#pragma once

// WebSocket over TLS 1.3: wssServer alias for the TLS-enabled wsServer and
// synchronous wssClient over tlsClientStream.
// No std/CRT, no exceptions, no RTTI, no virtual dispatch.

#include "websocket.hpp"
#include "tls.hpp"
#include "../crypto/base64.hpp"

namespace ftl::protocol {

namespace detail {
inline bool wssStartsWithIgnoreCase(const char* text, const char* prefix) noexcept {
    if (text == nullptr || prefix == nullptr) {
        return false;
    }
    usize index = 0;
    while (prefix[index] != '\0') {
        char left = text[index];
        if (left >= 'A' && left <= 'Z') {
            left = static_cast<char>(left - 'A' + 'a');
        }
        char right = prefix[index];
        if (right >= 'A' && right <= 'Z') {
            right = static_cast<char>(right - 'A' + 'a');
        }
        if (left != right) {
            return false;
        }
        ++index;
    }
    return true;
}
} // namespace detail

using wssServer = wsServer;

struct wssClientMessage {
    wsOpcode opcode = wsOpcode::text;
    ftl::vector<u8> payload;
};

class wssClient {
public:
    wssClient() noexcept = default;
    ~wssClient() noexcept { closeNow(); }
    wssClient(const wssClient&) = delete;
    wssClient& operator=(const wssClient&) = delete;

    bool connect(const char* host, u16 port, const char* path,
                 const tlsClientContext& tlsContext,
                 const char* subprotocol = nullptr,
                 i32 timeoutMs = 5000) noexcept {
        error_ = tlsError::none;
        open_ = false;
        closeSent_ = false;
        handshakeDone_ = false;
        fragmenting_ = false;
        fragmentOpcode_ = wsOpcode::text;
        rx_.clear();
        rxOffset_ = 0;
        fragment_.clear();
        timeoutMs_ = timeoutMs > 0 ? timeoutMs : 5000;
        if (host == nullptr || host[0] == '\0' || port == 0 ||
            path == nullptr || path[0] != '/') {
            error_ = tlsError::invalidArgument;
            return false;
        }
        if (!stream_.connect(host, port, tlsContext, timeoutMs)) {
            error_ = stream_.error();
            return false;
        }
        u8 nonce[16] = {};
        if (!ftl::sf::SecureRandom::Fill(nonce, sizeof(nonce))) {
            error_ = tlsError::internalError;
            stream_.closeNow();
            return false;
        }
        char key[32] = {};
        usize keyLength = 0;
        if (!ftl::sf::Base64Encode(nonce, sizeof(nonce), key,
                                       sizeof(key), &keyLength) ||
            keyLength != 24u) {
            error_ = tlsError::internalError;
            stream_.closeNow();
            return false;
        }
        ftl::string hostHeader;
        if (!hostHeader.append(host)) {
            error_ = tlsError::outOfMemory;
            stream_.closeNow();
            return false;
        }
        if (port != 443u) {
            char portText[8] = {};
            usize position = 0;
            u16 value = port;
            char reversed[5] = {};
            usize digits = 0;
            while (value != 0 && digits < 5u) {
                reversed[digits++] =
                    static_cast<char>('0' + static_cast<char>(value % 10u));
                value = static_cast<u16>(value / 10u);
            }
            if (!hostHeader.push_back(':')) {
                error_ = tlsError::outOfMemory;
                stream_.closeNow();
                return false;
            }
            while (digits > 0) {
                if (!hostHeader.push_back(reversed[--digits])) {
                    error_ = tlsError::outOfMemory;
                    stream_.closeNow();
                    return false;
                }
            }
            (void)position;
            (void)portText;
        }
        char request[1024];
        usize requestLength = 0;
        if (!wsClientRequest(hostHeader.c_str(), path, key, keyLength,
                             subprotocol,
                             ftl::net::MutableByteSpan(
                                 request, sizeof(request)),
                             &requestLength)) {
            error_ = tlsError::invalidArgument;
            stream_.closeNow();
            return false;
        }
        if (stream_.write(request, requestLength, timeoutMs_) < 0) {
            error_ = stream_.error();
            stream_.closeNow();
            return false;
        }
        if (!readHandshakeResponse()) {
            stream_.closeNow();
            return false;
        }
        char accept[29] = {};
        if (!wsComputeAccept(key, keyLength, accept, sizeof(accept))) {
            error_ = tlsError::internalError;
            stream_.closeNow();
            return false;
        }
        if (!validateHandshakeResponse(accept, subprotocol)) {
            error_ = tlsError::badHandshake;
            stream_.closeNow();
            return false;
        }
        open_ = true;
        handshakeDone_ = true;
        return true;
    }

