#pragma once

// HTTP/1.1 request and response views.

#include "http_types.hpp"

namespace ftl::http {

class httpRequest {
public:
    httpRequest() noexcept = default;
    explicit httpRequest(const httpRequestState* state) noexcept
        : state_(state) {}

    [[nodiscard]] httpMethod method() const noexcept {
        return state_ != nullptr ? state_->method : httpMethod::unknown;
    }
    [[nodiscard]] stringRef methodName() const noexcept {
        return stringRef(httpMethodName(method()));
    }
    [[nodiscard]] httpVersion version() const noexcept {
        return state_ != nullptr ? state_->version : httpVersion::http11;
    }
    [[nodiscard]] bool isHttp11() const noexcept {
        return version() == httpVersion::http11;
    }
    [[nodiscard]] stringRef target() const noexcept {
        return state_ != nullptr ? stringRef(state_->target, state_->targetLength)
                                 : stringRef();
    }
    [[nodiscard]] stringRef path() const noexcept {
        return state_ != nullptr ? stringRef(state_->path, state_->pathLength)
                                 : stringRef();
    }
    [[nodiscard]] stringRef param(const char* name) const noexcept {
        if (state_ == nullptr || name == nullptr) {
            return stringRef();
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < state_->paramCount; ++i) {
            const httpRequestState::paramEntry& entry = state_->params[i];
            if (static_cast<usize>(entry.nameLength) == nameLength &&
                detail::equals(entry.name, entry.nameLength, name, nameLength)) {
                return stringRef(entry.value, entry.valueLength);
            }
        }
        return stringRef();
    }
    [[nodiscard]] stringRef query(const char* name) const noexcept {
        if (state_ == nullptr || name == nullptr) {
            return stringRef();
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < state_->queryCount; ++i) {
            const httpRequestState::queryEntry& entry = state_->queryEntries[i];
            if (static_cast<usize>(entry.nameLength) != nameLength) {
                continue;
            }
            if (detail::equals(state_->query + entry.nameOffset, entry.nameLength,
                               name, nameLength)) {
                return stringRef(state_->query + entry.valueOffset,
                                 entry.valueLength);
            }
        }
        return stringRef();
    }
    [[nodiscard]] stringRef header(const char* name) const noexcept {
        if (state_ == nullptr || name == nullptr || state_->headerBlock == nullptr) {
            return stringRef();
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < state_->headerCount; ++i) {
            const httpRequestState::headerEntry& entry = state_->headers[i];
            const char* entryName = reinterpret_cast<const char*>(
                state_->headerBlock + entry.nameOffset);
            if (static_cast<usize>(entry.nameLength) == nameLength &&
                detail::equalsNoCase(entryName, entry.nameLength, name,
                                     nameLength)) {
                return stringRef(
                    reinterpret_cast<const char*>(state_->headerBlock +
                                                  entry.valueOffset),
                    entry.valueLength);
            }
        }
        return stringRef();
    }
    [[nodiscard]] bool hasHeader(const char* name) const noexcept {
        if (state_ == nullptr || name == nullptr || state_->headerBlock == nullptr) {
            return false;
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < state_->headerCount; ++i) {
            const httpRequestState::headerEntry& entry = state_->headers[i];
            const char* entryName = reinterpret_cast<const char*>(
                state_->headerBlock + entry.nameOffset);
            if (static_cast<usize>(entry.nameLength) == nameLength &&
                detail::equalsNoCase(entryName, entry.nameLength, name,
                                     nameLength)) {
                return true;
            }
        }
        return false;
    }
    [[nodiscard]] usize headerCount() const noexcept {
        return state_ != nullptr ? state_->headerCount : 0;
    }
    [[nodiscard]] stringRef headerName(usize index) const noexcept {
        if (state_ == nullptr || index >= state_->headerCount ||
            state_->headerBlock == nullptr) {
            return stringRef();
        }
        const httpRequestState::headerEntry& entry = state_->headers[index];
        return stringRef(reinterpret_cast<const char*>(state_->headerBlock +
                                                       entry.nameOffset),
                         entry.nameLength);
    }
    [[nodiscard]] stringRef headerValue(usize index) const noexcept {
        if (state_ == nullptr || index >= state_->headerCount ||
            state_->headerBlock == nullptr) {
            return stringRef();
        }
        const httpRequestState::headerEntry& entry = state_->headers[index];
        return stringRef(reinterpret_cast<const char*>(state_->headerBlock +
                                                       entry.valueOffset),
                         entry.valueLength);
    }
    [[nodiscard]] stringRef cookie(const char* name) const noexcept {
        if (name == nullptr) {
            return stringRef();
        }
        const usize nameLength = ftl::cstr::Len(name);
        if (nameLength == 0) {
            return stringRef();
        }
        if (state_ == nullptr || state_->headerBlock == nullptr) {
            return stringRef();
        }
        for (usize h = 0; h < state_->headerCount; ++h) {
            const httpRequestState::headerEntry& entry = state_->headers[h];
            const char* entryName = reinterpret_cast<const char*>(
                state_->headerBlock + entry.nameOffset);
            if (!detail::equalsNoCase(entryName, entry.nameLength, "cookie", 6)) {
                continue;
            }
            const char* text = reinterpret_cast<const char*>(
                state_->headerBlock + entry.valueOffset);
            const usize length = entry.valueLength;
            usize pos = 0;
            while (pos < length) {
                while (pos < length && (text[pos] == ' ' || text[pos] == '\t' ||
                                        text[pos] == ';')) {
                    ++pos;
                }
                if (pos >= length) {
                    break;
                }
                const usize itemStart = pos;
                usize equals = length;
                while (pos < length && text[pos] != ';') {
                    if (text[pos] == '=' && equals == length) {
                        equals = pos;
                    }
                    ++pos;
                }
                usize itemEnd = pos;
                while (itemEnd > itemStart &&
                       (text[itemEnd - 1] == ' ' || text[itemEnd - 1] == '\t')) {
                    --itemEnd;
                }
                if (equals == length) {
                    continue;
                }
                const usize keyLength = equals - itemStart;
                if (keyLength != nameLength ||
                    !detail::equals(text + itemStart, keyLength, name, nameLength)) {
                    continue;
                }
                usize valueStart = equals + 1;
                while (valueStart < itemEnd &&
                       (text[valueStart] == ' ' || text[valueStart] == '\t')) {
                    ++valueStart;
                }
                usize valueEnd = itemEnd;
                while (valueEnd > valueStart &&
                       (text[valueEnd - 1] == ' ' || text[valueEnd - 1] == '\t')) {
                    --valueEnd;
                }
                return stringRef(text + valueStart, valueEnd - valueStart);
            }
        }
        return stringRef();
    }
    [[nodiscard]] ftl::net::ByteSpan body() const noexcept {
        if (state_ == nullptr || state_->body == nullptr) {
            return ftl::net::ByteSpan();
        }
        return ftl::net::ByteSpan(state_->body, state_->bodyLength);
    }
    [[nodiscard]] stringRef text() const noexcept {
        if (state_ == nullptr || state_->body == nullptr) {
            return stringRef();
        }
        return stringRef(reinterpret_cast<const char*>(state_->body),
                         state_->bodyLength);
    }
    [[nodiscard]] usize bodyLength() const noexcept {
        return state_ != nullptr ? state_->bodyLength : 0;
    }
    [[nodiscard]] bool hasBody() const noexcept { return bodyLength() != 0; }
    [[nodiscard]] u64 contentLength() const noexcept {
        return state_ != nullptr ? state_->contentLength : 0;
    }
    [[nodiscard]] bool keepAlive() const noexcept {
        return state_ != nullptr ? state_->keepAlive : false;
    }
    [[nodiscard]] stringRef remoteAddress() const noexcept {
        return state_ != nullptr
                   ? stringRef(state_->remoteText, state_->remoteTextLength)
                   : stringRef();
    }
    [[nodiscard]] ftl::net::Address address() const noexcept {
        return state_ != nullptr ? state_->address : ftl::net::Address();
    }
    [[nodiscard]] const httpRequestState* state() const noexcept {
        return state_;
    }

private:
    const httpRequestState* state_ = nullptr;
};

class httpResponse {
public:
    httpResponse() noexcept = default;

