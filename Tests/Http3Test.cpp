#include "protocol/http3.hpp"

#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>
#include <vector>

#if !defined(_WIN32)
#include <sys/wait.h>
#include <unistd.h>
#endif

namespace {

int gChecks = 0;
int gFailures = 0;

void check(bool condition, const char* expression, int line) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, line,
                     expression);
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

const char* kCertPem = R"(-----BEGIN CERTIFICATE-----
MIIBXzCCARGgAwIBAgIUV33jxGkkoWWivwfIGG4/6ZtZrs0wBQYDK2VwMBYxFDAS
BgNVBAMMC0ZUTCBUZXN0IENBMB4XDTI0MDEwMTAwMDAwMFoXDTM0MDEwMTAwMDAw
MFowFDESMBAGA1UEAwwJbG9jYWxob3N0MCowBQYDK2VwAyEAl1mjZVObZZ0MVO5t
aiiKQVY6Wd9nmRxG8cB9HuEzgrijczBxMAkGA1UdEwQCMAAwCwYDVR0PBAQDAgeA
MDsGA1UdEQQ0MDKCCWxvY2FsaG9zdIcEfwAAAYcQAAAAAAAAAAAAAAAAAAAAAYIN
Ki5leGFtcGxlLmNvbTAaBgkrBgEEAYOyAwEEDQwLdW5rbm93bi1leHQwBQYDK2Vw
A0EAojizREAAjGfJmCashLPGuCgUOYJxl9+kjPm1RY8jZfLZ37wCcNMU2htJbapn
6lTgmsuf8JgO3Q7cyXDK9aR1DQ==
-----END CERTIFICATE-----
)";

const char* kKeyPem = R"(-----BEGIN PRIVATE KEY-----
MC4CAQAwBQYDK2VwBCIEIMRzx49E4jy9ppdeUuVxDyRT/Ow9M4mQ5krYHxleGVuy
-----END PRIVATE KEY-----
)";

struct handlerContext {
    int requests = 0;
    int hello = 0;
    int json = 0;
    int echo = 0;
    int big = 0;
    int inspect = 0;
    int notFound = 0;
};

void handleRequest(const ftl::protocol::http3::http3Request& request,
                   ftl::protocol::http3::http3Response& response,
                   void* context) noexcept {
    handlerContext* state = static_cast<handlerContext*>(context);
    if (state != nullptr) {
        state->requests++;
    }
    const char* path = request.path.c_str();
    if (std::strcmp(path, "/hello") == 0) {
        if (state != nullptr) {
            state->hello++;
        }
        response.status(200).text("hello http3\n");
    } else if (std::strcmp(path, "/json") == 0) {
        if (state != nullptr) {
            state->json++;
        }
        response.status(200).json("{\"ok\":true}");
    } else if (std::strcmp(path, "/echo") == 0) {
        if (state != nullptr) {
            state->echo++;
        }
        response.status(200).bytes(request.body.data(), request.body.size(),
                                   "application/octet-stream");
    } else if (std::strcmp(path, "/big") == 0) {
        if (state != nullptr) {
            state->big++;
        }
        response.status(200);
        response.setHeaderValue("content-type", "application/octet-stream");
        const size_t size = 200000;
        if (response.body.resize(size)) {
            for (size_t i = 0; i < size; ++i) {
                response.body.data()[i] =
                    static_cast<ftl::u8>('A' + (i % 26u));
            }
        }
    } else if (std::strcmp(path, "/badresp") == 0) {
        response.header(":status", "999");
        response.text("bad");
    } else if (std::strcmp(path, "/badcrlf") == 0) {
        response.header("x-bad", "a\r\nb");
        response.text("bad");
    } else if (std::strcmp(path, "/badcl") == 0) {
        response.header("content-length", "999");
        response.text("bad");
    } else if (std::strcmp(path, "/inspect") == 0) {
        if (state != nullptr) {
            state->inspect++;
        }
        const ftl::string* header = request.header("x-test");
        ftl::string body;
        (void)body.append(request.method.c_str());
        (void)body.push_back(' ');
        (void)body.append(request.path.c_str());
        (void)body.push_back(' ');
        if (header != nullptr) {
            (void)body.append(header->c_str(), header->size());
        }
        if (request.authority.size() != 0) {
            (void)body.push_back(' ');
            (void)body.append(request.authority.c_str(),
                              request.authority.size());
        }
        response.status(200).text(body.c_str());
    } else {
        if (state != nullptr) {
            state->notFound++;
        }
        response.status(404).text("not found\n");
    }
}

#if !defined(_WIN32)
bool readTextFile(const std::string& path, std::string* out) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return false;
    }
    out->clear();
    char buffer[4096];
    for (;;) {
        const size_t count = std::fread(buffer, 1, sizeof(buffer), file);
        if (count == 0) {
            break;
        }
        out->append(buffer, count);
    }
    std::fclose(file);
    return true;
}

