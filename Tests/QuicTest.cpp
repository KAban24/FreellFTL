#include "protocol/quic.hpp"
#include "protocol/qpack.hpp"

#include <cstdio>
#include <cstring>
#include <string>
#include <vector>
#include <sys/socket.h>
#include <unistd.h>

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

using namespace ftl::protocol::quic;
using namespace ftl::protocol::qpack;

int hexNibble(char c) {
    if (c >= '0' && c <= '9') {
        return c - '0';
    }
    if (c >= 'a' && c <= 'f') {
        return c - 'a' + 10;
    }
    if (c >= 'A' && c <= 'F') {
        return c - 'A' + 10;
    }
    return -1;
}

bool fromHex(const char* text, ftl::u8* out, ftl::usize length) {
    if (std::strlen(text) != length * 2u) {
        return false;
    }
    for (ftl::usize i = 0; i < length; ++i) {
        const int high = hexNibble(text[i * 2u]);
        const int low = hexNibble(text[i * 2u + 1u]);
        if (high < 0 || low < 0) {
            return false;
        }
        out[i] = static_cast<ftl::u8>((high << 4) | low);
    }
    return true;
}

bool bytesEqual(const ftl::u8* data, ftl::usize length, const char* hex) {
    if (std::strlen(hex) != length * 2u) {
        return false;
    }
    for (ftl::usize i = 0; i < length; ++i) {
        const int high = hexNibble(hex[i * 2u]);
        const int low = hexNibble(hex[i * 2u + 1u]);
        if (high < 0 || low < 0 ||
            data[i] != static_cast<ftl::u8>((high << 4) | low)) {
            return false;
        }
    }
    return true;
}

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

void testVarInt() {
    const ftl::u64 values[] = {0, 1, 63, 64, 16383, 16384, 1073741823,
                               1073741824, 4611686018427387903ull};
    for (ftl::u64 value : values) {
        ftl::u8 buffer[8];
        ftl::usize written = 0;
        CHECK(writeVarInt(buffer, sizeof(buffer), value, &written));
        CHECK(written == varIntSize(value));
        ftl::u64 decoded = 0;
        ftl::usize consumed = 0;
        CHECK(readVarInt(buffer, written, &decoded, &consumed));
        CHECK(decoded == value);
        CHECK(consumed == written);
    }
    ftl::u8 small[2] = {0x40, 0x00};
    ftl::u64 out = 0;
    CHECK(!readVarInt(small, 1, &out));
    ftl::u8 bad[1] = {0x40};
    CHECK(!readVarInt(bad, 1, &out));
    ftl::u8 maxVarInt[8] = {0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff, 0xff};
    CHECK(readVarInt(maxVarInt, 8, &out));
    CHECK(out == ((1ull << 62) - 1ull));
    ftl::u8 truncatedVarInt[4] = {0xff, 0xff, 0xff, 0xff};
    CHECK(!readVarInt(truncatedVarInt, 4, &out));
    ftl::u8 tooSmall[1];
    CHECK(!writeVarInt(tooSmall, 1, 64));
}

void testPacketNumber() {
    ftl::u64 decoded = 0;
    CHECK(decodePacketNumber(0xa82f30eau, 0x9b32u, 2, &decoded));
    CHECK(decoded == 0xa82f9b32u);
    CHECK(decodePacketNumber(0, 0, 1, &decoded));
    CHECK(decoded == 0);
    ftl::u8 buffer[4];
    bool ok = false;
    const ftl::u8 length =
        encodePacketNumber(buffer, sizeof(buffer), 0x1234u, 0x1200u, true,
                           &ok);
    CHECK(ok);
    CHECK(length == 1 || length == 2 || length == 4);
    ftl::u64 truncated = 0;
    for (ftl::usize i = 0; i < static_cast<ftl::usize>(length); ++i) {
        truncated = (truncated << 8) | buffer[i];
    }
    CHECK(decodePacketNumber(0x1200u, truncated, length, &decoded));
    CHECK(decoded == 0x1234u);
}

void testInitialKeys() {
    ftl::u8 dcid[8];
    CHECK(fromHex("8394c8f03e515708", dcid, 8));
    quicInitialSecrets secrets;
    CHECK(deriveInitialSecrets(dcid, 8, &secrets));
    CHECK(bytesEqual(secrets.initialSecret, 32,
                     "7db5df06e7a69e432496adedb00851923595221596ae2ae9fb8115c1e9ed0a44"));
    CHECK(bytesEqual(secrets.clientSecret, 32,
                     "c00cf151ca5be075ed0ebfb5c80323c42d6b7db67881289af4008f1f6c357aea"));
    CHECK(bytesEqual(secrets.serverSecret, 32,
                     "3c199828fd139efd216c155ad844cc81fb82fa8d7446fa7d78be803acdda951b"));
    quicKeySet clientKeys;
    quicKeySet serverKeys;
    CHECK(deriveInitialKeySets(dcid, 8, &clientKeys, &serverKeys));
    CHECK(bytesEqual(clientKeys.key, 16, "1f369613dd76d5467730efcbe3b1a22d"));
    CHECK(bytesEqual(clientKeys.iv, 12, "fa044b2f42a3fd3b46fb255c"));
    CHECK(bytesEqual(clientKeys.hp, 16, "9f50449e04a0e810283a1e9933adedd2"));
    CHECK(bytesEqual(serverKeys.key, 16, "cf3a5331653c364c88f0f379b6067e37"));
    CHECK(bytesEqual(serverKeys.iv, 12, "0ac1493ca1905853b0bba03e"));
    CHECK(bytesEqual(serverKeys.hp, 16, "c206b8d9b9f0f37644430b490eeaa314"));
    ftl::u8 sample[16];
    CHECK(fromHex("d1b1c98dd7689fb8ec11d242b123dc9b", sample, 16));
    ftl::u8 mask[5];
    CHECK(headerProtectionMask(clientKeys, sample, mask));
    CHECK(bytesEqual(mask, 5, "437b9aec36"));
}

