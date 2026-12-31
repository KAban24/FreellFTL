#pragma once

// QPACK (RFC 9204) header compression for HTTP/3: static table, prefix
// integers, string literals with Huffman decoding, dynamic table and
// encoder/decoder stream instructions.
// Freestanding-safe, no std/CRT.

#include "../types.hpp"
#include "../core/vector.hpp"
#include "../core/string.hpp"
#include "hpack.hpp"

namespace ftl::protocol::qpack {

inline constexpr usize qpackStaticTableCount = 99;
inline constexpr usize qpackEntryOverhead = 32;
inline constexpr usize qpackMaxStringLength = 65536;
inline constexpr usize qpackMaxFields = 128;
inline constexpr u64 qpackMaxDynamicTableCapacity = 1024u * 1024u;
inline constexpr usize qpackMaxInstructionBuffer = 1024u * 1024u;
inline constexpr u64 qpackMaxInstructionCount = 1048576;

struct qpackStaticEntry {
    const char* name;
    const char* value;
};

inline constexpr qpackStaticEntry qpackStaticTable[qpackStaticTableCount] = {
    {":authority", ""},
    {":path", "/"},
    {"age", "0"},
    {"content-disposition", ""},
    {"content-length", "0"},
    {"cookie", ""},
    {"date", ""},
    {"etag", ""},
    {"if-modified-since", ""},
    {"if-none-match", ""},
    {"last-modified", ""},
    {"link", ""},
    {"location", ""},
    {"referer", ""},
    {"set-cookie", ""},
    {":method", "CONNECT"},
    {":method", "DELETE"},
    {":method", "GET"},
    {":method", "HEAD"},
    {":method", "OPTIONS"},
    {":method", "POST"},
    {":method", "PUT"},
    {":scheme", "http"},
    {":scheme", "https"},
    {":status", "103"},
    {":status", "200"},
    {":status", "304"},
    {":status", "404"},
    {":status", "503"},
    {"accept", "*/*"},
    {"accept", "application/dns-message"},
    {"accept-encoding", "gzip, deflate, br"},
    {"accept-ranges", "bytes"},
    {"access-control-allow-headers", "cache-control"},
    {"access-control-allow-headers", "content-type"},
    {"access-control-allow-origin", "*"},
    {"cache-control", "max-age=0"},
    {"cache-control", "max-age=2592000"},
    {"cache-control", "max-age=604800"},
    {"cache-control", "no-cache"},
    {"cache-control", "no-store"},
    {"cache-control", "public, max-age=31536000"},
    {"content-encoding", "br"},
    {"content-encoding", "gzip"},
    {"content-type", "application/dns-message"},
    {"content-type", "application/javascript"},
    {"content-type", "application/json"},
    {"content-type", "application/x-www-form-urlencoded"},
    {"content-type", "image/gif"},
    {"content-type", "image/jpeg"},
    {"content-type", "image/png"},
    {"content-type", "text/css"},
    {"content-type", "text/html; charset=utf-8"},
    {"content-type", "text/plain"},
    {"content-type", "text/plain;charset=utf-8"},
    {"range", "bytes=0-"},
    {"strict-transport-security", "max-age=31536000"},
    {"strict-transport-security", "max-age=31536000; includesubdomains"},
    {"strict-transport-security",
     "max-age=31536000; includesubdomains; preload"},
    {"vary", "accept-encoding"},
    {"vary", "origin"},
    {"x-content-type-options", "nosniff"},
    {"x-xss-protection", "1; mode=block"},
    {":status", "100"},
    {":status", "204"},
    {":status", "206"},
    {":status", "302"},
    {":status", "400"},
    {":status", "403"},
    {":status", "421"},
    {":status", "425"},
    {":status", "500"},
    {"accept-language", ""},
    {"access-control-allow-credentials", "FALSE"},
    {"access-control-allow-credentials", "TRUE"},
    {"access-control-allow-headers", "*"},
    {"access-control-allow-methods", "get"},
    {"access-control-allow-methods", "get, post, options"},
    {"access-control-allow-methods", "options"},
    {"access-control-expose-headers", "content-length"},
    {"access-control-request-headers", "content-type"},
    {"access-control-request-method", "get"},
    {"access-control-request-method", "post"},
    {"alt-svc", "clear"},
    {"authorization", ""},
    {"content-security-policy",
     "script-src 'self'; object-src 'none'; base-uri 'none'"},
    {"early-data", "1"},
    {"expect-ct", ""},
    {"forwarded", ""},
    {"if-range", ""},
    {"origin", ""},
    {"purpose", "prefetch"},
    {"server", ""},
    {"timing-allow-origin", "*"},
    {"upgrade-insecure-requests", "1"},
    {"user-agent", ""},
    {"x-forwarded-for", ""},
    {"x-frame-options", "deny"},
    {"x-frame-options", "sameorigin"},
};

struct qpackField {
    ftl::string name;
    ftl::string value;
};

inline usize qpackTextLength(const char* text) noexcept {
    if (text == nullptr) {
        return 0;
    }
    usize length = 0;
    while (text[length] != '\0') {
        ++length;
    }
    return length;
}

inline bool qpackBytesEqual(const char* a, usize aLength, const char* b,
                            usize bLength) noexcept {
    if (aLength != bLength) {
        return false;
    }
    for (usize i = 0; i < aLength; ++i) {
        if (a[i] != b[i]) {
            return false;
        }
    }
    return true;
}

inline bool qpackFindStaticExact(const char* name, usize nameLength,
                                 const char* value,
                                 usize valueLength) noexcept {
    for (usize i = 0; i < qpackStaticTableCount; ++i) {
        const qpackStaticEntry& entry = qpackStaticTable[i];
        if (entry.name == nullptr || entry.value == nullptr) {
            continue;
        }
        if (qpackBytesEqual(entry.name, qpackTextLength(entry.name), name,
                            nameLength) &&
            qpackBytesEqual(entry.value, qpackTextLength(entry.value), value,
                            valueLength)) {
            return true;
        }
    }
    return false;
}

inline bool qpackLookupStaticExact(const char* name, usize nameLength,
                                   const char* value, usize valueLength,
                                   usize* indexOut) noexcept {
    for (usize i = 0; i < qpackStaticTableCount; ++i) {
        const qpackStaticEntry& entry = qpackStaticTable[i];
        if (entry.name == nullptr || entry.value == nullptr) {
            continue;
        }
        if (qpackBytesEqual(entry.name, qpackTextLength(entry.name), name,
                            nameLength) &&
            qpackBytesEqual(entry.value, qpackTextLength(entry.value), value,
                            valueLength)) {
            if (indexOut != nullptr) {
                *indexOut = i;
            }
            return true;
        }
    }
    return false;
}

inline bool qpackLookupStaticName(const char* name, usize nameLength,
                                  usize* indexOut) noexcept {
    for (usize i = 0; i < qpackStaticTableCount; ++i) {
        const qpackStaticEntry& entry = qpackStaticTable[i];
        if (entry.name == nullptr) {
            continue;
        }
        if (qpackBytesEqual(entry.name, qpackTextLength(entry.name), name,
                            nameLength)) {
            if (indexOut != nullptr) {
                *indexOut = i;
            }
            return true;
        }
    }
    return false;
}

inline bool qpackAppendByte(ftl::vector<u8>& out, u8 value) noexcept {
    return out.push_back(value);
}

inline bool qpackAppendBytes(ftl::vector<u8>& out, const u8* data,
                             usize length) noexcept {
    const usize oldSize = out.size();
    if (length > static_cast<usize>(-1) - oldSize) {
        return false;
    }
    if (!out.resize(oldSize + length)) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        out.data()[oldSize + i] = data[i];
    }
    return true;
}