bool writeBinaryFile(const std::string& path, const std::vector<unsigned char>& data) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const size_t written =
        data.empty() ? 0 : std::fwrite(data.data(), 1, data.size(), file);
    std::fclose(file);
    return written == data.size();
}

int runCommand(const std::string& command) {
    const int result = std::system(command.c_str());
    if (result == -1) {
        return -1;
    }
    if (WIFEXITED(result)) {
        return WEXITSTATUS(result);
    }
    return -1;
}

bool curlSupportsHttp3() {
    std::FILE* pipe = popen("curl --version 2>/dev/null", "r");
    if (pipe == nullptr) {
        return false;
    }
    char buffer[4096];
    std::string output;
    while (std::fgets(buffer, sizeof(buffer), pipe) != nullptr) {
        output += buffer;
    }
    const int status = pclose(pipe);
    if (status != 0) {
        return false;
    }
    return output.find("HTTP3") != std::string::npos;
}

struct curlResult {
    int exitCode = -1;
    int httpCode = 0;
    std::string body;
    std::string log;
};

curlResult runCurl(const std::string& arguments, const std::string& base) {
    curlResult result;
    const std::string bodyPath = base + ".body";
    const std::string statusPath = base + ".status";
    const std::string logPath = base + ".log";
    const std::string command = "curl --http3-only -sk --max-time 15 " +
                                arguments + " -o \"" + bodyPath + "\" -w '%{http_code}' > \"" +
                                statusPath + "\" 2> \"" + logPath + "\"";
    result.exitCode = runCommand(command);
    std::string statusText;
    if (readTextFile(statusPath, &statusText)) {
        result.httpCode = std::atoi(statusText.c_str());
    }
    (void)readTextFile(bodyPath, &result.body);
    (void)readTextFile(logPath, &result.log);
    std::remove(bodyPath.c_str());
    std::remove(statusPath.c_str());
    std::remove(logPath.c_str());
    return result;
}
#endif

void appendVarInt(std::vector<ftl::u8>& out, ftl::u64 value) {
    ftl::u8 bytes[8];
    ftl::usize written = 0;
    CHECK(ftl::protocol::quic::writeVarInt(bytes, sizeof(bytes), value,
                                           &written));
    out.insert(out.end(), bytes, bytes + written);
}

bool appendHttp3Frame(std::vector<ftl::u8>& out, ftl::u64 type,
                       const ftl::u8* payload, ftl::usize length) {
    ftl::u8 bytes[8];
    ftl::usize written = 0;
    if (!ftl::protocol::quic::writeVarInt(bytes, sizeof(bytes), type,
                                          &written)) {
        return false;
    }
    out.insert(out.end(), bytes, bytes + written);
    if (!ftl::protocol::quic::writeVarInt(bytes, sizeof(bytes), length,
                                          &written)) {
        return false;
    }
    out.insert(out.end(), bytes, bytes + written);
    out.insert(out.end(), payload, payload + length);
    return true;
}

int decodeQueuedStatus(ftl::protocol::quic::quicConnection& conn,
                       ftl::u64 streamId) {
    ftl::protocol::quic::quicStream* stream = conn.findStream(streamId);
    if (stream == nullptr || stream->sendData.size() == 0) {
        return -1;
    }
    const ftl::u8* data = stream->sendData.data();
    const ftl::usize size = stream->sendData.size();
    ftl::usize position = 0;
    ftl::u64 frameType = 0;
    ftl::usize consumed = 0;
    if (!ftl::protocol::quic::readVarInt(data, size, &frameType, &consumed) ||
        frameType != 0x01u) {
        return -1;
    }
    position += consumed;
    ftl::u64 frameLength = 0;
    if (!ftl::protocol::quic::readVarInt(data + position, size - position,
                                         &frameLength, &consumed) ||
        frameLength > size - position - consumed) {
        return -1;
    }
    position += consumed;
    ftl::protocol::qpack::qpackDecoder decoder;
    ftl::vector<ftl::protocol::qpack::qpackField> fields;
    if (!decoder.decodeFieldSection(data + position,
                                    static_cast<ftl::usize>(frameLength),
                                    fields)) {
        return -1;
    }
    for (ftl::usize i = 0; i < fields.size(); ++i) {
        if (fields[i].name == ftl::string(":status")) {
            return std::atoi(fields[i].value.c_str());
        }
    }
    return -1;
}

