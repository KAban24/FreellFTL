#pragma once

// HTTP/3 (RFC 9114) server over the FTL QUIC v1 transport with QPACK
// (RFC 9204) request/response header blocks and unidirectional control,
// QPACK encoder and QPACK decoder streams.
// Freestanding-safe, no std/CRT.

#include "quic.hpp"
#include "qpack.hpp"

namespace ftl::protocol::http3 {

inline constexpr u64 http3FrameData = 0x00;
inline constexpr u64 http3FrameHeaders = 0x01;
inline constexpr u64 http3FrameCancelPush = 0x03;
inline constexpr u64 http3FrameSettings = 0x04;
inline constexpr u64 http3FramePushPromise = 0x05;
inline constexpr u64 http3FrameGoAway = 0x07;
inline constexpr u64 http3FrameMaxPushId = 0x0d;

inline constexpr u64 http3StreamControl = 0x00;
inline constexpr u64 http3StreamPush = 0x01;
inline constexpr u64 http3StreamQpackEncoder = 0x02;
inline constexpr u64 http3StreamQpackDecoder = 0x03;

inline constexpr u64 http3SettingQpackMaxTableCapacity = 0x01;
inline constexpr u64 http3SettingMaxFieldSectionSize = 0x06;
inline constexpr u64 http3SettingQpackBlockedStreams = 0x07;
inline constexpr u64 http3SettingEnableConnectProtocol = 0x08;
inline constexpr u64 http3SettingH3Datagram = 0x33;

inline constexpr u32 http3ErrorGeneralProtocol = 0x101;
inline constexpr u32 http3ErrorStreamCreation = 0x103;
inline constexpr u32 http3ErrorClosedCriticalStream = 0x104;
inline constexpr u32 http3ErrorFrameUnexpected = 0x105;
inline constexpr u32 http3ErrorFrameError = 0x106;
inline constexpr u32 http3ErrorExcessiveLoad = 0x107;
inline constexpr u32 http3ErrorSettings = 0x109;
inline constexpr u32 http3ErrorMissingSettings = 0x10a;
inline constexpr u32 http3ErrorMessage = 0x10e;
inline constexpr u32 qpackErrorDecompressionFailed = 0x200;
inline constexpr u32 qpackErrorEncoderStream = 0x201;
inline constexpr u32 qpackErrorDecoderStream = 0x202;

inline constexpr usize http3MaxHeaders = 64;
inline constexpr usize http3MaxStreams = 256;
inline constexpr usize http3MaxSettingsEntries = 4096;
inline constexpr usize http3MaxInputBytes = 16u * 1024u * 1024u;

struct http3Header {
    ftl::string name;
    ftl::string value;
};

inline bool http3EqualsNoCase(const char* left, usize leftLength,
                              const char* right) noexcept {
    if (left == nullptr || right == nullptr) {
        return false;
    }
    usize rightLength = 0;
    while (right[rightLength] != '\0') {
        ++rightLength;
    }
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        char ca = left[i];
        char cb = right[i];
        if (ca >= 'A' && ca <= 'Z') {
            ca = static_cast<char>(ca - 'A' + 'a');
        }
        if (cb >= 'A' && cb <= 'Z') {
            cb = static_cast<char>(cb - 'A' + 'a');
        }
        if (ca != cb) {
            return false;
        }
    }
    return true;
}

inline bool http3IsTchar(char c) noexcept {
    if ((c >= '0' && c <= '9') || (c >= 'a' && c <= 'z') ||
        (c >= 'A' && c <= 'Z')) {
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

inline bool http3IsToken(const char* name, usize length) noexcept {
    if (name == nullptr || length == 0) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        if (!http3IsTchar(name[i])) {
            return false;
        }
    }
    return true;
}

inline bool http3IsLowerToken(const char* name, usize length) noexcept {
    if (name == nullptr || length == 0) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            return false;
        }
        if (!http3IsTchar(c)) {
            return false;
        }
    }
    return true;
}

inline bool http3IsPseudoName(const char* name, usize length) noexcept {
    return name != nullptr && length > 1 && name[0] == ':' &&
           http3IsLowerToken(name + 1, length - 1);
}

inline bool http3ValidFieldValue(const char* value, usize length) noexcept {
    if (length == 0) {
        return true;
    }
    if (value == nullptr) {
        return false;
    }
    const unsigned char first = static_cast<unsigned char>(value[0]);
    const unsigned char last = static_cast<unsigned char>(value[length - 1]);
    if (first == ' ' || first == '\t' || last == ' ' || last == '\t') {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const unsigned char c = static_cast<unsigned char>(value[i]);
        if (c == '\t') {
            continue;
        }
        if (c < 0x20u || c == 0x7fu) {
            return false;
        }
    }
    return true;
}

inline bool http3ParseUnsigned(const char* text, usize length,
                               u64* out) noexcept {
    if (text == nullptr || length == 0 || out == nullptr) {
        return false;
    }
    u64 value = 0;
    for (usize i = 0; i < length; ++i) {
        const char c = text[i];
        if (c < '0' || c > '9') {
            return false;
        }
        const u64 digit = static_cast<u64>(c - '0');
        if (value > (static_cast<u64>(-1) - digit) / 10u) {
            return false;
        }
        value = value * 10u + digit;
    }
    *out = value;
    return true;
}

inline void http3Lowercopy(ftl::string& out, const char* name,
                           usize length) noexcept {
    out.clear();
    if (name == nullptr || length == 0) {
        return;
    }
    for (usize i = 0; i < length; ++i) {
        char c = name[i];
        if (c >= 'A' && c <= 'Z') {
            c = static_cast<char>(c - 'A' + 'a');
        }
        if (!out.push_back(c)) {
            return;
        }
    }
}

inline usize http3FormatUnsigned(u64 value, char* out,
                                 usize capacity) noexcept {
    if (out == nullptr || capacity == 0) {
        return 0;
    }
    char reversed[24];
    usize count = 0;
    if (value == 0) {
        reversed[count++] = '0';
    } else {
        while (value != 0 && count < sizeof(reversed)) {
            reversed[count++] = static_cast<char>('0' + value % 10u);
            value /= 10u;
        }
    }
    if (count + 1 > capacity) {
        return 0;
    }
    for (usize i = 0; i < count; ++i) {
        out[i] = reversed[count - 1 - i];
    }
    out[count] = '\0';
    return count;
}

