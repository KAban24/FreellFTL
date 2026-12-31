#pragma once

// QUIC v1 transport parameters and TLS 1.3 handshake messages carried in
// CRYPTO frames (RFC 9000/9001/8446). X25519 key exchange, Ed25519
// CertificateVerify, SHA-256 transcript, HKDF-SHA256 key schedule.

#include "quic_crypto.hpp"
#include "x25519.hpp"
#include "ed25519.hpp"
#include "x509.hpp"

namespace ftl::protocol::quic {

struct quicTransportParameters {
    bool hasOriginalDcid = false;
    u8 originalDcid[quicMaxCidSize] = {};
    u8 originalDcidLength = 0;

    bool hasMaxIdleTimeout = false;
    u64 maxIdleTimeout = 0;

    bool hasStatelessResetToken = false;
    u8 statelessResetToken[16] = {};

    bool hasMaxUdpPayloadSize = false;
    u64 maxUdpPayloadSize = 0;

    bool hasInitialMaxData = false;
    u64 initialMaxData = 0;

    bool hasInitialMaxStreamDataBidiLocal = false;
    u64 initialMaxStreamDataBidiLocal = 0;

    bool hasInitialMaxStreamDataBidiRemote = false;
    u64 initialMaxStreamDataBidiRemote = 0;

    bool hasInitialMaxStreamDataUni = false;
    u64 initialMaxStreamDataUni = 0;

    bool hasInitialMaxStreamsBidi = false;
    u64 initialMaxStreamsBidi = 0;

    bool hasInitialMaxStreamsUni = false;
    u64 initialMaxStreamsUni = 0;

    bool hasAckDelayExponent = false;
    u64 ackDelayExponent = 3;

    bool hasMaxAckDelay = false;
    u64 maxAckDelay = 25;

    bool hasDisableActiveMigration = false;
    bool disableActiveMigration = false;

    bool hasActiveConnectionIdLimit = false;
    u64 activeConnectionIdLimit = 2;

    bool hasInitialSourceCid = false;
    u8 initialSourceCid[quicMaxCidSize] = {};
    u8 initialSourceCidLength = 0;

    void reset() noexcept {
        *this = quicTransportParameters();
    }