int testInProcessSession(const char* certPem, const char* keyPem) {
    ftl::protocol::quic::quicServerSettings settings;
    settings.certPem = certPem;
    settings.keyPem = keyPem;
    settings.initialMaxData = 65536;
    settings.initialMaxStreamData = 65536;
    settings.initialMaxStreamsBidi = 100;
    settings.initialMaxStreamsUni = 100;
    ftl::protocol::quic::quicCredentials credentials;
    CHECK(credentials.loadPem(certPem, std::strlen(certPem), keyPem,
                              std::strlen(keyPem)));
    ftl::protocol::quic::quicCallbacks callbacks;
    ftl::protocol::quic::quicTransportContext context;
    context.credentials = &credentials;
    context.settings = &settings;
    context.callbacks = &callbacks;
    ftl::protocol::quic::quicConnection conn;
    const ftl::u8 odcid[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    const ftl::u8 scid[8] = {9, 10, 11, 12, 13, 14, 15, 16};
    CHECK(conn.init(ftl::net::Address::LoopbackIpv4(20000), odcid, 8, scid, 8,
                    &context));
    conn.handshakeComplete = true;
    conn.clientFinishedVerified = true;
    conn.appReady = true;
    conn.addressValidated = true;
    conn.peerTp.initialMaxData = 65536;
    conn.peerTp.initialMaxStreamDataBidiLocal = 65536;
    conn.peerTp.initialMaxStreamDataBidiRemote = 65536;
    conn.peerTp.initialMaxStreamDataUni = 65536;
    conn.peerMaxData = 65536;
    conn.peerMaxStreamsBidi = 10;
    conn.peerMaxStreamsUni = 10;

    handlerContext handlerState;
    ftl::protocol::http3::http3Session session;
    session.start(&conn, &settings, &handleRequest, &handlerState, 65536);
    const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
    CHECK(session.onStreamData(2, controlSettings.data(),
                               controlSettings.size(), false));

    auto sendRequest = [&](ftl::u64 streamId,
                           const std::vector<std::pair<std::string, std::string>>& headers) {
        ftl::vector<ftl::protocol::qpack::qpackField> fields;
        for (const auto& pair : headers) {
            ftl::protocol::qpack::qpackField field;
            CHECK(field.name.append(pair.first.c_str()));
            CHECK(field.value.append(pair.second.c_str(),
                                     pair.second.size()));
            CHECK(fields.push_back(
                static_cast<ftl::protocol::qpack::qpackField&&>(field)));
        }
        ftl::protocol::qpack::qpackEncoder encoder;
        ftl::vector<ftl::u8> block;
        CHECK(encoder.encodeFieldSection(fields, block));
        std::vector<ftl::u8> frame;
        CHECK(appendHttp3Frame(frame, 0x01, block.data(), block.size()));
        CHECK(session.onStreamData(streamId, frame.data(), frame.size(),
                                   true));
    };

    sendRequest(0, {{":method", "GET"}, {":path", "/hello"}});
    CHECK(decodeQueuedStatus(conn, 0) == 400);
    sendRequest(4, {{":method", "GET"},
                    {":scheme", "https"},
                    {":path", "/hello"},
                    {"x-test", "a\r\nb"}});
    CHECK(decodeQueuedStatus(conn, 4) == 400);
    sendRequest(8, {{":method", "GET"},
                    {":scheme", "https"},
                    {":path", "/hello"},
                    {"x-test", "ok"}});
    CHECK(decodeQueuedStatus(conn, 8) == 200);
    CHECK(handlerState.hello == 1);
    sendRequest(12, {{":method", "POST"},
                     {":scheme", "https"},
                     {":path", "/echo"},
                     {"content-length", "5"}});
    CHECK(decodeQueuedStatus(conn, 12) == 400);
    return 0;
}

bool sendHeadersRequest(ftl::protocol::http3::http3Session& session,
                        ftl::u64 streamId,
                        const std::vector<std::pair<std::string, std::string>>& headers,
                        bool fin) {
    ftl::vector<ftl::protocol::qpack::qpackField> fields;
    for (const auto& pair : headers) {
        ftl::protocol::qpack::qpackField field;
        CHECK(field.name.append(pair.first.c_str()));
        CHECK(field.value.append(pair.second.c_str(), pair.second.size()));
        CHECK(fields.push_back(
            static_cast<ftl::protocol::qpack::qpackField&&>(field)));
    }
    ftl::protocol::qpack::qpackEncoder encoder;
    ftl::vector<ftl::u8> block;
    CHECK(encoder.encodeFieldSection(fields, block));
    std::vector<ftl::u8> frame;
    CHECK(appendHttp3Frame(frame, 0x01, block.data(), block.size()));
    return session.onStreamData(streamId, frame.data(), frame.size(), fin);
}

struct sessionFixture {
    ftl::protocol::quic::quicServerSettings settings;
    ftl::protocol::quic::quicCredentials credentials;
    ftl::protocol::quic::quicCallbacks callbacks;
    ftl::protocol::quic::quicTransportContext context;
    ftl::protocol::quic::quicConnection conn;
    ftl::protocol::http3::http3Session session;
    handlerContext state;
    std::vector<std::vector<ftl::u8>> sent;

    static bool sendDatagram(void* context, const ftl::net::Address&,
                             const ftl::u8* data, ftl::usize length) noexcept {
        sessionFixture* fixture = static_cast<sessionFixture*>(context);
        fixture->sent.emplace_back(data, data + length);
        return true;
    }

    static ftl::u32 onStreamDataCallback(void* context,
                                         ftl::protocol::quic::quicConnection&,
                                         ftl::u64 streamId,
                                         const ftl::u8* data,
                                         ftl::usize length,
                                         bool fin) noexcept {
        sessionFixture* fixture = static_cast<sessionFixture*>(context);
        if (fixture->session.onStreamData(streamId, data, length, fin)) {
            return 0;
        }
        const ftl::u32 error = fixture->session.lastErrorCode();
        return error != 0 ? error : 0x101u;
    }

    sessionFixture(const char* certPem, const char* keyPem) {
        settings.certPem = certPem;
        settings.keyPem = keyPem;
        settings.initialMaxData = 65536;
        settings.initialMaxStreamData = 65536;
        settings.initialMaxStreamsBidi = 100;
        settings.initialMaxStreamsUni = 100;
        CHECK(credentials.loadPem(certPem, std::strlen(certPem), keyPem,
                                  std::strlen(keyPem)));
        callbacks.context = this;
        callbacks.onStreamData = &sessionFixture::onStreamDataCallback;
        context.sendContext = this;
        context.sendDatagram = &sessionFixture::sendDatagram;
        context.credentials = &credentials;
        context.settings = &settings;
        context.callbacks = &callbacks;
        const ftl::u8 odcid[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        const ftl::u8 scid[8] = {9, 10, 11, 12, 13, 14, 15, 16};
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(21000), odcid, 8,
                        scid, 8, &context));
        ftl::u8 clientSecret[32];
        ftl::u8 serverSecret[32];
        for (ftl::usize i = 0; i < 32; ++i) {
            clientSecret[i] = static_cast<ftl::u8>(i + 1u);
            serverSecret[i] = static_cast<ftl::u8>(i + 101u);
        }
        CHECK(conn.clientAppKeys.derive(clientSecret, 32,
                                        ftl::protocol::quic::quicAead::aes128Gcm));
        CHECK(conn.serverAppKeys.derive(serverSecret, 32,
                                        ftl::protocol::quic::quicAead::aes128Gcm));
        conn.handshakeComplete = true;
        conn.clientFinishedVerified = true;
        conn.appReady = true;
        conn.addressValidated = true;
        conn.peerTp.initialMaxData = 65536;
        conn.peerTp.initialMaxStreamDataBidiLocal = 65536;
        conn.peerTp.initialMaxStreamDataBidiRemote = 65536;
        conn.peerTp.initialMaxStreamDataUni = 65536;
        conn.peerMaxData = 65536;
        conn.peerMaxStreamsBidi = 10;
        conn.peerMaxStreamsUni = 10;
        session.start(&conn, &settings, &handleRequest, &state, 65536);
    }
};