void testAeadAndHeaderProtection() {
    for (int algorithm = 0; algorithm < 2; ++algorithm) {
        const quicAead aead = algorithm == 0 ? quicAead::aes128Gcm
                                             : quicAead::chacha20Poly1305;
        ftl::u8 secret[32];
        CHECK(ftl::crypto::SecureRandom::Fill(secret, sizeof(secret)));
        quicKeySet keys;
        CHECK(keys.derive(secret, 32, aead));
        const ftl::u8 plaintext[] = "quic aead test payload";
        ftl::u8 nonce[12];
        makeNonce(keys.iv, 7, nonce);
        const ftl::u8 aad[] = {0xc3, 0, 0, 0, 1};
        ftl::u8 ciphertext[sizeof(plaintext)] = {};
        ftl::u8 tag[16] = {};
        CHECK(aeadSeal(keys, nonce, aad, sizeof(aad), plaintext,
                       sizeof(plaintext), ciphertext, tag));
        ftl::u8 opened[sizeof(plaintext)] = {};
        CHECK(aeadOpen(keys, nonce, aad, sizeof(aad), ciphertext,
                       sizeof(ciphertext), tag, opened));
        CHECK(std::memcmp(opened, plaintext, sizeof(plaintext)) == 0);
        tag[0] = static_cast<ftl::u8>(tag[0] ^ 1u);
        CHECK(!aeadOpen(keys, nonce, aad, sizeof(aad), ciphertext,
                        sizeof(ciphertext), tag, opened));
        ftl::u8 packet[64] = {};
        packet[0] = 0xc3;
        const ftl::usize pnOffset = 13;
        packet[pnOffset] = 0;
        packet[pnOffset + 1] = 0;
        packet[pnOffset + 2] = 0;
        packet[pnOffset + 3] = 2;
        for (ftl::usize i = 0; i < 32; ++i) {
            packet[pnOffset + 4 + i] = static_cast<ftl::u8>(i + 1);
        }
        ftl::u8 original[64];
        std::memcpy(original, packet, sizeof(packet));
        CHECK(applyHeaderProtection(keys, packet, sizeof(packet), pnOffset, 4,
                                    true));
        CHECK(std::memcmp(original, packet, 1 + pnOffset + 4) != 0);
        ftl::usize pnLength = 0;
        CHECK(removeHeaderProtection(keys, packet, sizeof(packet), pnOffset,
                                     true, &pnLength));
        CHECK(pnLength == 4);
        CHECK(std::memcmp(original, packet, 1 + pnOffset + 4) == 0);
    }
}

void testTransportParameters() {
    quicTransportParameters params;
    params.hasOriginalDcid = true;
    params.originalDcidLength = 8;
    for (ftl::usize i = 0; i < 8; ++i) {
        params.originalDcid[i] = static_cast<ftl::u8>(i + 1);
    }
    params.hasInitialSourceCid = true;
    params.initialSourceCidLength = 4;
    params.initialSourceCid[0] = 0xaa;
    params.initialSourceCid[1] = 0xbb;
    params.initialSourceCid[2] = 0xcc;
    params.initialSourceCid[3] = 0xdd;
    params.hasMaxIdleTimeout = true;
    params.maxIdleTimeout = 30000;
    params.hasMaxUdpPayloadSize = true;
    params.maxUdpPayloadSize = 1200;
    params.hasInitialMaxData = true;
    params.initialMaxData = 1048576;
    params.hasInitialMaxStreamDataBidiLocal = true;
    params.initialMaxStreamDataBidiLocal = 65536;
    params.hasInitialMaxStreamDataBidiRemote = true;
    params.initialMaxStreamDataBidiRemote = 65536;
    params.hasInitialMaxStreamDataUni = true;
    params.initialMaxStreamDataUni = 16384;
    params.hasInitialMaxStreamsBidi = true;
    params.initialMaxStreamsBidi = 100;
    params.hasInitialMaxStreamsUni = true;
    params.initialMaxStreamsUni = 100;
    params.hasAckDelayExponent = true;
    params.ackDelayExponent = 3;
    params.hasMaxAckDelay = true;
    params.maxAckDelay = 25;
    params.hasActiveConnectionIdLimit = true;
    params.activeConnectionIdLimit = 4;
    ftl::u8 encoded[256];
    const ftl::usize length = params.encode(encoded, sizeof(encoded));
    CHECK(length > 0);
    quicTransportParameters decoded;
    CHECK(decoded.decode(encoded, length));
    CHECK(decoded.hasOriginalDcid && decoded.originalDcidLength == 8);
    CHECK(std::memcmp(decoded.originalDcid, params.originalDcid, 8) == 0);
    CHECK(decoded.hasInitialSourceCid && decoded.initialSourceCidLength == 4);
    CHECK(decoded.initialSourceCid[3] == 0xdd);
    CHECK(decoded.maxIdleTimeout == 30000);
    CHECK(decoded.maxUdpPayloadSize == 1200);
    CHECK(decoded.initialMaxData == 1048576);
    CHECK(decoded.initialMaxStreamDataBidiLocal == 65536);
    CHECK(decoded.initialMaxStreamDataBidiRemote == 65536);
    CHECK(decoded.initialMaxStreamDataUni == 16384);
    CHECK(decoded.initialMaxStreamsBidi == 100);
    CHECK(decoded.initialMaxStreamsUni == 100);
    CHECK(decoded.ackDelayExponent == 3);
    CHECK(decoded.maxAckDelay == 25);
    CHECK(decoded.activeConnectionIdLimit == 4);
    ftl::u8 invalidTp[] = {0x03, 0x02, 0x44, 0xaf};
    CHECK(!decoded.decode(invalidTp, sizeof(invalidTp)));
}