    bool decode(const u8* data, usize length) noexcept {
        reset();
        if (data == nullptr && length != 0) {
            return false;
        }
        usize position = 0;
        while (position < length) {
            u64 id = 0;
            u64 valueLength = 0;
            usize consumed = 0;
            if (!readVarInt(data + position, length - position, &id,
                            &consumed)) {
                return false;
            }
            position += consumed;
            if (!readVarInt(data + position, length - position, &valueLength,
                            &consumed)) {
                return false;
            }
            position += consumed;
            if (valueLength > static_cast<u64>(length - position)) {
                return false;
            }
            const usize fieldLength = static_cast<usize>(valueLength);
            const u8* field = data + position;
            position += fieldLength;
            switch (id) {
                case 0x00: {
                    if (fieldLength == 0 || fieldLength > quicMaxCidSize) {
                        return false;
                    }
                    detail::copyBytes(originalDcid, field, fieldLength);
                    originalDcidLength = static_cast<u8>(fieldLength);
                    hasOriginalDcid = true;
                    break;
                }
                case 0x01: {
                    u64 value = 0;
                    if (!readVarInt(field, fieldLength, &value)) {
                        return false;
                    }
                    maxIdleTimeout = value;
                    hasMaxIdleTimeout = true;
                    break;
                }
                case 0x02: {
                    if (fieldLength != 16) {
                        return false;
                    }
                    detail::copyBytes(statelessResetToken, field, 16);
                    hasStatelessResetToken = true;
                    break;
                }
                case 0x03: {
                    u64 value = 0;
                    if (!readVarInt(field, fieldLength, &value) ||
                        value < 1200) {
                        return false;
                    }
                    maxUdpPayloadSize = value;
                    hasMaxUdpPayloadSize = true;
                    break;
                }
                case 0x04:
                case 0x05:
                case 0x06:
                case 0x07:
                case 0x08:
                case 0x09:
                case 0x0a:
                case 0x0b:
                case 0x0e: {
                    u64 value = 0;
                    if (!readVarInt(field, fieldLength, &value)) {
                        return false;
                    }
                    if (id == 0x04) {
                        initialMaxData = value;
                        hasInitialMaxData = true;
                    } else if (id == 0x05) {
                        initialMaxStreamDataBidiLocal = value;
                        hasInitialMaxStreamDataBidiLocal = true;
                    } else if (id == 0x06) {
                        initialMaxStreamDataBidiRemote = value;
                        hasInitialMaxStreamDataBidiRemote = true;
                    } else if (id == 0x07) {
                        initialMaxStreamDataUni = value;
                        hasInitialMaxStreamDataUni = true;
                    } else if (id == 0x08) {
                        initialMaxStreamsBidi = value;
                        hasInitialMaxStreamsBidi = true;
                    } else if (id == 0x09) {
                        initialMaxStreamsUni = value;
                        hasInitialMaxStreamsUni = true;
                    } else if (id == 0x0a) {
                        if (value > 20) {
                            return false;
                        }
                        ackDelayExponent = value;
                        hasAckDelayExponent = true;
                    } else if (id == 0x0b) {
                        if (value > 0x3FFFu) {
                            return false;
                        }
                        maxAckDelay = value;
                        hasMaxAckDelay = true;
                    } else {
                        if (value < 2) {
                            return false;
                        }
                        activeConnectionIdLimit = value;
                        hasActiveConnectionIdLimit = true;
                    }
                    break;
                }
                case 0x0c: {
                    if (fieldLength != 0) {
                        return false;
                    }
                    disableActiveMigration = true;
                    hasDisableActiveMigration = true;
                    break;
                }
                case 0x0f: {
                    if (fieldLength == 0 || fieldLength > quicMaxCidSize) {
                        return false;
                    }
                    detail::copyBytes(initialSourceCid, field, fieldLength);
                    initialSourceCidLength = static_cast<u8>(fieldLength);
                    hasInitialSourceCid = true;
                    break;
                }
                default:
                    break;
            }
        }
        return true;
    }