std::vector<ftl::u8> buildClientShortPacket(
    ftl::protocol::quic::quicConnection& conn, ftl::u64 pn,
    const std::vector<ftl::u8>& frames) {
    const ftl::usize headerLength =
        1 + static_cast<ftl::usize>(conn.serverCidLength) + 4;
    const ftl::usize total = headerLength + frames.size() + 16;
    std::vector<ftl::u8> packet(total, 0);
    packet[0] = 0x43;
    std::memcpy(packet.data() + 1, conn.serverCid, conn.serverCidLength);
    packet[headerLength - 4] = static_cast<ftl::u8>((pn >> 24) & 0xffu);
    packet[headerLength - 3] = static_cast<ftl::u8>((pn >> 16) & 0xffu);
    packet[headerLength - 2] = static_cast<ftl::u8>((pn >> 8) & 0xffu);
    packet[headerLength - 1] = static_cast<ftl::u8>(pn & 0xffu);
    ftl::u8 nonce[12];
    ftl::protocol::quic::makeNonce(conn.clientAppKeys.iv, pn, nonce);
    CHECK(ftl::protocol::quic::aeadSeal(
        conn.clientAppKeys, nonce, packet.data(), headerLength,
        frames.data(), frames.size(), packet.data() + headerLength,
        packet.data() + headerLength + frames.size()));
    CHECK(ftl::protocol::quic::applyHeaderProtection(
        conn.clientAppKeys, packet.data(), total, headerLength - 4, 4,
        false));
    return packet;
}

std::vector<ftl::u8> buildStreamFrames(ftl::u64 streamId,
                                       const std::vector<ftl::u8>& data,
                                       bool fin) {
    std::vector<ftl::u8> frames;
    appendVarInt(frames, fin ? 0x0fu : 0x0eu);
    appendVarInt(frames, streamId);
    appendVarInt(frames, 0);
    appendVarInt(frames, static_cast<ftl::u64>(data.size()));
    frames.insert(frames.end(), data.begin(), data.end());
    return frames;
}

