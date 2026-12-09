#include "net/sync_client.h"
#include <Arduino.h>
#include <NetworkClient.h>
#include <NetworkClientSecure.h>
#include <algorithm>
#include <cstdio>
#include <sys/stat.h>
#include "core/http_util.h"
#include "hal/config.h"
#include "hal/fsutil.h"
#include "hal/notes_store.h"

static bool (*abortFn)() = nullptr;
void syncSetAbortCheck(bool (*fn)()) { abortFn = fn; }
static bool aborted() { return abortFn && abortFn(); }

static const size_t kMaxResponse = 64 * 1024 + 2048;  // contract: body up to 64 KB, plus headers
static int lastHttpStatus = 0;
int syncLastHttpStatus() { return lastHttpStatus; }

static const uint32_t kConnectMs = 10000, kResponseMs = 180000;  // Whisper on a long note can take minutes

static std::string isoUtc(time_t t) {
    if (t < 1700000000) return "";  // clock was unset when recorded (old firmware stored uptime): date unknown
    struct tm tm;
    gmtime_r(&t, &tm);
    char b[24];
    strftime(b, sizeof b, "%Y-%m-%dT%H:%M:%SZ", &tm);
    return b;
}

static bool sendAll(NetworkClient& c, const uint8_t* p, size_t n) {
    while (n) {
        size_t w = c.write(p, n);
        if (w == 0) return false;
        p += w;
        n -= w;
    }
    return true;
}

// Returns the HTTP status (>0) with `body` set, 0 on any transport problem, -1 when the user aborted.
static int post(const Config& cfg, const Url& u, const std::string& wavPath, size_t wavBytes, const NoteMeta& m,
                std::string& body) {
    NetworkClientSecure tls;
    NetworkClient plain;
    NetworkClient* c = &plain;
    if (u.https) { tls.useBuiltinCACertBundle(); c = &tls; }  // certificates are always verified
    c->setTimeout(15);
    if (!c->connect(u.host.c_str(), u.port, kConnectMs)) return 0;

    Multipart mp = buildMultipart("----AliceAI" + m.id, m.id, isoUtc(m.recordedAt), m.id + ".wav");
    std::string hdr = "POST " + u.path + " HTTP/1.1\r\nHost: " + u.host +
                      (u.port == (u.https ? 443 : 80) ? "" : ":" + std::to_string(u.port)) +
                      "\r\nAuthorization: Bearer " + cfg.token + "\r\nContent-Type: " + mp.contentType +
                      "\r\nContent-Length: " + std::to_string(mp.total(wavBytes)) + "\r\nConnection: close\r\n\r\n";
    if (!sendAll(*c, (const uint8_t*)hdr.data(), hdr.size()) ||
        !sendAll(*c, (const uint8_t*)mp.head.data(), mp.head.size())) return 0;

    FILE* f = fopen(wavPath.c_str(), "rb");
    if (!f) return 0;
    uint8_t* buf = (uint8_t*)malloc(8192);
    if (!buf) { fclose(f); return 0; }
    bool ok = true;
    size_t left = wavBytes;
    while (left && ok) {
        if (aborted()) { free(buf); fclose(f); c->stop(); return -1; }
        size_t n = fread(buf, 1, std::min(left, (size_t)8192), f);
        if (n == 0) { ok = false; break; }  // file shorter than its size: do not send a corrupt body
        ok = sendAll(*c, buf, n);
        left -= n;
    }
    free(buf);
    fclose(f);
    if (!ok || !sendAll(*c, (const uint8_t*)mp.tail.data(), mp.tail.size())) return 0;

    std::string raw;
    uint32_t t0 = millis();
    while ((c->connected() || c->available()) && millis() - t0 < kResponseMs && raw.size() < kMaxResponse) {
        if (aborted()) { c->stop(); return -1; }
        int n = c->available();
        if (n <= 0) { delay(20); continue; }
        char tmp[512];
        n = c->read((uint8_t*)tmp, std::min(n, (int)sizeof tmp));
        if (n > 0) raw.append(tmp, n);
    }
    c->stop();
    HttpResponse r;
    if (!parseHttpResponse(raw, r)) return 0;
    body = r.body;
    return r.status;
}

SyncKind syncOne(NoteMeta& m) {
    lastHttpStatus = 0;
    auto fail = [&](SyncKind k) {
        if (m.attempts < 255) m.attempts++;
        noteWriteMeta(m);
        return k;
    };
    Config cfg = configLoad();
    Url u;
    if (!parseUrl(cfg.url, u) || cfg.token.empty()) return fail(SyncKind::NetworkError);
    std::string wav = noteFile(m.id, "wav");
    struct stat st;
    if (stat(wav.c_str(), &st) != 0 || st.st_size <= 44) return fail(SyncKind::LocalError);   // nothing to send: skip this note, not the queue

    std::string body;
    int status = post(cfg, u, wav, (size_t)st.st_size, m, body);
    lastHttpStatus = status > 0 ? status : 0;
    if (status < 0) return SyncKind::Aborted;   // not a failure: no attempt counted
    if (status == 0) return fail(SyncKind::NetworkError);
    if (status == 401 || status == 403) return fail(SyncKind::AuthFailed);
    if (status != 200) return fail(SyncKind::ServerError);

    NoteMeta done = m;
    std::string md;
    if (!applyServerResponse(done, body, md)) return fail(SyncKind::ServerError);
    // markdown first: a crash between the two writes leaves the note Pending and the next sync rewrites the same .md
    std::string mdPath = noteFile(m.id, "md");
    if (!fsMkdirs(dirOf(mdPath)) || !fsWriteAtomic(mdPath, md) || !noteWriteMeta(done)) return fail(SyncKind::ServerError);
    m = done;
    return SyncKind::Ok;
}

int syncAllPending(SyncKind* firstFailure) {
    std::vector<NoteMeta> pending;
    for (auto& n : notesScan()) if (n.status == Status::Pending) pending.push_back(n);
    std::sort(pending.begin(), pending.end(), [](const NoteMeta& a, const NoteMeta& b) {
        return a.recordedAt != b.recordedAt ? a.recordedAt < b.recordedAt : a.id < b.id;
    });
    int done = 0;
    if (firstFailure) *firstFailure = SyncKind::Ok;
    for (auto& n : pending) {
        SyncKind k = syncOne(n);
        if (k == SyncKind::Ok) { done++; continue; }
        if (firstFailure && *firstFailure == SyncKind::Ok) *firstFailure = k;
        if (syncStopsQueue(k)) break;
    }
    return done;
}