    usize encode(u8* out, usize capacity) const noexcept {
        quicWriter writer(out, capacity);
        auto writeBytesParam = [&](u64 id, const u8* bytes,
                                   usize length) noexcept -> bool {
            if (!writer.writeVarInt(id) || !writer.writeVarInt(length) ||
                !writer.writeBytes(bytes, length)) {
                return false;
            }
            return true;
        };
        auto writeVarParam = [&](u64 id, u64 value) noexcept -> bool {
            u8 temp[8];
            usize written = 0;
            if (!writeVarInt(temp, sizeof(temp), value, &written)) {
                return false;
            }
            return writeBytesParam(id, temp, written);
        };
        if (hasOriginalDcid &&
            !writeBytesParam(0x00, originalDcid, originalDcidLength)) {
            return 0;
        }
        if (hasMaxIdleTimeout && !writeVarParam(0x01, maxIdleTimeout)) {
            return 0;
        }
        if (hasStatelessResetToken &&
            !writeBytesParam(0x02, statelessResetToken, 16)) {
            return 0;
        }
        if (hasMaxUdpPayloadSize && !writeVarParam(0x03, maxUdpPayloadSize)) {
            return 0;
        }
        if (hasInitialMaxData && !writeVarParam(0x04, initialMaxData)) {
            return 0;
        }
        if (hasInitialMaxStreamDataBidiLocal &&
            !writeVarParam(0x05, initialMaxStreamDataBidiLocal)) {
            return 0;
        }
        if (hasInitialMaxStreamDataBidiRemote &&
            !writeVarParam(0x06, initialMaxStreamDataBidiRemote)) {
            return 0;
        }
        if (hasInitialMaxStreamDataUni &&
            !writeVarParam(0x07, initialMaxStreamDataUni)) {
            return 0;
        }
        if (hasInitialMaxStreamsBidi &&
            !writeVarParam(0x08, initialMaxStreamsBidi)) {
            return 0;
        }
        if (hasInitialMaxStreamsUni &&
            !writeVarParam(0x09, initialMaxStreamsUni)) {
            return 0;
        }
        if (hasAckDelayExponent &&
            !writeVarParam(0x0a, ackDelayExponent)) {
            return 0;
        }
        if (hasMaxAckDelay && !writeVarParam(0x0b, maxAckDelay)) {
            return 0;
        }
        if (hasDisableActiveMigration &&
            !writeBytesParam(0x0c, nullptr, 0)) {
            return 0;
        }
        if (hasActiveConnectionIdLimit &&
            !writeVarParam(0x0e, activeConnectionIdLimit)) {
            return 0;
        }
        if (hasInitialSourceCid &&
            !writeBytesParam(0x0f, initialSourceCid, initialSourceCidLength)) {
            return 0;
        }
        return writer.ok ? writer.pos : 0;
    }
};

inline usize appendTlsBytes(ftl::vector<u8>& out, const u8* bytes,
                            usize length) noexcept {
    const usize oldSize = out.size();
    if (length > static_cast<usize>(-1) - oldSize) {
        return 0;
    }
    if (!out.resize(oldSize + length)) {
        return 0;
    }
    detail::copyBytes(out.data() + oldSize, bytes, length);
    return length;
}

inline usize appendTlsByte(ftl::vector<u8>& out, u8 value) noexcept {
    return appendTlsBytes(out, &value, 1);
}

inline usize appendTlsU16(ftl::vector<u8>& out, u16 value) noexcept {
    u8 bytes[2];
    detail::storeBe16(bytes, value);
    return appendTlsBytes(out, bytes, 2);
}

inline usize appendTlsU24(ftl::vector<u8>& out, u32 value) noexcept {
    u8 bytes[3];
    detail::storeBe24(bytes, value);
    return appendTlsBytes(out, bytes, 3);
}

inline usize wrapHandshakeMessage(ftl::vector<u8>& out, u8 type,
                                  const u8* body, usize bodyLength) noexcept {
    const usize start = out.size();
    if (appendTlsByte(out, type) == 0 ||
        appendTlsU24(out, static_cast<u32>(bodyLength)) == 0 ||
        (bodyLength != 0 && appendTlsBytes(out, body, bodyLength) == 0)) {
        return 0;
    }
    return out.size() - start;
}

struct tlsByteReader {
    const u8* data = nullptr;
    usize length = 0;
    usize position = 0;
    bool ok = true;

    tlsByteReader(const u8* bytes, usize size) noexcept
        : data(bytes), length(size), position(0), ok(bytes != nullptr) {}

    bool readU8(u8* value) noexcept {
        if (!ok || value == nullptr || length - position < 1) {
            ok = false;
            return false;
        }
        *value = data[position];
        ++position;
        return true;
    }

    bool readU16(u16* value) noexcept {
        if (!ok || value == nullptr || length - position < 2) {
            ok = false;
            return false;
        }
        *value = detail::loadBe16(data + position);
        position += 2;
        return true;
    }

    bool readU24(u32* value) noexcept {
        if (!ok || value == nullptr || length - position < 3) {
            ok = false;
            return false;
        }
        *value = (static_cast<u32>(data[position]) << 16) |
                 (static_cast<u32>(data[position + 1]) << 8) |
                 static_cast<u32>(data[position + 2]);
        position += 3;
        return true;
    }

    bool readBytes(const u8** out, usize count) noexcept {
        if (!ok || out == nullptr || count > length - position) {
            ok = false;
            return false;
        }
        *out = data + position;
        position += count;
        return true;
    }

