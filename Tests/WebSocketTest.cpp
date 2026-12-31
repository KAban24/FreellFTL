#include "protocol/websocket.hpp"

#include <atomic>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <string_view>
#include <thread>
#include <vector>

using namespace ftl::protocol;
using ftl::i64;
using ftl::u16;
using ftl::u32;
using ftl::u64;
using ftl::u8;
using ftl::usize;

namespace {

int gChecks = 0;

#define CHECK(condition)                                                        \
    do {                                                                        \
        ++gChecks;                                                              \
        if (!(condition)) {                                                     \
            std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, __LINE__, \
                         #condition);                                           \
            std::fflush(stderr);                                                \
            std::abort();                                                       \
        }                                                                       \
    } while (false)

using Clock = std::chrono::steady_clock;

i64 elapsedMs(Clock::time_point start) noexcept {
    return static_cast<i64>(
        std::chrono::duration_cast<std::chrono::milliseconds>(Clock::now() - start)
            .count());
}

template <typename Predicate>
bool waitUntil(Predicate predicate, i64 timeoutMs) {
    const Clock::time_point start = Clock::now();
    while (!predicate()) {
        if (elapsedMs(start) > timeoutMs) {
            return false;
        }
        std::this_thread::sleep_for(std::chrono::milliseconds(1));
    }
    return true;
}

ftl::net::ByteSpan bytesOf(const char* text) noexcept {
    return ftl::net::ByteSpan(text, std::strlen(text));
}

ftl::net::ByteSpan bytesOf(const std::vector<u8>& data) noexcept {
    return ftl::net::ByteSpan(data.data(), data.size());
}

std::string hexText(const u8 digest[20]) {
    char hex[41];
    sha1::hex(digest, hex);
    return std::string(hex);
}

void checkSha1(const char* name, const u8* data, usize length,
               const char* expected) {
    u8 digest[20];
    sha1::hash(data, length, digest);
    const std::string got = hexText(digest);
    if (got != expected) {
        std::fprintf(stderr, "SHA1 %s: got %s expected %s\n",
                     name, got.c_str(), expected);
    }
    CHECK(got == expected);
}

void testSha1() {
    checkSha1("empty", nullptr, 0,
              "da39a3ee5e6b4b0d3255bfef95601890afd80709");
    checkSha1("abc", reinterpret_cast<const u8*>("abc"), 3,
              "a9993e364706816aba3e25717850c26c9cd0d89d");
    const char* long1 =
        "abcdbcdecdefdefgefghfghighijhijkijkljklmklmnlmnomnopnopq";
    checkSha1("448", reinterpret_cast<const u8*>(long1), std::strlen(long1),
              "84983e441c3bd26ebaae4aa1f95129e5e54670f1");
    const char* long2 =
        "abcdefghbcdefghicdefghijdefghijkefghijklfghijklmghijklmnhijklmno"
        "ijklmnopjklmnopqklmnopqrlmnopqrsmnopqrstnopqrstu";
    checkSha1("896", reinterpret_cast<const u8*>(long2), std::strlen(long2),
              "a49b2446a02c645bf419f995b67091253a04a259");

    struct boundaryVector {
        usize length;
        const char* hex;
    };
    const boundaryVector boundaries[] = {
        {55, "c1c8bbdc22796e28c0e15163d20899b65621d65a"},
        {56, "c2db330f6083854c99d4b5bfb6e8f29f201be699"},
        {57, "f08f24908d682555111be7ff6f004e78283d989a"},
        {63, "03f09f5b158a7a8cdad920bddc29b81c18a551f5"},
        {64, "0098ba824b5c16427bd7a1122a5a442a25ec644d"},
        {65, "11655326c708d70319be2610e8a57d9a5b959d3b"},
    };
    for (const boundaryVector& item : boundaries) {
        std::vector<u8> data(item.length, static_cast<u8>('a'));
        checkSha1("boundary", data.data(), data.size(), item.hex);
        for (usize chunk : {usize(1), usize(2), usize(7), usize(13),
                            usize(64), usize(65)}) {
            sha1 hasher;
            usize position = 0;
            while (position < data.size()) {
                const usize take =
                    data.size() - position < chunk ? data.size() - position
                                                   : chunk;
                hasher.update(data.data() + position, take);
                position += take;
            }
            u8 digest[20];
            hasher.final(digest);
            CHECK(hexText(digest) == item.hex);
        }
    }
    std::vector<u8> million(1000000u, static_cast<u8>('a'));
    checkSha1("1M", million.data(), million.size(),
              "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    {
        sha1 hasher;
        for (usize i = 0; i < million.size(); i += 997u) {
            const usize take = million.size() - i < 997u ? million.size() - i
                                                          : 997u;
            hasher.update(million.data() + i, take);
        }
        u8 digest[20];
        hasher.final(digest);
        CHECK(hexText(digest) ==
              "34aa973cd4c4daa4f61eeb2bdbad27316534016f");
    }
    {
        u8 digest[20];
        sha1::hash(ftl::span<const u8>(
                       reinterpret_cast<const u8*>("abc"), 3),
                   digest);
        CHECK(hexText(digest) ==
              "a9993e364706816aba3e25717850c26c9cd0d89d");
        char b64[64];
        usize b64Length = 0;
        CHECK(sha1::base64(digest, 20, b64, sizeof(b64), &b64Length));
        CHECK(b64Length == 28u);
        CHECK(std::string(b64, b64Length) == "qZk+NkcGgWq6PiVxeFDCbJzQ2J0=");
        CHECK(!sha1::base64(digest, 20, b64, 27, &b64Length));
        CHECK(!sha1::base64(nullptr, 1, b64, sizeof(b64), &b64Length));
    }
}

void testHandshake() {
    const char* validRequest =
        "GET /chat?room=1&x=2 HTTP/1.1\r\n"
        "Host: server.example.com\r\n"
        "Upgrade: websocket\r\n"
        "Connection: keep-alive, Upgrade\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Protocol: chat, superchat\r\n"
        "Cookie: sid=42\r\n"
        "X-Custom: hello\r\n"
        "\r\n";
    wsHandshakeRequest request;
    usize headerBytes = 0;
    CHECK(wsParseHttpUpgrade(bytesOf(validRequest), &request, &headerBytes) ==
          wsHandshakeError::ok);
    CHECK(headerBytes == std::strlen(validRequest));
    CHECK(request.pathLength == 5u);
    CHECK(std::string(request.path, request.pathLength) == "/chat");
    CHECK(std::string(request.query, request.queryLength) == "room=1&x=2");
    CHECK(std::string(request.key, request.keyLength) ==
          "dGhlIHNhbXBsZSBub25jZQ==");
    CHECK(std::string(request.cookie, request.cookieLength) == "sid=42");
    CHECK(std::string(request.subprotocol, request.subprotocolLength) ==
          "chat, superchat");
    CHECK(request.hasHost);
    CHECK(wsPathMatches(request, "/chat"));
    CHECK(!wsPathMatches(request, "/other"));
    CHECK(wsPathMatches(request, ""));

    char accept[29];
    CHECK(wsComputeAccept(request.key, request.keyLength, accept, sizeof(accept)));
    CHECK(std::string(accept) == "s3pPLMBiTxaQ9kYGzzhZRbK+xOo=");

    char response[512];
    usize written = 0;
    CHECK(wsBuildUpgradeResponse(request.key, request.keyLength, "chat",
                                 ftl::net::MutableByteSpan(response,
                                                           sizeof(response)),
                                 &written));
    const std::string responseText(response, written);
    CHECK(responseText.find("HTTP/1.1 101 Switching Protocols\r\n") == 0);
    CHECK(responseText.find("Upgrade: websocket\r\n") != std::string::npos);
    CHECK(responseText.find("Connection: Upgrade\r\n") != std::string::npos);
    CHECK(responseText.find("Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n") !=
          std::string::npos);
    CHECK(responseText.find("Sec-WebSocket-Protocol: chat\r\n") !=
          std::string::npos);
    CHECK(responseText.size() >= 4u &&
          responseText.compare(responseText.size() - 4u, 4u, "\r\n\r\n") == 0);

    CHECK(wsBuildUpgradeResponse("bad", 3, nullptr,
                                 ftl::net::MutableByteSpan(response,
                                                           sizeof(response)),
                                 &written) == false);
    {
        const usize n = wsBuildErrorResponse(
            426, ftl::net::MutableByteSpan(response, sizeof(response)));
        const std::string errorText(response, n);
        CHECK(errorText.find("HTTP/1.1 426 Upgrade Required\r\n") == 0);
        CHECK(errorText.find("Sec-WebSocket-Version: 13\r\n") !=
              std::string::npos);
    }
    {
        const usize n = wsBuildErrorResponse(
            404, ftl::net::MutableByteSpan(response, sizeof(response)));
        CHECK(std::string(response, n).find("HTTP/1.1 404 Not Found\r\n") == 0);
    }

    const char* lowerRequest =
        "GET /ws HTTP/1.1\r\n"
        "host: localhost\r\n"
        "upgrade: WebSocket\r\n"
        "connection: keep-alive, upgrade\r\n"
        "sec-websocket-key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "sec-websocket-version: 13\r\n"
        "\r\n";
    CHECK(wsParseHttpUpgrade(bytesOf(lowerRequest), &request, &headerBytes) ==
          wsHandshakeError::ok);
    CHECK(request.pathLength == 3u);
    CHECK(request.queryLength == 0u);

    // Incomplete request: only a prefix, then completion.
    {
        std::string partial(validRequest);
        partial.resize(40);
        CHECK(wsParseHttpUpgrade(bytesOf(partial.c_str()), &request,
                                 &headerBytes) ==
              wsHandshakeError::incomplete);
        CHECK(wsParseHttpUpgrade(bytesOf(validRequest), &request,
                                 &headerBytes) == wsHandshakeError::ok);
    }
    // Header size limit.
    CHECK(wsParseHttpUpgrade(bytesOf(validRequest), &request, &headerBytes,
                             64u) == wsHandshakeError::badRequest);

    auto expectBad = [](const std::string& text,
                        wsHandshakeError expected) {
        wsHandshakeRequest parsed;
        usize consumed = 0;
        CHECK(wsParseHttpUpgrade(bytesOf(text.c_str()), &parsed, &consumed) ==
              expected);
    };
    // Wrong method.
    expectBad(
        "POST /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    // Missing upgrade.
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nConnection: Upgrade\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    // Missing connection upgrade.
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    // Missing version.
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    // Wrong version -> 426.
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 8\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::upgradeRequired);
    // Invalid keys.
    const char* badKeys[] = {
        "short",
        "dGhlIHNhbXBsZSBub25jZQ=",
        "dGhlIHNhbXBsZSBub25jZQ===",
        "dGhlIHNhbXBsZSBub25jZR==",
        "dGhlIHNhbXBsZSBub25j!Q==",
        "AAAAAAAAAAAAAAAAAAAAAB==",
    };
    for (const char* badKey : badKeys) {
        CHECK(!wsIsValidKey(badKey, std::strlen(badKey)));
        std::string bad =
            "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: ";
        bad += badKey;
        bad += "\r\n\r\n";
        expectBad(bad, wsHandshakeError::badRequest);
    }
    // Duplicate key / duplicate version / header folding / bad header name.
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
        " folded\r\n\r\n",
        wsHandshakeError::badRequest);
    expectBad(
        "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
        "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
        "Bad Name: x\r\n"
        "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n",
        wsHandshakeError::badRequest);