inline bool qpackWritePrefixedInt(ftl::vector<u8>& out, u8 pattern,
                                  u8 prefixBits, u64 value) noexcept {
    if (prefixBits == 0 || prefixBits > 8) {
        return false;
    }
    const u64 maxPrefix = (1ull << prefixBits) - 1ull;
    const u8 mask = static_cast<u8>((1u << prefixBits) - 1u);
    const u8 high = static_cast<u8>(pattern & static_cast<u8>(~mask));
    if (value < maxPrefix) {
        return qpackAppendByte(out,
                               static_cast<u8>(high | static_cast<u8>(value)));
    }
    if (!qpackAppendByte(out, static_cast<u8>(high | mask))) {
        return false;
    }
    u64 remaining = value - maxPrefix;
    while (remaining >= 128ull) {
        if (!qpackAppendByte(
                out, static_cast<u8>((remaining & 0x7Full) | 0x80u))) {
            return false;
        }
        remaining >>= 7u;
    }
    return qpackAppendByte(out, static_cast<u8>(remaining));
}

inline bool qpackReadPrefixedInt(const u8* data, usize length, usize* offset,
                                 u8 prefixBits, u64* value) noexcept {
    if (data == nullptr || offset == nullptr || value == nullptr ||
        prefixBits == 0 || prefixBits > 8 || *offset >= length) {
        return false;
    }
    const u64 maxPrefix = (1ull << prefixBits) - 1ull;
    const u8 mask = static_cast<u8>(maxPrefix);
    u64 result = static_cast<u64>(data[*offset] & mask);
    ++(*offset);
    if (result < maxPrefix) {
        *value = result;
        return true;
    }
    u32 shift = 0;
    for (;;) {
        if (*offset >= length || shift >= 63u) {
            return false;
        }
        const u8 byte = data[*offset];
        ++(*offset);
        const u64 chunk = static_cast<u64>(byte & 0x7Fu);
        if (shift == 63u && (chunk > 1u || (chunk == 1u))) {
            return false;
        }
        const u64 shifted = chunk << shift;
        if (shift >= 64u - 7u && (shifted >> shift) != chunk) {
            return false;
        }
        if (result > static_cast<u64>(-1) - shifted) {
            return false;
        }
        result += shifted;
        if ((byte & 0x80u) == 0u) {
            break;
        }
        shift += 7u;
    }
    *value = result;
    return true;
}