    bool sendText(const char* text) noexcept {
        if (text == nullptr) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        const usize length = ftl::cstr::Len(text);
        return sendFrame(wsOpcode::text, reinterpret_cast<const u8*>(text),
                         length);
    }

    bool sendText(const ftl::string& text) noexcept {
        return sendFrame(wsOpcode::text,
                         reinterpret_cast<const u8*>(text.data()),
                         text.size());
    }

    bool sendBinary(const void* data, usize length) noexcept {
        if (data == nullptr && length != 0) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        return sendFrame(wsOpcode::binary, static_cast<const u8*>(data),
                         length);
    }

    bool sendPing(const char* text) noexcept {
        if (text == nullptr) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        return sendFrame(wsOpcode::ping, reinterpret_cast<const u8*>(text),
                         ftl::cstr::Len(text));
    }

    bool receive(wssClientMessage* out, i32 timeoutMs = 5000) noexcept {
        if (out == nullptr || !handshakeDone_) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        out->payload.clear();
        const i32 waitMs = timeoutMs > 0 ? timeoutMs : timeoutMs_;
        for (;;) {
            if (rxOffset_ < rx_.size()) {
                wsFrameHeader header;
                const ftl::net::ByteSpan input(rx_.data() + rxOffset_,
                                               rx_.size() - rxOffset_);
                const wsError headerError = wsDecodeFrameHeader(
                    input, &header, kMaxFrameBytes,
                    wsMaskRule::requireUnmasked);
                if (headerError == wsError::needMoreData) {
                    if (!fill(waitMs)) {
                        return false;
                    }
                    continue;
                }
                if (headerError != wsError::none) {
                    error_ = tlsError::badRecord;
                    return false;
                }
                if (header.payloadLength >
                    static_cast<u64>(input.Length - header.headerLength)) {
                    if (!fill(waitMs)) {
                        return false;
                    }
                    continue;
                }
                const usize payloadLength =
                    static_cast<usize>(header.payloadLength);
                ftl::vector<u8> payload;
                if (!payload.resize(payloadLength)) {
                    error_ = tlsError::outOfMemory;
                    return false;
                }
                if (payloadLength != 0) {
                    ftl::mem::Copy(payload.data(),
                                   rx_.data() + rxOffset_ +
                                       header.headerLength,
                                   payloadLength);
                    if (header.masked) {
                        wsApplyMask(payload.data(), payloadLength,
                                    header.maskKey);
                    }
                }
                rxOffset_ += header.headerLength + payloadLength;
                compactRx();
                if (header.opcode == wsOpcode::ping) {
                    (void)sendFrame(wsOpcode::pong, payload.data(),
                                    payload.size());
                    continue;
                }
                if (header.opcode == wsOpcode::pong) {
                    continue;
                }
                if (header.opcode == wsOpcode::close) {
                    u16 code = static_cast<u16>(wsCloseCode::noStatus);
                    ftl::net::ByteSpan reason;
                    (void)wsParseClosePayload(
                        ftl::net::ByteSpan(payload.data(), payload.size()),
                        &code, &reason);
                    if (!closeSent_) {
                        (void)sendFrame(wsOpcode::close, payload.data(),
                                        payload.size());
                        closeSent_ = true;
                    }
                    out->opcode = wsOpcode::close;
                    out->payload = ftl::Move(payload);
                    open_ = false;
                    return true;
                }
                if (header.opcode == wsOpcode::text ||
                    header.opcode == wsOpcode::binary) {
                    if (fragmenting_) {
                        error_ = tlsError::badHandshake;
                        return false;
                    }
                    if (!header.fin) {
                        fragmenting_ = true;
                        fragmentOpcode_ = header.opcode;
                        fragment_ = ftl::Move(payload);
                        continue;
                    }
                    if (header.opcode == wsOpcode::text &&
                        !wsIsValidUtf8(payload.data(), payload.size())) {
                        error_ = tlsError::badHandshake;
                        return false;
                    }
                    out->opcode = header.opcode;
                    out->payload = ftl::Move(payload);
                    return true;
                }
                if (header.opcode == wsOpcode::continuation) {
                    if (!fragmenting_) {
                        error_ = tlsError::badHandshake;
                        return false;
                    }
                    if (fragment_.size() + payload.size() >
                        kMaxMessageBytes) {
                        error_ = tlsError::recordOverflow;
                        return false;
                    }
                    for (usize i = 0; i < payload.size(); ++i) {
                        if (!fragment_.push_back(payload[i])) {
                            error_ = tlsError::outOfMemory;
                            return false;
                        }
                    }
                    if (!header.fin) {
                        continue;
                    }
                    fragmenting_ = false;
                    if (fragmentOpcode_ == wsOpcode::text &&
                        !wsIsValidUtf8(fragment_.data(), fragment_.size())) {
                        error_ = tlsError::badHandshake;
                        return false;
                    }
                    out->opcode = fragmentOpcode_;
                    out->payload = ftl::Move(fragment_);
                    fragment_.clear();
                    return true;
                }
                error_ = tlsError::badHandshake;
                return false;
            }
            if (!fill(waitMs)) {
                return false;
            }
        }
    }