    {
        char requestText[512];
        usize n = 0;
        CHECK(wsClientRequest(
            "example.com:8080", "/ws?z=1", "dGhlIHNhbXBsZSBub25jZQ==", 24,
            "chat", ftl::net::MutableByteSpan(requestText, sizeof(requestText)),
            &n));
        const std::string built(requestText, n);
        wsHandshakeRequest parsed;
        usize consumed = 0;
        CHECK(wsParseHttpUpgrade(
                  ftl::net::ByteSpan(requestText, n), &parsed, &consumed) ==
              wsHandshakeError::ok);
        CHECK(std::string(parsed.path, parsed.pathLength) == "/ws");
        CHECK(std::string(parsed.query, parsed.queryLength) == "z=1");
        CHECK(std::string(parsed.subprotocol, parsed.subprotocolLength) ==
              "chat");
        CHECK(built.find("Host: example.com:8080\r\n") != std::string::npos);
    }
    // Host header validation: reject CRLF injection and malformed authority
    // values before touching the output buffer.
    {
        const char* badHosts[] = {
            "evil\r\nX-Injected: 1",
            "evil\nX-Injected: 1",
            "a b",
            "host/path",
            "",
            "host:0",
            "host:65536",
            "host:",
            ":80",
            "[::1",
            "[::1]x",
            "user@host",
            "host?q=1",
            "host#frag",
            "1.2.3.4.5",
            "999.1.1.1",
            "a..b",
            "-bad.example",
            "bad-.example",
            "host\\evil",
            "host,evil",
            "host\r\n",
            nullptr,
        };
        for (const char* badHost : badHosts) {
            char requestText[256];
            std::memset(requestText, 'Z', sizeof(requestText));
            usize n = 123u;
            CHECK(!wsClientRequest(
                badHost, "/ws", "dGhlIHNhbXBsZSBub25jZQ==", 24, "chat",
                ftl::net::MutableByteSpan(requestText, sizeof(requestText)),
                &n));
            CHECK(n == 0u);
            CHECK(requestText[0] == 'Z');
            CHECK(std::memchr(requestText, 'Z', sizeof(requestText)) != nullptr);
            CHECK(std::string(requestText, sizeof(requestText))
                      .find("X-Injected") == std::string::npos);
        }
        const char* goodHosts[] = {
            "127.0.0.1",
            "localhost",
            "example.com:8080",
            "[::1]:8080",
            "[::1]",
            "[2001:db8::1]:443",
            "example.com",
            "sub.domain-1.example",
        };
        for (const char* goodHost : goodHosts) {
            char requestText[512];
            usize n = 0;
            CHECK(wsClientRequest(
                goodHost, "/ws", "dGhlIHNhbXBsZSBub25jZQ==", 24, "chat",
                ftl::net::MutableByteSpan(requestText, sizeof(requestText)),
                &n));
            const std::string built(requestText, n);
            wsHandshakeRequest parsed;
            usize consumed = 0;
            CHECK(wsParseHttpUpgrade(
                      ftl::net::ByteSpan(requestText, n), &parsed, &consumed) ==
                  wsHandshakeError::ok);
            CHECK(std::string(parsed.path, parsed.pathLength) == "/ws");
            CHECK(built.find(std::string("Host: ") + goodHost + "\r\n") !=
                  std::string::npos);
            CHECK(built.find("X-Injected") == std::string::npos);
            CHECK(built.find("\r\nHost: ") != std::string::npos);
            CHECK(built.find("\r\n\r\n") == built.size() - 4u);
        }
        // Small output buffer fails without partial headers.
        char tiny[8];
        std::memset(tiny, 'Q', sizeof(tiny));
        usize n = 99u;
        CHECK(!wsClientRequest(
            "localhost", "/ws", "dGhlIHNhbXBsZSBub25jZQ==", 24, nullptr,
            ftl::net::MutableByteSpan(tiny, sizeof(tiny)), &n));
        CHECK(n == 0u);
        CHECK(tiny[0] == 'Q');
    }
}

