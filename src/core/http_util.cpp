#include "core/http_util.h"
#include <cctype>
#include <cstdlib>

static bool hasBadChar(const std::string& s) {
    for (unsigned char c : s) if (c <= 0x20 || c == 0x7F) return true;
    return false;
}

bool parseUrl(const std::string& s, Url& out) {
    if (hasBadChar(s)) return false;
    Url u;
    std::string rest;
    if (s.rfind("https://", 0) == 0) { u.https = true; u.port = 443; rest = s.substr(8); }
    else if (s.rfind("http://", 0) == 0) { u.https = false; u.port = 80; rest = s.substr(7); }
    else return false;
    size_t slash = rest.find('/');
    std::string authority = slash == std::string::npos ? rest : rest.substr(0, slash);
    u.path = slash == std::string::npos ? "/" : rest.substr(slash);
    size_t colon = authority.find(':');
    u.host = colon == std::string::npos ? authority : authority.substr(0, colon);
    if (u.host.empty()) return false;
    for (unsigned char c : u.host) if (!(isalnum(c) || c == '.' || c == '-')) return false;
    if (colon != std::string::npos) {
        std::string p = authority.substr(colon + 1);
        if (p.empty() || p.size() > 5) return false;
        for (unsigned char c : p) if (!isdigit(c)) return false;
        long v = strtol(p.c_str(), nullptr, 10);
        if (v < 1 || v > 65535) return false;
        u.port = (uint16_t)v;
    }
    out = u;
    return true;
}

static std::string lower(std::string s) {
    for (auto& c : s) c = (char)tolower((unsigned char)c);
    return s;
}

static const size_t kMaxChunkedBody = 128 * 1024;   // contract: responses are at most 64 KB

static bool decodeChunked(const std::string& in, std::string& out) {
    size_t pos = 0;
    std::string body;
    for (;;) {
        size_t eol = in.find("\r\n", pos);
        if (eol == std::string::npos) return false;
        std::string sizeHex = in.substr(pos, eol - pos);
        size_t semi = sizeHex.find(';');
        if (semi != std::string::npos) sizeHex.resize(semi);
        if (sizeHex.empty() || sizeHex.size() > 8) return false;   // > 4 GB is hostile; also keeps n small
        for (unsigned char c : sizeHex) if (!isxdigit(c)) return false;
        size_t n = (size_t)strtoul(sizeHex.c_str(), nullptr, 16);
        pos = eol + 2;
        if (n == 0) { out = body; return true; }
        size_t left = in.size() - pos;                              // pos <= in.size() here: no wrap-around
        if (n > left || left - n < 2 || body.size() + n > kMaxChunkedBody) return false;
        body.append(in, pos, n);
        pos += n;
        if (in.compare(pos, 2, "\r\n") != 0) return false;
        pos += 2;
    }
}

bool parseHttpResponse(const std::string& raw, HttpResponse& out) {
    size_t hdrEnd = raw.find("\r\n\r\n");
    if (hdrEnd == std::string::npos) return false;
    std::string head = raw.substr(0, hdrEnd);
    std::string body = raw.substr(hdrEnd + 4);
    if (head.rfind("HTTP/1.", 0) != 0 || head.size() < 12) return false;
    int status = atoi(head.substr(9, 3).c_str());
    if (status < 100 || status > 599) return false;

    bool chunked = false;
    long contentLength = -1;
    size_t pos = head.find("\r\n");
    while (pos != std::string::npos) {
        size_t next = head.find("\r\n", pos + 2);
        std::string line = head.substr(pos + 2, next == std::string::npos ? std::string::npos : next - pos - 2);
        size_t colon = line.find(':');
        if (colon != std::string::npos) {
            std::string name = lower(line.substr(0, colon));
            std::string value = lower(line.substr(colon + 1));
            if (name == "content-length") contentLength = atol(value.c_str());
            else if (name == "transfer-encoding" && value.find("chunked") != std::string::npos) chunked = true;
        }
        pos = next;
    }

    HttpResponse r;
    r.status = status;
    if (chunked) {
        if (!decodeChunked(body, r.body)) return false;
    } else if (contentLength >= 0) {
        if ((long)body.size() < contentLength) return false;  // body cut short
        r.body = body.substr(0, (size_t)contentLength);
    } else {
        r.body = body;  // close-delimited
    }
    out = r;
    return true;
}

Multipart buildMultipart(const std::string& b, const std::string& id, const std::string& iso, const std::string& fn) {
    Multipart m;
    m.contentType = "multipart/form-data; boundary=" + b;
    m.head = "--" + b + "\r\nContent-Disposition: form-data; name=\"id\"\r\n\r\n" + id + "\r\n" +
             "--" + b + "\r\nContent-Disposition: form-data; name=\"recorded_at\"\r\n\r\n" + iso + "\r\n" +
             "--" + b + "\r\nContent-Disposition: form-data; name=\"audio\"; filename=\"" + fn + "\"\r\n" +
             "Content-Type: audio/wav\r\n\r\n";
    m.tail = "\r\n--" + b + "--\r\n";
    return m;
}