    httpResponse& status(u16 code, const char* reason = nullptr) noexcept {
        statusCode_ = code;
        if (reason != nullptr) {
            const usize length = ftl::cstr::Len(reason);
            if (length == 0 || length >= sizeof(reason_) ||
                !detail::validHeaderValue(reason, length)) {
                failed_ = true;
                return *this;
            }
            ftl::mem::Copy(reason_, reason, length);
            reason_[length] = '\0';
            reasonLength_ = length;
        } else {
            reasonLength_ = 0;
            reason_[0] = '\0';
        }
        return *this;
    }
    httpResponse& status(httpStatus code, const char* reason = nullptr) noexcept {
        return status(httpStatusCode(code), reason);
    }

    httpResponse& header(const char* name, const char* value) noexcept {
        if (value == nullptr) {
            return header(name, stringRef());
        }
        return header(name, stringRef(value));
    }
    httpResponse& header(const char* name, const ftl::string& value) noexcept {
        return header(name, stringRef(value.c_str(), value.size()));
    }
    httpResponse& header(const char* name, stringRef value) noexcept {
        if (name == nullptr) {
            failed_ = true;
            return *this;
        }
        const usize nameLength = ftl::cstr::Len(name);
        if (!detail::validHeaderName(name, nameLength) ||
            !detail::validHeaderValue(value.data, value.length) ||
            headerCount_ >= kMaxResponseHeaders ||
            value.length > kMaxResponseHeaderValue) {
            failed_ = true;
            return *this;
        }
        headerField& field = headers_[headerCount_];
        ftl::mem::Copy(field.name, name, nameLength);
        field.name[nameLength] = '\0';
        field.nameLength = static_cast<u16>(nameLength);
        if (value.length != 0) {
            ftl::mem::Copy(field.value, value.data, value.length);
        }
        field.value[value.length] = '\0';
        field.valueLength = static_cast<u16>(value.length);
        ++headerCount_;
        return *this;
    }