inline int qpackReadStringAt(const u8* data, usize length, usize* offset,
                             ftl::string* out,
                             usize maxLength = qpackMaxStringLength) noexcept {
    if (data == nullptr || offset == nullptr || out == nullptr ||
        *offset >= length) {
        return 0;
    }
    const usize start = *offset;
    const bool huffman = (data[start] & 0x80u) != 0u;
    u64 stringLength = 0;
    usize cursor = start;
    if (!qpackReadPrefixedInt(data, length, &cursor, 7, &stringLength)) {
        return (data[start] & 0x7Fu) == 0x7Fu && cursor >= length ? 0 : -1;
    }
    if (stringLength > maxLength) {
        return -1;
    }
    const usize size = static_cast<usize>(stringLength);
    if (size > length - cursor) {
        return 0;
    }
    if (huffman) {
        const hpackError error =
            hpackDetail::hpackHuffmanDecode(data + cursor, size, out,
                                            maxLength);
        if (error != hpackError::none) {
            return -1;
        }
    } else if (size != 0) {
        if (!out->append(reinterpret_cast<const char*>(data + cursor), size)) {
            return -1;
        }
    }
    *offset = cursor + size;
    return 1;
}

inline bool qpackWriteString(ftl::vector<u8>& out, const char* data,
                             usize length) noexcept {
    if (!qpackWritePrefixedInt(out, 0, 7, static_cast<u64>(length))) {
        return false;
    }
    if (length == 0) {
        return true;
    }
    return qpackAppendBytes(out, reinterpret_cast<const u8*>(data), length);
}