    bool close(u16 code = 1000, const char* reason = nullptr) noexcept {
        if (!handshakeDone_ || closeSent_) {
            return false;
        }
        u8 payload[125];
        usize written = 0;
        const usize reasonLength =
            reason != nullptr ? ftl::cstr::Len(reason) : 0u;
        if (!wsBuildClosePayload(
                code, reason, reasonLength,
                ftl::net::MutableByteSpan(payload, sizeof(payload)),
                &written)) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        const bool ok = sendFrame(wsOpcode::close, payload, written);
        closeSent_ = true;
        open_ = false;
        return ok;
    }

    void closeNow() noexcept {
        stream_.closeNow();
        open_ = false;
        handshakeDone_ = false;
    }

    [[nodiscard]] bool isOpen() const noexcept {
        return open_ && handshakeDone_ && stream_.isOpen();
    }
    [[nodiscard]] tlsError error() const noexcept {
        if (error_ != tlsError::none) {
            return error_;
        }
        return stream_.error();
    }
    [[nodiscard]] tlsClientStream& transport() noexcept { return stream_; }
    [[nodiscard]] const tlsClientStream& transport() const noexcept {
        return stream_;
    }

private:
    static constexpr usize kMaxFrameBytes = 16u * 1024u * 1024u;
    static constexpr usize kMaxMessageBytes = 16u * 1024u * 1024u;

    bool sendFrame(wsOpcode opcode, const u8* data, usize length) noexcept {
        if (!handshakeDone_ || stream_.error() == tlsError::closed) {
            error_ = tlsError::closed;
            return false;
        }
        if (length != 0 && data == nullptr) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        wsFrame frame;
        frame.opcode = opcode;
        frame.fin = true;
        frame.masked = true;
        frame.rsv = 0;
        frame.payload = ftl::net::ByteSpan(data, length);
        if (!ftl::sf::SecureRandom::Fill(frame.maskKey, sizeof(frame.maskKey))) {
            error_ = tlsError::internalError;
            return false;
        }
        const usize headerLength = wsFrameHeaderLength(length, true);
        if (length > static_cast<usize>(-1) - headerLength) {
            error_ = tlsError::invalidArgument;
            return false;
        }
        ftl::vector<u8> encoded;
        if (!encoded.resize(headerLength + length)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        usize written = 0;
        if (!wsEncodeFrame(frame,
                           ftl::net::MutableByteSpan(encoded.data(),
                                                     encoded.size()),
                           &written) ||
            written != encoded.size()) {
            error_ = tlsError::internalError;
            return false;
        }
        if (stream_.write(encoded.data(), encoded.size(), timeoutMs_) < 0) {
            error_ = stream_.error();
            return false;
        }
        return true;
    }

    bool fill(i32 timeoutMs) noexcept {
        u8 buffer[4096];
        const i32 got = stream_.read(buffer, sizeof(buffer), timeoutMs);
        if (got < 0) {
            error_ = stream_.timedOut() ? tlsError::timeout
                                        : stream_.error();
            return false;
        }
        if (got == 0) {
            error_ = tlsError::closed;
            return false;
        }
        const usize count = static_cast<usize>(got);
        if (!rx_.reserve(rx_.size() + count)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            if (!rx_.push_back(buffer[i])) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        return true;
    }

    void compactRx() noexcept {
        if (rxOffset_ == 0) {
            return;
        }
        if (rxOffset_ >= rx_.size()) {
            rx_.clear();
            rxOffset_ = 0;
            return;
        }
        const usize remaining = rx_.size() - rxOffset_;
        for (usize i = 0; i < remaining; ++i) {
            rx_[i] = rx_[rxOffset_ + i];
        }
        (void)rx_.resize(remaining);
        rxOffset_ = 0;
    }

    bool readHandshakeResponse() noexcept {
        usize headerEnd = 0;
        for (;;) {
            for (usize i = rxOffset_; i + 3u < rx_.size(); ++i) {
                if (rx_[i] == '\r' && rx_[i + 1u] == '\n' &&
                    rx_[i + 2u] == '\r' && rx_[i + 3u] == '\n') {
                    headerEnd = i + 4u - rxOffset_;
                    break;
                }
            }
            if (headerEnd != 0) {
                break;
            }
            if (rx_.size() - rxOffset_ > 16384u) {
                error_ = tlsError::badHandshake;
                return false;
            }
            if (!fill(timeoutMs_)) {
                return false;
            }
        }
        response_.clear();
        if (!response_.reserve(headerEnd)) {
            error_ = tlsError::outOfMemory;
            return false;
        }
        for (usize i = 0; i < headerEnd; ++i) {
            if (!response_.push_back(
                    static_cast<char>(rx_[rxOffset_ + i]))) {
                error_ = tlsError::outOfMemory;
                return false;
            }
        }
        rxOffset_ += headerEnd;
        compactRx();
        return true;
    }

    static bool tokenChar(char value) noexcept {
        const u8 c = static_cast<u8>(value);
        if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
            (c >= '0' && c <= '9')) {
            return true;
        }
        switch (c) {
            case '!': case '#': case '$': case '%': case '&': case '\'':
            case '*': case '+': case '-': case '.': case '^': case '_':
            case '`': case '|': case '~':
                return true;
            default:
                return false;
        }
    }

    static char lowerAscii(char value) noexcept {
        return (value >= 'A' && value <= 'Z')
                   ? static_cast<char>(value - 'A' + 'a')
                   : value;
    }

    static bool nameEquals(const char* name, usize length,
                           const char* lowerText, usize lowerLength) noexcept {
        if (name == nullptr || lowerText == nullptr || length != lowerLength) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            if (lowerAscii(name[i]) != lowerText[i]) {
                return false;
            }
        }
        return true;
    }