    httpResponse& json(const char* text) noexcept {
        if (text == nullptr) {
            return json(stringRef());
        }
        return json(stringRef(text));
    }
    httpResponse& json(const char* text, usize length) noexcept {
        return json(stringRef(text, length));
    }
    httpResponse& json(const ftl::string& text) noexcept {
        return json(stringRef(text.c_str(), text.size()));
    }
    httpResponse& json(stringRef text) noexcept {
        if (!setBody(text)) {
            return *this;
        }
        setDefaultHeader("Content-Type", "application/json; charset=utf-8");
        return *this;
    }
    httpResponse& text(const char* text) noexcept {
        if (text == nullptr) {
            return this->text(stringRef());
        }
        return this->text(stringRef(text));
    }
    httpResponse& text(const char* text, usize length) noexcept {
        return this->text(stringRef(text, length));
    }
    httpResponse& text(const ftl::string& text) noexcept {
        return this->text(stringRef(text.c_str(), text.size()));
    }
    httpResponse& text(stringRef text) noexcept {
        if (!setBody(text)) {
            return *this;
        }
        setDefaultHeader("Content-Type", "text/plain; charset=utf-8");
        return *this;
    }
    httpResponse& html(const char* text) noexcept {
        if (text == nullptr) {
            return html(stringRef());
        }
        return html(stringRef(text));
    }
    httpResponse& html(const ftl::string& text) noexcept {
        return html(stringRef(text.c_str(), text.size()));
    }
    httpResponse& html(stringRef text) noexcept {
        if (!setBody(text)) {
            return *this;
        }
        setDefaultHeader("Content-Type", "text/html; charset=utf-8");
        return *this;
    }
    httpResponse& bytes(ftl::net::ByteSpan data,
                        const char* contentType = "application/octet-stream") noexcept {
        if (data.Length != 0 && data.Data == nullptr) {
            failed_ = true;
            return *this;
        }
        if (!setBody(stringRef(reinterpret_cast<const char*>(data.Data),
                               data.Length))) {
            return *this;
        }
        if (contentType != nullptr) {
            setDefaultHeader("Content-Type", contentType);
        }
        return *this;
    }
    httpResponse& bytes(const void* data, usize length,
                        const char* contentType = "application/octet-stream") noexcept {
        if (data == nullptr && length != 0) {
            failed_ = true;
            return *this;
        }
        return bytes(ftl::net::ByteSpan(data, length), contentType);
    }
    httpResponse& redirect(u16 code, const char* location) noexcept {
        status(code);
        clearBody();
        hasBody_ = true;
        if (location == nullptr) {
            failed_ = true;
            return *this;
        }
        return header("Location", location);
    }
    httpResponse& redirect(httpStatus code, const char* location) noexcept {
        return redirect(httpStatusCode(code), location);
    }
    httpResponse& noContent() noexcept {
        status(httpStatus::noContent);
        clearBody();
        hasBody_ = true;
        return *this;
    }
    httpResponse& file(const char* path) noexcept {
        return file(path, path != nullptr ? ftl::cstr::Len(path) : 0);
    }
    httpResponse& file(const char* path, usize length) noexcept {
        if (path == nullptr || length == 0 || length >= sizeof(filePath_)) {
            failed_ = true;
            return *this;
        }
        ftl::mem::Copy(filePath_, path, length);
        filePath_[length] = '\0';
        filePathLength_ = length;
        fileMode_ = true;
        hasFileOptions_ = false;
        hasRootOverride_ = false;
        body_.clear();
        hasBody_ = true;
        sseMode_ = false;
        return *this;
    }
    httpResponse& fileAt(const char* root, const char* relativePath,
                         const httpStaticOptions& options = httpStaticOptions()) noexcept {
        if (root == nullptr || relativePath == nullptr) {
            failed_ = true;
            return *this;
        }
        const usize relativeLength = ftl::cstr::Len(relativePath);
        if (relativeLength == 0 || relativeLength >= sizeof(filePath_)) {
            failed_ = true;
            return *this;
        }
        ftl::mem::Copy(filePath_, relativePath, relativeLength);
        filePath_[relativeLength] = '\0';
        filePathLength_ = relativeLength;
        fileRootOverride_ = root;
        hasRootOverride_ = true;
        fileOptions_ = options;
        hasFileOptions_ = true;
        fileMode_ = true;
        body_.clear();
        hasBody_ = true;
        sseMode_ = false;
        return *this;
    }