struct qpackDynamicEntry {
    ftl::string name;
    ftl::string value;
};

class qpackDynamicTable {
public:
    ftl::vector<qpackDynamicEntry> entries;
    u64 insertCount = 0;
    u64 droppedCount = 0;
    u64 maxCapacity = 0;
    u64 currentSize = 0;

    void reset() noexcept {
        entries.clear();
        insertCount = 0;
        droppedCount = 0;
        maxCapacity = 0;
        currentSize = 0;
    }

    static u64 entrySize(const ftl::string& name,
                         const ftl::string& value) noexcept {
        return static_cast<u64>(name.size()) +
               static_cast<u64>(value.size()) +
               static_cast<u64>(qpackEntryOverhead);
    }

    void evict() noexcept {
        while (currentSize > maxCapacity && entries.size() != 0) {
            const qpackDynamicEntry& oldest = entries[0];
            const u64 size = entrySize(oldest.name, oldest.value);
            currentSize = currentSize >= size ? currentSize - size : 0;
            (void)entries.erase(0);
            ++droppedCount;
        }
    }

    bool setCapacity(u64 capacity) noexcept {
        if (capacity > (1ull << 30)) {
            return false;
        }
        maxCapacity = capacity;
        evict();
        return currentSize <= maxCapacity;
    }

    bool insert(const char* name, usize nameLength, const char* value,
                usize valueLength) noexcept {
        const u64 size =
            static_cast<u64>(nameLength) + static_cast<u64>(valueLength) +
            static_cast<u64>(qpackEntryOverhead);
        if (size > maxCapacity) {
            return false;
        }
        evict();
        while (currentSize + size > maxCapacity && entries.size() != 0) {
            const qpackDynamicEntry& oldest = entries[0];
            const u64 oldestSize = entrySize(oldest.name, oldest.value);
            currentSize =
                currentSize >= oldestSize ? currentSize - oldestSize : 0;
            (void)entries.erase(0);
            ++droppedCount;
        }
        if (currentSize + size > maxCapacity) {
            return false;
        }
        qpackDynamicEntry entry;
        if (!entry.name.append(name, nameLength)) {
            return false;
        }
        if (!entry.value.append(value, valueLength)) {
            return false;
        }
        if (!entries.push_back(static_cast<qpackDynamicEntry&&>(entry))) {
            return false;
        }
        currentSize += size;
        ++insertCount;
        return true;
    }

    bool insertStrings(const ftl::string& name,
                       const ftl::string& value) noexcept {
        return insert(name.c_str(), name.size(), value.c_str(), value.size());
    }

    const qpackDynamicEntry* lookupAbsolute(u64 absoluteIndex) const noexcept {
        if (absoluteIndex < droppedCount || absoluteIndex >= insertCount) {
            return nullptr;
        }
        const u64 index = absoluteIndex - droppedCount;
        if (index >= entries.size()) {
            return nullptr;
        }
        return &entries[static_cast<usize>(index)];
    }

    const qpackDynamicEntry* lookupRelative(u64 base,
                                            u64 relativeIndex) const noexcept {
        if (base <= relativeIndex) {
            return nullptr;
        }
        return lookupAbsolute(base - 1u - relativeIndex);
    }
};