void testFrames() {
    quicAckTracker tracker;
    CHECK(tracker.insert(0));
    CHECK(tracker.insert(1));
    CHECK(tracker.insert(2));
    CHECK(tracker.insert(5));
    CHECK(tracker.insert(7));
    CHECK(!tracker.insert(5));
    CHECK(tracker.contains(7));
    CHECK(!tracker.contains(6));
    ftl::u8 buffer[256];
    quicWriter writer(buffer, sizeof(buffer));
    CHECK(tracker.writeAckFrame(writer));
    ftl::usize position = 0;
    quicFrame frame;
    CHECK(decodeFrame(buffer, writer.pos, &position, &frame));
    CHECK(position == writer.pos);
    CHECK(frame.type == quicFrameAck);
    CHECK(frame.largestAcked == 7);
    CHECK(frame.ackRangeCount == 3);
    CHECK(frame.ackRanges[0].smallest == 7 && frame.ackRanges[0].largest == 7);
    CHECK(frame.ackRanges[1].smallest == 5 && frame.ackRanges[1].largest == 5);
    CHECK(frame.ackRanges[2].smallest == 0 && frame.ackRanges[2].largest == 2);

    quicWriter streamWriter(buffer, sizeof(buffer));
    CHECK(streamWriter.writeVarInt(0x0fu));
    CHECK(streamWriter.writeVarInt(4));
    CHECK(streamWriter.writeVarInt(10));
    CHECK(streamWriter.writeVarInt(5));
    const ftl::u8 streamBytes[5] = {'h', 'e', 'l', 'l', 'o'};
    CHECK(streamWriter.writeBytes(streamBytes, 5));
    position = 0;
    CHECK(decodeFrame(buffer, streamWriter.pos, &position, &frame));
    CHECK(frame.type == 0x0f);
    CHECK(frame.streamId == 4);
    CHECK(frame.offset == 10);
    CHECK(frame.length == 5);
    CHECK(frame.fin);
    CHECK(frame.dataLength == 5);
    CHECK(std::memcmp(frame.data, streamBytes, 5) == 0);

    quicWriter cryptoWriter(buffer, sizeof(buffer));
    CHECK(cryptoWriter.writeVarInt(quicFrameCrypto));
    CHECK(cryptoWriter.writeVarInt(0));
    CHECK(cryptoWriter.writeVarInt(3));
    const ftl::u8 cryptoBytes[3] = {1, 2, 3};
    CHECK(cryptoWriter.writeBytes(cryptoBytes, 3));
    position = 0;
    CHECK(decodeFrame(buffer, cryptoWriter.pos, &position, &frame));
    CHECK(frame.type == quicFrameCrypto && frame.dataLength == 3);

    const ftl::u8 truncated[] = {0x0e, 0x04};
    position = 0;
    CHECK(!decodeFrame(truncated, sizeof(truncated), &position, &frame));
    const ftl::u8 ping[] = {0x01};
    position = 0;
    CHECK(decodeFrame(ping, 1, &position, &frame));
    CHECK(frame.type == quicFramePing);

    quicReorderBuffer reorder;
    reorder.reset(1024);
    const ftl::u8 tail[] = "world";
    const ftl::u8 head[] = "hello";
    CHECK(reorder.insert(5, tail, 5));
    CHECK(reorder.contiguous == 0);
    CHECK(reorder.insert(0, head, 5));
    CHECK(reorder.contiguous == 10);
    CHECK(reorder.available() == 10);
    CHECK(std::memcmp(reorder.availableData(), "helloworld", 10) == 0);
    reorder.markConsumed();
    CHECK(reorder.available() == 0);
    CHECK(!reorder.insert(1022, head, 5));
}

std::vector<ftl::u8> buildClientHelloMessage(const ftl::u8 clientPublic[32]) {
    quicTransportParameters tp;
    tp.hasInitialSourceCid = true;
    tp.initialSourceCidLength = 4;
    tp.initialSourceCid[0] = 1;
    tp.hasInitialMaxData = true;
    tp.initialMaxData = 1000000;
    ftl::u8 tpBytes[128];
    const ftl::usize tpLength = tp.encode(tpBytes, sizeof(tpBytes));
    CHECK(tpLength > 0);
    std::vector<ftl::u8> extensions;
    auto addU16 = [&extensions](ftl::u16 value) {
        extensions.push_back(static_cast<ftl::u8>(value >> 8));
        extensions.push_back(static_cast<ftl::u8>(value & 0xffu));
    };
    auto addExtension = [&extensions, &addU16](ftl::u16 type,
                                               const std::vector<ftl::u8>& data) {
        addU16(type);
        addU16(static_cast<ftl::u16>(data.size()));
        extensions.insert(extensions.end(), data.begin(), data.end());
    };
    addExtension(0x002b, {0x02, 0x03, 0x04});
    std::vector<ftl::u8> keyShare;
    keyShare.push_back(0x00);
    keyShare.push_back(0x24);
    keyShare.push_back(0x00);
    keyShare.push_back(0x1d);
    keyShare.push_back(0x00);
    keyShare.push_back(0x20);
    keyShare.insert(keyShare.end(), clientPublic, clientPublic + 32);
    addExtension(0x0033, keyShare);
    addExtension(0x000d, {0x00, 0x02, 0x08, 0x07});
    addExtension(0x0010, {0x00, 0x03, 0x02, 'h', '3'});
    std::vector<ftl::u8> tpData(tpBytes, tpBytes + tpLength);
    addExtension(0x0039, tpData);
    const char host[] = "localhost";
    std::vector<ftl::u8> sni;
    sni.push_back(0x00);
    sni.push_back(static_cast<ftl::u8>(1 + 2 + 9));
    sni.push_back(0x00);
    sni.push_back(0x00);
    sni.push_back(0x09);
    sni.insert(sni.end(), host, host + 9);
    addExtension(0x0000, sni);
    std::vector<ftl::u8> body;
    body.push_back(0x03);
    body.push_back(0x03);
    body.insert(body.end(), 32, 0x11);
    body.push_back(32);
    body.insert(body.end(), 32, 0x22);
    body.push_back(0x00);
    body.push_back(0x04);
    body.push_back(0x13);
    body.push_back(0x01);
    body.push_back(0x13);
    body.push_back(0x03);
    body.push_back(0x01);
    body.push_back(0x00);
    body.push_back(static_cast<ftl::u8>(extensions.size() >> 8));
    body.push_back(static_cast<ftl::u8>(extensions.size() & 0xffu));
    body.insert(body.end(), extensions.begin(), extensions.end());
    std::vector<ftl::u8> message;
    message.push_back(0x01);
    message.push_back(static_cast<ftl::u8>((body.size() >> 16) & 0xffu));
    message.push_back(static_cast<ftl::u8>((body.size() >> 8) & 0xffu));
    message.push_back(static_cast<ftl::u8>(body.size() & 0xffu));
    message.insert(message.end(), body.begin(), body.end());
    return message;
}