void testUtf8AndClose() {
    CHECK(wsIsValidUtf8(nullptr, 0));
    CHECK(wsIsValidUtf8(reinterpret_cast<const u8*>("hello"), 5));
    const u8 cyrillic[] = {0xD0, 0x9F, 0xD1, 0x80, 0xD0, 0xB8, 0xD0, 0xB2,
                           0xD0, 0xB5, 0xD1, 0x82};
    CHECK(wsIsValidUtf8(cyrillic, sizeof(cyrillic)));
    const u8 emoji[] = {0xF0, 0x9F, 0x98, 0x80};
    CHECK(wsIsValidUtf8(emoji, sizeof(emoji)));
    const u8 invalidUtf8[][4] = {
        {0x80, 0, 0, 0},
        {0xC0, 0xAF, 0, 0},
        {0xC2, 0x20, 0, 0},
        {0xE0, 0x80, 0x80, 0},
        {0xED, 0xA0, 0x80, 0},
        {0xF0, 0x80, 0x80, 0x80},
        {0xF4, 0x90, 0x80, 0x80},
        {0xF5, 0x80, 0x80, 0x80},
        {0xFF, 0, 0, 0},
    };
    for (const auto& item : invalidUtf8) {
        usize length = 4;
        if (item[0] == 0x80 || item[0] == 0xFF) {
            length = 1;
        } else if (item[0] == 0xC0 || item[0] == 0xC2) {
            length = 2;
        } else if (item[0] == 0xE0 || item[0] == 0xED) {
            length = 3;
        }
        CHECK(!wsIsValidUtf8(item, length));
    }
    const u8 truncated2[] = {0xC2};
    CHECK(!wsIsValidUtf8(truncated2, 1));
    const u8 truncated3[] = {0xE2, 0x82};
    CHECK(!wsIsValidUtf8(truncated3, 2));
    const u8 truncated4[] = {0xF0, 0x9F, 0x98};
    CHECK(!wsIsValidUtf8(truncated4, 3));

    CHECK(wsIsValidCloseCode(1000));
    CHECK(wsIsValidCloseCode(1001));
    CHECK(wsIsValidCloseCode(1002));
    CHECK(wsIsValidCloseCode(1003));
    CHECK(wsIsValidCloseCode(1007));
    CHECK(wsIsValidCloseCode(1014));
    CHECK(wsIsValidCloseCode(3000));
    CHECK(wsIsValidCloseCode(4999));
    CHECK(!wsIsValidCloseCode(0));
    CHECK(!wsIsValidCloseCode(999));
    CHECK(!wsIsValidCloseCode(1004));
    CHECK(!wsIsValidCloseCode(1005));
    CHECK(!wsIsValidCloseCode(1006));
    CHECK(!wsIsValidCloseCode(1015));
    CHECK(!wsIsValidCloseCode(1016));
    CHECK(!wsIsValidCloseCode(2999));
    CHECK(!wsIsValidCloseCode(5000));

    u8 buffer[125];
    usize written = 0;
    CHECK(wsBuildClosePayload(1000, "bye", 3,
                              ftl::net::MutableByteSpan(buffer, sizeof(buffer)),
                              &written));
    CHECK(written == 5u);
    CHECK(buffer[0] == 0x03u && buffer[1] == 0xE8u);
    CHECK(buffer[2] == 'b' && buffer[3] == 'y' && buffer[4] == 'e');
    u16 code = 0;
    ftl::net::ByteSpan reason;
    wsError error = wsError::none;
    CHECK(wsParseClosePayload(ftl::net::ByteSpan(buffer, written), &code,
                              &reason, &error));
    CHECK(error == wsError::none);
    CHECK(code == 1000u);
    CHECK(reason.Length == 3u &&
          std::memcmp(reason.Data, "bye", 3) == 0);
    CHECK(wsParseClosePayload(ftl::net::ByteSpan(), &code, &reason, &error));
    CHECK(code == 1005u && reason.Length == 0u);
    const u8 oneByte[] = {0x03};
    CHECK(!wsParseClosePayload(ftl::net::ByteSpan(oneByte, 1), &code, &reason,
                               &error));
    CHECK(error == wsError::badClosePayload);
    const u8 reservedCode[] = {0x03, 0xED};  // 1005
    CHECK(!wsParseClosePayload(ftl::net::ByteSpan(reservedCode, 2), &code,
                               &reason, &error));
    CHECK(error == wsError::badCloseCode);
    const u8 badReason[] = {0x03, 0xE8, 0xC0, 0xAF};
    CHECK(!wsParseClosePayload(ftl::net::ByteSpan(badReason, 4), &code,
                               &reason, &error));
    CHECK(error == wsError::invalidUtf8);
    CHECK(!wsBuildClosePayload(1005, nullptr, 0,
                               ftl::net::MutableByteSpan(buffer, sizeof(buffer)),
                               &written));
    CHECK(!wsBuildClosePayload(1000, nullptr, 124,
                               ftl::net::MutableByteSpan(buffer, sizeof(buffer)),
                               &written));
    const char badText[] = "\xC0\xAF";
    CHECK(!wsBuildClosePayload(1000, badText, 2,
                               ftl::net::MutableByteSpan(buffer, sizeof(buffer)),
                               &written));
}