inline bool http3AppendVarInt(ftl::vector<u8>& out, u64 value) noexcept {
    u8 bytes[8];
    usize written = 0;
    if (!quic::writeVarInt(bytes, sizeof(bytes), value, &written)) {
        return false;
    }
    return qpack::qpackAppendBytes(out, bytes, written);
}

struct http3Request {
    ftl::string method;
    ftl::string scheme;
    ftl::string path;
    ftl::string authority;
    ftl::vector<http3Header> headers;
    ftl::vector<u8> body;
    u64 streamId = 0;

    [[nodiscard]] const ftl::string* header(const char* name) const noexcept {
        if (name == nullptr) {
            return nullptr;
        }
        for (usize i = 0; i < headers.size(); ++i) {
            if (http3EqualsNoCase(headers[i].name.c_str(),
                                  headers[i].name.size(), name)) {
                return &headers[i].value;
            }
        }
        return nullptr;
    }
};

struct http3Response {
    u16 statusCode = 200;
    bool invalid = false;
    ftl::vector<http3Header> headers;
    ftl::vector<u8> body;

    http3Response& status(u16 code) noexcept {
        if (code < 100u || code > 599u) {
            invalid = true;
            return *this;
        }
        statusCode = code;
        return *this;
    }

    http3Response& header(const char* name, const char* value) noexcept {
        if (name == nullptr || value == nullptr) {
            invalid = true;
            return *this;
        }
        usize nameLength = 0;
        while (name[nameLength] != '\0') {
            ++nameLength;
        }
        usize valueLength = 0;
        while (value[valueLength] != '\0') {
            ++valueLength;
        }
        return headerValue(name, nameLength, value, valueLength);
    }

    http3Response& header(const char* name,
                          const ftl::string& value) noexcept {
        if (name == nullptr) {
            invalid = true;
            return *this;
        }
        usize nameLength = 0;
        while (name[nameLength] != '\0') {
            ++nameLength;
        }
        return headerValue(name, nameLength, value.c_str(), value.size());
    }

    http3Response& headerValue(const char* name, usize nameLength,
                               const char* value, usize valueLength) noexcept {
        if (name == nullptr || nameLength == 0 || name[0] == ':' ||
            !http3IsLowerToken(name, nameLength) ||
            !http3ValidFieldValue(value, valueLength)) {
            invalid = true;
            return *this;
        }
        if (headers.size() >= http3MaxHeaders) {
            invalid = true;
            return *this;
        }
        http3Header entry;
        if (!entry.name.append(name, nameLength) ||
            (valueLength != 0 &&
             !entry.value.append(value, valueLength))) {
            invalid = true;
            return *this;
        }
        if (!headers.push_back(static_cast<http3Header&&>(entry))) {
            invalid = true;
        }
        return *this;
    }

    bool setHeaderValue(const char* name, const char* value) noexcept {
        if (name == nullptr || value == nullptr) {
            invalid = true;
            return false;
        }
        usize nameLength = 0;
        while (name[nameLength] != '\0') {
            ++nameLength;
        }
        usize valueLength = 0;
        while (value[valueLength] != '\0') {
            ++valueLength;
        }
        if (name[0] == ':' || !http3IsLowerToken(name, nameLength) ||
            !http3ValidFieldValue(value, valueLength)) {
            invalid = true;
            return false;
        }
        for (usize i = 0; i < headers.size(); ++i) {
            if (http3EqualsNoCase(headers[i].name.c_str(),
                                  headers[i].name.size(), name)) {
                headers[i].value.clear();
                if (!headers[i].value.append(value, valueLength)) {
                    invalid = true;
                    return false;
                }
                return true;
            }
        }
        (void)header(name, value);
        return !invalid;
    }

    http3Response& setBody(const u8* data, usize length) noexcept {
        body.clear();
        if (length == 0 || data == nullptr) {
            return *this;
        }
        if (!body.resize(length)) {
            invalid = true;
            return *this;
        }
        for (usize i = 0; i < length; ++i) {
            body.data()[i] = data[i];
        }
        return *this;
    }

    http3Response& bytes(const u8* data, usize length,
                         const char* contentType = nullptr) noexcept {
        (void)setBody(data, length);
        if (contentType != nullptr) {
            (void)setHeaderValue("content-type", contentType);
        }
        return *this;
    }

    http3Response& text(const char* text) noexcept {
        if (text == nullptr) {
            return *this;
        }
        usize length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        (void)setBody(reinterpret_cast<const u8*>(text), length);
        (void)setHeaderValue("content-type", "text/plain; charset=utf-8");
        return *this;
    }

    http3Response& html(const char* text) noexcept {
        if (text == nullptr) {
            return *this;
        }
        usize length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        (void)setBody(reinterpret_cast<const u8*>(text), length);
        (void)setHeaderValue("content-type", "text/html; charset=utf-8");
        return *this;
    }

    http3Response& json(const char* text) noexcept {
        if (text == nullptr) {
            return *this;
        }
        usize length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        (void)setBody(reinterpret_cast<const u8*>(text), length);
        (void)setHeaderValue("content-type", "application/json; charset=utf-8");
        return *this;
    }
};

using http3RequestHandler = void (*)(const http3Request&, http3Response&,
                                     void*) noexcept;

class http3Server;

class http3Session {
public:
    struct streamState {
        bool used = false;
        bool isUni = false;
        bool typeKnown = false;
        bool finReceived = false;
        bool headersParsed = false;
        bool dispatched = false;
        bool badRequest = false;
        bool hasContentLength = false;
        bool controlSettingsSeen = false;
        bool controlGoAwaySeen = false;
        u64 contentLength = 0;
        u8 uniKind = 0;
        u64 streamId = 0;
        usize parsePos = 0;
        ftl::vector<u8> input;
        http3Request request;

        void resetState() noexcept {
            used = false;
            isUni = false;
            typeKnown = false;
            finReceived = false;
            headersParsed = false;
            dispatched = false;
            badRequest = false;
            hasContentLength = false;
            controlSettingsSeen = false;
            controlGoAwaySeen = false;
            contentLength = 0;
            uniKind = 0;
            streamId = 0;
            parsePos = 0;
            input.clear();
            request.method.clear();
            request.scheme.clear();
            request.path.clear();
            request.authority.clear();
            request.headers.clear();
            request.body.clear();
            request.streamId = 0;
        }
    };