void appendVarInt(std::vector<ftl::u8>& out, ftl::u64 value) {
    ftl::u8 bytes[8];
    ftl::usize written = 0;
    CHECK(ftl::protocol::quic::writeVarInt(bytes, sizeof(bytes), value,
                                           &written));
    out.insert(out.end(), bytes, bytes + written);
}

void appendCryptoFrame(std::vector<ftl::u8>& out, ftl::u64 offset,
                       const ftl::u8* data, ftl::usize length) {
    appendVarInt(out, quicFrameCrypto);
    appendVarInt(out, offset);
    appendVarInt(out, static_cast<ftl::u64>(length));
    out.insert(out.end(), data, data + length);
}

void appendStreamFrame(std::vector<ftl::u8>& out, ftl::u64 streamId,
                       ftl::u64 offset, const ftl::u8* data, ftl::usize length,
                       bool fin) {
    appendVarInt(out, 0x0fu | (fin ? 0u : 0u));
    appendVarInt(out, streamId);
    appendVarInt(out, offset);
    appendVarInt(out, static_cast<ftl::u64>(length));
    if (length != 0) {
        out.insert(out.end(), data, data + length);
    }
}

std::vector<ftl::u8> buildInitialDatagram(const ftl::u8 dcid[8],
                                          const ftl::u8 scid[8],
                                          const std::vector<ftl::u8>& frames) {
    const ftl::usize total = 1200;
    const ftl::usize pnOffset = 26;
    const ftl::usize plainLength = total - pnOffset - 4 - 16;
    CHECK(frames.size() <= plainLength);
    quicKeySet clientKeys;
    quicKeySet serverKeys;
    CHECK(deriveInitialKeySets(dcid, 8, &clientKeys, &serverKeys));
    std::vector<ftl::u8> packet(total, 0);
    packet[0] = 0xc3;
    packet[1] = 0;
    packet[2] = 0;
    packet[3] = 0;
    packet[4] = 1;
    packet[5] = 8;
    std::memcpy(packet.data() + 6, dcid, 8);
    packet[14] = 8;
    std::memcpy(packet.data() + 15, scid, 8);
    packet[23] = 0;
    ftl::u8 lengthBytes[4];
    ftl::usize lengthWritten = 0;
    CHECK(ftl::protocol::quic::writeVarInt(
        lengthBytes, sizeof(lengthBytes),
        static_cast<ftl::u64>(4 + plainLength + 16), &lengthWritten));
    CHECK(lengthWritten == 2);
    std::memcpy(packet.data() + 24, lengthBytes, lengthWritten);
    std::vector<ftl::u8> plain(plainLength, 0);
    std::memcpy(plain.data(), frames.data(), frames.size());
    ftl::u8 nonce[12];
    makeNonce(clientKeys.iv, 0, nonce);
    CHECK(aeadSeal(clientKeys, nonce, packet.data(), pnOffset + 4,
                   plain.data(), plainLength,
                   packet.data() + pnOffset + 4,
                   packet.data() + pnOffset + 4 + plainLength));
    CHECK(applyHeaderProtection(clientKeys, packet.data(), total, pnOffset, 4,
                                true));
    return packet;
}

std::vector<ftl::u8> buildShortDatagram(quicConnection& conn, ftl::u64 pn,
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
    makeNonce(conn.clientAppKeys.iv, pn, nonce);
    CHECK(aeadSeal(conn.clientAppKeys, nonce, packet.data(), headerLength,
                   frames.data(), frames.size(),
                   packet.data() + headerLength,
                   packet.data() + headerLength + frames.size()));
    CHECK(applyHeaderProtection(conn.clientAppKeys, packet.data(), total,
                                headerLength - 4, 4, false));
    return packet;
}

struct testTransport {
    quicServerSettings settings;
    quicCredentials credentials;
    quicCallbacks callbacks;
    quicTransportContext context;
    std::vector<std::vector<ftl::u8>> sent;
    std::size_t sentBytes = 0;
    int connectedCount = 0;
    int streamDataCount = 0;
    std::size_t streamBytes = 0;
    bool sawFin = false;
    bool rejectStreamData = false;

    testTransport() {
        CHECK(credentials.loadPem(kCertPem, std::strlen(kCertPem), kKeyPem,
                                  std::strlen(kKeyPem)));
        callbacks.context = this;
        callbacks.onConnected = &testTransport::onConnected;
        callbacks.onStreamData = &testTransport::onStreamData;
        context.sendContext = this;
        context.sendDatagram = &testTransport::send;
        context.credentials = &credentials;
        context.settings = &settings;
        context.callbacks = &callbacks;
    }

    static void onConnected(void* context, quicConnection&) noexcept {
        static_cast<testTransport*>(context)->connectedCount++;
    }

    static ftl::u32 onStreamData(void* context, quicConnection&, ftl::u64,
                                 const ftl::u8*, ftl::usize length,
                                 bool fin) noexcept {
        testTransport* transport = static_cast<testTransport*>(context);
        transport->streamDataCount++;
        transport->streamBytes += length;
        if (fin) {
            transport->sawFin = true;
        }
        return transport->rejectStreamData ? 0x103u : 0u;
    }