bool decryptServerClose(ftl::protocol::quic::quicConnection& conn,
                        const std::vector<ftl::u8>& packet,
                        ftl::u64* frameType, ftl::u64* errorCode) {
    if (packet.size() < 20 || conn.nextPn[ftl::protocol::quic::quicLevelApplication] == 0) {
        return false;
    }
    std::vector<ftl::u8> buffer = packet;
    const ftl::usize pnOffset = 1 + static_cast<ftl::usize>(conn.clientCidLength);
    ftl::usize pnLength = 0;
    if (!ftl::protocol::quic::removeHeaderProtection(
            conn.serverAppKeys, buffer.data(), buffer.size(), pnOffset, false,
            &pnLength)) {
        return false;
    }
    if (pnOffset + pnLength + 16 > buffer.size()) {
        return false;
    }
    const ftl::u64 pn =
        conn.nextPn[ftl::protocol::quic::quicLevelApplication] - 1u;
    const ftl::usize cipherLength =
        buffer.size() - (pnOffset + pnLength) - 16;
    ftl::u8 nonce[12];
    ftl::protocol::quic::makeNonce(conn.serverAppKeys.iv, pn, nonce);
    std::vector<ftl::u8> plain(cipherLength, 0);
    if (!ftl::protocol::quic::aeadOpen(
            conn.serverAppKeys, nonce, buffer.data(), pnOffset + pnLength,
            buffer.data() + pnOffset + pnLength, cipherLength,
            buffer.data() + buffer.size() - 16, plain.data())) {
        return false;
    }
    ftl::usize position = 0;
    ftl::protocol::quic::quicFrame frame;
    if (!ftl::protocol::quic::decodeFrame(plain.data(), cipherLength,
                                          &position, &frame)) {
        return false;
    }
    *frameType = frame.type;
    *errorCode = frame.errorCode;
    return true;
}