inline bool qpackLowercaseEquals(const char* a, usize aLength,
                                 const char* b) noexcept {
    const usize bLength = qpackTextLength(b);
    if (aLength != bLength) {
        return false;
    }
    for (usize i = 0; i < aLength; ++i) {
        char ca = a[i];
        char cb = b[i];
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

class qpackDecoder {
public:
    qpackDynamicTable table;
    u64 decoderMaxCapacity = 0;
    ftl::vector<u8> instructionBuffer;
    usize instructionPosition = 0;
    u64 instructionCount = 0;
    ftl::vector<u8> decoderOutput;
    bool failed = false;

    void reset() noexcept {
        table.reset();
        decoderMaxCapacity = 0;
        instructionBuffer.clear();
        instructionPosition = 0;
        instructionCount = 0;
        decoderOutput.clear();
        failed = false;
    }

    bool setMaxTableCapacity(u64 capacity) noexcept {
        if (capacity > qpackMaxDynamicTableCapacity) {
            return false;
        }
        decoderMaxCapacity = capacity;
        return table.setCapacity(capacity);
    }

    void appendDecoderInstruction(const u8* data, usize length) noexcept {
        if (data == nullptr || length == 0) {
            return;
        }
        (void)qpackAppendBytes(decoderOutput, data, length);
    }

    void drainDecoderOutput(ftl::vector<u8>& out) noexcept {
        if (decoderOutput.size() == 0) {
            return;
        }
        (void)qpackAppendBytes(out, decoderOutput.data(),
                              decoderOutput.size());
        decoderOutput.clear();
    }

    bool onEncoderData(const u8* data, usize length) noexcept {
        if (failed) {
            return false;
        }
        if (data == nullptr && length != 0) {
            failed = true;
            return false;
        }
        if (length > qpackMaxInstructionBuffer ||
            instructionBuffer.size() >
                qpackMaxInstructionBuffer - length) {
            failed = true;
            return false;
        }
        if (length != 0 &&
            !qpackAppendBytes(instructionBuffer, data, length)) {
            failed = true;
            return false;
        }
        while (instructionPosition < instructionBuffer.size()) {
            usize consumed = 0;
            const int status = parseInstruction(
                instructionBuffer.data() + instructionPosition,
                instructionBuffer.size() - instructionPosition, &consumed);
            if (status == 0) {
                break;
            }
            if (status < 0) {
                failed = true;
                return false;
            }
            instructionPosition += consumed;
            instructionCount++;
            if (instructionCount > qpackMaxInstructionCount) {
                failed = true;
                return false;
            }
        }
        if (instructionPosition > 0 &&
            instructionPosition >= instructionBuffer.size()) {
            instructionBuffer.clear();
            instructionPosition = 0;
        } else if (instructionPosition > 4096) {
            ftl::vector<u8> compact;
            const usize remaining =
                instructionBuffer.size() - instructionPosition;
            if (!qpackAppendBytes(compact,
                                  instructionBuffer.data() +
                                      instructionPosition,
                                  remaining)) {
                failed = true;
                return false;
            }
            instructionBuffer = static_cast<ftl::vector<u8>&&>(compact);
            instructionPosition = 0;
        }
        return true;
    }

    bool decodeFieldSection(const u8* data, usize length,
                            ftl::vector<qpackField>& fields,
                            u64 streamId = 0,
                            bool acknowledge = false) noexcept {
        fields.clear();
        if (data == nullptr || length == 0) {
            return false;
        }
        usize position = 0;
        u64 encodedInsertCount = 0;
        if (!qpackReadPrefixedInt(data, length, &position, 8,
                                  &encodedInsertCount)) {
            return false;
        }
        u64 requiredInsertCount = 0;
        if (encodedInsertCount != 0) {
            const u64 maxEntries = table.maxCapacity / 32u;
            if (maxEntries == 0) {
                return false;
            }
            const u64 fullRange = 2u * maxEntries;
            if (encodedInsertCount > fullRange) {
                return false;
            }
            const u64 maxValue = table.insertCount + maxEntries;
            const u64 maxWrapped = (maxValue / fullRange) * fullRange;
            requiredInsertCount = maxWrapped + encodedInsertCount - 1u;
            if (requiredInsertCount > maxValue) {
                if (requiredInsertCount < fullRange) {
                    return false;
                }
                requiredInsertCount -= fullRange;
            }
            if (requiredInsertCount == 0 ||
                requiredInsertCount > table.insertCount) {
                return false;
            }
        }
        if (position >= length) {
            return false;
        }
        const bool sign = (data[position] & 0x80u) != 0u;
        u64 deltaBase = 0;
        if (!qpackReadPrefixedInt(data, length, &position, 7, &deltaBase)) {
            return false;
        }
        u64 base = 0;
        if (sign) {
            if (requiredInsertCount <= deltaBase) {
                return false;
            }
            base = requiredInsertCount - deltaBase - 1u;
        } else {
            if (requiredInsertCount >
                static_cast<u64>(-1) - deltaBase) {
                return false;
            }
            base = requiredInsertCount + deltaBase;
        }
        if (base > table.insertCount) {
            return false;
        }
        while (position < length) {
            qpackField field;
            const u8 first = data[position];
            if ((first & 0x80u) != 0u) {
                const bool isStatic = (first & 0x40u) != 0u;
                u64 index = 0;
                if (!qpackReadPrefixedInt(data, length, &position, 6,
                                          &index)) {
                    return false;
                }
                if (isStatic) {
                    if (index >= qpackStaticTableCount) {
                        return false;
                    }
                    const qpackStaticEntry& entry =
                        qpackStaticTable[static_cast<usize>(index)];
                    if (!field.name.append(entry.name) ||
                        !field.value.append(entry.value)) {
                        return false;
                    }
                } else {
                    const qpackDynamicEntry* entry =
                        table.lookupRelative(base, index);
                    if (entry == nullptr ||
                        !field.name.append(entry->name) ||
                        !field.value.append(entry->value)) {
                        return false;
                    }
                }
            } else if ((first & 0xF0u) == 0x10u) {
                u64 index = 0;
                if (!qpackReadPrefixedInt(data, length, &position, 4,
                                          &index)) {
                    return false;
                }
                if (base > static_cast<u64>(-1) - index) {
                    return false;
                }
                const qpackDynamicEntry* entry =
                    table.lookupAbsolute(base + index);
                if (entry == nullptr || !field.name.append(entry->name) ||
                    !field.value.append(entry->value)) {
                    return false;
                }
            } else if ((first & 0xC0u) == 0x40u) {
                const bool isStatic = (first & 0x10u) != 0u;
                u64 index = 0;
                if (!qpackReadPrefixedInt(data, length, &position, 4,
                                          &index)) {
                    return false;
                }
                if (isStatic) {
                    if (index >= qpackStaticTableCount) {
                        return false;
                    }
                    if (!field.name.append(
                            qpackStaticTable[static_cast<usize>(index)]
                                .name)) {
                        return false;
                    }
                } else {
                    const qpackDynamicEntry* entry =
                        table.lookupRelative(base, index);
                    if (entry == nullptr ||
                        !field.name.append(entry->name)) {
                        return false;
                    }
                }
                const int status =
                    qpackReadStringAt(data, length, &position, &field.value);
                if (status <= 0) {
                    return false;
                }
            } else if ((first & 0xE0u) == 0x20u) {
                const bool huffman = (first & 0x08u) != 0u;
                u64 nameLength = 0;
                if (!qpackReadPrefixedInt(data, length, &position, 3,
                                          &nameLength) ||
                    nameLength > qpackMaxStringLength) {
                    return false;
                }
                const usize size = static_cast<usize>(nameLength);
                if (size > length - position) {
                    return false;
                }
                if (huffman) {
                    if (hpackDetail::hpackHuffmanDecode(
                            data + position, size, &field.name,
                            qpackMaxStringLength) !=
                        hpackError::none) {
                        return false;
                    }
                } else if (size != 0 &&
                           !field.name.append(
                               reinterpret_cast<const char*>(data + position),
                               size)) {
                    return false;
                }
                position += size;
                const int status =
                    qpackReadStringAt(data, length, &position, &field.value);
                if (status <= 0) {
                    return false;
                }
            } else if ((first & 0xF0u) == 0x00u) {
                u64 index = 0;
                if (!qpackReadPrefixedInt(data, length, &position, 3,
                                          &index)) {
                    return false;
                }
                if (base > static_cast<u64>(-1) - index) {
                    return false;
                }
                const qpackDynamicEntry* entry =
                    table.lookupAbsolute(base + index);
                if (entry == nullptr ||
                    !field.name.append(entry->name)) {
                    return false;
                }
                const int status =
                    qpackReadStringAt(data, length, &position, &field.value);
                if (status <= 0) {
                    return false;
                }
            } else {
                return false;
            }
            if (!fields.push_back(static_cast<qpackField&&>(field))) {
                return false;
            }
            if (fields.size() > qpackMaxFields) {
                return false;
            }
        }
        if (acknowledge && requiredInsertCount != 0) {
            (void)qpackWritePrefixedInt(decoderOutput, 0x80u, 7, streamId);
        }
        return position == length;
    }

private:
    int parseInstruction(const u8* data, usize length,
                         usize* consumedOut) noexcept {
        if (length == 0 || consumedOut == nullptr) {
            return 0;
        }
        *consumedOut = 0;
        const u8 first = data[0];
        if ((first & 0x80u) != 0u) {
            const bool isStatic = (first & 0x40u) != 0u;
            usize position = 0;
            u64 index = 0;
            if (!qpackReadPrefixedInt(data, length, &position, 6, &index)) {
                return (first & 0x3Fu) == 0x3Fu && position >= length ? 0 : -1;
            }
            ftl::string value;
            const int stringStatus =
                qpackReadStringAt(data, length, &position, &value);
            if (stringStatus == 0) {
                return 0;
            }
            if (stringStatus < 0) {
                return -1;
            }
            ftl::string name;
            if (isStatic) {
                if (index >= qpackStaticTableCount) {
                    return -1;
                }
                if (!name.append(
                        qpackStaticTable[static_cast<usize>(index)].name)) {
                    return -1;
                }
            } else {
                const qpackDynamicEntry* entry =
                    table.lookupRelative(table.insertCount, index);
                if (entry == nullptr || !name.append(entry->name)) {
                    return -1;
                }
            }
            if (!table.insertStrings(name, value)) {
                return -1;
            }
            *consumedOut = position;
            return 1;
        }
        if ((first & 0xC0u) == 0x40u) {
            const bool huffman = (first & 0x20u) != 0u;
            usize position = 0;
            u64 nameLength = 0;
            if (!qpackReadPrefixedInt(data, length, &position, 5,
                                      &nameLength)) {
                return (first & 0x1Fu) == 0x1Fu && position >= length ? 0 : -1;
            }
            if (nameLength > qpackMaxStringLength) {
                return -1;
            }
            const usize size = static_cast<usize>(nameLength);
            if (size > length - position) {
                return 0;
            }
            ftl::string name;
            if (huffman) {
                if (hpackDetail::hpackHuffmanDecode(
                        data + position, size, &name,
                        qpackMaxStringLength) !=
                    hpackError::none) {
                    return -1;
                }
            } else if (size != 0 &&
                       !name.append(
                           reinterpret_cast<const char*>(data + position),
                           size)) {
                return -1;
            }
            position += size;
            ftl::string value;
            const int stringStatus =
                qpackReadStringAt(data, length, &position, &value);
            if (stringStatus == 0) {
                return 0;
            }
            if (stringStatus < 0) {
                return -1;
            }
            if (!table.insertStrings(name, value)) {
                return -1;
            }
            *consumedOut = position;
            return 1;
        }
        if ((first & 0xE0u) == 0x20u) {
            usize position = 0;
            u64 capacity = 0;
            if (!qpackReadPrefixedInt(data, length, &position, 5,
                                      &capacity)) {
                return (first & 0x1Fu) == 0x1Fu && position >= length ? 0 : -1;
            }
            if (capacity > decoderMaxCapacity ||
                capacity > qpackMaxDynamicTableCapacity ||
                !table.setCapacity(capacity)) {
                return -1;
            }
            *consumedOut = position;
            return 1;
        }
        if ((first & 0xE0u) == 0x00u) {
            usize position = 0;
            u64 index = 0;
            if (!qpackReadPrefixedInt(data, length, &position, 5, &index)) {
                return (first & 0x1Fu) == 0x1Fu && position >= length ? 0 : -1;
            }
            const qpackDynamicEntry* entry =
                table.lookupRelative(table.insertCount, index);
            if (entry == nullptr) {
                return -1;
            }
            ftl::string name;
            ftl::string value;
            if (!name.append(entry->name) || !value.append(entry->value)) {
                return -1;
            }
            if (!table.insertStrings(name, value)) {
                return -1;
            }
            *consumedOut = position;
            return 1;
        }
        return -1;
    }
};

class qpackEncoder {
public:
    ftl::vector<u8> decoderBuffer;
    usize decoderPosition = 0;
    bool failed = false;

    void reset() noexcept {
        decoderBuffer.clear();
        decoderPosition = 0;
        failed = false;
    }

    bool encodeFieldSection(const ftl::vector<qpackField>& fields,
                            ftl::vector<u8>& out) noexcept {
        if (!qpackAppendByte(out, 0) || !qpackAppendByte(out, 0)) {
            return false;
        }
        for (usize i = 0; i < fields.size(); ++i) {
            const qpackField& field = fields[i];
            usize index = 0;
            if (qpackLookupStaticExact(field.name.c_str(), field.name.size(),
                                       field.value.c_str(),
                                       field.value.size(), &index)) {
                if (!qpackWritePrefixedInt(out, 0xC0u, 6,
                                           static_cast<u64>(index))) {
                    return false;
                }
                continue;
            }
            if (qpackLookupStaticName(field.name.c_str(), field.name.size(),
                                      &index)) {
                if (!qpackWritePrefixedInt(out, 0x50u, 4,
                                           static_cast<u64>(index)) ||
                    !qpackWriteString(out, field.value.c_str(),
                                      field.value.size())) {
                    return false;
                }
                continue;
            }
            if (!qpackWritePrefixedInt(out, 0x20u, 3,
                                       static_cast<u64>(field.name.size())) ||
                !qpackAppendBytes(out,
                                  reinterpret_cast<const u8*>(
                                      field.name.c_str()),
                                  field.name.size()) ||
                !qpackWriteString(out, field.value.c_str(),
                                  field.value.size())) {
                return false;
            }
        }
        return true;
    }

    bool onDecoderData(const u8* data, usize length) noexcept {
        if (failed) {
            return false;
        }
        if (data == nullptr && length != 0) {
            failed = true;
            return false;
        }
        if (length == 0) {
            return true;
        }
        if (length > qpackMaxInstructionBuffer ||
            decoderBuffer.size() > qpackMaxInstructionBuffer - length) {
            failed = true;
            return false;
        }
        if (!qpackAppendBytes(decoderBuffer, data, length)) {
            failed = true;
            return false;
        }
        while (decoderPosition < decoderBuffer.size()) {
            const u8 first = decoderBuffer[decoderPosition];
            const u8 prefixBits = (first & 0x80u) != 0u
                                      ? 7u
                                      : ((first & 0x40u) != 0u ? 6u : 6u);
            usize probe = decoderPosition;
            u64 value = 0;
            if (!qpackReadPrefixedInt(decoderBuffer.data(),
                                      decoderBuffer.size(), &probe,
                                      prefixBits, &value)) {
                if ((first & static_cast<u8>((1u << prefixBits) - 1u)) ==
                        static_cast<u8>((1u << prefixBits) - 1u) &&
                    probe >= decoderBuffer.size()) {
                    break;
                }
                failed = true;
                return false;
            }
            decoderPosition = probe;
        }
        if (decoderPosition == decoderBuffer.size()) {
            decoderBuffer.clear();
            decoderPosition = 0;
        }
        return true;
    }
};

} // namespace ftl::protocol::qpack