    static bool tokenListContains(const char* value, usize length,
                                  const char* token, usize tokenLength) noexcept {
        if (value == nullptr || token == nullptr || tokenLength == 0) {
            return false;
        }
        usize position = 0;
        while (position < length) {
            usize start = position;
            while (start < length && (value[start] == ' ' ||
                                      value[start] == '\t')) {
                ++start;
            }
            usize end = start;
            while (end < length && value[end] != ',') {
                ++end;
            }
            usize trimmedEnd = end;
            while (trimmedEnd > start &&
                   (value[trimmedEnd - 1u] == ' ' ||
                    value[trimmedEnd - 1u] == '\t')) {
                --trimmedEnd;
            }
            const usize itemLength = trimmedEnd - start;
            if (itemLength == tokenLength) {
                bool equal = true;
                for (usize i = 0; i < tokenLength; ++i) {
                    if (lowerAscii(value[start + i]) !=
                        lowerAscii(token[i])) {
                        equal = false;
                        break;
                    }
                }
                if (equal) {
                    return true;
                }
            }
            position = end + 1u;
        }
        return false;
    }

    static bool requestedListContains(const char* requested,
                                      usize requestedLength,
                                      const char* selected,
                                      usize selectedLength) noexcept {
        if (requested == nullptr || selected == nullptr ||
            selectedLength == 0) {
            return false;
        }
        usize position = 0;
        while (position < requestedLength) {
            usize start = position;
            while (start < requestedLength &&
                   (requested[start] == ' ' || requested[start] == '\t')) {
                ++start;
            }
            usize end = start;
            while (end < requestedLength && requested[end] != ',') {
                ++end;
            }
            usize trimmedEnd = end;
            while (trimmedEnd > start &&
                   (requested[trimmedEnd - 1u] == ' ' ||
                    requested[trimmedEnd - 1u] == '\t')) {
                --trimmedEnd;
            }
            const usize itemLength = trimmedEnd - start;
            if (itemLength == selectedLength &&
                ftl::mem::Compare(requested + start, selected,
                                  selectedLength) == 0) {
                return true;
            }
            position = end + 1u;
        }
        return false;
    }

