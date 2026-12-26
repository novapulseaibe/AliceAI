#include "net/viewer.h"
#include <Arduino.h>
#include <ESPmDNS.h>
#include <WebServer.h>
#include <WiFi.h>
#include <cstdio>
#include <mbedtls/base64.h>
#include <sys/stat.h>
#include "core/ids.h"
#include "core/meta.h"
#include "hal/agenda_store.h"
#include "hal/config.h"
#include "hal/fsutil.h"
#include "core/tags.h"
#include "hal/notes_store.h"
#include "hal/tags_store.h"
#include "net/sync_client.h"

extern const char indexHtml[] asm("_binary_data_viewer_index_html_start");
extern const char indexHtmlEnd[] asm("_binary_data_viewer_index_html_end");
extern const char appJs[] asm("_binary_data_viewer_app_js_start");
extern const char appJsEnd[] asm("_binary_data_viewer_app_js_end");
extern const char appCss[] asm("_binary_data_viewer_app_css_start");
extern const char appCssEnd[] asm("_binary_data_viewer_app_css_end");

extern const uint8_t alicePortrait[] asm("_binary_data_viewer_alice_webp_start");
extern const uint8_t alicePortraitEnd[] asm("_binary_data_viewer_alice_webp_end");

static const uint32_t kIdleMs = 10 * 60 * 1000;
static WebServer* web = nullptr;
static std::string pass;
static uint32_t lastReqMs = 0;

static void sendAsset(const char* start, const char* end, const char* type) {
    web->send_P(200, type, start, end - start - 1);  // embed_txtfiles appends a NUL terminator: not part of the file
}

// Streams a file with optional single "Range: bytes=a-b" (what <audio> uses to seek).
static void sendFile(const std::string& path, const char* type, bool download) {
    struct stat st;
    FILE* f = stat(path.c_str(), &st) == 0 ? fopen(path.c_str(), "rb") : nullptr;
    if (!f) { web->send(404, "text/plain", "introuvable"); return; }
    size_t total = st.st_size, from = 0, to = total ? total - 1 : 0;
    int code = 200;
    String range = web->header("Range");
    if (range.startsWith("bytes=")) {
        long a = -1, b = -1;
        if (sscanf(range.c_str() + 6, "%ld-%ld", &a, &b) >= 1 && a >= 0 && (size_t)a < total) {
            from = a;
            if (b >= a && (size_t)b < total) to = b;
            code = 206;
        } else {
            fclose(f);
            web->sendHeader("Content-Range", "bytes */" + String((unsigned)total));
            web->send(416, "text/plain", "plage invalide");
            return;
        }
    }
    size_t len = total ? to - from + 1 : 0;
    web->sendHeader("Accept-Ranges", "bytes");
    if (code == 206) web->sendHeader("Content-Range", "bytes " + String((unsigned)from) + "-" + String((unsigned)to) + "/" + String((unsigned)total));
    if (download) web->sendHeader("Content-Disposition", "attachment");
    web->setContentLength(len);
    web->send(code, type, "");  // headers only, body streamed below
    fseek(f, from, SEEK_SET);
    uint8_t* buf = (uint8_t*)malloc(4096);
    NetworkClient c = web->client();
    while (buf && len && c.connected()) {
        size_t n = fread(buf, 1, len < 4096 ? len : 4096, f);
        if (n == 0 || c.write(buf, n) != n) break;
        len -= n;
    }
    free(buf);
    fclose(f);
}

// HTTP Basic: "Authorization: Basic base64(aliceai:password)", compared in constant time.
// (WebServer::authenticate() rejected correct credentials here, so it is not used.)
static bool authOk() {
    String h = web->header("Authorization");
    if (!h.startsWith("Basic ")) return false;
    String b64 = h.substring(6);
    b64.trim();
    unsigned char out[160];
    size_t n = 0;
    int rc = mbedtls_base64_decode(out, sizeof out, &n, (const unsigned char*)b64.c_str(), b64.length());
    std::string want = "aliceai:" + pass;
    if (rc != 0) return false;
    if (n != want.size()) return false;
    unsigned char diff = 0;
    for (size_t i = 0; i < n; i++) diff |= out[i] ^ (unsigned char)want[i];
    return diff == 0;
}