    httpResponse& sseOpen() noexcept {
        sseMode_ = true;
        fileMode_ = false;
        body_.clear();
        hasBody_ = true;
        if (statusCode_ == 200) {
            statusCode_ = 200;
        }
        setDefaultHeader("Content-Type", "text/event-stream");
        setDefaultHeader("Cache-Control", "no-cache");
        return *this;
    }
    httpResponse& sseEvent(const char* data) noexcept {
        return sseEvent(stringRef(), stringRef(), stringRef(data));
    }
    httpResponse& sseEvent(const char* id, const char* event,
                           const char* data) noexcept {
        return sseEvent(stringRef(id), stringRef(event), stringRef(data));
    }
    httpResponse& sseEvent(stringRef id, stringRef event,
                           stringRef data) noexcept {
        if (!sseMode_) {
            sseOpen();
        }
        if (!id.empty()) {
            if (!appendRaw("id: ", 4)) return *this;
            if (!appendRaw(id.data, id.length)) return *this;
            if (!appendRaw("\n", 1)) return *this;
        }
        if (!event.empty()) {
            if (!appendRaw("event: ", 7)) return *this;
            if (!appendRaw(event.data, event.length)) return *this;
            if (!appendRaw("\n", 1)) return *this;
        }
        if (data.data == nullptr || data.length == 0) {
            if (!appendRaw("data: \n\n", 8)) return *this;
            return *this;
        }
        usize start = 0;
        for (;;) {
            usize end = start;
            while (end < data.length && data.data[end] != '\n') {
                ++end;
            }
            usize lineEnd = end;
            if (lineEnd > start && data.data[lineEnd - 1] == '\r') {
                --lineEnd;
            }
            if (!appendRaw("data: ", 6)) return *this;
            if (!appendRaw(data.data + start, lineEnd - start)) return *this;
            if (!appendRaw("\n", 1)) return *this;
            if (end >= data.length) {
                break;
            }
            start = end + 1;
            if (start == data.length) {
                break;
            }
        }
        if (!appendRaw("\n", 1)) return *this;
        return *this;
    }
    httpResponse& sseRetry(u32 milliseconds) noexcept {
        if (!sseMode_) {
            sseOpen();
        }
        char number[16];
        ftl::fmt::TextBuilder builder(number, sizeof(number));
        builder.AppendUint(static_cast<u64>(milliseconds));
        if (!appendRaw("retry: ", 7)) return *this;
        if (!appendRaw(builder.CStr(), builder.Length())) return *this;
        if (!appendRaw("\n\n", 2)) return *this;
        return *this;
    }
    httpResponse& sseComment(const char* comment) noexcept {
        if (!sseMode_) {
            sseOpen();
        }
        if (comment == nullptr) {
            return *this;
        }
        if (!appendRaw(": ", 2)) return *this;
        if (!appendRaw(comment, ftl::cstr::Len(comment))) return *this;
        if (!appendRaw("\n\n", 2)) return *this;
        return *this;
    }