    bool validateHandshakeResponse(const char* accept,
                                   const char* requestedSubprotocol) noexcept {
        const char* text = response_.data();
        const usize length = response_.size();
        if (text == nullptr || length < 14u || accept == nullptr) {
            return false;
        }
        usize lineEnd = 0;
        while (lineEnd + 1u < length &&
               !(text[lineEnd] == '\r' && text[lineEnd + 1u] == '\n')) {
            ++lineEnd;
        }
        if (lineEnd + 1u >= length) {
            return false;
        }
        static constexpr char kVersion[] = "HTTP/1.1 ";
        const usize versionLength = sizeof(kVersion) - 1u;
        if (lineEnd < versionLength + 3u) {
            return false;
        }
        for (usize i = 0; i < versionLength; ++i) {
            if (text[i] != kVersion[i]) {
                return false;
            }
        }
        if (text[9] != '1' || text[10] != '0' || text[11] != '1') {
            return false;
        }
        if (lineEnd > 12u && text[12] != ' ') {
            return false;
        }
        for (usize i = 12u; i < lineEnd; ++i) {
            const u8 c = static_cast<u8>(text[i]);
            if (c < 0x20u || c == 0x7fu) {
                return false;
            }
        }
        usize position = lineEnd + 2u;
        bool sawUpgrade = false;
        bool upgradeOk = false;
        bool sawConnection = false;
        bool connectionOk = false;
        bool sawAccept = false;
        bool acceptOk = false;
        bool sawProtocol = false;
        bool protocolOk = false;
        for (;;) {
            usize end = position;
            while (end + 1u < length &&
                   !(text[end] == '\r' && text[end + 1u] == '\n')) {
                if (text[end] == '\r' || text[end] == '\n') {
                    return false;
                }
                ++end;
            }
            if (end + 1u >= length) {
                return false;
            }
            if (end == position) {
                position = end + 2u;
                break;
            }
            usize colon = position;
            while (colon < end && text[colon] != ':') {
                ++colon;
            }
            if (colon == position || colon >= end) {
                return false;
            }
            const usize nameLength = colon - position;
            for (usize i = position; i < colon; ++i) {
                if (!tokenChar(text[i])) {
                    return false;
                }
            }
            for (usize i = colon + 1u; i < end; ++i) {
                const u8 c = static_cast<u8>(text[i]);
                if ((c < 0x20u && c != '\t') || c == 0x7fu) {
                    return false;
                }
            }
            usize valueStart = colon + 1u;
            while (valueStart < end &&
                   (text[valueStart] == ' ' || text[valueStart] == '\t')) {
                ++valueStart;
            }
            usize valueEnd = end;
            while (valueEnd > valueStart &&
                   (text[valueEnd - 1u] == ' ' ||
                    text[valueEnd - 1u] == '\t')) {
                --valueEnd;
            }
            const char* name = text + position;
            const char* value = text + valueStart;
            const usize valueLength = valueEnd - valueStart;
            if (nameEquals(name, nameLength, "upgrade", 7u)) {
                sawUpgrade = true;
                if (tokenListContains(value, valueLength, "websocket", 9u)) {
                    upgradeOk = true;
                }
            } else if (nameEquals(name, nameLength, "connection", 10u)) {
                sawConnection = true;
                if (tokenListContains(value, valueLength, "upgrade", 7u)) {
                    connectionOk = true;
                }
            } else if (nameEquals(name, nameLength,
                                  "sec-websocket-accept", 20u)) {
                if (sawAccept || valueLength != 28u ||
                    ftl::mem::Compare(value, accept, 28u) != 0) {
                    return false;
                }
                sawAccept = true;
                acceptOk = true;
            } else if (nameEquals(name, nameLength,
                                  "sec-websocket-protocol", 22u)) {
                if (sawProtocol || requestedSubprotocol == nullptr ||
                    requestedSubprotocol[0] == '\0' || valueLength == 0) {
                    return false;
                }
                for (usize i = 0; i < valueLength; ++i) {
                    if (!tokenChar(value[i])) {
                        return false;
                    }
                }
                if (!requestedListContains(
                        requestedSubprotocol,
                        ftl::cstr::Len(requestedSubprotocol), value,
                        valueLength)) {
                    return false;
                }
                sawProtocol = true;
                protocolOk = true;
            } else if (nameEquals(name, nameLength,
                                  "sec-websocket-extensions", 24u)) {
                if (valueLength != 0) {
                    return false;
                }
            }
            position = end + 2u;
        }
        if (position != length) {
            return false;
        }
        if (!sawUpgrade || !upgradeOk || !sawConnection || !connectionOk) {
            return false;
        }
        if (!sawAccept || !acceptOk) {
            return false;
        }
        if (sawProtocol && !protocolOk) {
            return false;
        }
        return true;
    }

    tlsClientStream stream_;
    ftl::vector<u8> rx_;
    usize rxOffset_ = 0;
    ftl::vector<u8> fragment_;
    wsOpcode fragmentOpcode_ = wsOpcode::text;
    ftl::string response_;
    bool open_ = false;
    bool handshakeDone_ = false;
    bool closeSent_ = false;
    bool fragmenting_ = false;
    tlsError error_ = tlsError::none;
    i32 timeoutMs_ = 5000;
};

} // namespace ftl::protocol