void testHttp3SessionLimitsAndErrors(const char* certPem,
                                     const char* keyPem) {
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
        CHECK(fixture.session.onStreamData(2, controlSettings.data(),
                                           controlSettings.size(), false));
        const ftl::u8 unknownType = 0x21;
        for (ftl::u64 i = 0; i < 100; ++i) {
            CHECK(fixture.session.onStreamData(6u + i * 4u, &unknownType, 1,
                                               false));
        }
        for (ftl::u64 i = 0; i < 29; ++i) {
            const ftl::u64 streamId = i * 4u;
            CHECK(sendHeadersRequest(
                fixture.session, streamId,
                {{":method", "GET"},
                 {":scheme", "https"},
                 {":path", "/hello"},
                 {":authority", "127.0.0.1"}},
                true));
            CHECK(decodeQueuedStatus(fixture.conn, streamId) == 200);
        }
        CHECK(fixture.state.hello == 29);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
        CHECK(fixture.session.onStreamData(2, controlSettings.data(),
                                           controlSettings.size(), false));
        const std::vector<ftl::u8> secondControl = {0x00, 0x04, 0x00};
        CHECK(!fixture.session.onStreamData(6, secondControl.data(),
                                            secondControl.size(), false));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorStreamCreation);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
        CHECK(fixture.session.onStreamData(2, controlSettings.data(),
                                           controlSettings.size(), false));
        const std::vector<ftl::u8> settingsOnRequest = {0x04, 0x00};
        CHECK(!fixture.session.onStreamData(0, settingsOnRequest.data(),
                                            settingsOnRequest.size(), true));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorFrameUnexpected);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlMaxFieldZero = {
            0x00, 0x04, 0x02, 0x06, 0x00};
        CHECK(fixture.session.onStreamData(2, controlMaxFieldZero.data(),
                                           controlMaxFieldZero.size(),
                                           false));
        CHECK(!sendHeadersRequest(
            fixture.session, 0,
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/hello"},
             {":authority", "127.0.0.1"}},
            true));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorExcessiveLoad);
        CHECK(decodeQueuedStatus(fixture.conn, 0) == -1);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> goAwayFirst = {0x00, 0x07, 0x01, 0x00};
        CHECK(!fixture.session.onStreamData(2, goAwayFirst.data(),
                                            goAwayFirst.size(), false));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorMissingSettings);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> reservedSetting = {
            0x00, 0x04, 0x02, 0x02, 0x00};
        CHECK(!fixture.session.onStreamData(2, reservedSetting.data(),
                                            reservedSetting.size(), false));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorSettings);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> duplicateSetting = {
            0x00, 0x04, 0x04, 0x01, 0x00, 0x01, 0x00};
        CHECK(!fixture.session.onStreamData(2, duplicateSetting.data(),
                                            duplicateSetting.size(), false));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorSettings);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
        CHECK(fixture.session.onStreamData(2, controlSettings.data(),
                                           controlSettings.size(), false));
        const ftl::u8 qpackEncoderType = 0x02;
        CHECK(fixture.session.onStreamData(6, &qpackEncoderType, 1, false));
        CHECK(!fixture.session.onStreamData(10, &qpackEncoderType, 1,
                                            false));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorStreamCreation);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        CHECK(!sendHeadersRequest(
            fixture.session, 0,
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/hello"},
             {":authority", "127.0.0.1"}},
            true));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorMissingSettings);
        CHECK(decodeQueuedStatus(fixture.conn, 0) == -1);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        std::vector<ftl::u8> control;
        appendVarInt(control, 0x00);
        appendVarInt(control, 0x04);
        std::vector<ftl::u8> payload;
        appendVarInt(payload, 0x06);
        appendVarInt(payload, 100);
        appendVarInt(control, static_cast<ftl::u64>(payload.size()));
        control.insert(control.end(), payload.begin(), payload.end());
        CHECK(fixture.session.onStreamData(2, control.data(), control.size(),
                                           false));
        CHECK(!sendHeadersRequest(
            fixture.session, 0,
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/hello"},
             {":authority", "127.0.0.1"}},
            true));
        CHECK(fixture.session.lastErrorCode() ==
              ftl::protocol::http3::http3ErrorExcessiveLoad);
        CHECK(decodeQueuedStatus(fixture.conn, 0) == -1);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        std::vector<ftl::u8> control;
        appendVarInt(control, 0x00);
        appendVarInt(control, 0x04);
        std::vector<ftl::u8> payload;
        for (ftl::u64 i = 0; i < 40; ++i) {
            appendVarInt(payload, 0x100u + i);
            appendVarInt(payload, i);
        }
        appendVarInt(control, static_cast<ftl::u64>(payload.size()));
        control.insert(control.end(), payload.begin(), payload.end());
        CHECK(fixture.session.onStreamData(2, control.data(), control.size(),
                                           false));
        CHECK(sendHeadersRequest(
            fixture.session, 0,
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/hello"},
             {":authority", "127.0.0.1"}},
            true));
        CHECK(decodeQueuedStatus(fixture.conn, 0) == 200);
        CHECK(fixture.state.hello == 1);
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> controlSettings = {0x00, 0x04, 0x00};
        const std::vector<ftl::u8> firstFrames =
            buildStreamFrames(2, controlSettings, false);
        std::vector<ftl::u8> firstPacket =
            buildClientShortPacket(fixture.conn, 0, firstFrames);
        std::vector<ftl::u8> plain(65536);
        fixture.conn.processDatagram(firstPacket.data(), firstPacket.size(),
                                     &fixture.context, plain.data(),
                                     plain.size());
        CHECK(fixture.conn.active);
        CHECK(fixture.sent.empty());
        const std::vector<ftl::u8> secondFrames =
            buildStreamFrames(6, controlSettings, false);
        std::vector<ftl::u8> secondPacket =
            buildClientShortPacket(fixture.conn, 1, secondFrames);
        fixture.conn.processDatagram(secondPacket.data(), secondPacket.size(),
                                     &fixture.context, plain.data(),
                                     plain.size());
        CHECK(!fixture.conn.active);
        CHECK(fixture.sent.size() == 1);
        if (!fixture.sent.empty()) {
            ftl::u64 frameType = 0;
            ftl::u64 errorCode = 0;
            CHECK(decryptServerClose(fixture.conn, fixture.sent.back(),
                                     &frameType, &errorCode));
            CHECK(frameType == 0x1du);
            CHECK(errorCode == 0x103u);
        }
    }
    {
        sessionFixture fixture(certPem, keyPem);
        const std::vector<ftl::u8> qpackError = {0x02, 0x3f, 0xe1, 0x01};
        const std::vector<ftl::u8> frames =
            buildStreamFrames(2, qpackError, false);
        std::vector<ftl::u8> packet =
            buildClientShortPacket(fixture.conn, 0, frames);
        std::vector<ftl::u8> plain(65536);
        fixture.conn.processDatagram(packet.data(), packet.size(),
                                     &fixture.context, plain.data(),
                                     plain.size());
        CHECK(!fixture.conn.active);
        CHECK(fixture.sent.size() == 1);
        if (!fixture.sent.empty()) {
            ftl::u64 frameType = 0;
            ftl::u64 errorCode = 0;
            CHECK(decryptServerClose(fixture.conn, fixture.sent.back(),
                                     &frameType, &errorCode));
            CHECK(frameType == 0x1du);
            CHECK(errorCode == 0x201u);
        }
    }
}

} // namespace