    http3Session() noexcept
        : connection_(nullptr), settings_(nullptr), handler_(nullptr),
          handlerContext_(nullptr), maxBody_(8u * 1024u * 1024u),
          encoder_(), decoder_() {
        for (usize i = 0; i < http3MaxStreams; ++i) {
            streams_[i].resetState();
        }
    }

    void reset() noexcept {
        connection_ = nullptr;
        settings_ = nullptr;
        handler_ = nullptr;
        handlerContext_ = nullptr;
        sawControlStream_ = false;
        sawQpackEncoderStream_ = false;
        sawQpackDecoderStream_ = false;
        clientSettingsReceived_ = false;
        hasPeerMaxFieldSectionSize_ = false;
        peerMaxFieldSectionSize_ = 0;
        peerQpackMaxTableCapacity_ = 0;
        peerQpackBlockedStreams_ = 0;
        peerEnableConnectProtocol_ = 0;
        peerH3Datagram_ = 0;
        lastError_ = 0;
        encoder_.reset();
        decoder_.reset();
        for (usize i = 0; i < http3MaxStreams; ++i) {
            streams_[i].resetState();
        }
    }

    void start(quic::quicConnection* connection,
               const quic::quicServerSettings* settings,
               http3RequestHandler handler, void* handlerContext,
               usize maxBody) noexcept {
        reset();
        connection_ = connection;
        settings_ = settings;
        handler_ = handler;
        handlerContext_ = handlerContext;
        maxBody_ = maxBody;
        (void)decoder_.setMaxTableCapacity(0);
        if (connection_ == nullptr || settings_ == nullptr) {
            return;
        }
        u8 control[128];
        quic::quicWriter writer(control, sizeof(control));
        if (!writer.writeVarInt(http3StreamControl)) {
            return;
        }
        u8 settingsPayload[64];
        quic::quicWriter payload(settingsPayload, sizeof(settingsPayload));
        if (!payload.writeVarInt(http3SettingQpackMaxTableCapacity) ||
            !payload.writeVarInt(0) ||
            !payload.writeVarInt(http3SettingQpackBlockedStreams) ||
            !payload.writeVarInt(0) ||
            !payload.writeVarInt(http3SettingMaxFieldSectionSize) ||
            !payload.writeVarInt(65536)) {
            return;
        }
        if (!writer.writeVarInt(http3FrameSettings) ||
            !writer.writeVarInt(payload.pos) ||
            !writer.writeBytes(settingsPayload, payload.pos)) {
            return;
        }
        (void)connection_->queueStreamData(3, control, writer.pos, false,
                                           settings_);
        const u8 encoderType = static_cast<u8>(http3StreamQpackEncoder);
        const u8 decoderType = static_cast<u8>(http3StreamQpackDecoder);
        (void)connection_->queueStreamData(7, &encoderType, 1, false,
                                           settings_);
        (void)connection_->queueStreamData(11, &decoderType, 1, false,
                                           settings_);
    }

    bool onStreamData(u64 streamId, const u8* data, usize length,
                      bool fin) noexcept {
        if (connection_ == nullptr || settings_ == nullptr) {
            return false;
        }
        const u64 kind = streamId & 3u;
        if (kind == 1u || kind == 3u) {
            return true;
        }
        streamState* state = findOrCreateStream(streamId);
        if (state == nullptr) {
            lastError_ = http3ErrorExcessiveLoad;
            return false;
        }
        if (state->dispatched) {
            return true;
        }
        if (data != nullptr && length != 0) {
            if (state->input.size() > http3MaxInputBytes ||
                length > http3MaxInputBytes - state->input.size()) {
                lastError_ = http3ErrorExcessiveLoad;
                return false;
            }
            const usize oldSize = state->input.size();
            if (!state->input.resize(oldSize + length)) {
                lastError_ = http3ErrorExcessiveLoad;
                return false;
            }
            for (usize i = 0; i < length; ++i) {
                state->input.data()[oldSize + i] = data[i];
            }
        }
        if (fin) {
            state->finReceived = true;
        }
        if (state->isUni) {
            if (!processUniStream(*state)) {
                return false;
            }
            if (state->finReceived && state->uniKind == uniIgnored) {
                state->resetState();
            }
            return true;
        }
        return processRequestStream(*state);
    }

    [[nodiscard]] u32 lastErrorCode() const noexcept { return lastError_; }

    void onStreamReset(u64 streamId, u64 errorCode) noexcept {
        (void)errorCode;
        streamState* state = findStream(streamId);
        if (state != nullptr) {
            state->resetState();
        }
    }

    quic::quicConnection* connection() const noexcept { return connection_; }

    qpack::qpackEncoder& encoder() noexcept { return encoder_; }
    qpack::qpackDecoder& decoder() noexcept { return decoder_; }

private:
    static constexpr u8 uniUnknown = 0;
    static constexpr u8 uniControl = 1;
    static constexpr u8 uniQpackEncoder = 2;
    static constexpr u8 uniQpackDecoder = 3;
    static constexpr u8 uniIgnored = 4;

    streamState* findStream(u64 streamId) noexcept {
        for (usize i = 0; i < http3MaxStreams; ++i) {
            if (streams_[i].used && streams_[i].streamId == streamId) {
                return &streams_[i];
            }
        }
        return nullptr;
    }

    streamState* findOrCreateStream(u64 streamId) noexcept {
        streamState* existing = findStream(streamId);
        if (existing != nullptr) {
            return existing;
        }
        for (usize i = 0; i < http3MaxStreams; ++i) {
            if (streams_[i].used) {
                continue;
            }
            streams_[i].resetState();
            streams_[i].used = true;
            streams_[i].streamId = streamId;
            streams_[i].isUni = (streamId & 3u) == 2u;
            streams_[i].request.streamId = streamId;
            return &streams_[i];
        }
        return nullptr;
    }