    static bool send(void* context, const ftl::net::Address&,
                     const ftl::u8* data, ftl::usize length) noexcept {
        testTransport* transport = static_cast<testTransport*>(context);
        transport->sent.emplace_back(data, data + length);
        transport->sentBytes += length;
        return true;
    }
};

void testTlsHello() {
    ftl::u8 clientSecret[32];
    ftl::u8 clientPublic[32];
    CHECK(ftl::protocol::x25519::generate(clientSecret, clientPublic));
    quicTransportParameters tp;
    tp.hasInitialSourceCid = true;
    tp.initialSourceCidLength = 4;
    tp.initialSourceCid[0] = 1;
    tp.hasInitialMaxData = true;
    tp.initialMaxData = 1000000;
    std::vector<ftl::u8> message = buildClientHelloMessage(clientPublic);
    tlsClientHelloInfo info;
    CHECK(parseClientHello(message.data(), message.size(), "h3", 2, &info));
    CHECK(info.valid);
    CHECK(info.selectedCipher == 0x1301);
    CHECK(info.hasX25519);
    CHECK(std::memcmp(info.keyShareX25519, clientPublic, 32) == 0);
    CHECK(info.hasAlpn && info.hasEd25519Signature && info.hasVersion13);
    CHECK(info.hasTransportParameters);
    CHECK(info.transportParameters.initialMaxData == 1000000);
    CHECK(info.serverNameLength == 9);
    CHECK(std::memcmp(info.serverName, "localhost", 9) == 0);

    ftl::u8 serverSecret[32];
    ftl::u8 serverPublic[32];
    CHECK(ftl::protocol::x25519::generate(serverSecret, serverPublic));
    ftl::u8 random[32] = {};
    ftl::vector<ftl::u8> serverHello;
    CHECK(buildServerHello(info, serverPublic, random, serverHello));
    CHECK(serverHello.size() > 40 && serverHello[0] == 2);
    quicCredentials credentials;
    CHECK(credentials.loadPem(kCertPem, std::strlen(kCertPem), kKeyPem,
                              std::strlen(kKeyPem)));
    CHECK(credentials.ready);
    ftl::vector<ftl::u8> encryptedExtensions;
    CHECK(buildEncryptedExtensions(tp, encryptedExtensions));
    CHECK(encryptedExtensions.size() > 4 && encryptedExtensions[0] == 8);
}