int main() {
    ftl::protocol::http3::http3Server badServer;
    badServer.set.bind("127.0.0.1").port(0).cert("bad").key("bad");
    CHECK(!badServer.start());
    CHECK(!badServer.running());
    ftl::protocol::http3::http3Server workerServer;
    workerServer.set.bind("127.0.0.1")
        .port(0)
        .cert(kCertPem)
        .key(kKeyPem)
        .workers(2);
    CHECK(!workerServer.start());
    CHECK(!workerServer.running());

    handlerContext context;
    ftl::protocol::http3::http3Server server;
    server.set.bind("127.0.0.1")
        .port(0)
        .cert(kCertPem)
        .key(kKeyPem)
        .alpn("h3")
        .workers(1)
        .context(&context);
    server.onRequest(handleRequest);
    CHECK(server.start());
    CHECK(server.running());
    const ftl::u16 port = server.boundPort();
    CHECK(port != 0);
    if (port == 0) {
        return 1;
    }

    // QPACK round-trip sanity independent of the network.
    ftl::protocol::qpack::qpackEncoder encoder;
    ftl::protocol::qpack::qpackDecoder decoder;
    ftl::vector<ftl::protocol::qpack::qpackField> fields;
    ftl::protocol::qpack::qpackField statusField;
    CHECK(statusField.name.append(":status"));
    CHECK(statusField.value.append("200"));
    CHECK(fields.push_back(static_cast<ftl::protocol::qpack::qpackField&&>(
        statusField)));
    ftl::vector<ftl::u8> block;
    CHECK(encoder.encodeFieldSection(fields, block));
    ftl::vector<ftl::protocol::qpack::qpackField> decodedFields;
    CHECK(decoder.decodeFieldSection(block.data(), block.size(),
                                     decodedFields));
    CHECK(decodedFields.size() == 1);
    CHECK(decodedFields[0].value == ftl::string("200"));

    CHECK(ftl::protocol::http3::http3IsLowerToken("x-test", 6));
    CHECK(!ftl::protocol::http3::http3IsLowerToken("X-Test", 6));
    CHECK(!ftl::protocol::http3::http3IsLowerToken("x test", 6));
    CHECK(ftl::protocol::http3::http3IsPseudoName(":method", 7));
    CHECK(!ftl::protocol::http3::http3IsPseudoName(":Method", 7));
    CHECK(ftl::protocol::http3::http3IsToken("GET", 3));
    CHECK(!ftl::protocol::http3::http3IsToken("GE T", 4));
    CHECK(ftl::protocol::http3::http3ValidFieldValue("abc", 3));
    CHECK(!ftl::protocol::http3::http3ValidFieldValue("a\r\nb", 4));
    CHECK(!ftl::protocol::http3::http3ValidFieldValue(" abc", 4));
    CHECK(!ftl::protocol::http3::http3ValidFieldValue("abc ", 4));
    {
        ftl::protocol::http3::http3Response invalidPseudo;
        invalidPseudo.header(":status", "999");
        CHECK(invalidPseudo.invalid);
        ftl::protocol::http3::http3Response invalidValue;
        invalidValue.header("x-bad", "a\r\nb");
        CHECK(invalidValue.invalid);
        ftl::protocol::http3::http3Response invalidStatus;
        invalidStatus.status(999);
        CHECK(invalidStatus.invalid);
        ftl::protocol::http3::http3Response validResponse;
        validResponse.status(200).text("ok");
        CHECK(!validResponse.invalid);
    }
    CHECK(testInProcessSession(kCertPem, kKeyPem) == 0);
    testHttp3SessionLimitsAndErrors(kCertPem, kKeyPem);

#if defined(_WIN32)
    server.stop();
    std::printf("Http3Test: %d checks, %d failures (curl skipped on Windows)\n",
                gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
#else
    if (!curlSupportsHttp3()) {
        server.stop();
        std::printf("Http3Test: %d checks, %d failures (curl HTTP/3 not available, e2e skipped)\n",
                    gChecks, gFailures);
        return gFailures == 0 ? 0 : 1;
    }
    const std::string baseUrl =
        "https://127.0.0.1:" + std::to_string(static_cast<unsigned>(port));
    const std::string tempBase =
        "/tmp/ftl_http3_test_" + std::to_string(static_cast<long>(::getpid()));

    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/hello\"", tempBase + "_hello");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body == "hello http3\n");
        if (result.exitCode != 0) {
            std::fprintf(stderr, "curl hello failed: %s\n",
                         result.log.c_str());
        }
    }
    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/json\"", tempBase + "_json");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body == "{\"ok\":true}");
    }
    {
        const curlResult result = runCurl(
            "-H \"X-Test: abc123\" \"" + baseUrl + "/inspect\"",
            tempBase + "_inspect");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body.find("GET /inspect abc123") != std::string::npos);
        CHECK(result.body.find("127.0.0.1:") != std::string::npos);
    }
    {
        const std::string inputPath = tempBase + "_input.bin";
        std::vector<unsigned char> input(150000);
        for (size_t i = 0; i < input.size(); ++i) {
            input[i] = static_cast<unsigned char>((i * 13u + 7u) % 251u);
        }
        CHECK(writeBinaryFile(inputPath, input));
        const curlResult result = runCurl(
            "-X POST --data-binary @\"" + inputPath + "\" \"" + baseUrl +
                "/echo\"",
            tempBase + "_echo");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body.size() == input.size());
        CHECK(result.body.size() == input.size() &&
              std::memcmp(result.body.data(), input.data(), input.size()) == 0);
        std::remove(inputPath.c_str());
    }
    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/big\"", tempBase + "_big");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body.size() == 200000);
        bool patternOk = result.body.size() == 200000;
        for (size_t i = 0; patternOk && i < result.body.size(); ++i) {
            if (static_cast<unsigned char>(result.body[i]) !=
                static_cast<unsigned char>('A' + (i % 26u))) {
                patternOk = false;
            }
        }
        CHECK(patternOk);
    }
    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/badresp\"", tempBase + "_badresp");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 500);
        CHECK(result.body == "Internal Server Error");
    }
    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/badcrlf\"", tempBase + "_badcrlf");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 500);
        CHECK(result.body == "Internal Server Error");
    }
    {
        const curlResult result =
            runCurl("\"" + baseUrl + "/badcl\"", tempBase + "_badcl");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 500);
        CHECK(result.body == "Internal Server Error");
    }
    {
        const curlResult result = runCurl(
            "--tls13-ciphers TLS_CHACHA20_POLY1305_SHA256 \"" + baseUrl +
                "/hello\"",
            tempBase + "_chacha");
        CHECK(result.exitCode == 0);
        CHECK(result.httpCode == 200);
        CHECK(result.body == "hello http3\n");
    }
    {
        const std::string commandPrefix =
            "curl --http3-only -sk --max-time 20 --parallel --parallel-max 30 ";
        std::string command = commandPrefix;
        std::vector<std::string> files;
        for (int i = 0; i < 30; ++i) {
            const std::string path =
                tempBase + "_par30_" + std::to_string(i);
            files.push_back(path);
            command += "-o \"" + path + "\" \"" + baseUrl + "/hello\" ";
        }
        command += "> /dev/null 2>&1";
        CHECK(runCommand(command) == 0);
        for (size_t i = 0; i < files.size(); ++i) {
            std::string body;
            CHECK(readTextFile(files[i], &body));
            CHECK(body == "hello http3\n");
            std::remove(files[i].c_str());
        }
    }
    {
        const std::string f1 = tempBase + "_p1";
        const std::string f2 = tempBase + "_p2";
        const std::string command =
            "curl --http3-only -sk --max-time 15 --parallel --parallel-max 2 "
            "-o \"" + f1 + "\" \"" + baseUrl + "/hello\" -o \"" + f2 +
            "\" \"" + baseUrl + "/json\" > /dev/null 2>&1";
        CHECK(runCommand(command) == 0);
        std::string body1;
        std::string body2;
        CHECK(readTextFile(f1, &body1));
        CHECK(readTextFile(f2, &body2));
        CHECK(body1 == "hello http3\n");
        CHECK(body2 == "{\"ok\":true}");
        std::remove(f1.c_str());
        std::remove(f2.c_str());
    }
    {
        const std::string f1 = tempBase + "_k1";
        const std::string f2 = tempBase + "_k2";
        const std::string connectionsPath = tempBase + "_conns";
        const std::string command =
            "curl --http3-only -sk --max-time 15 -o \"" + f1 + "\" \"" +
            baseUrl + "/hello\" -o \"" + f2 + "\" \"" + baseUrl +
            "/json\" -w '%{num_connects},' > \"" + connectionsPath +
            "\" 2>/dev/null";
        CHECK(runCommand(command) == 0);
        std::string body1;
        std::string body2;
        std::string connections;
        CHECK(readTextFile(f1, &body1));
        CHECK(readTextFile(f2, &body2));
        CHECK(readTextFile(connectionsPath, &connections));
        CHECK(body1 == "hello http3\n");
        CHECK(body2 == "{\"ok\":true}");
        CHECK(connections.find("1,0,") != std::string::npos);
        std::remove(f1.c_str());
        std::remove(f2.c_str());
        std::remove(connectionsPath.c_str());
    }

    CHECK(server.transport() != nullptr);
    if (server.transport() != nullptr) {
        CHECK(server.transport()->packetsReceived() > 0);
        bool sawConnection = false;
        for (size_t i = 0; i < server.transport()->connectionCount(); ++i) {
            ftl::protocol::quic::quicConnectionSnapshot snapshot;
            if (server.transport()->connectionSnapshot(i, &snapshot) &&
                snapshot.exists) {
                sawConnection = true;
                CHECK(snapshot.packetsReceived > 0);
                break;
            }
        }
        CHECK(sawConnection);
    }
    server.stop();
    CHECK(!server.running());
    CHECK(context.requests >= 8);
    CHECK(context.hello >= 3);
    CHECK(context.json >= 3);
    CHECK(context.echo >= 1);
    CHECK(context.big >= 1);
    CHECK(context.inspect >= 1);
    CHECK(context.notFound == 0);

    std::printf("Http3Test: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
#endif
}