    static int readVarAt(const ftl::vector<u8>& buffer, usize position,
                         u64* value, usize* consumed) noexcept {
        if (position >= buffer.size()) {
            return 0;
        }
        usize used = 0;
        if (!quic::readVarInt(buffer.data() + position,
                              buffer.size() - position, value, &used)) {
            if (buffer.size() - position >= 8) {
                return -1;
            }
            return 0;
        }
        *consumed = used;
        return 1;
    }

    void drainDecoderOutput() noexcept {
        if (connection_ == nullptr || settings_ == nullptr) {
            return;
        }
        decoder_.drainDecoderOutput(decoderScratch_);
        if (decoderScratch_.size() == 0) {
            return;
        }
        (void)connection_->queueStreamData(11, decoderScratch_.data(),
                                           decoderScratch_.size(), false,
                                           settings_);
        decoderScratch_.clear();
    }

    bool processSettingsPayload(streamState& state, const u8* payload,
                                usize length) noexcept {
        ftl::vector<u64> seen;
        usize position = 0;
        while (position < length) {
            u64 settingId = 0;
            u64 settingValue = 0;
            usize used = 0;
            if (!quic::readVarInt(payload + position, length - position,
                                  &settingId, &used)) {
                lastError_ = http3ErrorSettings;
                return false;
            }
            position += used;
            if (!quic::readVarInt(payload + position, length - position,
                                  &settingValue, &used)) {
                lastError_ = http3ErrorSettings;
                return false;
            }
            position += used;
            if (seen.size() >= http3MaxSettingsEntries) {
                lastError_ = http3ErrorSettings;
                return false;
            }
            for (usize i = 0; i < seen.size(); ++i) {
                if (seen.data()[i] == settingId) {
                    lastError_ = http3ErrorSettings;
                    return false;
                }
            }
            if (!seen.push_back(settingId)) {
                lastError_ = http3ErrorSettings;
                return false;
            }
            if (settingId >= 0x02u && settingId <= 0x05u) {
                lastError_ = http3ErrorSettings;
                return false;
            }
            if (settingId == http3SettingQpackMaxTableCapacity) {
                peerQpackMaxTableCapacity_ = settingValue;
            } else if (settingId == http3SettingMaxFieldSectionSize) {
                hasPeerMaxFieldSectionSize_ = true;
                peerMaxFieldSectionSize_ = settingValue;
            } else if (settingId == http3SettingQpackBlockedStreams) {
                peerQpackBlockedStreams_ = settingValue;
            } else if (settingId == http3SettingEnableConnectProtocol) {
                if (settingValue > 1u) {
                    lastError_ = http3ErrorSettings;
                    return false;
                }
                peerEnableConnectProtocol_ = settingValue;
            } else if (settingId == http3SettingH3Datagram) {
                if (settingValue > 1u) {
                    lastError_ = http3ErrorSettings;
                    return false;
                }
                peerH3Datagram_ = settingValue;
            }
        }
        state.controlSettingsSeen = true;
        clientSettingsReceived_ = true;
        return true;
    }

    bool processUniStream(streamState& state) noexcept {
        if (!state.typeKnown) {
            u64 type = 0;
            usize consumed = 0;
            const int status =
                readVarAt(state.input, state.parsePos, &type, &consumed);
            if (status <= 0) {
                if (status < 0) {
                    lastError_ = http3ErrorFrameError;
                    return false;
                }
                return true;
            }
            state.parsePos += consumed;
            state.typeKnown = true;
            if (type == http3StreamControl) {
                if (sawControlStream_) {
                    lastError_ = http3ErrorStreamCreation;
                    return false;
                }
                sawControlStream_ = true;
                state.uniKind = uniControl;
            } else if (type == http3StreamQpackEncoder) {
                if (sawQpackEncoderStream_) {
                    lastError_ = http3ErrorStreamCreation;
                    return false;
                }
                sawQpackEncoderStream_ = true;
                state.uniKind = uniQpackEncoder;
            } else if (type == http3StreamQpackDecoder) {
                if (sawQpackDecoderStream_) {
                    lastError_ = http3ErrorStreamCreation;
                    return false;
                }
                sawQpackDecoderStream_ = true;
                state.uniKind = uniQpackDecoder;
            } else if (type == http3StreamPush) {
                state.uniKind = uniIgnored;
            } else {
                state.uniKind = uniIgnored;
            }
        }
        if (state.uniKind == uniIgnored) {
            state.input.clear();
            state.parsePos = 0;
            return true;
        }
        if (state.uniKind == uniQpackEncoder) {
            if (state.finReceived) {
                lastError_ = http3ErrorClosedCriticalStream;
                return false;
            }
            if (state.parsePos < state.input.size()) {
                if (!decoder_.onEncoderData(
                        state.input.data() + state.parsePos,
                        state.input.size() - state.parsePos)) {
                    lastError_ = qpackErrorEncoderStream;
                    return false;
                }
                state.input.clear();
                state.parsePos = 0;
            }
            return true;
        }
        if (state.uniKind == uniQpackDecoder) {
            if (state.finReceived) {
                lastError_ = http3ErrorClosedCriticalStream;
                return false;
            }
            if (state.parsePos < state.input.size()) {
                if (!encoder_.onDecoderData(
                        state.input.data() + state.parsePos,
                        state.input.size() - state.parsePos)) {
                    lastError_ = qpackErrorDecoderStream;
                    return false;
                }
                state.input.clear();
                state.parsePos = 0;
            }
            return true;
        }
        if (state.uniKind == uniControl) {
            if (state.finReceived) {
                lastError_ = http3ErrorClosedCriticalStream;
                return false;
            }
            for (;;) {
                u64 frameType = 0;
                usize consumed = 0;
                const int status =
                    readVarAt(state.input, state.parsePos, &frameType,
                              &consumed);
                if (status <= 0) {
                    if (status < 0) {
                        lastError_ = http3ErrorFrameError;
                        return false;
                    }
                    return true;
                }
                usize headerPos = state.parsePos + consumed;
                u64 frameLength = 0;
                usize consumed2 = 0;
                const int status2 =
                    readVarAt(state.input, headerPos, &frameLength,
                              &consumed2);
                if (status2 <= 0) {
                    if (status2 < 0) {
                        lastError_ = http3ErrorFrameError;
                        return false;
                    }
                    return true;
                }
                headerPos += consumed2;
                if (frameLength > 1024u * 1024u) {
                    lastError_ = http3ErrorExcessiveLoad;
                    return false;
                }
                if (frameLength >
                    static_cast<u64>(state.input.size() - headerPos)) {
                    return true;
                }
                const usize payloadLength =
                    static_cast<usize>(frameLength);
                const u8* payload = state.input.data() + headerPos;
                if (!state.controlSettingsSeen &&
                    frameType != http3FrameSettings) {
                    lastError_ = http3ErrorMissingSettings;
                    return false;
                }
                if (frameType == http3FrameSettings) {
                    if (state.controlSettingsSeen) {
                        lastError_ = http3ErrorFrameUnexpected;
                        return false;
                    }
                    if (!processSettingsPayload(state, payload,
                                                payloadLength)) {
                        return false;
                    }
                } else if (frameType == http3FrameGoAway) {
                    usize probe = 0;
                    u64 goAwayId = 0;
                    if (!quic::readVarInt(payload, payloadLength,
                                          &goAwayId, &probe) ||
                        probe != payloadLength) {
                        lastError_ = http3ErrorFrameError;
                        return false;
                    }
                    state.controlGoAwaySeen = true;
                } else if (frameType == http3FrameCancelPush ||
                           frameType == http3FrameMaxPushId) {
                    usize probe = 0;
                    u64 pushId = 0;
                    if (!quic::readVarInt(payload, payloadLength, &pushId,
                                          &probe) ||
                        probe != payloadLength) {
                        lastError_ = http3ErrorFrameError;
                        return false;
                    }
                } else if (frameType <= 0x0du) {
                    lastError_ = http3ErrorFrameUnexpected;
                    return false;
                }
                state.parsePos = headerPos + payloadLength;
            }
        }
        return true;
    }