    bool skip(usize count) noexcept {
        if (!ok || count > length - position) {
            ok = false;
            return false;
        }
        position += count;
        return true;
    }

    [[nodiscard]] usize remaining() const noexcept {
        return position <= length ? length - position : 0;
    }
};

struct tlsClientHelloInfo {
    u8 sessionId[32] = {};
    usize sessionIdLength = 0;
    u8 keyShareX25519[32] = {};
    bool hasX25519 = false;
    bool hasVersion13 = false;
    bool hasAlpn = false;
    bool hasEd25519Signature = false;
    bool hasTransportParameters = false;
    char serverName[64] = {};
    usize serverNameLength = 0;
    u16 selectedCipher = 0;
    quicTransportParameters transportParameters;
    bool valid = false;
};

inline bool parseClientHello(const u8* message, usize messageLength,
                             const char* alpn, usize alpnLength,
                             tlsClientHelloInfo* out) noexcept {
    if (message == nullptr || messageLength < 4 || out == nullptr) {
        return false;
    }
    *out = tlsClientHelloInfo();
    if (message[0] != 1) {
        return false;
    }
    const usize bodyLength = (static_cast<usize>(message[1]) << 16) |
                             (static_cast<usize>(message[2]) << 8) |
                             static_cast<usize>(message[3]);
    if (bodyLength != messageLength - 4) {
        return false;
    }
    tlsByteReader reader(message + 4, bodyLength);
    u16 legacyVersion = 0;
    if (!reader.readU16(&legacyVersion)) {
        return false;
    }
    if (!reader.skip(32)) {
        return false;
    }
    u8 sessionIdLength = 0;
    const u8* sessionId = nullptr;
    if (!reader.readU8(&sessionIdLength) || sessionIdLength > 32 ||
        !reader.readBytes(&sessionId, sessionIdLength)) {
        return false;
    }
    out->sessionIdLength = sessionIdLength;
    if (sessionIdLength != 0) {
        detail::copyBytes(out->sessionId, sessionId, sessionIdLength);
    }
    u16 cipherLength = 0;
    if (!reader.readU16(&cipherLength) || (cipherLength & 1u) != 0) {
        return false;
    }
    const u8* cipherBytes = nullptr;
    if (!reader.readBytes(&cipherBytes, cipherLength)) {
        return false;
    }
    bool sawAes128 = false;
    bool sawChaCha = false;
    for (usize pos = 0; pos + 1 < cipherLength; pos += 2) {
        const u16 suite = detail::loadBe16(cipherBytes + pos);
        if (suite == 0x1301u) {
            sawAes128 = true;
        } else if (suite == 0x1303u) {
            sawChaCha = true;
        }
    }
    if (sawAes128) {
        out->selectedCipher = 0x1301u;
    } else if (sawChaCha) {
        out->selectedCipher = 0x1303u;
    }
    u8 compressionLength = 0;
    if (!reader.readU8(&compressionLength) ||
        !reader.skip(compressionLength)) {
        return false;
    }
    if (reader.remaining() == 0) {
        return false;
    }
    u16 extensionsLength = 0;
    if (!reader.readU16(&extensionsLength) ||
        extensionsLength > reader.remaining()) {
        return false;
    }
    const usize extensionsEnd = reader.position + extensionsLength;
    if (alpn == nullptr || alpnLength == 0) {
        alpn = "h3";
        alpnLength = 2;
    }
    while (reader.position < extensionsEnd) {
        u16 extensionType = 0;
        u16 extensionLength = 0;
        const u8* extensionData = nullptr;
        if (!reader.readU16(&extensionType) ||
            !reader.readU16(&extensionLength) ||
            extensionLength > extensionsEnd - reader.position ||
            !reader.readBytes(&extensionData, extensionLength)) {
            return false;
        }
        tlsByteReader ext(extensionData, extensionLength);
        if (extensionType == 0x002bu) {
            u8 listLength = 0;
            const u8* list = nullptr;
            if (!ext.readU8(&listLength) || !ext.readBytes(&list, listLength) ||
                (listLength & 1u) != 0) {
                return false;
            }
            for (usize pos = 0; pos + 1 < listLength; pos += 2) {
                if (detail::loadBe16(list + pos) == 0x0304u) {
                    out->hasVersion13 = true;
                }
            }
        } else if (extensionType == 0x0033u) {
            u16 sharesLength = 0;
            const u8* shares = nullptr;
            if (!ext.readU16(&sharesLength) ||
                !ext.readBytes(&shares, sharesLength)) {
                return false;
            }
            tlsByteReader shareReader(shares, sharesLength);
            while (shareReader.remaining() >= 4) {
                u16 group = 0;
                u16 keyLength = 0;
                const u8* key = nullptr;
                if (!shareReader.readU16(&group) ||
                    !shareReader.readU16(&keyLength) ||
                    !shareReader.readBytes(&key, keyLength)) {
                    return false;
                }
                if (group == 0x001du && keyLength == 32) {
                    detail::copyBytes(out->keyShareX25519, key, 32);
                    out->hasX25519 = true;
                }
            }
        } else if (extensionType == 0x0010u) {
            u16 protocolsLength = 0;
            const u8* protocols = nullptr;
            if (!ext.readU16(&protocolsLength) ||
                !ext.readBytes(&protocols, protocolsLength)) {
                return false;
            }
            tlsByteReader protocolReader(protocols, protocolsLength);
            while (protocolReader.remaining() >= 1) {
                u8 protocolLength = 0;
                const u8* protocol = nullptr;
                if (!protocolReader.readU8(&protocolLength) ||
                    !protocolReader.readBytes(&protocol, protocolLength)) {
                    return false;
                }
                if (static_cast<usize>(protocolLength) == alpnLength) {
                    bool equal = true;
                    for (usize i = 0; i < alpnLength; ++i) {
                        if (protocol[i] != static_cast<u8>(alpn[i])) {
                            equal = false;
                            break;
                        }
                    }
                    if (equal) {
                        out->hasAlpn = true;
                    }
                }
            }
        } else if (extensionType == 0x000du) {
            u16 algsLength = 0;
            const u8* algs = nullptr;
            if (!ext.readU16(&algsLength) ||
                !ext.readBytes(&algs, algsLength) ||
                (algsLength & 1u) != 0) {
                return false;
            }
            for (usize pos = 0; pos + 1 < algsLength; pos += 2) {
                if (detail::loadBe16(algs + pos) == 0x0807u) {
                    out->hasEd25519Signature = true;
                }
            }
        } else if (extensionType == 0x0000u) {
            u16 namesLength = 0;
            const u8* names = nullptr;
            if (!ext.readU16(&namesLength) ||
                !ext.readBytes(&names, namesLength)) {
                return false;
            }
            tlsByteReader nameReader(names, namesLength);
            while (nameReader.remaining() >= 3) {
                u8 nameType = 0;
                u16 nameLength = 0;
                const u8* name = nullptr;
                if (!nameReader.readU8(&nameType) ||
                    !nameReader.readU16(&nameLength) ||
                    !nameReader.readBytes(&name, nameLength)) {
                    return false;
                }
                if (nameType == 0u && nameLength != 0 &&
                    nameLength < sizeof(out->serverName)) {
                    for (usize i = 0; i < nameLength; ++i) {
                        out->serverName[i] =
                            static_cast<char>(name[i]);
                    }
                    out->serverName[nameLength] = '\0';
                    out->serverNameLength = nameLength;
                    break;
                }
            }
        } else if (extensionType == 0x0039u) {
            if (!out->transportParameters.decode(extensionData,
                                                 extensionLength)) {
                return false;
            }
            out->hasTransportParameters = true;
        }
    }
    if (extensionsEnd != reader.length) {
        return false;
    }
    if (out->selectedCipher == 0 || !out->hasVersion13 ||
        !out->hasX25519 || !out->hasAlpn ||
        !out->hasEd25519Signature || !out->hasTransportParameters) {
        return false;
    }
    out->valid = true;
    return true;
}

inline bool sha256Transcript(const ftl::vector<u8>& transcript,
                             u8 out[32]) noexcept {
    return detail::sha256Hash(transcript.data(), transcript.size(), out);
}

inline bool buildServerHello(const tlsClientHelloInfo& hello,
                             const u8 serverPublicKey[32],
                             const u8 serverRandom[32],
                             ftl::vector<u8>& out) noexcept {
    ftl::vector<u8> extensions;
    if (appendTlsU16(extensions, 0x002bu) == 0 ||
        appendTlsU16(extensions, 2) == 0 ||
        appendTlsU16(extensions, 0x0304u) == 0) {
        return false;
    }
    if (appendTlsU16(extensions, 0x0033u) == 0 ||
        appendTlsU16(extensions, 36) == 0 ||
        appendTlsU16(extensions, 0x001du) == 0 ||
        appendTlsU16(extensions, 32) == 0 ||
        appendTlsBytes(extensions, serverPublicKey, 32) == 0) {
        return false;
    }
    ftl::vector<u8> body;
    if (appendTlsU16(body, 0x0303u) == 0 ||
        appendTlsBytes(body, serverRandom, 32) == 0 ||
        appendTlsByte(body, static_cast<u8>(hello.sessionIdLength)) == 0 ||
        (hello.sessionIdLength != 0 &&
         appendTlsBytes(body, hello.sessionId, hello.sessionIdLength) == 0) ||
        appendTlsU16(body, hello.selectedCipher) == 0 ||
        appendTlsByte(body, 0) == 0 ||
        appendTlsU16(body, static_cast<u16>(extensions.size())) == 0 ||
        appendTlsBytes(body, extensions.data(), extensions.size()) == 0) {
        return false;
    }
    return wrapHandshakeMessage(out, 2, body.data(), body.size()) != 0;
}

inline bool buildEncryptedExtensions(
    const quicTransportParameters& parameters, ftl::vector<u8>& out) noexcept {
    u8 parameterBytes[512];
    const usize parameterLength =
        parameters.encode(parameterBytes, sizeof(parameterBytes));
    if (parameterLength == 0) {
        return false;
    }
    ftl::vector<u8> body;
    if (appendTlsU16(body, static_cast<u16>(4 + parameterLength)) == 0 ||
        appendTlsU16(body, 0x0039u) == 0 ||
        appendTlsU16(body, static_cast<u16>(parameterLength)) == 0 ||
        appendTlsBytes(body, parameterBytes, parameterLength) == 0) {
        return false;
    }
    return wrapHandshakeMessage(out, 8, body.data(), body.size()) != 0;
}

inline bool buildCertificateMessage(const u8* certDer, usize certLength,
                                    ftl::vector<u8>& out) noexcept {
    if (certDer == nullptr || certLength == 0 ||
        certLength > 0xFFFFFFu - 6u) {
        return false;
    }
    ftl::vector<u8> body;
    const u32 listLength = static_cast<u32>(certLength + 5u);
    if (appendTlsByte(body, 0) == 0 ||
        appendTlsU24(body, listLength) == 0 ||
        appendTlsU24(body, static_cast<u32>(certLength)) == 0 ||
        appendTlsBytes(body, certDer, certLength) == 0 ||
        appendTlsU16(body, 0) == 0) {
        return false;
    }
    return wrapHandshakeMessage(out, 11, body.data(), body.size()) != 0;
}

inline bool buildCertificateVerify(
    const u8 keySeed[32], const ftl::vector<u8>& transcript,
    ftl::vector<u8>& out) noexcept {
    u8 hash[32];
    if (!sha256Transcript(transcript, hash)) {
        return false;
    }
    static constexpr char context[] = "TLS 1.3, server CertificateVerify";
    u8 content[64 + 33 + 1 + 32];
    for (usize i = 0; i < 64; ++i) {
        content[i] = 0x20u;
    }
    detail::copyBytes(content + 64, reinterpret_cast<const u8*>(context), 33);
    content[64 + 33] = 0;
    detail::copyBytes(content + 64 + 33 + 1, hash, 32);
    u8 signature[64];
    if (!ed25519::sign(keySeed, content, sizeof(content), signature)) {
        return false;
    }
    ftl::vector<u8> body;
    if (appendTlsU16(body, 0x0807u) == 0 ||
        appendTlsU16(body, 64) == 0 ||
        appendTlsBytes(body, signature, 64) == 0) {
        return false;
    }
    return wrapHandshakeMessage(out, 15, body.data(), body.size()) != 0;
}

inline bool buildFinishedMessage(const u8 trafficSecret[32],
                                 const ftl::vector<u8>& transcript,
                                 ftl::vector<u8>& out) noexcept {
    u8 hash[32];
    u8 verifyData[32];
    if (!sha256Transcript(transcript, hash) ||
        !deriveFinishedVerifyData(trafficSecret, hash, 32, verifyData)) {
        return false;
    }
    return wrapHandshakeMessage(out, 20, verifyData, 32) != 0;
}

inline bool verifyClientFinished(const u8 trafficSecret[32],
                                 const ftl::vector<u8>& transcript,
                                 const u8* message,
                                 usize messageLength) noexcept {
    if (message == nullptr || messageLength != 4 + 32 ||
        message[0] != 20 || message[1] != 0 || message[2] != 0 ||
        message[3] != 32) {
        return false;
    }
    u8 hash[32];
    u8 expected[32];
    if (!sha256Transcript(transcript, hash) ||
        !deriveFinishedVerifyData(trafficSecret, hash, 32, expected)) {
        return false;
    }
    return detail::constantTimeEqual(expected, message + 4, 32);
}

struct quicCredentials {
    u8 certDer[2048] = {};
    usize certDerLength = 0;
    u8 publicKey[32] = {};
    u8 keySeed[32] = {};
    bool ready = false;