void testQpack() {
    CHECK(qpackStaticTableCount == 99);
    CHECK(qpackStaticTable[17].name == std::string(":method"));
    CHECK(qpackStaticTable[17].value == std::string("GET"));
    CHECK(qpackStaticTable[25].name == std::string(":status"));
    CHECK(qpackStaticTable[25].value == std::string("200"));

    ftl::vector<qpackField> fields;
    qpackField f1;
    CHECK(f1.name.append(":status"));
    CHECK(f1.value.append("200"));
    CHECK(fields.push_back(static_cast<qpackField&&>(f1)));
    qpackField f2;
    CHECK(f2.name.append("content-type"));
    CHECK(f2.value.append("text/plain; charset=utf-8"));
    CHECK(fields.push_back(static_cast<qpackField&&>(f2)));
    qpackField f3;
    CHECK(f3.name.append("x-custom"));
    CHECK(f3.value.append("value-123"));
    CHECK(fields.push_back(static_cast<qpackField&&>(f3)));

    qpackEncoder encoder;
    qpackDecoder decoder;
    CHECK(decoder.setMaxTableCapacity(0));
    ftl::vector<ftl::u8> block;
    CHECK(encoder.encodeFieldSection(fields, block));
    ftl::vector<qpackField> decoded;
    CHECK(decoder.decodeFieldSection(block.data(), block.size(), decoded));
    CHECK(decoded.size() == 3);
    CHECK(decoded[0].name == ftl::string(":status"));
    CHECK(decoded[0].value == ftl::string("200"));
    CHECK(decoded[1].name == ftl::string("content-type"));
    CHECK(decoded[1].value == ftl::string("text/plain; charset=utf-8"));
    CHECK(decoded[2].name == ftl::string("x-custom"));
    CHECK(decoded[2].value == ftl::string("value-123"));

    const ftl::u8 requestBlock[] = {
        0x00, 0x00, 0xd1, 0xd7, 0xc1,
        0x50, 0x0d, '1', '2', '7', '.', '0', '.', '0', '.', '1', ':', '4', '4', '3'};
    CHECK(decoder.decodeFieldSection(requestBlock, sizeof(requestBlock),
                                     decoded));
    CHECK(decoded.size() == 4);
    CHECK(decoded[0].name == ftl::string(":method"));
    CHECK(decoded[0].value == ftl::string("GET"));
    CHECK(decoded[1].value == ftl::string("https"));
    CHECK(decoded[2].name == ftl::string(":path"));
    CHECK(decoded[2].value == ftl::string("/"));
    CHECK(decoded[3].name == ftl::string(":authority"));
    CHECK(decoded[3].value == ftl::string("127.0.0.1:443"));

    ftl::vector<ftl::u8> huffmanValue;
    const char* authority = "localhost:443";
    CHECK(ftl::protocol::hpackDetail::hpackHuffmanEncode(
              authority, 13, &huffmanValue) ==
          ftl::protocol::hpackError::none);
    std::vector<ftl::u8> huffmanBlock;
    huffmanBlock.push_back(0x00);
    huffmanBlock.push_back(0x00);
    huffmanBlock.push_back(0x50);
    huffmanBlock.push_back(static_cast<ftl::u8>(0x80u |
                                                huffmanValue.size()));
    for (ftl::usize i = 0; i < huffmanValue.size(); ++i) {
        huffmanBlock.push_back(huffmanValue.data()[i]);
    }
    CHECK(decoder.decodeFieldSection(huffmanBlock.data(), huffmanBlock.size(),
                                     decoded));
    CHECK(decoded.size() == 1);
    CHECK(decoded[0].name == ftl::string(":authority"));
    CHECK(decoded[0].value == ftl::string("localhost:443"));

    qpackDecoder dynamicDecoder;
    CHECK(dynamicDecoder.setMaxTableCapacity(0));
    const ftl::u8 cap256[] = {0x3f, 0xe1, 0x01};
    CHECK(!dynamicDecoder.onEncoderData(cap256, sizeof(cap256)));
    qpackDecoder boundedDecoder;
    CHECK(boundedDecoder.setMaxTableCapacity(256));
    CHECK(!boundedDecoder.setMaxTableCapacity(1ull << 30));
    ftl::vector<ftl::u8> cap1024;
    CHECK(qpackWritePrefixedInt(cap1024, 0x20u, 5, 1024));
    CHECK(!boundedDecoder.onEncoderData(cap1024.data(), cap1024.size()));
    CHECK(!dynamicDecoder.setMaxTableCapacity(1ull << 30));

    qpackDecoder rfcDecoder;
    CHECK(rfcDecoder.setMaxTableCapacity(220));
    const ftl::u8 rfcInstructions[] = {
        0x3f, 0xbd, 0x01,
        0xc0, 0x0f, 'w', 'w', 'w', '.', 'e', 'x', 'a', 'm', 'p', 'l', 'e',
        '.', 'c', 'o', 'm',
        0xc1, 0x0c, '/', 's', 'a', 'm', 'p', 'l', 'e', '/', 'p', 'a', 't',
        'h'};
    CHECK(rfcDecoder.onEncoderData(rfcInstructions, sizeof(rfcInstructions)));
    CHECK(rfcDecoder.table.insertCount == 2);
    const ftl::u8 postBaseIndexed[] = {0x03, 0x81, 0x10, 0x11};
    CHECK(rfcDecoder.decodeFieldSection(postBaseIndexed,
                                        sizeof(postBaseIndexed), decoded, 4,
                                        true));
    CHECK(decoded.size() == 2);
    CHECK(decoded[0].name == ftl::string(":authority"));
    CHECK(decoded[0].value == ftl::string("www.example.com"));
    CHECK(decoded[1].name == ftl::string(":path"));
    CHECK(decoded[1].value == ftl::string("/sample/path"));
    ftl::vector<ftl::u8> decoderOutput;
    rfcDecoder.drainDecoderOutput(decoderOutput);
    CHECK(decoderOutput.size() == 1 && decoderOutput[0] == 0x84);

    const ftl::u8 postBaseLiteral[] = {0x03, 0x81, 0x00, 0x03, 'a', 'b', 'c'};
    CHECK(rfcDecoder.decodeFieldSection(postBaseLiteral,
                                        sizeof(postBaseLiteral), decoded, 4,
                                        true));
    CHECK(decoded.size() == 1);
    CHECK(decoded[0].name == ftl::string(":authority"));
    CHECK(decoded[0].value == ftl::string("abc"));
    decoderOutput.clear();
    rfcDecoder.drainDecoderOutput(decoderOutput);
    CHECK(decoderOutput.size() == 1 && decoderOutput[0] == 0x84);

    qpackDecoder dynamicDecoder2;
    CHECK(dynamicDecoder2.setMaxTableCapacity(256));
    const ftl::u8 instructions[] = {0x3f, 0xe1, 0x01, 0x46, 'x', '-',
                                    't',  'e',  's',  't',  0x05, 'h',
                                    'e',  'l',  'l',  'o'};
    CHECK(dynamicDecoder2.onEncoderData(instructions, sizeof(instructions)));
    CHECK(dynamicDecoder2.table.insertCount == 1);
    const ftl::u8 dynamicBlock[] = {0x02, 0x00, 0x80};
    CHECK(dynamicDecoder2.decodeFieldSection(dynamicBlock,
                                             sizeof(dynamicBlock), decoded, 4,
                                             true));
    CHECK(decoded.size() == 1);
    CHECK(decoded[0].name == ftl::string("x-test"));
    CHECK(decoded[0].value == ftl::string("hello"));
    decoderOutput.clear();
    dynamicDecoder2.drainDecoderOutput(decoderOutput);
    CHECK(decoderOutput.size() == 1 && decoderOutput[0] == 0x84);

    const ftl::u8 badBaseStatic[] = {0x00, 0x01, 0xd1};
    CHECK(!decoder.decodeFieldSection(badBaseStatic, sizeof(badBaseStatic),
                                      decoded));
    const ftl::u8 badBaseDynamic[] = {0x02, 0x02, 0x80};
    CHECK(!dynamicDecoder2.decodeFieldSection(badBaseDynamic,
                                              sizeof(badBaseDynamic),
                                              decoded, 4, true));
}