void testFrameCodec() {
    CHECK(wsFrameHeaderLength(0, false) == 2u);
    CHECK(wsFrameHeaderLength(125, false) == 2u);
    CHECK(wsFrameHeaderLength(126, false) == 4u);
    CHECK(wsFrameHeaderLength(65535, false) == 4u);
    CHECK(wsFrameHeaderLength(65536, false) == 10u);
    CHECK(wsFrameHeaderLength(65536, true) == 14u);

    const usize sizes[] = {0, 1, 125, 126, 127, 65535, 65536};
    for (usize size : sizes) {
        std::vector<u8> payload(size);
        for (usize i = 0; i < size; ++i) {
            payload[i] = static_cast<u8>((i * 31u + 7u) & 0xFFu);
        }
        for (bool masked : {false, true}) {
            wsFrame frame;
            frame.opcode = wsOpcode::binary;
            frame.fin = true;
            frame.masked = masked;
            frame.maskKey[0] = 0x11;
            frame.maskKey[1] = 0x22;
            frame.maskKey[2] = 0x33;
            frame.maskKey[3] = 0x44;
            frame.payload = ftl::net::ByteSpan(payload.data(), payload.size());
            const usize headerLength = wsFrameHeaderLength(payload.size(), masked);
            std::vector<u8> encoded(headerLength + payload.size());
            usize written = 0;
            CHECK(wsEncodeFrame(frame,
                                ftl::net::MutableByteSpan(encoded.data(),
                                                          encoded.size()),
                                &written));
            CHECK(written == encoded.size());
            CHECK((encoded[0] & 0x80u) != 0);
            CHECK((encoded[0] & 0x0Fu) == 0x02u);
            const u8 lenCode = static_cast<u8>(encoded[1] & 0x7Fu);
            if (payload.size() <= 125u) {
                CHECK(lenCode == payload.size());
            } else if (payload.size() <= 65535u) {
                CHECK(lenCode == 126u);
            } else {
                CHECK(lenCode == 127u);
            }
            CHECK(((encoded[1] & 0x80u) != 0) == masked);

            std::vector<u8> decodedPayload(payload.size() + 1u, 0xAA);
            wsFrame decoded;
            usize consumed = 0;
            CHECK(wsDecodeFrame(
                      ftl::net::ByteSpan(encoded.data(), encoded.size()),
                      &decoded,
                      ftl::net::MutableByteSpan(decodedPayload.data(),
                                                decodedPayload.size()),
                      &consumed, 0,
                      masked ? wsMaskRule::requireMasked
                             : wsMaskRule::requireUnmasked) == wsError::none);
            CHECK(consumed == written);
            CHECK(decoded.opcode == wsOpcode::binary);
            CHECK(decoded.fin && decoded.masked == masked);
            CHECK(decoded.payload.Length == payload.size());
            CHECK(payload.empty() ||
                  std::memcmp(decoded.payload.Data, payload.data(),
                              payload.size()) == 0);

            // Truncated frames must request more data.
            const usize cuts[] = {0u, 1u, 2u, 3u, headerLength - 1u,
                                  headerLength, encoded.size() - 1u};
            for (usize cut : cuts) {
                if (cut >= encoded.size()) {
                    continue;
                }
                wsFrame partial;
                usize partConsumed = 0;
                const wsError partialError = wsDecodeFrame(
                    ftl::net::ByteSpan(encoded.data(), cut), &partial,
                    ftl::net::MutableByteSpan(decodedPayload.data(),
                                              decodedPayload.size()),
                    &partConsumed, 0);
                CHECK(partialError == wsError::needMoreData);
            }
            // Buffer too small for payload.
            if (!payload.empty()) {
                wsFrame small;
                usize smallConsumed = 0;
                CHECK(wsDecodeFrame(
                          ftl::net::ByteSpan(encoded.data(), encoded.size()),
                          &small,
                          ftl::net::MutableByteSpan(decodedPayload.data(),
                                                    payload.size() - 1u),
                          &smallConsumed, 0) == wsError::bufferTooSmall);
            }
            // Frame limit.
            if (payload.size() > 10u) {
                wsFrameHeader header;
                CHECK(wsDecodeFrameHeader(
                          ftl::net::ByteSpan(encoded.data(), encoded.size()),
                          &header, 10u) == wsError::frameTooLarge);
            }
            // Mask policy mismatch.
            if (masked) {
                wsFrameHeader header;
                CHECK(wsDecodeFrameHeader(
                          ftl::net::ByteSpan(encoded.data(), encoded.size()),
                          &header, 0, wsMaskRule::requireUnmasked) ==
                      wsError::invalidMask);
            } else {
                wsFrameHeader header;
                CHECK(wsDecodeFrameHeader(
                          ftl::net::ByteSpan(encoded.data(), encoded.size()),
                          &header, 0, wsMaskRule::requireMasked) ==
                      wsError::invalidMask);
            }
        }
    }

    // Invalid raw headers.
    {
        const u8 rsv[] = {0xC1, 0x00};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(rsv, 2), &header) ==
              wsError::badRsv);
    }
    {
        const u8 unknownOpcode[] = {0x83, 0x00};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(unknownOpcode, 2),
                                  &header) == wsError::badOpcode);
    }
    {
        const u8 fragmentedPing[] = {0x09, 0x00};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(fragmentedPing, 2),
                                  &header) == wsError::fragmentedControl);
    }
    {
        const u8 hugeControl[] = {0x89, 126};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(hugeControl, 2),
                                  &header) == wsError::controlTooLarge);
    }
    {
        const u8 overlong16[] = {0x82, 126, 0x00, 0x7D};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(overlong16, 4),
                                  &header) == wsError::badFrame);
    }
    {
        const u8 overlong64[] = {0x82, 127, 0, 0, 0, 0, 0, 0, 0x01, 0x00};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(overlong64, 10),
                                  &header) == wsError::badFrame);
    }
    {
        const u8 highBit[] = {0x82, 127, 0x80, 0, 0, 0, 0, 0, 0, 0};
        wsFrameHeader header;
        CHECK(wsDecodeFrameHeader(ftl::net::ByteSpan(highBit, 10),
                                  &header) == wsError::lengthOverflow);
    }
    {
        wsFrame frame;
        frame.opcode = wsOpcode::ping;
        frame.fin = false;
        frame.payload = ftl::net::ByteSpan();
        u8 out[16];
        usize written = 0;
        CHECK(!wsEncodeFrame(frame, ftl::net::MutableByteSpan(out, sizeof(out)),
                             &written));
        frame.fin = true;
        frame.rsv = 1;
        CHECK(!wsEncodeFrame(frame, ftl::net::MutableByteSpan(out, sizeof(out)),
                             &written));
    }
    {
        const u8 payload[4] = {1, 2, 3, 4};
        const u8 mask[4] = {0x10, 0x20, 0x30, 0x40};
        wsFrame frame;
        frame.opcode = wsOpcode::text;
        frame.masked = true;
        frame.maskKey[0] = mask[0];
        frame.maskKey[1] = mask[1];
        frame.maskKey[2] = mask[2];
        frame.maskKey[3] = mask[3];
        frame.payload = ftl::net::ByteSpan(payload, 4);
        u8 encoded[16];
        usize written = 0;
        CHECK(wsEncodeFrame(frame, ftl::net::MutableByteSpan(encoded, sizeof(encoded)),
                            &written));
        u8 expected[4];
        for (usize i = 0; i < 4; ++i) {
            expected[i] = static_cast<u8>(payload[i] ^ mask[i]);
        }
        CHECK(std::memcmp(encoded + 6, expected, 4) == 0);
        wsApplyMask(encoded + 6, 4, mask);
        CHECK(std::memcmp(encoded + 6, payload, 4) == 0);
    }
}

struct testCtx {
    std::atomic<int> opens{0};
    std::atomic<int> messages{0};
    std::atomic<int> textMessages{0};
    std::atomic<int> binaryMessages{0};
    std::atomic<int> closes{0};
    std::atomic<int> lastCloseCode{0};
    std::atomic<int> pings{0};
    std::atomic<int> pongs{0};
    std::atomic<int> pathOk{1};
    std::atomic<int> queryOk{1};
    std::atomic<int> cookieOk{1};
    std::atomic<int> headerOk{1};
    std::atomic<int> subprotocolOk{1};
    std::atomic<int> userDataOk{1};
    std::atomic<int> closePathOk{1};
};

void testOnOpen(wsConnection& conn, void* context) {
    auto* ctx = static_cast<testCtx*>(context);
    ctx->opens.fetch_add(1, std::memory_order_relaxed);
    if (std::strcmp(conn.path(), "/ws") != 0) {
        ctx->pathOk.store(0);
    }
    if (std::strcmp(conn.query(), "x=1") != 0) {
        ctx->queryOk.store(0);
    }
    if (std::strcmp(conn.cookie(), "a=b") != 0) {
        ctx->cookieOk.store(0);
    }
    char headerValue[64];
    if (!conn.header("X-Test", headerValue, sizeof(headerValue)) ||
        std::strcmp(headerValue, "yes") != 0) {
        ctx->headerOk.store(0);
    }
    if (std::strcmp(conn.subprotocol(), "chat") != 0) {
        ctx->subprotocolOk.store(0);
    }
    if (conn.userData() != nullptr) {
        ctx->userDataOk.store(0);
    }
    conn.setUserData(ctx);
    if (!conn.sendText("welcome")) {
        ctx->userDataOk.store(0);
    }
}