    void decodeHeaders(streamState& state, const u8* payload,
                       usize length) noexcept {
        ftl::vector<qpack::qpackField> fields;
        if (!decoder_.decodeFieldSection(payload, length, fields,
                                         state.streamId, true)) {
            state.badRequest = true;
            return;
        }
        drainDecoderOutput();
        bool sawRegular = false;
        bool sawMethod = false;
        bool sawScheme = false;
        bool sawPath = false;
        bool sawAuthority = false;
        for (usize i = 0; i < fields.size(); ++i) {
            const qpack::qpackField& field = fields[i];
            const usize nameLength = field.name.size();
            const usize valueLength = field.value.size();
            if (nameLength == 0 ||
                !http3ValidFieldValue(field.value.c_str(), valueLength)) {
                state.badRequest = true;
                return;
            }
            if (field.name.c_str()[0] == ':') {
                if (sawRegular ||
                    !http3IsPseudoName(field.name.c_str(), nameLength)) {
                    state.badRequest = true;
                    return;
                }
                if (http3EqualsNoCase(field.name.c_str(), nameLength,
                                      ":method")) {
                    if (sawMethod || valueLength == 0 ||
                        !http3IsToken(field.value.c_str(), valueLength)) {
                        state.badRequest = true;
                        return;
                    }
                    sawMethod = true;
                    state.request.method = field.value;
                } else if (http3EqualsNoCase(field.name.c_str(), nameLength,
                                             ":scheme")) {
                    if (sawScheme || valueLength == 0 ||
                        !http3IsToken(field.value.c_str(), valueLength)) {
                        state.badRequest = true;
                        return;
                    }
                    sawScheme = true;
                    state.request.scheme = field.value;
                } else if (http3EqualsNoCase(field.name.c_str(), nameLength,
                                             ":path")) {
                    if (sawPath || valueLength == 0) {
                        state.badRequest = true;
                        return;
                    }
                    sawPath = true;
                    state.request.path = field.value;
                } else if (http3EqualsNoCase(field.name.c_str(), nameLength,
                                             ":authority")) {
                    if (sawAuthority || valueLength == 0) {
                        state.badRequest = true;
                        return;
                    }
                    sawAuthority = true;
                    state.request.authority = field.value;
                } else {
                    state.badRequest = true;
                    return;
                }
                continue;
            }
            sawRegular = true;
            if (!http3IsLowerToken(field.name.c_str(), nameLength) ||
                state.request.headers.size() >= http3MaxHeaders) {
                state.badRequest = true;
                return;
            }
            if (http3EqualsNoCase(field.name.c_str(), nameLength,
                                  "content-length")) {
                u64 parsed = 0;
                if (state.hasContentLength ||
                    !http3ParseUnsigned(field.value.c_str(), valueLength,
                                        &parsed)) {
                    state.badRequest = true;
                    return;
                }
                state.hasContentLength = true;
                state.contentLength = parsed;
            }
            http3Header header;
            header.name = field.name;
            header.value = field.value;
            if (!state.request.headers.push_back(
                    static_cast<http3Header&&>(header))) {
                state.badRequest = true;
                return;
            }
        }
        if (!sawMethod || !http3IsToken(state.request.method.c_str(),
                                        state.request.method.size())) {
            state.badRequest = true;
            return;
        }
        const bool isConnect = http3EqualsNoCase(
            state.request.method.c_str(), state.request.method.size(),
            "CONNECT");
        if (isConnect) {
            if (!sawAuthority || sawScheme || sawPath) {
                state.badRequest = true;
                return;
            }
        } else {
            if (!sawScheme || !sawPath) {
                state.badRequest = true;
                return;
            }
            const char* path = state.request.path.c_str();
            const bool optionsStar =
                http3EqualsNoCase(state.request.method.c_str(),
                                  state.request.method.size(), "OPTIONS") &&
                state.request.path.size() == 1 && path[0] == '*';
            if (path[0] != '/' && !optionsStar) {
                state.badRequest = true;
                return;
            }
        }
        state.headersParsed = true;
    }