static void dispatch() {
    lastReqMs = millis();
    if (!authOk()) {
        web->requestAuthentication(BASIC_AUTH, "AliceAI");
        return;
    }
    String uri = web->uri();
    HTTPMethod m = web->method();
    if (m == HTTP_GET && uri == "/") return sendAsset(indexHtml, indexHtmlEnd, "text/html; charset=utf-8");
    if (m == HTTP_GET && uri == "/app.js") return sendAsset(appJs, appJsEnd, "text/javascript; charset=utf-8");
    if (m == HTTP_GET && uri == "/alice.webp") {   // embed_files: binary, no NUL appended
        web->sendHeader("Cache-Control", "max-age=86400");
        return web->send_P(200, "image/webp", reinterpret_cast<PGM_P>(alicePortrait), alicePortraitEnd - alicePortrait);
    }
    if (m == HTTP_GET && uri == "/app.css") return sendAsset(appCss, appCssEnd, "text/css; charset=utf-8");
    if (m == HTTP_GET && uri == "/api/notes") {
        std::string j = buildIndexJson(notesScan());
        web->send(200, "application/json; charset=utf-8", j.c_str());
        return;
    }
    if (m == HTTP_GET && uri == "/api/agenda") {   // Google-only events of the synced month
        web->send(200, "application/json; charset=utf-8", agendaLoad().c_str());
        return;
    }
    if (m == HTTP_PUT && uri == "/api/agenda/sync") {   // PUT like the other writes: no cross-site form can send it
        SyncKind k = agendaSyncNow();   // blocks the viewer for the few seconds the server needs
        if (k != SyncKind::Ok) {
            String why = k == SyncKind::LocalError ? "Sync Google impossible : serveur, jeton ou horloge manquant (Réglages)."
                : k == SyncKind::AuthFailed ? "Jeton refusé par le serveur."
                : k == SyncKind::NetworkError ? "Serveur injoignable."
                : k == SyncKind::Aborted ? "Interrompu."
                : syncLastHttpStatus() == 501 ? "Google n'est pas configuré sur le serveur."
                : "Le serveur a refusé la synchronisation (code " + String(syncLastHttpStatus()) + ").";
            web->send(502, "text/plain; charset=utf-8", why);
            return;
        }
        web->send(200, "application/json; charset=utf-8", agendaLoad().c_str());
        return;
    }
    if (uri == "/api/tags") {
        if (m == HTTP_GET) {
            std::string j = tagListToJson(tagsLoad());
            web->send(200, "application/json; charset=utf-8", j.c_str());
            return;
        }
        if (m == HTTP_PUT) {   // PUT with a JSON body: not sendable by a cross-site form (see the tasks route)
            std::vector<std::string> tags;
            if (!tagListFromJson(web->arg("plain").c_str(), tags)) { web->send(400, "text/plain", "liste invalide"); return; }
            if (!tagsSave(tags)) { web->send(500, "text/plain", "ecriture impossible"); return; }
            std::string j = tagListToJson(tagsLoad());   // what is really stored (sanitized)
            web->send(200, "application/json; charset=utf-8", j.c_str());
            return;
        }
    }
    if (uri.startsWith("/api/notes/")) {
        String rest = uri.substring(11);
        int slash = rest.indexOf('/');
        std::string id = (slash < 0 ? rest : rest.substring(0, slash)).c_str();
        String sub = slash < 0 ? "" : rest.substring(slash);
        if (!isValidNoteId(id)) { web->send(400, "text/plain", "identifiant invalide"); return; }
        if (m == HTTP_GET && sub == "/audio") return sendFile(noteFile(id, "wav"), "audio/wav", false);
        if (m == HTTP_GET && sub == "/note") return sendFile(noteFile(id, "md"), "text/markdown; charset=utf-8", false);
        // PUT (not POST): a cross-site page cannot send it without a CORS preflight, which this server never answers.
        // PUT /api/notes/<id>/tasks/<n>/done or /open
        if (m == HTTP_PUT && sub.startsWith("/tasks/")) {
            int s2 = sub.indexOf('/', 7);
            String num = s2 < 0 ? String("") : sub.substring(7, s2);
            String act = s2 < 0 ? String("") : sub.substring(s2 + 1);
            bool digits = num.length() > 0 && num.length() <= 2;
            for (size_t i = 0; i < num.length(); i++) digits = digits && isdigit((unsigned char)num[i]);
            std::string text;
            NoteMeta nm;
            if (!digits || (act != "done" && act != "open") || !fsReadAll(noteFile(id, "json"), text, 8 * 1024) ||
                !metaFromJson(text, nm) || nm.id != id || !setTaskDone(nm, (size_t)num.toInt(), act == "done")) {
                web->send(404, "text/plain", "introuvable");
                return;
            }
            if (!noteWriteMeta(nm)) { web->send(500, "text/plain", "ecriture impossible"); return; }
            web->send(204);
            return;
        }
        // PUT /api/notes/<id>: corrected title, tags and tasks (PUT for the same cross-site reason)
        if (m == HTTP_PUT && sub == "") {
            std::string text, md;
            NoteMeta nm;
            if (!fsReadAll(noteFile(id, "json"), text, 8 * 1024) || !metaFromJson(text, nm) || nm.id != id) {
                web->send(404, "text/plain", "introuvable");
                return;
            }
            NoteMeta before = nm;
            if (!applyNoteEdit(nm, web->arg("plain").c_str())) { web->send(400, "text/plain", "correction invalide"); return; }
            std::string mdPath = noteFile(id, "md");
            if (fsReadAll(mdPath, md, 64 * 1024) && !fsWriteAtomic(mdPath, editedMarkdown(md, before, nm))) {
                web->send(500, "text/plain", "ecriture impossible");
                return;
            }
            if (!noteWriteMeta(nm)) { web->send(500, "text/plain", "ecriture impossible"); return; }
            web->send(204);
            return;
        }
        if (m == HTTP_DELETE && sub == "") {
            for (const char* ext : {"json", "json.tmp", "wav", "md", "md.tmp"}   /* json first: a half-done delete never leaves a listed note without audio */) remove(noteFile(id, ext).c_str());
            web->send(204);
            return;
        }
    }
    web->send(404, "text/plain", "introuvable");
}

bool viewerStart() {
    pass = configLoad().viewerPass;
    if (pass.empty()) return false;
    if (web) viewerStop();
    WiFi.setSleep(false);  // modem sleep makes the board miss incoming connections
    web = new WebServer(80);
    const char* keys[] = {"Range"};
    web->collectHeaders(keys, 1);
    web->onNotFound(dispatch);
    web->begin();
    MDNS.begin("aliceai");
    Serial.printf("[viewer] listening on %s\n", WiFi.localIP().toString().c_str());
    lastReqMs = millis();
    return true;
}

void viewerLoop() {
    if (!web) return;
    web->handleClient();
    if (millis() - lastReqMs > kIdleMs) viewerStop();
}

void viewerStop() {
    if (!web) return;
    web->stop();
    delete web;
    web = nullptr;
    MDNS.end();
}

bool viewerRunning() { return web != nullptr; }