void testOnMessage(wsConnection& conn, const wsMessage& message, void* context) {
    auto* ctx = static_cast<testCtx*>(context);
    ctx->messages.fetch_add(1, std::memory_order_relaxed);
    if (message.isText()) {
        ctx->textMessages.fetch_add(1, std::memory_order_relaxed);
        if (message.size() == 8u &&
            std::memcmp(message.data(), "close-me", 8) == 0) {
            (void)conn.close(1000, "bye");
            return;
        }
        if (message.size() == 11u &&
            std::memcmp(message.data(), "server-ping", 11) == 0) {
            (void)conn.sendPing("sping");
            return;
        }
        (void)conn.sendText(message.payload);
    } else {
        ctx->binaryMessages.fetch_add(1, std::memory_order_relaxed);
        (void)conn.sendBinary(message.payload);
    }
}

void testOnClose(wsConnection& conn, u16 code, void* context) {
    auto* ctx = static_cast<testCtx*>(context);
    if (conn.isOpen() || conn.userData() != ctx ||
        std::strcmp(conn.path(), "/ws") != 0) {
        ctx->closePathOk.store(0);
    }
    ctx->lastCloseCode.store(static_cast<int>(code));
    ctx->closes.fetch_add(1, std::memory_order_relaxed);
}

void testOnPing(wsConnection&, ftl::net::ByteSpan, void* context) {
    static_cast<testCtx*>(context)->pings.fetch_add(1,
                                                    std::memory_order_relaxed);
}

void testOnPong(wsConnection&, ftl::net::ByteSpan, void* context) {
    static_cast<testCtx*>(context)->pongs.fetch_add(1,
                                                    std::memory_order_relaxed);
}

struct testClient {
    ftl::net::TcpStream stream;
    std::vector<u8> buffer;
    usize offset = 0;

    bool connect(u16 port) {
        const ftl::net::Address address = ftl::net::Address::LoopbackIpv4(port);
        return ftl::net::TcpStream::Connect(address, &stream, 2000).Ok();
    }

    bool sendRaw(const void* data, usize length) {
        return stream.SendAll(data, length, 2000).Ok();
    }

    bool readMore(int timeoutMs = 500) {
        u8 chunk[8192];
        const ftl::net::SocketIoResult result =
            stream.RecvSome(chunk, sizeof(chunk), timeoutMs);
        if (result.Bytes == 0) {
            return false;
        }
        buffer.insert(buffer.end(), chunk, chunk + result.Bytes);
        return true;
    }

    void compact() {
        if (offset == 0) {
            return;
        }
        const usize remaining = buffer.size() - offset;
        if (remaining == 0) {
            buffer.clear();
        } else {
            std::memmove(buffer.data(), buffer.data() + offset, remaining);
            buffer.resize(remaining);
        }
        offset = 0;
    }

    bool readHttpHead(std::string* head) {
        const Clock::time_point start = Clock::now();
        for (;;) {
            const std::string_view view(
                reinterpret_cast<const char*>(buffer.data() + offset),
                buffer.size() - offset);
            const usize end = view.find("\r\n\r\n");
            if (end != std::string::npos) {
                const usize headerLength = end + 4u;
                *head = std::string(view.data(), headerLength);
                offset += headerLength;
                compact();
                return true;
            }
            if (elapsedMs(start) > 3000) {
                return false;
            }
            (void)readMore(500);
        }
    }

    bool sendFrame(wsFrame frame, ftl::net::ByteSpan payload) {
        frame.masked = true;
        frame.maskKey[0] = 0x37;
        frame.maskKey[1] = 0xFA;
        frame.maskKey[2] = 0x21;
        frame.maskKey[3] = 0x3D;
        frame.payload = payload;
        std::vector<u8> encoded(
            wsFrameHeaderLength(payload.Length, true) + payload.Length);
        usize written = 0;
        if (!wsEncodeFrame(frame,
                           ftl::net::MutableByteSpan(encoded.data(),
                                                     encoded.size()),
                           &written)) {
            return false;
        }
        return sendRaw(encoded.data(), written);
    }

    bool sendTextFrame(const char* text, bool fin = true) {
        wsFrame frame;
        frame.opcode = wsOpcode::text;
        frame.fin = fin;
        return sendFrame(frame, bytesOf(text));
    }

    bool sendBinaryFrame(const std::vector<u8>& data) {
        wsFrame frame;
        frame.opcode = wsOpcode::binary;
        frame.fin = true;
        return sendFrame(frame, bytesOf(data));
    }

    bool sendContinuation(const char* text, bool fin) {
        wsFrame frame;
        frame.opcode = wsOpcode::continuation;
        frame.fin = fin;
        return sendFrame(frame, bytesOf(text));
    }

    bool sendPingFrame(const char* text) {
        wsFrame frame;
        frame.opcode = wsOpcode::ping;
        frame.fin = true;
        return sendFrame(frame, bytesOf(text));
    }

    bool sendPongFrame(const char* text) {
        wsFrame frame;
        frame.opcode = wsOpcode::pong;
        frame.fin = true;
        return sendFrame(frame, bytesOf(text));
    }

    bool sendCloseFrame(u16 code, const char* reason) {
        u8 payload[125];
        usize written = 0;
        const usize reasonLength = reason != nullptr ? std::strlen(reason) : 0u;
        if (!wsBuildClosePayload(
                code, reason, reasonLength,
                ftl::net::MutableByteSpan(payload, sizeof(payload)), &written)) {
            return false;
        }
        wsFrame frame;
        frame.opcode = wsOpcode::close;
        frame.fin = true;
        return sendFrame(frame, ftl::net::ByteSpan(payload, written));
    }

    bool readFrame(wsFrame* frame, std::vector<u8>* payloadOut,
                   int timeoutMs = 3000) {
        const Clock::time_point start = Clock::now();
        for (;;) {
            const ftl::net::ByteSpan input(
                buffer.data() + offset, buffer.size() - offset);
            wsFrameHeader header;
            const wsError headerError = wsDecodeFrameHeader(
                input, &header, 0, wsMaskRule::requireUnmasked);
            if (headerError == wsError::needMoreData) {
                if (elapsedMs(start) > timeoutMs) {
                    return false;
                }
                (void)readMore(100);
                continue;
            }
            if (headerError != wsError::none) {
                return false;
            }
            if (header.payloadLength >
                static_cast<u64>(input.Length - header.headerLength)) {
                if (elapsedMs(start) > timeoutMs) {
                    return false;
                }
                (void)readMore(100);
                continue;
            }
            payloadOut->resize(static_cast<usize>(header.payloadLength));
            usize consumed = 0;
            const wsError decodeError = wsDecodeFrame(
                input, frame,
                ftl::net::MutableByteSpan(payloadOut->data(),
                                          payloadOut->size()),
                &consumed, 0, wsMaskRule::requireUnmasked);
            if (decodeError != wsError::none) {
                return false;
            }
            offset += consumed;
            compact();
            return true;
        }
    }