    // Requests are not served until the client control stream delivers SETTINGS.
    // This matches the RFC 9114 requirement that SETTINGS precedes requests on
    // the control stream; violations fail with H3_MISSING_SETTINGS.
    bool processRequestStream(streamState& state) noexcept {
        if (state.dispatched) {
            return true;
        }
        if (!clientSettingsReceived_) {
            lastError_ = http3ErrorMissingSettings;
            return false;
        }
        if (state.badRequest) {
            if (!state.finReceived) {
                return true;
            }
            return sendBadRequest(state);
        }
        for (;;) {
            u64 frameType = 0;
            usize consumed = 0;
            const int status =
                readVarAt(state.input, state.parsePos, &frameType, &consumed);
            if (status <= 0) {
                if (status < 0) {
                    state.badRequest = true;
                }
                break;
            }
            usize headerPos = state.parsePos + consumed;
            u64 frameLength = 0;
            usize consumed2 = 0;
            const int status2 =
                readVarAt(state.input, headerPos, &frameLength, &consumed2);
            if (status2 <= 0) {
                if (status2 < 0) {
                    state.badRequest = true;
                }
                break;
            }
            headerPos += consumed2;
            if (frameLength > static_cast<u64>(http3MaxInputBytes)) {
                state.badRequest = true;
                break;
            }
            if (frameLength >
                static_cast<u64>(state.input.size() - headerPos)) {
                break;
            }
            const usize payloadLength = static_cast<usize>(frameLength);
            const u8* payload = state.input.data() + headerPos;
            if (frameType == http3FrameSettings ||
                frameType == http3FrameGoAway ||
                frameType == http3FrameCancelPush ||
                frameType == http3FramePushPromise ||
                frameType == http3FrameMaxPushId ||
                frameType == 0x02u || frameType == 0x06u ||
                frameType == 0x08u || frameType == 0x09u) {
                lastError_ = http3ErrorFrameUnexpected;
                return false;
            }
            if (frameType == http3FrameHeaders) {
                if (!state.headersParsed) {
                    decodeHeaders(state, payload, payloadLength);
                }
            } else if (frameType == http3FrameData) {
                if (!state.headersParsed) {
                    state.badRequest = true;
                    break;
                }
                if (state.hasContentLength &&
                    (state.request.body.size() > state.contentLength ||
                     static_cast<u64>(payloadLength) >
                         state.contentLength - state.request.body.size())) {
                    state.badRequest = true;
                    break;
                }
                if (frameLength > 0) {
                    if (state.request.body.size() > maxBody_ ||
                        payloadLength >
                            maxBody_ - state.request.body.size()) {
                        state.badRequest = true;
                        break;
                    }
                    const usize oldSize = state.request.body.size();
                    if (!state.request.body.resize(oldSize + payloadLength)) {
                        state.badRequest = true;
                        break;
                    }
                    for (usize i = 0; i < payloadLength; ++i) {
                        state.request.body.data()[oldSize + i] = payload[i];
                    }
                }
            }
            state.parsePos = headerPos + payloadLength;
            if (state.badRequest) {
                break;
            }
        }
        if (!state.finReceived) {
            return true;
        }
        if (state.badRequest || state.parsePos != state.input.size()) {
            return sendBadRequest(state);
        }
        if (!state.headersParsed) {
            return sendBadRequest(state);
        }
        if (state.hasContentLength &&
            static_cast<u64>(state.request.body.size()) !=
                state.contentLength) {
            return sendBadRequest(state);
        }
        return dispatchRequest(state);
    }

    bool sendBadRequest(streamState& state) noexcept {
        if (state.dispatched) {
            return true;
        }
        const u64 streamId = state.streamId;
        http3Response response;
        (void)response.status(400).text("Bad Request");
        const bool queued =
            queueResponse(streamId, response, state.request.method.c_str());
        state.dispatched = true;
        if (!queued) {
            return false;
        }
        state.resetState();
        return true;
    }

    bool dispatchRequest(streamState& state) noexcept {
        if (state.dispatched) {
            return true;
        }
        const u64 streamId = state.streamId;
        http3Response response;
        if (handler_ != nullptr) {
            handler_(state.request, response, handlerContext_);
        } else {
            (void)response.status(404).text("Not Found");
        }
        const bool isHead =
            http3EqualsNoCase(state.request.method.c_str(),
                              state.request.method.size(), "HEAD");
        const bool queued =
            queueResponse(streamId, response, isHead ? "HEAD" : "GET");
        state.dispatched = true;
        if (!queued) {
            return false;
        }
        state.resetState();
        return true;
    }