void testInitialAndHandshakeGating() {
    ftl::u8 odcid[8] = {1, 2, 3, 4, 5, 6, 7, 8};
    ftl::u8 scid[8] = {9, 10, 11, 12, 13, 14, 15, 16};
    ftl::u8 clientSecret[32];
    ftl::u8 clientPublic[32];
    CHECK(ftl::protocol::x25519::generate(clientSecret, clientPublic));
    const std::vector<ftl::u8> clientHello =
        buildClientHelloMessage(clientPublic);

    {
        testTransport transport;
        quicConnection conn;
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(10000), odcid, 8,
                        scid, 8, &transport.context));
        std::vector<ftl::u8> frames;
        const ftl::u8 evil[] = {'e', 'v', 'i', 'l'};
        appendStreamFrame(frames, 0, 0, evil, 4, true);
        std::vector<ftl::u8> initial =
            buildInitialDatagram(odcid, scid, frames);
        std::vector<ftl::u8> plain(65536);
        conn.processDatagram(initial.data(), initial.size(),
                             &transport.context, plain.data(), plain.size());
        CHECK(transport.connectedCount == 0);
        CHECK(transport.streamDataCount == 0);
        CHECK(!conn.active);
        CHECK(conn.lastErrorCode == quicTransportErrorProtocolViolation);
    }
    {
        testTransport transport;
        quicConnection conn;
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(10001), odcid, 8,
                        scid, 8, &transport.context));
        std::vector<ftl::u8> frames;
        appendCryptoFrame(frames, 0, clientHello.data(), clientHello.size());
        std::vector<ftl::u8> initial =
            buildInitialDatagram(odcid, scid, frames);
        std::vector<ftl::u8> plain(65536);
        conn.processDatagram(initial.data(), initial.size(),
                             &transport.context, plain.data(), plain.size());
        conn.flush(quicNowNs(), &transport.context);
        CHECK(conn.helloProcessed);
        CHECK(!conn.appReady);
        CHECK(!conn.handshakeComplete);
        CHECK(transport.connectedCount == 0);
        CHECK(transport.streamDataCount == 0);
        CHECK(conn.clientAppKeys.ready);
        CHECK(conn.bytesReceivedTotal == 1200);
        CHECK(conn.bytesSentTotal == transport.sentBytes);
        CHECK(transport.sentBytes > 0 && transport.sentBytes <= 3600);
        CHECK(!conn.addressValidated);

        ftl::u8 originalCid[8];
        std::memcpy(originalCid, conn.clientCid, 8);
        const ftl::u8 forgedScid[8] = {0xaa, 0xbb, 0xcc, 0xdd,
                                       0xee, 0x11, 0x22, 0x33};
        std::vector<ftl::u8> forged(146, 0);
        forged[0] = 0xe3;
        forged[1] = 0;
        forged[2] = 0;
        forged[3] = 0;
        forged[4] = 1;
        forged[5] = 8;
        std::memcpy(forged.data() + 6, conn.serverCid, 8);
        forged[14] = 8;
        std::memcpy(forged.data() + 15, forgedScid, 8);
        forged[23] = 0x40;
        forged[24] = 0x78;
        conn.processDatagram(forged.data(), forged.size(),
                             &transport.context, plain.data(), plain.size());
        CHECK(std::memcmp(conn.clientCid, originalCid, 8) == 0);
        CHECK(conn.clientCidLength == 8);

        const ftl::u8 early[] = {'d', 'a', 't', 'a'};
        std::vector<ftl::u8> shortFrames;
        appendStreamFrame(shortFrames, 0, 0, early, 4, true);
        std::vector<ftl::u8> earlyPacket =
            buildShortDatagram(conn, 0, shortFrames);
        conn.processDatagram(earlyPacket.data(), earlyPacket.size(),
                             &transport.context, plain.data(), plain.size());
        CHECK(transport.streamDataCount == 0);
        CHECK(transport.streamBytes == 0);

        conn.handshakeComplete = true;
        conn.clientFinishedVerified = true;
        conn.appReady = true;
        conn.addressValidated = true;
        std::vector<ftl::u8> validPacket =
            buildShortDatagram(conn, 1, shortFrames);
        conn.processDatagram(validPacket.data(), validPacket.size(),
                             &transport.context, plain.data(), plain.size());
        CHECK(transport.streamDataCount == 1);
        CHECK(transport.streamBytes == 4);
        CHECK(transport.sawFin);
        CHECK(conn.active);
        CHECK(conn.peerMaxData > 0);
        CHECK(conn.queueStreamData(0, reinterpret_cast<const ftl::u8*>("resp"),
                                   4, true, &transport.settings));
        conn.flush(quicNowNs(), &transport.context);
        CHECK(!transport.sent.empty());
        if (!transport.sent.empty()) {
            const std::vector<ftl::u8>& out = transport.sent.back();
            CHECK(out.size() > 9);
            CHECK((out[0] & 0x80u) == 0u);
            CHECK(std::memcmp(out.data() + 1, originalCid, 8) == 0);
        }
    }
    {
        testTransport transport;
        quicConnection conn;
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(10002), odcid, 8,
                        scid, 8, &transport.context));
        std::vector<ftl::u8> frames;
        appendCryptoFrame(frames, 0, clientHello.data(), clientHello.size());
        std::vector<ftl::u8> initial =
            buildInitialDatagram(odcid, scid, frames);
        std::vector<ftl::u8> plain(65536);
        conn.processDatagram(initial.data(), initial.size(),
                             &transport.context, plain.data(), plain.size());
        CHECK(!transport.connectedCount);
        CHECK(conn.active);
    }
}