    bool handshake(const char* path, const char* protocolHeader,
                   const char* cookieHeader, const char* extraHeader,
                   std::string* responseHead) {
        std::string request = "GET ";
        request += path;
        request +=
            " HTTP/1.1\r\nHost: 127.0.0.1\r\n"
            "Upgrade: websocket\r\nConnection: Upgrade\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
            "Sec-WebSocket-Version: 13\r\n";
        if (protocolHeader != nullptr) {
            request += "Sec-WebSocket-Protocol: ";
            request += protocolHeader;
            request += "\r\n";
        }
        if (cookieHeader != nullptr) {
            request += "Cookie: ";
            request += cookieHeader;
            request += "\r\n";
        }
        if (extraHeader != nullptr) {
            request += extraHeader;
            request += "\r\n";
        }
        request += "\r\n";
        if (!sendRaw(request.data(), request.size())) {
            return false;
        }
        if (!readHttpHead(responseHead)) {
            return false;
        }
        return responseHead->find("HTTP/1.1 101 Switching Protocols\r\n") == 0 &&
               responseHead->find(
                   "Sec-WebSocket-Accept: s3pPLMBiTxaQ9kYGzzhZRbK+xOo=\r\n") !=
                   std::string::npos;
    }

    void closeStream() {
        (void)stream.Close();
    }
};

std::atomic<u16> gServerPort{0};

std::string rawHttpRequest(const std::string& request, std::string* head) {
    testClient client;
    CHECK(client.connect(gServerPort.load()));
    CHECK(client.sendRaw(request.data(), request.size()));
    std::string response;
    const bool got = client.readHttpHead(&response);
    client.closeStream();
    CHECK(got);
    if (head != nullptr) {
        *head = response;
    }
    return response;
}

bool expectCloseFrame(testClient& client, u16 expectedCode) {
    wsFrame frame;
    std::vector<u8> payload;
    if (!client.readFrame(&frame, &payload)) {
        return false;
    }
    if (frame.opcode != wsOpcode::close) {
        return false;
    }
    u16 code = 0;
    ftl::net::ByteSpan reason;
    wsError error = wsError::none;
    if (!wsParseClosePayload(ftl::net::ByteSpan(payload.data(), payload.size()),
                             &code, &reason, &error)) {
        return false;
    }
    return code == expectedCode;
}

void openRaw(testClient& client) {
    CHECK(client.connect(gServerPort.load()));
    std::string head;
    CHECK(client.handshake("/ws?x=1", "chat", "a=b", "X-Test: yes", &head));
    CHECK(head.find("Sec-WebSocket-Protocol: chat\r\n") != std::string::npos);
    wsFrame frame;
    std::vector<u8> payload;
    CHECK(client.readFrame(&frame, &payload));
    CHECK(frame.opcode == wsOpcode::text);
    CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                      payload.size()) == "welcome");
}