    void clear() noexcept {
        detail::zeroBytes(certDer, sizeof(certDer));
        certDerLength = 0;
        detail::zeroBytes(publicKey, sizeof(publicKey));
        detail::zeroBytes(keySeed, sizeof(keySeed));
        ready = false;
    }

    bool loadPem(const char* certPem, usize certPemLength, const char* keyPem,
                 usize keyPemLength) noexcept {
        clear();
        if (certPem == nullptr || keyPem == nullptr ||
            certPemLength == 0 || keyPemLength == 0) {
            return false;
        }
        usize certLength = 0;
        if (!x509::loadCertificatePem(certPem, certPemLength, certDer,
                                      sizeof(certDer), &certLength) ||
            certLength == 0) {
            clear();
            return false;
        }
        x509::x509Certificate parsed;
        if (!parsed.parseDer(certDer, certLength) || !parsed.ed25519) {
            clear();
            return false;
        }
        u8 seed[32];
        if (!x509::loadPrivateKeyEd25519Pem(keyPem, keyPemLength, seed)) {
            ftl::sf::detail::CryptoSecureZero(seed, sizeof(seed));
            clear();
            return false;
        }
        u8 derivedPublic[32];
        if (!ed25519::publicFromSeed(seed, derivedPublic)) {
            ftl::sf::detail::CryptoSecureZero(seed, sizeof(seed));
            clear();
            return false;
        }
        const bool matches =
            detail::constantTimeEqual(derivedPublic, parsed.publicKey, 32);
        detail::copyBytes(publicKey, parsed.publicKey, 32);
        detail::copyBytes(keySeed, seed, 32);
        ftl::sf::detail::CryptoSecureZero(seed, sizeof(seed));
        if (!matches) {
            clear();
            return false;
        }
        certDerLength = certLength;
        ready = true;
        return true;
    }
};

} // namespace ftl::protocol::quic
