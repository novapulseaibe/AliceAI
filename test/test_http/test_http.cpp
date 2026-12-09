#include <unity.h>
#include <string>
#include "core/http_util.h"

void setUp() {}
void tearDown() {}

void test_parse_url_https_defaults_and_path() {
    Url u;
    TEST_ASSERT_TRUE(parseUrl("https://n8n.example.com/webhook/aliceai", u));
    TEST_ASSERT_TRUE(u.https);
    TEST_ASSERT_EQUAL_STRING("n8n.example.com", u.host.c_str());
    TEST_ASSERT_EQUAL_UINT16(443, u.port);
    TEST_ASSERT_EQUAL_STRING("/webhook/aliceai", u.path.c_str());
}

void test_parse_url_http_with_port_and_no_path() {
    Url u;
    TEST_ASSERT_TRUE(parseUrl("http://192.168.1.5:8787", u));
    TEST_ASSERT_FALSE(u.https);
    TEST_ASSERT_EQUAL_UINT16(8787, u.port);
    TEST_ASSERT_EQUAL_STRING("/", u.path.c_str());
}

void test_parse_url_rejects_other_schemes_empty_hosts_and_header_injection() {
    Url u;
    TEST_ASSERT_FALSE(parseUrl("ftp://x.com/a", u));
    TEST_ASSERT_FALSE(parseUrl("https://", u));
    TEST_ASSERT_FALSE(parseUrl("https:///path", u));
    TEST_ASSERT_FALSE(parseUrl("https://a.com/x\r\nHost: evil", u));
    TEST_ASSERT_FALSE(parseUrl("https://a b.com/x", u));
    TEST_ASSERT_FALSE(parseUrl("http://a.com:99999/x", u));
}

void test_response_with_content_length() {
    HttpResponse r;
    TEST_ASSERT_TRUE(parseHttpResponse("HTTP/1.1 200 OK\r\nContent-Length: 5\r\n\r\nhello", r));
    TEST_ASSERT_EQUAL_INT(200, r.status);
    TEST_ASSERT_EQUAL_STRING("hello", r.body.c_str());
}

void test_response_chunked() {
    HttpResponse r;
    TEST_ASSERT_TRUE(parseHttpResponse(
        "HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhello\r\n6\r\n world\r\n0\r\n\r\n", r));
    TEST_ASSERT_EQUAL_STRING("hello world", r.body.c_str());
}

void test_response_close_delimited_and_empty_body() {
    HttpResponse r;
    TEST_ASSERT_TRUE(parseHttpResponse("HTTP/1.0 200 OK\r\n\r\nall of it", r));
    TEST_ASSERT_EQUAL_STRING("all of it", r.body.c_str());
    TEST_ASSERT_TRUE(parseHttpResponse("HTTP/1.1 401 Unauthorized\r\n\r\n", r));
    TEST_ASSERT_EQUAL_INT(401, r.status);
    TEST_ASSERT_EQUAL_STRING("", r.body.c_str());
}

void test_truncated_or_garbage_responses_are_rejected() {
    HttpResponse r;
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nContent-Length: 50\r\n\r\nshort", r));      // body cut
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nContent-Length: 5", r));                     // headers cut
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n5\r\nhel", r));  // chunk cut
    TEST_ASSERT_FALSE(parseHttpResponse("garbage", r));
    TEST_ASSERT_FALSE(parseHttpResponse("", r));
}

void test_hostile_chunk_sizes_are_rejected_without_looping() {
    HttpResponse r;
    // size that wraps pos+n+2 around (the parser would step back onto its own size line and accept garbage),
    // then 32-bit-style and huge sizes with too little data
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nfffffffffffffffe\r\n0\r\n\r\n", r));
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\nfffffffe\r\nab\r\n0\r\n\r\n", r));
    TEST_ASSERT_FALSE(parseHttpResponse("HTTP/1.1 200 OK\r\nTransfer-Encoding: chunked\r\n\r\n7fffffff\r\nab\r\n0\r\n\r\n", r));
}

void test_multipart_layout_and_total_length() {
    Multipart m = buildMultipart("BOUND", "20261202T143205-ab12", "2026-12-02T14:32:05Z", "20261202T143205-ab12.wav");
    TEST_ASSERT_EQUAL_STRING("multipart/form-data; boundary=BOUND", m.contentType.c_str());
    TEST_ASSERT_TRUE(m.head.find("name=\"id\"\r\n\r\n20261202T143205-ab12\r\n") != std::string::npos);
    TEST_ASSERT_TRUE(m.head.find("name=\"recorded_at\"\r\n\r\n2026-12-02T14:32:05Z\r\n") != std::string::npos);
    TEST_ASSERT_TRUE(m.head.find("name=\"audio\"; filename=\"20261202T143205-ab12.wav\"") != std::string::npos);
    TEST_ASSERT_TRUE(m.head.find("Content-Type: audio/wav\r\n\r\n") != std::string::npos);
    TEST_ASSERT_EQUAL_STRING("\r\n--BOUND--\r\n", m.tail.c_str());
    TEST_ASSERT_EQUAL_UINT(m.head.size() + 1000 + m.tail.size(), m.total(1000));
}

int main(int, char**) {
    UNITY_BEGIN();
    RUN_TEST(test_parse_url_https_defaults_and_path);
    RUN_TEST(test_parse_url_http_with_port_and_no_path);
    RUN_TEST(test_parse_url_rejects_other_schemes_empty_hosts_and_header_injection);
    RUN_TEST(test_response_with_content_length);
    RUN_TEST(test_response_chunked);
    RUN_TEST(test_response_close_delimited_and_empty_body);
    RUN_TEST(test_truncated_or_garbage_responses_are_rejected);
    RUN_TEST(test_hostile_chunk_sizes_are_rejected_without_looping);
    RUN_TEST(test_multipart_layout_and_total_length);
    return UNITY_END();
}