void testServer() {
    testCtx ctx;
    wsServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(2)
        .backlog(128)
        .maxConnections(64)
        .headerTimeoutMs(3000)
        .writeTimeoutMs(3000)
        .keepAlive(0)
        .maxHeaderBytes(16384)
        .maxFrameBytes(131072)
        .maxMessageBytes(200000)
        .path("/ws")
        .subprotocol("chat")
        .context(&ctx);
    server.onOpen(testOnOpen);
    server.onMessage(testOnMessage);
    server.onClose(testOnClose);
    server.onPing(testOnPing);
    server.onPong(testOnPong);
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.running());
    CHECK(server.port() != 0);
    CHECK(server.workerCount() == 2u);
    gServerPort.store(server.port());
    CHECK(server.context() == &ctx);

    // Basic text/binary/fragmentation/ping/pong/close on one connection.
    testClient client;
    openRaw(client);
    CHECK(waitUntil([&] { return ctx.opens.load() == 1; }, 2000));
    CHECK(server.activeConnections() == 1u);
    {
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(client.sendTextFrame("hello"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text && frame.fin && !frame.masked);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "hello");
        const std::vector<u8> binary = {0, 1, 2, 127, 128, 255};
        CHECK(client.sendBinaryFrame(binary));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::binary);
        CHECK(payload == binary);
        // Fragmentation with an interleaved control frame.
        CHECK(client.sendTextFrame("frag", false));
        CHECK(client.sendPingFrame("mid"));
        CHECK(client.sendContinuation("mented", true));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::pong);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "mid");
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "fragmented");
        // Ping auto-pong.
        CHECK(client.sendPingFrame("abc"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::pong);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "abc");
        CHECK(waitUntil([&] { return ctx.pings.load() >= 2; }, 2000));
        // Server-initiated ping and pong handling.
        CHECK(client.sendTextFrame("server-ping"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::ping);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "sping");
        CHECK(client.sendPongFrame("sping"));
        CHECK(waitUntil([&] { return ctx.pongs.load() >= 1; }, 2000));
        CHECK(ctx.opens.load() == 1);
        CHECK(ctx.pathOk.load() == 1);
        CHECK(ctx.queryOk.load() == 1);
        CHECK(ctx.cookieOk.load() == 1);
        CHECK(ctx.headerOk.load() == 1);
        CHECK(ctx.subprotocolOk.load() == 1);
        CHECK(ctx.userDataOk.load() == 1);
        CHECK(client.sendCloseFrame(1000, "client-bye"));
        CHECK(expectCloseFrame(client, 1000));
        CHECK(waitUntil([&] { return ctx.closes.load() >= 1; }, 2000));
        CHECK(ctx.lastCloseCode.load() == 1000);
        CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
    }
    client.closeStream();

    // Multiple concurrent connections.
    {
        testClient clients[3];
        for (int i = 0; i < 3; ++i) {
            openRaw(clients[i]);
        }
        CHECK(waitUntil([&] { return server.activeConnections() == 3; }, 2000));
        for (int i = 0; i < 3; ++i) {
            wsFrame frame;
            std::vector<u8> payload;
            const std::string message = "client-" + std::to_string(i);
            CHECK(clients[i].sendTextFrame(message.c_str()));
            CHECK(clients[i].readFrame(&frame, &payload));
            CHECK(frame.opcode == wsOpcode::text);
            CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                              payload.size()) == message);
        }
        for (int i = 0; i < 3; ++i) {
            CHECK(clients[i].sendCloseFrame(1000, "done"));
            CHECK(expectCloseFrame(clients[i], 1000));
            clients[i].closeStream();
        }
        CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
    }

    // Server-initiated close.
    {
        testClient closer;
        openRaw(closer);
        CHECK(closer.sendTextFrame("close-me"));
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(closer.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::close);
        u16 code = 0;
        ftl::net::ByteSpan reason;
        CHECK(wsParseClosePayload(ftl::net::ByteSpan(payload.data(), payload.size()),
                                  &code, &reason));
        CHECK(code == 1000u);
        CHECK(std::string(reinterpret_cast<const char*>(reason.Data),
                          reason.Length) == "bye");
        CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
        CHECK(waitUntil([&] { return ctx.closes.load() >= 5; }, 2000));
        closer.closeStream();
    }

    // Protocol errors produce the proper close codes.
    {
        const auto expectProtocolClose = [&](const char* label,
                                             const std::vector<u8>& raw,
                                             u16 expectedCode) {
            (void)label;
            testClient bad;
            openRaw(bad);
            CHECK(bad.sendRaw(raw.data(), raw.size()));
            CHECK(expectCloseFrame(bad, expectedCode));
            CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
            bad.closeStream();
        };
        // Unmasked client frame -> 1002.
        {
            wsFrame frame;
            frame.opcode = wsOpcode::text;
            frame.fin = true;
            frame.masked = false;
            frame.payload = bytesOf("x");
            u8 encoded[16];
            usize written = 0;
            CHECK(wsEncodeFrame(frame,
                                ftl::net::MutableByteSpan(encoded, sizeof(encoded)),
                                &written));
            expectProtocolClose("unmasked",
                                std::vector<u8>(encoded, encoded + written), 1002);
        }
        // RSV1 set -> 1002.
        expectProtocolClose("rsv", {0xC1, 0x80, 0x11, 0x22, 0x33, 0x44}, 1002);
        // Invalid UTF-8 text -> 1007.
        {
            wsFrame frame;
            frame.opcode = wsOpcode::text;
            frame.fin = true;
            frame.masked = true;
            frame.maskKey[0] = 1;
            frame.maskKey[1] = 2;
            frame.maskKey[2] = 3;
            frame.maskKey[3] = 4;
            const u8 badText[2] = {0xC0, 0xAF};
            frame.payload = ftl::net::ByteSpan(badText, 2);
            u8 encoded[16];
            usize written = 0;
            CHECK(wsEncodeFrame(frame,
                                ftl::net::MutableByteSpan(encoded, sizeof(encoded)),
                                &written));
            expectProtocolClose("utf8",
                                std::vector<u8>(encoded, encoded + written), 1007);
        }
        // Frame larger than maxFrameBytes -> 1009 from header alone.
        {
            const u8 huge[] = {0x81, 0xFF, 0x00, 0x00, 0x00, 0x00, 0x00, 0x03,
                               0x0D, 0x40, 0x11, 0x22, 0x33, 0x44};
            expectProtocolClose("frameTooLarge",
                                std::vector<u8>(huge, huge + sizeof(huge)), 1009);
        }
        // Fragmented control frame -> 1002.
        expectProtocolClose("fragmentedPing", {0x09, 0x80, 1, 2, 3, 4}, 1002);
        // Control frame length code 126 -> 1002.
        expectProtocolClose("controlTooLarge", {0x89, 0xFE}, 1002);
        // Invalid close code (1005 cannot be sent on the wire) -> 1002.
        {
            wsFrame frame;
            frame.opcode = wsOpcode::close;
            frame.fin = true;
            frame.masked = true;
            frame.maskKey[0] = 1;
            frame.maskKey[1] = 2;
            frame.maskKey[2] = 3;
            frame.maskKey[3] = 4;
            const u8 payload[2] = {0x03, 0xED};
            frame.payload = ftl::net::ByteSpan(payload, 2);
            u8 encoded[16];
            usize written = 0;
            CHECK(wsEncodeFrame(frame,
                                ftl::net::MutableByteSpan(encoded, sizeof(encoded)),
                                &written));
            expectProtocolClose("badCloseCode",
                                std::vector<u8>(encoded, encoded + written), 1002);
        }
        // Reassembled message over maxMessageBytes -> 1009.
        {
            testClient big;
            openRaw(big);
            std::vector<u8> chunk(120000u, static_cast<u8>('a'));
            wsFrame first;
            first.opcode = wsOpcode::text;
            first.fin = false;
            CHECK(big.sendFrame(first, bytesOf(chunk)));
            wsFrame second;
            second.opcode = wsOpcode::continuation;
            second.fin = true;
            CHECK(big.sendFrame(second, bytesOf(chunk)));
            CHECK(expectCloseFrame(big, 1009));
            CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
            big.closeStream();
        }
    }

    // Handshake error responses.
    {
        const std::string version8 =
            "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 8\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n";
        std::string head;
        rawHttpRequest(version8, &head);
        CHECK(head.find("HTTP/1.1 426 Upgrade Required\r\n") == 0);
        CHECK(head.find("Sec-WebSocket-Version: 13\r\n") != std::string::npos);
    }
    {
        const std::string wrongPath =
            "GET /other HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n";
        std::string head;
        rawHttpRequest(wrongPath, &head);
        CHECK(head.find("HTTP/1.1 404 Not Found\r\n") == 0);
    }
    {
        const std::string badKey =
            "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: short\r\n\r\n";
        std::string head;
        rawHttpRequest(badKey, &head);
        CHECK(head.find("HTTP/1.1 400 Bad Request\r\n") == 0);
    }
    {
        const std::string missingUpgrade =
            "GET /ws HTTP/1.1\r\nHost: x\r\nConnection: Upgrade\r\n"
            "Sec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n";
        std::string head;
        rawHttpRequest(missingUpgrade, &head);
        CHECK(head.find("HTTP/1.1 400 Bad Request\r\n") == 0);
    }
    {
        const std::string post =
            "POST /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n\r\n";
        std::string head;
        rawHttpRequest(post, &head);
        CHECK(head.find("HTTP/1.1 400 Bad Request\r\n") == 0);
    }
    {
        testClient partial;
        CHECK(partial.connect(gServerPort.load()));
        const std::string request =
            "GET /ws HTTP/1.1\r\nHost: x\r\nUpgrade: websocket\r\n"
            "Connection: Upgrade\r\nSec-WebSocket-Version: 13\r\n"
            "Sec-WebSocket-Key: dGhlIHNhbXBsZSBub25jZQ==\r\n"
            "Sec-WebSocket-Protocol: chat\r\n\r\n";
        // Send the handshake byte by byte to exercise partial reads.
        for (char c : request) {
            CHECK(partial.sendRaw(&c, 1));
        }
        std::string head;
        CHECK(partial.readHttpHead(&head));
        CHECK(head.find("HTTP/1.1 101 Switching Protocols\r\n") == 0);
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(partial.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        // Send one masked data frame byte by byte as well.
        {
            wsFrame split;
            split.opcode = wsOpcode::text;
            split.fin = true;
            split.masked = true;
            split.maskKey[0] = 0x12;
            split.maskKey[1] = 0x34;
            split.maskKey[2] = 0x56;
            split.maskKey[3] = 0x78;
            split.payload = bytesOf("split");
            std::vector<u8> encoded(
                wsFrameHeaderLength(5u, true) + 5u);
            usize written = 0;
            CHECK(wsEncodeFrame(
                split, ftl::net::MutableByteSpan(encoded.data(), encoded.size()),
                &written));
            for (usize i = 0; i < written; ++i) {
                CHECK(partial.sendRaw(encoded.data() + i, 1));
            }
            CHECK(partial.readFrame(&frame, &payload));
            CHECK(frame.opcode == wsOpcode::text);
            CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                              payload.size()) == "split");
        }
        CHECK(partial.sendCloseFrame(1000, "partial"));
        CHECK(expectCloseFrame(partial, 1000));
        partial.closeStream();
    }
    // Configured subprotocol not offered: handshake succeeds without the header.
    {
        testClient unoffered;
        CHECK(unoffered.connect(gServerPort.load()));
        std::string head;
        CHECK(unoffered.handshake("/ws?x=1", "other", "a=b", "X-Test: yes",
                                  &head));
        CHECK(head.find("Sec-WebSocket-Protocol:") == std::string::npos);
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(unoffered.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(unoffered.sendCloseFrame(1000, "no-proto"));
        CHECK(expectCloseFrame(unoffered, 1000));
        unoffered.closeStream();
    }
    CHECK(ctx.closePathOk.load() == 1);
    CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
    // Server stop closes active connections and reports going-away.
    {
        testClient lingering;
        openRaw(lingering);
        CHECK(server.activeConnections() == 1u);
        const int beforeCloses = ctx.closes.load();
        CHECK(server.stop() == ftl::net::ReactorError::None);
        CHECK(!server.running());
        CHECK(waitUntil([&] { return ctx.closes.load() == beforeCloses + 1; },
                        2000));
        CHECK(ctx.lastCloseCode.load() == 1001);
        CHECK(server.activeConnections() == 0u);
        lingering.closeStream();
    }
    CHECK(server.stats().Accepted > 0);
    std::printf("[ OK ] websocket server e2e (%d checks)\n", gChecks);
}

