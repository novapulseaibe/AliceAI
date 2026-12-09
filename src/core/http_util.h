#pragma once
#include <cstddef>
#include <cstdint>
#include <string>

struct Url { bool https = true; std::string host; uint16_t port = 443; std::string path = "/"; };

// http(s)://host[:port][/path]. Rejects any other scheme, an empty host, control characters or spaces
// anywhere (header injection), and ports outside 1..65535.
bool parseUrl(const std::string& s, Url& out);

struct HttpResponse { int status = 0; std::string body; };

// Parses a complete raw HTTP/1.x response (Content-Length, chunked, or close-delimited body).
// False when the header block, the declared body or a chunk is incomplete, or when it is not HTTP.
bool parseHttpResponse(const std::string& raw, HttpResponse& out);

struct Multipart {
    std::string contentType, head, tail;
    size_t total(size_t fileBytes) const { return head.size() + fileBytes + tail.size(); }
};
// Fields `id` and `recorded_at`, then the WAV as field `audio`. Stream: head, file bytes, tail.
Multipart buildMultipart(const std::string& boundary, const std::string& id, const std::string& recordedAtIso,
                         const std::string& filename);