    bool queueResponse(u64 streamId, const http3Response& inputResponse,
                       const char* method) noexcept {
        if (connection_ == nullptr || settings_ == nullptr) {
            return false;
        }
        http3Response safeResponse;
        const http3Response* response = &inputResponse;
        bool invalid = inputResponse.invalid ||
                       inputResponse.statusCode < 100u ||
                       inputResponse.statusCode > 599u;
        bool hasContentType = false;
        bool hasContentLength = false;
        u64 declaredContentLength = 0;
        usize contentLengthCount = 0;
        if (!invalid) {
            for (usize i = 0; i < inputResponse.headers.size(); ++i) {
                const http3Header& header = inputResponse.headers[i];
                if (header.name.size() == 0 ||
                    header.name.c_str()[0] == ':' ||
                    !http3IsLowerToken(header.name.c_str(),
                                       header.name.size()) ||
                    !http3ValidFieldValue(header.value.c_str(),
                                          header.value.size())) {
                    invalid = true;
                    break;
                }
                if (http3EqualsNoCase(header.name.c_str(),
                                      header.name.size(), "content-type")) {
                    hasContentType = true;
                }
                if (http3EqualsNoCase(header.name.c_str(),
                                      header.name.size(), "content-length")) {
                    contentLengthCount++;
                    u64 parsed = 0;
                    if (!http3ParseUnsigned(header.value.c_str(),
                                            header.value.size(), &parsed)) {
                        invalid = true;
                        break;
                    }
                    if (hasContentLength && parsed != declaredContentLength) {
                        invalid = true;
                        break;
                    }
                    hasContentLength = true;
                    declaredContentLength = parsed;
                }
            }
            if (!invalid && contentLengthCount > 1u) {
                invalid = true;
            }
            if (!invalid && hasContentLength &&
                declaredContentLength !=
                    static_cast<u64>(inputResponse.body.size())) {
                invalid = true;
            }
        }
        if (invalid) {
            (void)safeResponse.status(500).text("Internal Server Error");
            response = &safeResponse;
            hasContentType = true;
            hasContentLength = false;
            contentLengthCount = 0;
        }
        ftl::vector<qpack::qpackField> fields;
        qpack::qpackField statusField;
        (void)statusField.name.append(":status");
        char number[24];
        const usize numberLength =
            http3FormatUnsigned(response->statusCode, number, sizeof(number));
        if (numberLength == 0 ||
            !statusField.value.append(number, numberLength) ||
            !fields.push_back(static_cast<qpack::qpackField&&>(statusField))) {
            return false;
        }
        if (!hasContentType) {
            qpack::qpackField contentType;
            (void)contentType.name.append("content-type");
            (void)contentType.value.append("text/plain; charset=utf-8");
            (void)fields.push_back(
                static_cast<qpack::qpackField&&>(contentType));
        }
        if (!hasContentLength) {
            qpack::qpackField contentLength;
            (void)contentLength.name.append("content-length");
            const usize length = http3FormatUnsigned(
                static_cast<u64>(response->body.size()), number,
                sizeof(number));
            if (length != 0) {
                (void)contentLength.value.append(number, length);
                (void)fields.push_back(
                    static_cast<qpack::qpackField&&>(contentLength));
            }
        }
        for (usize i = 0; i < response->headers.size(); ++i) {
            qpack::qpackField field;
            if (!field.name.append(response->headers[i].name.c_str(),
                                   response->headers[i].name.size()) ||
                !field.value.append(response->headers[i].value.c_str(),
                                    response->headers[i].value.size())) {
                return false;
            }
            if (!fields.push_back(static_cast<qpack::qpackField&&>(field))) {
                return false;
            }
        }
        u64 fieldSectionSize = 0;
        for (usize i = 0; i < fields.size(); ++i) {
            const u64 entrySize =
                static_cast<u64>(fields[i].name.size()) +
                static_cast<u64>(fields[i].value.size()) + 32u;
            if (fieldSectionSize >
                static_cast<u64>(-1) - entrySize) {
                lastError_ = http3ErrorExcessiveLoad;
                return false;
            }
            fieldSectionSize += entrySize;
        }
        if (hasPeerMaxFieldSectionSize_ &&
            fieldSectionSize > peerMaxFieldSectionSize_) {
            lastError_ = http3ErrorExcessiveLoad;
            return false;
        }
        ftl::vector<u8> block;
        if (!encoder_.encodeFieldSection(fields, block)) {
            return false;
        }
        ftl::vector<u8> output;
        const u64 blockLength = static_cast<u64>(block.size());
        if (!http3AppendVarInt(output, http3FrameHeaders) ||
            !http3AppendVarInt(output, blockLength) ||
            !qpack::qpackAppendBytes(output, block.data(), block.size())) {
            return false;
        }
        const bool isHead =
            http3EqualsNoCase(method != nullptr ? method : "",
                              method != nullptr ? http3TextLength(method) : 0,
                              "HEAD");
        const bool statusNoBody =
            response->statusCode == 204 || response->statusCode == 304 ||
            (response->statusCode >= 100 && response->statusCode < 200);
        if (!isHead && !statusNoBody && response->body.size() != 0) {
            const u64 bodyLength = static_cast<u64>(response->body.size());
            if (!http3AppendVarInt(output, http3FrameData) ||
                !http3AppendVarInt(output, bodyLength) ||
                !qpack::qpackAppendBytes(output, response->body.data(),
                                         response->body.size())) {
                return false;
            }
        }
        if (!connection_->queueStreamData(streamId, output.data(),
                                          output.size(), true, settings_)) {
            lastError_ = http3ErrorExcessiveLoad;
            return false;
        }
        return true;
    }

    static usize http3TextLength(const char* text) noexcept {
        if (text == nullptr) {
            return 0;
        }
        usize length = 0;
        while (text[length] != '\0') {
            ++length;
        }
        return length;
    }

    quic::quicConnection* connection_;
    const quic::quicServerSettings* settings_;
    http3RequestHandler handler_;
    void* handlerContext_;
    usize maxBody_;
    qpack::qpackEncoder encoder_;
    qpack::qpackDecoder decoder_;
    ftl::vector<u8> decoderScratch_;
    bool sawControlStream_ = false;
    bool sawQpackEncoderStream_ = false;
    bool sawQpackDecoderStream_ = false;
    bool clientSettingsReceived_ = false;
    bool hasPeerMaxFieldSectionSize_ = false;
    u64 peerMaxFieldSectionSize_ = 0;
    u64 peerQpackMaxTableCapacity_ = 0;
    u64 peerQpackBlockedStreams_ = 0;
    u64 peerEnableConnectProtocol_ = 0;
    u64 peerH3Datagram_ = 0;
    u32 lastError_ = 0;
    streamState streams_[http3MaxStreams];
};

// Single-threaded event loop HTTP/3 server. workers must be 1; workers > 1
// makes start() fail. Public statistics are atomic.
class http3Server {
public:
    struct setter {
        http3Server* owner = nullptr;
        setter& bind(const char* ip) noexcept;
        setter& port(u16 value) noexcept;
        setter& cert(const char* pem) noexcept;
        setter& key(const char* pem) noexcept;
        setter& alpn(const char* value) noexcept;
        setter& workers(u32 value) noexcept;
        setter& context(void* value) noexcept;
        setter& maxBody(usize bytes) noexcept;
        setter& maxIdleTimeout(u64 milliseconds) noexcept;
    };

    http3Server() noexcept
        : bindAddress_("127.0.0.1"), certPem_(), keyPem_(), alpn_("h3"),
          port_(0), workers_(1), maxBody_(8u * 1024u * 1024u),
          maxIdleTimeoutMs_(quic::quicDefaultIdleTimeoutMs),
          handler_(nullptr), handlerContext_(nullptr), quic_(), sessions_(),
          packetCount_(0) {
        set.owner = this;
        for (usize i = 0; i < quic::quicMaxConnections; ++i) {
            sessions_[i].reset();
        }
    }

    ~http3Server() noexcept { stop(); }

    http3Server(const http3Server&) = delete;
    http3Server& operator=(const http3Server&) = delete;

    http3Server& onRequest(http3RequestHandler handler,
                           void* context = nullptr) noexcept {
        handler_ = handler;
        if (context != nullptr) {
            handlerContext_ = context;
        }
        return *this;
    }