    [[nodiscard]] u16 statusCode() const noexcept { return statusCode_; }
    [[nodiscard]] stringRef reason() const noexcept {
        if (reasonLength_ != 0) {
            return stringRef(reason_, reasonLength_);
        }
        return stringRef(reasonPhrase(statusCode_));
    }
    [[nodiscard]] usize headerCount() const noexcept { return headerCount_; }
    [[nodiscard]] const headerField& headerAt(usize index) const noexcept {
        return headers_[index];
    }
    [[nodiscard]] bool hasHeader(const char* name) const noexcept {
        if (name == nullptr) {
            return false;
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < headerCount_; ++i) {
            const headerField& field = headers_[i];
            if (static_cast<usize>(field.nameLength) == nameLength &&
                detail::equalsNoCase(field.name, field.nameLength, name,
                                     nameLength)) {
                return true;
            }
        }
        return false;
    }
    [[nodiscard]] stringRef headerValue(const char* name) const noexcept {
        if (name == nullptr) {
            return stringRef();
        }
        const usize nameLength = ftl::cstr::Len(name);
        for (usize i = 0; i < headerCount_; ++i) {
            const headerField& field = headers_[i];
            if (static_cast<usize>(field.nameLength) == nameLength &&
                detail::equalsNoCase(field.name, field.nameLength, name,
                                     nameLength)) {
                return stringRef(field.value, field.valueLength);
            }
        }
        return stringRef();
    }
    [[nodiscard]] const char* bodyData() const noexcept { return body_.data(); }
    [[nodiscard]] usize bodyLength() const noexcept { return body_.size(); }
    [[nodiscard]] stringRef bodyText() const noexcept {
        return stringRef(body_.data(), body_.size());
    }
    [[nodiscard]] bool hasBody() const noexcept { return hasBody_; }
    [[nodiscard]] bool isFile() const noexcept { return fileMode_; }
    [[nodiscard]] stringRef filePath() const noexcept {
        return stringRef(filePath_, filePathLength_);
    }
    [[nodiscard]] bool hasFileRootOverride() const noexcept {
        return hasRootOverride_;
    }
    [[nodiscard]] const char* fileRootOverride() const noexcept {
        return fileRootOverride_.c_str();
    }
    [[nodiscard]] const httpStaticOptions* fileOptions() const noexcept {
        return hasFileOptions_ ? &fileOptions_ : nullptr;
    }
    [[nodiscard]] bool isSse() const noexcept { return sseMode_; }
    [[nodiscard]] bool failed() const noexcept { return failed_; }
    [[nodiscard]] bool ok() const noexcept { return !failed_; }

    void clearBody() noexcept {
        body_.clear();
        fileMode_ = false;
        sseMode_ = false;
        hasBody_ = false;
        filePathLength_ = 0;
        hasFileOptions_ = false;
        hasRootOverride_ = false;
    }
    void markFailed() noexcept { failed_ = true; }

private:
    bool setBody(stringRef data) noexcept {
        body_.clear();
        if (data.length != 0) {
            if (data.data == nullptr || !body_.append(data.data, data.length)) {
                failed_ = true;
                return false;
            }
        }
        hasBody_ = true;
        fileMode_ = false;
        sseMode_ = false;
        hasFileOptions_ = false;
        return true;
    }
    bool appendRaw(const char* data, usize length) noexcept {
        if (length == 0) {
            return true;
        }
        if (data == nullptr || !body_.append(data, length)) {
            failed_ = true;
            return false;
        }
        return true;
    }
    void setDefaultHeader(const char* name, const char* value) noexcept {
        if (!hasHeader(name)) {
            (void)header(name, value);
        }
    }

    u16 statusCode_ = 200;
    char reason_[40] = {};
    usize reasonLength_ = 0;
    headerField headers_[kMaxResponseHeaders] = {};
    usize headerCount_ = 0;
    ftl::string body_;
    bool hasBody_ = false;
    bool fileMode_ = false;
    bool sseMode_ = false;
    bool failed_ = false;
    char filePath_[kMaxPathBytes] = {};
    usize filePathLength_ = 0;
    ftl::string fileRootOverride_;
    httpStaticOptions fileOptions_;
    bool hasRootOverride_ = false;
    bool hasFileOptions_ = false;
};

} // namespace ftl::http