struct freezeCtx {
    std::atomic<int> opens{0};
    std::atomic<int> messages{0};
    std::atomic<int> closes{0};
    std::atomic<int> pings{0};
};

void freezeOnOpenA(wsConnection& conn, void* context) {
    static_cast<freezeCtx*>(context)->opens.fetch_add(1);
    (void)conn.sendText("open-A");
}

void freezeOnOpenB(wsConnection& conn, void* context) {
    static_cast<freezeCtx*>(context)->opens.fetch_add(1);
    (void)conn.sendText("open-B");
}

void freezeOnMessageA(wsConnection& conn, const wsMessage& message,
                      void* context) {
    static_cast<freezeCtx*>(context)->messages.fetch_add(1);
    if (message.isText()) {
        (void)conn.sendText(message.payload);
    }
}

void freezeOnMessageB(wsConnection& conn, const wsMessage& message,
                      void* context) {
    static_cast<freezeCtx*>(context)->messages.fetch_add(1);
    if (message.isText()) {
        (void)conn.sendText("B-echo");
    }
}

void freezeOnCloseA(wsConnection&, u16, void* context) {
    static_cast<freezeCtx*>(context)->closes.fetch_add(1);
}

void freezeOnCloseB(wsConnection&, u16, void* context) {
    static_cast<freezeCtx*>(context)->closes.fetch_add(1);
}

void freezeOnPingA(wsConnection&, ftl::net::ByteSpan, void* context) {
    static_cast<freezeCtx*>(context)->pings.fetch_add(1);
}

void freezeOnPingB(wsConnection&, ftl::net::ByteSpan, void* context) {
    static_cast<freezeCtx*>(context)->pings.fetch_add(1);
}

void testFreezeAndRestart() {
    freezeCtx a;
    freezeCtx b;
    wsServer server;
    server.set
        .bind("127.0.0.1", 0)
        .workers(1)
        .backlog(64)
        .maxConnections(16)
        .maxHeaderBytes(16384)
        .maxFrameBytes(131072)
        .maxMessageBytes(200000)
        .path("/ws")
        .subprotocol("chat")
        .context(&a);
    server.onOpen(freezeOnOpenA);
    server.onMessage(freezeOnMessageA);
    server.onClose(freezeOnCloseA);
    server.onPing(freezeOnPingA);
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.running());
    CHECK(server.start() == ftl::net::ReactorError::Busy);

    // Concurrent mutations while running must be ignored and race-free.
    std::thread mutator([&server] {
        for (int i = 0; i < 2000; ++i) {
            server.onMessage(freezeOnMessageB);
            server.set.path("/mutated").subprotocol("other")
                .maxHeaderBytes(4).maxFrameBytes(4).maxMessageBytes(4)
                .context(nullptr);
        }
    });
    server.set.path("/changed")
        .subprotocol("other")
        .maxHeaderBytes(8)
        .maxFrameBytes(4)
        .maxMessageBytes(4)
        .context(&b)
        .workers(4)
        .backlog(0);
    server.onOpen(freezeOnOpenB);
    server.onMessage(freezeOnMessageB);
    server.onClose(freezeOnCloseB);
    server.onPing(freezeOnPingB);
    CHECK(server.context() == &a);
    {
        testClient client;
        CHECK(client.connect(server.port()));
        std::string head;
        CHECK(client.handshake("/ws", "chat", nullptr, nullptr, &head));
        CHECK(head.find("Sec-WebSocket-Protocol: chat\r\n") !=
              std::string::npos);
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "open-A");
        CHECK(client.sendTextFrame("hello"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "hello");
        CHECK(client.sendPingFrame("p"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::pong);
        CHECK(waitUntil([&] { return a.pings.load() >= 1; }, 2000));
        CHECK(b.pings.load() == 0);
        CHECK(client.sendCloseFrame(1000, "a-close"));
        CHECK(expectCloseFrame(client, 1000));
        CHECK(waitUntil([&] { return a.closes.load() >= 1; }, 2000));
        client.closeStream();
    }
    mutator.join();
    CHECK(a.opens.load() == 1);
    CHECK(a.messages.load() == 1);
    CHECK(a.closes.load() == 1);
    CHECK(b.opens.load() == 0);
    CHECK(b.messages.load() == 0);
    CHECK(b.closes.load() == 0);
    CHECK(b.pings.load() == 0);
    CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
    CHECK(server.stop() == ftl::net::ReactorError::None);
    CHECK(!server.running());

    // After stop the configuration is mutable and applies on restart.
    server.set.path("/alt")
        .subprotocol("altproto")
        .maxHeaderBytes(16384)
        .maxFrameBytes(1024)
        .maxMessageBytes(2048)
        .context(&b);
    server.onOpen(freezeOnOpenB);
    server.onMessage(freezeOnMessageB);
    server.onClose(freezeOnCloseB);
    server.onPing(freezeOnPingB);
    CHECK(server.context() == &b);
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.running());
    CHECK(server.context() == &b);
    {
        testClient client;
        CHECK(client.connect(server.port()));
        std::string head;
        CHECK(client.handshake("/alt", "altproto", nullptr, nullptr, &head));
        CHECK(head.find("Sec-WebSocket-Protocol: altproto\r\n") !=
              std::string::npos);
        wsFrame frame;
        std::vector<u8> payload;
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "open-B");
        CHECK(client.sendTextFrame("hello"));
        CHECK(client.readFrame(&frame, &payload));
        CHECK(frame.opcode == wsOpcode::text);
        CHECK(std::string(reinterpret_cast<const char*>(payload.data()),
                          payload.size()) == "B-echo");
        CHECK(client.sendCloseFrame(1000, "b-close"));
        CHECK(expectCloseFrame(client, 1000));
        CHECK(waitUntil([&] { return b.closes.load() >= 1; }, 2000));
        client.closeStream();
    }
    CHECK(a.opens.load() == 1);
    CHECK(a.messages.load() == 1);
    CHECK(b.opens.load() == 1);
    CHECK(b.messages.load() == 1);
    CHECK(b.closes.load() == 1);
    CHECK(waitUntil([&] { return server.activeConnections() == 0; }, 2000));
    CHECK(server.stop() == ftl::net::ReactorError::None);
    CHECK(!server.running());
    CHECK(server.stop() == ftl::net::ReactorError::None);
    std::printf("[ OK ] websocket freeze/restart (%d checks)\n", gChecks);
}

} // namespace

int main() {
    testSha1();
    testHandshake();
    testUtf8AndClose();
    testFrameCodec();
    testServer();
    testFreezeAndRestart();
    std::printf("WebSocketTest passed: %d checks\n", gChecks);
    return 0;
}