void testStreamFlowControlAndLimits() {
    ftl::u8 odcid[8] = {21, 22, 23, 24, 25, 26, 27, 28};
    ftl::u8 scid[8] = {31, 32, 33, 34, 35, 36, 37, 38};
    {
        testTransport transport;
        transport.settings.initialMaxData = 1000;
        transport.settings.initialMaxStreamData = 1000;
        quicConnection conn;
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(10003), odcid, 8,
                        scid, 8, &transport.context));
        conn.handshakeComplete = true;
        conn.clientFinishedVerified = true;
        conn.appReady = true;
        conn.addressValidated = true;
        std::vector<ftl::u8> data(1000, 0x5a);
        quicFrame frame;
        frame.type = 0x0f;
        frame.streamId = 0;
        frame.offset = 0;
        frame.length = 1000;
        frame.data = data.data();
        frame.dataLength = 1000;
        frame.fin = true;
        CHECK(conn.handleStreamFrame(frame, &transport.context));
        CHECK(conn.handleStreamFrame(frame, &transport.context));
        CHECK(conn.active);
        CHECK(conn.lastErrorCode == 0);
        CHECK(conn.localDataReceived == 1000);
        CHECK(transport.streamDataCount == 1);
        CHECK(transport.streamBytes == 1000);
        CHECK(transport.sawFin);
        const ftl::u8 extra = 0x11;
        quicFrame pastFinal;
        pastFinal.type = 0x0f;
        pastFinal.streamId = 0;
        pastFinal.offset = 1000;
        pastFinal.length = 1;
        pastFinal.data = &extra;
        pastFinal.dataLength = 1;
        CHECK(!conn.handleStreamFrame(pastFinal, &transport.context));
        CHECK(conn.lastErrorCode == quicTransportErrorFinalSize);
        conn.lastErrorCode = 0;

        const ftl::u8 first[] = {'a', 'b', 'c', 'd'};
        const ftl::u8 second[] = {'a', 'b', 'c', 'e'};
        quicFrame overlap;
        overlap.type = 0x0f;
        overlap.streamId = 4;
        overlap.offset = 0;
        overlap.length = 4;
        overlap.data = first;
        overlap.dataLength = 4;
        CHECK(conn.handleStreamFrame(overlap, &transport.context));
        overlap.data = second;
        CHECK(!conn.handleStreamFrame(overlap, &transport.context));
        CHECK(conn.lastErrorCode == quicTransportErrorProtocolViolation);
    }
    {
        testTransport transport;
        quicConnection conn;
        CHECK(conn.init(ftl::net::Address::LoopbackIpv4(10004), odcid, 8,
                        scid, 8, &transport.context));
        conn.handshakeComplete = true;
        conn.clientFinishedVerified = true;
        conn.appReady = true;
        conn.addressValidated = true;
        const ftl::u8 byte = 0x7f;
        quicFrame frame;
        frame.type = 0x0f;
        frame.offset = 0;
        frame.length = 1;
        frame.data = &byte;
        frame.dataLength = 1;
        for (ftl::u64 index = 0; index < 40; ++index) {
            frame.streamId = index * 4u;
            CHECK(conn.handleStreamFrame(frame, &transport.context));
        }
        CHECK(conn.queueStreamData(3, reinterpret_cast<const ftl::u8*>("ctrl"),
                                   4, false, &transport.settings));
        quicStream* control = conn.findStream(3);
        CHECK(control != nullptr);
        frame.streamId = 3;
        CHECK(!conn.handleStreamFrame(frame, &transport.context));
        CHECK(conn.lastErrorCode == quicTransportErrorStreamState);
        CHECK(control != nullptr && control->sendData.size() == 4);
        frame.streamId = 396;
        CHECK(conn.handleStreamFrame(frame, &transport.context));
        frame.streamId = 400;
        CHECK(!conn.handleStreamFrame(frame, &transport.context));
        CHECK(conn.lastErrorCode == quicTransportErrorStreamLimit);
        transport.rejectStreamData = true;
        conn.lastErrorCode = 0;
        frame.streamId = 160;
        CHECK(!conn.handleStreamFrame(frame, &transport.context));
        CHECK(conn.lastErrorCode == 0x103u);
        CHECK(conn.applicationError);
    }
}

void testAntiAmplificationServer() {
    quicServer bad;
    bad.set.workers(2).bind("127.0.0.1").port(0).cert(kCertPem).key(kKeyPem);
    CHECK(!bad.start());

    ftl::u8 odcid[8] = {41, 42, 43, 44, 45, 46, 47, 48};
    ftl::u8 scid[8] = {51, 52, 53, 54, 55, 56, 57, 58};
    ftl::u8 clientSecret[32];
    ftl::u8 clientPublic[32];
    CHECK(ftl::protocol::x25519::generate(clientSecret, clientPublic));
    const std::vector<ftl::u8> clientHello =
        buildClientHelloMessage(clientPublic);
    std::vector<ftl::u8> frames;
    appendCryptoFrame(frames, 0, clientHello.data(), clientHello.size());
    std::vector<ftl::u8> initial = buildInitialDatagram(odcid, scid, frames);

    quicServer server;
    server.set.bind("127.0.0.1").port(0).cert(kCertPem).key(kKeyPem).workers(1);
    CHECK(server.start());
    CHECK(server.running());
    const ftl::u16 port = server.boundPort();
    CHECK(port != 0);
    if (port == 0) {
        server.stop();
        return;
    }
    ftl::net::UdpSocket client;
    CHECK(client.OpenIpv4().Ok());
    CHECK(client.Bind(ftl::net::Address::LoopbackIpv4(0), true).Ok());
    const ftl::net::Address target = ftl::net::Address::LoopbackIpv4(port);
    CHECK(client.SendTo(initial.data(), 200, target, 100).Ok());
    ftl::u8 buffer[2048];
    ftl::net::Address sender;
    const ftl::net::SocketIoResult shortReply =
        client.RecvFrom(buffer, sizeof(buffer), &sender, 150);
    CHECK(!shortReply.Ok());

    CHECK(client.SendTo(initial.data(), initial.size(), target, 100).Ok());
    std::size_t receivedTotal = 0;
    int datagrams = 0;
    for (int i = 0; i < 6; ++i) {
        const ftl::net::SocketIoResult reply =
            client.RecvFrom(buffer, sizeof(buffer), &sender, 80);
        if (!reply.Ok() || reply.Bytes == 0) {
            break;
        }
        receivedTotal += reply.Bytes;
        ++datagrams;
    }
    CHECK(datagrams > 0);
    CHECK(receivedTotal > 0 && receivedTotal <= 3600);
    usleep(30000);
    CHECK(server.packetsReceived() > 0);
    quicConnectionSnapshot snapshot;
    CHECK(server.connectionSnapshot(0, &snapshot));
    CHECK(snapshot.exists);
    server.stop();
    CHECK(!server.running());
    CHECK(client.Close().Ok());
}

} // namespace

int main() {
    testVarInt();
    testPacketNumber();
    testInitialKeys();
    testAeadAndHeaderProtection();
    testTransportParameters();
    testFrames();
    testTlsHello();
    testQpack();
    testInitialAndHandshakeGating();
    testStreamFlowControlAndLimits();
    testAntiAmplificationServer();
    std::printf("QuicTest: %d checks, %d failures\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