    bool start() noexcept {
        if (quic_ || workers_ > 1u) {
            return false;
        }
        quic_ = ftl::make_unique<quic::quicServer>();
        if (!quic_) {
            return false;
        }
        quic::quicServerSettings& cfg = quic_->mutableSettings();
        cfg.bindAddress = bindAddress_;
        cfg.port = port_;
        cfg.certPem = certPem_;
        cfg.keyPem = keyPem_;
        cfg.alpn = alpn_;
        cfg.workers = workers_;
        cfg.maxIdleTimeoutMs = maxIdleTimeoutMs_;
        quic::quicCallbacks callbacks;
        callbacks.context = this;
        callbacks.onConnected = &http3Server::onConnectedCallback;
        callbacks.onClose = &http3Server::onCloseCallback;
        callbacks.onStreamData = &http3Server::onStreamDataCallback;
        callbacks.onStreamReset = &http3Server::onStreamResetCallback;
        quic_->setCallbacks(callbacks);
        if (!quic_->start()) {
            quic_.reset();
            return false;
        }
        return true;
    }

    void stop() noexcept {
        if (!quic_) {
            return;
        }
        quic_->stop();
        quic_.reset();
        for (usize i = 0; i < quic::quicMaxConnections; ++i) {
            sessions_[i].reset();
        }
    }

    [[nodiscard]] bool running() const noexcept {
        return quic_ && quic_->running();
    }

    [[nodiscard]] u16 boundPort() const noexcept {
        return quic_ ? quic_->boundPort() : 0;
    }

    [[nodiscard]] u64 packetsReceived() const noexcept {
        return packetCount_.Load(ftl::MemoryOrder::Acquire);
    }

    [[nodiscard]] quic::quicServer* transport() noexcept {
        return quic_.get();
    }

private:
    static void onConnectedCallback(void* context,
                                    quic::quicConnection& connection) noexcept {
        http3Server* server = static_cast<http3Server*>(context);
        if (server == nullptr) {
            return;
        }
        server->packetCount_.fetch_add(1, ftl::MemoryOrder::Relaxed);
        http3Session* session = server->findSession(&connection);
        if (session == nullptr) {
            session = server->allocateSession();
        }
        if (session == nullptr || !server->quic_) {
            return;
        }
        session->start(&connection, &server->quic_->settings(),
                       server->handler_, server->handlerContext_,
                       server->maxBody_);
    }

    static void onCloseCallback(void* context,
                                quic::quicConnection& connection) noexcept {
        http3Server* server = static_cast<http3Server*>(context);
        if (server == nullptr) {
            return;
        }
        http3Session* session = server->findSession(&connection);
        if (session != nullptr) {
            session->reset();
        }
    }

    static u32 onStreamDataCallback(void* context,
                                    quic::quicConnection& connection,
                                    u64 streamId, const u8* data,
                                    usize length, bool fin) noexcept {
        http3Server* server = static_cast<http3Server*>(context);
        if (server == nullptr) {
            return http3ErrorGeneralProtocol;
        }
        http3Session* session = server->findSession(&connection);
        if (session == nullptr) {
            session = server->allocateSession();
            if (session == nullptr || !server->quic_) {
                return http3ErrorExcessiveLoad;
            }
            session->start(&connection, &server->quic_->settings(),
                           server->handler_, server->handlerContext_,
                           server->maxBody_);
        }
        if (session->onStreamData(streamId, data, length, fin)) {
            return 0;
        }
        return session->lastErrorCode() != 0
                   ? session->lastErrorCode()
                   : http3ErrorGeneralProtocol;
    }

    static void onStreamResetCallback(void* context,
                                      quic::quicConnection& connection,
                                      u64 streamId, u64 errorCode) noexcept {
        http3Server* server = static_cast<http3Server*>(context);
        if (server == nullptr) {
            return;
        }
        http3Session* session = server->findSession(&connection);
        if (session != nullptr) {
            session->onStreamReset(streamId, errorCode);
        }
    }

    http3Session* findSession(quic::quicConnection* connection) noexcept {
        if (connection == nullptr) {
            return nullptr;
        }
        for (usize i = 0; i < quic::quicMaxConnections; ++i) {
            if (sessions_[i].connection() == connection) {
                return &sessions_[i];
            }
        }
        return nullptr;
    }

    http3Session* allocateSession() noexcept {
        for (usize i = 0; i < quic::quicMaxConnections; ++i) {
            if (sessions_[i].connection() == nullptr) {
                return &sessions_[i];
            }
        }
        return nullptr;
    }

    ftl::string bindAddress_;
    ftl::string certPem_;
    ftl::string keyPem_;
    ftl::string alpn_;
    u16 port_;
    u32 workers_;
    usize maxBody_;
    u64 maxIdleTimeoutMs_;
    http3RequestHandler handler_;
    void* handlerContext_;
    ftl::uniquePtr<quic::quicServer> quic_;
    http3Session sessions_[quic::quicMaxConnections];
    ftl::atomic<u64> packetCount_;

public:
    setter set;
};

inline http3Server::setter& http3Server::setter::bind(const char* ip) noexcept {
    if (owner != nullptr && ip != nullptr) {
        owner->bindAddress_ = ip;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::port(u16 value) noexcept {
    if (owner != nullptr) {
        owner->port_ = value;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::cert(const char* pem) noexcept {
    if (owner != nullptr && pem != nullptr) {
        owner->certPem_ = pem;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::key(const char* pem) noexcept {
    if (owner != nullptr && pem != nullptr) {
        owner->keyPem_ = pem;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::alpn(const char* value) noexcept {
    if (owner != nullptr && value != nullptr) {
        owner->alpn_ = value;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::workers(u32 value) noexcept {
    if (owner != nullptr) {
        owner->workers_ = value == 0 ? 1u : value;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::context(void* value) noexcept {
    if (owner != nullptr) {
        owner->handlerContext_ = value;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::maxBody(usize bytes) noexcept {
    if (owner != nullptr) {
        owner->maxBody_ = bytes;
    }
    return *this;
}

inline http3Server::setter& http3Server::setter::maxIdleTimeout(
    u64 milliseconds) noexcept {
    if (owner != nullptr) {
        owner->maxIdleTimeoutMs_ = milliseconds;
    }
    return *this;
}

} // namespace ftl::protocol::http3
