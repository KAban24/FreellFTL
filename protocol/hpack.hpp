#pragma once

// HPACK header compression (RFC 7541) and HTTP/2 header-list validation.
// Freestanding-safe: only FTL core containers and base types are used.

#include "../types.hpp"
#include "../core/vector.hpp"
#include "../core/string.hpp"

namespace ftl::protocol {

inline constexpr usize hpackStaticTableCount = 61;
inline constexpr u32 hpackDefaultTableSize = 4096;
inline constexpr usize hpackEntryOverhead = 32;
inline constexpr usize hpackMaxFieldStringLength = 16u * 1024u * 1024u;
inline constexpr usize hpackMaxFieldCount = 65536u;

enum class hpackError : u8 {
    none = 0,
    truncated,
    integerOverflow,
    invalidIndex,
    invalidHuffman,
    invalidLength,
    tableSizeUpdateNotAtStart,
    tableSizeTooLarge,
    headerListTooLarge,
    invalidHeaderName,
    uppercaseHeaderName,
    invalidHeaderValue,
    invalidPseudoHeader,
    duplicatePseudoHeader,
    pseudoAfterRegular,
    missingPseudoHeader,
    invalidStatus,
    connectionSpecificHeader,
    outOfMemory
};

inline constexpr const char* hpackErrorName(hpackError error) noexcept {
    switch (error) {
        case hpackError::none: return "none";
        case hpackError::truncated: return "truncated";
        case hpackError::integerOverflow: return "integer_overflow";
        case hpackError::invalidIndex: return "invalid_index";
        case hpackError::invalidHuffman: return "invalid_huffman";
        case hpackError::invalidLength: return "invalid_length";
        case hpackError::tableSizeUpdateNotAtStart:
            return "table_size_update_not_at_start";
        case hpackError::tableSizeTooLarge: return "table_size_too_large";
        case hpackError::headerListTooLarge: return "header_list_too_large";
        case hpackError::invalidHeaderName: return "invalid_header_name";
        case hpackError::uppercaseHeaderName: return "uppercase_header_name";
        case hpackError::invalidHeaderValue: return "invalid_header_value";
        case hpackError::invalidPseudoHeader: return "invalid_pseudo_header";
        case hpackError::duplicatePseudoHeader: return "duplicate_pseudo_header";
        case hpackError::pseudoAfterRegular: return "pseudo_after_regular";
        case hpackError::missingPseudoHeader: return "missing_pseudo_header";
        case hpackError::invalidStatus: return "invalid_status";
        case hpackError::connectionSpecificHeader:
            return "connection_specific_header";
        case hpackError::outOfMemory: return "out_of_memory";
    }
    return "unknown";
}

struct hpackField {
    ftl::string name;
    ftl::string value;
    bool sensitive = false;
};

struct hpackFieldView {
    const char* name = nullptr;
    usize nameLength = 0;
    const char* value = nullptr;
    usize valueLength = 0;
    bool sensitive = false;
};

enum class hpackRepresentation : u8 {
    indexed = 0,
    literalIncremental,
    literalWithoutIndexing,
    literalNeverIndexed
};

namespace hpackDetail {

inline constexpr u16 hpackTextLength(const char* text) noexcept {
    u16 length = 0;
    if (text != nullptr) {
        while (text[length] != '\0') {
            ++length;
        }
    }
    return length;
}

struct hpackStaticEntry {
    const char* name;
    const char* value;
};

inline constexpr hpackStaticEntry hpackStaticTable[hpackStaticTableCount] = {
    {":authority", ""},
    {":method", "GET"},
    {":method", "POST"},
    {":path", "/"},
    {":path", "/index.html"},
    {":scheme", "http"},
    {":scheme", "https"},
    {":status", "200"},
    {":status", "204"},
    {":status", "206"},
    {":status", "304"},
    {":status", "400"},
    {":status", "404"},
    {":status", "500"},
    {"accept-charset", ""},
    {"accept-encoding", "gzip, deflate"},
    {"accept-language", ""},
    {"accept-ranges", ""},
    {"accept", ""},
    {"access-control-allow-origin", ""},
    {"age", ""},
    {"allow", ""},
    {"authorization", ""},
    {"cache-control", ""},
    {"content-disposition", ""},
    {"content-encoding", ""},
    {"content-language", ""},
    {"content-length", ""},
    {"content-location", ""},
    {"content-range", ""},
    {"content-type", ""},
    {"cookie", ""},
    {"date", ""},
    {"etag", ""},
    {"expect", ""},
    {"expires", ""},
    {"from", ""},
    {"host", ""},
    {"if-match", ""},
    {"if-modified-since", ""},
    {"if-none-match", ""},
    {"if-range", ""},
    {"if-unmodified-since", ""},
    {"last-modified", ""},
    {"link", ""},
    {"location", ""},
    {"max-forwards", ""},
    {"proxy-authenticate", ""},
    {"proxy-authorization", ""},
    {"range", ""},
    {"referer", ""},
    {"refresh", ""},
    {"retry-after", ""},
    {"server", ""},
    {"set-cookie", ""},
    {"strict-transport-security", ""},
    {"transfer-encoding", ""},
    {"user-agent", ""},
    {"vary", ""},
    {"via", ""},
    {"www-authenticate", ""}
};

inline constexpr u32 hpackHuffmanCodes[257] = {
    0x1ff8u, 0x7fffd8u, 0xfffffe2u, 0xfffffe3u, 0xfffffe4u, 0xfffffe5u, 0xfffffe6u, 0xfffffe7u,
    0xfffffe8u, 0xffffeau, 0x3ffffffcu, 0xfffffe9u, 0xfffffeau, 0x3ffffffdu, 0xfffffebu, 0xfffffecu,
    0xfffffedu, 0xfffffeeu, 0xfffffefu, 0xffffff0u, 0xffffff1u, 0xffffff2u, 0x3ffffffeu, 0xffffff3u,
    0xffffff4u, 0xffffff5u, 0xffffff6u, 0xffffff7u, 0xffffff8u, 0xffffff9u, 0xffffffau, 0xffffffbu,
    0x14u, 0x3f8u, 0x3f9u, 0xffau, 0x1ff9u, 0x15u, 0xf8u, 0x7fau,
    0x3fau, 0x3fbu, 0xf9u, 0x7fbu, 0xfau, 0x16u, 0x17u, 0x18u,
    0x0u, 0x1u, 0x2u, 0x19u, 0x1au, 0x1bu, 0x1cu, 0x1du,
    0x1eu, 0x1fu, 0x5cu, 0xfbu, 0x7ffcu, 0x20u, 0xffbu, 0x3fcu,
    0x1ffau, 0x21u, 0x5du, 0x5eu, 0x5fu, 0x60u, 0x61u, 0x62u,
    0x63u, 0x64u, 0x65u, 0x66u, 0x67u, 0x68u, 0x69u, 0x6au,
    0x6bu, 0x6cu, 0x6du, 0x6eu, 0x6fu, 0x70u, 0x71u, 0x72u,
    0xfcu, 0x73u, 0xfdu, 0x1ffbu, 0x7fff0u, 0x1ffcu, 0x3ffcu, 0x22u,
    0x7ffdu, 0x3u, 0x23u, 0x4u, 0x24u, 0x5u, 0x25u, 0x26u,
    0x27u, 0x6u, 0x74u, 0x75u, 0x28u, 0x29u, 0x2au, 0x7u,
    0x2bu, 0x76u, 0x2cu, 0x8u, 0x9u, 0x2du, 0x77u, 0x78u,
    0x79u, 0x7au, 0x7bu, 0x7ffeu, 0x7fcu, 0x3ffdu, 0x1ffdu, 0xffffffcu,
    0xfffe6u, 0x3fffd2u, 0xfffe7u, 0xfffe8u, 0x3fffd3u, 0x3fffd4u, 0x3fffd5u, 0x7fffd9u,
    0x3fffd6u, 0x7fffdau, 0x7fffdbu, 0x7fffdcu, 0x7fffddu, 0x7fffdeu, 0xffffebu, 0x7fffdfu,
    0xffffecu, 0xffffedu, 0x3fffd7u, 0x7fffe0u, 0xffffeeu, 0x7fffe1u, 0x7fffe2u, 0x7fffe3u,
    0x7fffe4u, 0x1fffdcu, 0x3fffd8u, 0x7fffe5u, 0x3fffd9u, 0x7fffe6u, 0x7fffe7u, 0xffffefu,
    0x3fffdau, 0x1fffddu, 0xfffe9u, 0x3fffdbu, 0x3fffdcu, 0x7fffe8u, 0x7fffe9u, 0x1fffdeu,
    0x7fffeau, 0x3fffddu, 0x3fffdeu, 0xfffff0u, 0x1fffdfu, 0x3fffdfu, 0x7fffebu, 0x7fffecu,
    0x1fffe0u, 0x1fffe1u, 0x3fffe0u, 0x1fffe2u, 0x7fffedu, 0x3fffe1u, 0x7fffeeu, 0x7fffefu,
    0xfffeau, 0x3fffe2u, 0x3fffe3u, 0x3fffe4u, 0x7ffff0u, 0x3fffe5u, 0x3fffe6u, 0x7ffff1u,
    0x3ffffe0u, 0x3ffffe1u, 0xfffebu, 0x7fff1u, 0x3fffe7u, 0x7ffff2u, 0x3fffe8u, 0x1ffffecu,
    0x3ffffe2u, 0x3ffffe3u, 0x3ffffe4u, 0x7ffffdeu, 0x7ffffdfu, 0x3ffffe5u, 0xfffff1u, 0x1ffffedu,
    0x7fff2u, 0x1fffe3u, 0x3ffffe6u, 0x7ffffe0u, 0x7ffffe1u, 0x3ffffe7u, 0x7ffffe2u, 0xfffff2u,
    0x1fffe4u, 0x1fffe5u, 0x3ffffe8u, 0x3ffffe9u, 0xffffffdu, 0x7ffffe3u, 0x7ffffe4u, 0x7ffffe5u,
    0xfffecu, 0xfffff3u, 0xfffedu, 0x1fffe6u, 0x3fffe9u, 0x1fffe7u, 0x1fffe8u, 0x7ffff3u,
    0x3fffeau, 0x3fffebu, 0x1ffffeeu, 0x1ffffefu, 0xfffff4u, 0xfffff5u, 0x3ffffeau, 0x7ffff4u,
    0x3ffffebu, 0x7ffffe6u, 0x3ffffecu, 0x3ffffedu, 0x7ffffe7u, 0x7ffffe8u, 0x7ffffe9u, 0x7ffffeau,
    0x7ffffebu, 0xffffffeu, 0x7ffffecu, 0x7ffffedu, 0x7ffffeeu, 0x7ffffefu, 0x7fffff0u, 0x3ffffeeu,
    0x3fffffffu
};

inline constexpr u8 hpackHuffmanLengths[257] = {
    13u, 23u, 28u, 28u, 28u, 28u, 28u, 28u, 28u, 24u, 30u, 28u, 28u, 30u, 28u, 28u,
    28u, 28u, 28u, 28u, 28u, 28u, 30u, 28u, 28u, 28u, 28u, 28u, 28u, 28u, 28u, 28u,
    6u, 10u, 10u, 12u, 13u, 6u, 8u, 11u, 10u, 10u, 8u, 11u, 8u, 6u, 6u, 6u,
    5u, 5u, 5u, 6u, 6u, 6u, 6u, 6u, 6u, 6u, 7u, 8u, 15u, 6u, 12u, 10u,
    13u, 6u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u,
    7u, 7u, 7u, 7u, 7u, 7u, 7u, 7u, 8u, 7u, 8u, 13u, 19u, 13u, 14u, 6u,
    15u, 5u, 6u, 5u, 6u, 5u, 6u, 6u, 6u, 5u, 7u, 7u, 6u, 6u, 6u, 5u,
    6u, 7u, 6u, 5u, 5u, 6u, 7u, 7u, 7u, 7u, 7u, 15u, 11u, 14u, 13u, 28u,
    20u, 22u, 20u, 20u, 22u, 22u, 22u, 23u, 22u, 23u, 23u, 23u, 23u, 23u, 24u, 23u,
    24u, 24u, 22u, 23u, 24u, 23u, 23u, 23u, 23u, 21u, 22u, 23u, 22u, 23u, 23u, 24u,
    22u, 21u, 20u, 22u, 22u, 23u, 23u, 21u, 23u, 22u, 22u, 24u, 21u, 22u, 23u, 23u,
    21u, 21u, 22u, 21u, 23u, 22u, 23u, 23u, 20u, 22u, 22u, 22u, 23u, 22u, 22u, 23u,
    26u, 26u, 20u, 19u, 22u, 23u, 22u, 25u, 26u, 26u, 26u, 27u, 27u, 26u, 24u, 25u,
    19u, 21u, 26u, 27u, 27u, 26u, 27u, 24u, 21u, 21u, 26u, 26u, 28u, 27u, 27u, 27u,
    20u, 24u, 20u, 21u, 22u, 21u, 21u, 23u, 22u, 22u, 25u, 25u, 24u, 24u, 26u, 23u,
    26u, 27u, 26u, 26u, 27u, 27u, 27u, 27u, 27u, 28u, 27u, 27u, 27u, 27u, 27u, 26u,
    30u
};

struct hpackHuffmanNode {
    i16 child[2];
    i16 symbol;
};

struct hpackHuffmanTree {
    hpackHuffmanNode nodes[600];
    u16 count;
};

inline constexpr hpackHuffmanTree buildHpackHuffmanTree() noexcept {
    hpackHuffmanTree tree{};
    for (usize i = 0; i < 600; ++i) {
        tree.nodes[i].child[0] = -1;
        tree.nodes[i].child[1] = -1;
        tree.nodes[i].symbol = -1;
    }
    tree.count = 1;
    for (u16 symbol = 0; symbol <= 256; ++symbol) {
        const u32 code = hpackHuffmanCodes[symbol];
        const u8 length = hpackHuffmanLengths[symbol];
        u16 node = 0;
        for (u8 bitIndex = 0; bitIndex < length; ++bitIndex) {
            const u8 shift = static_cast<u8>(length - 1u - bitIndex);
            const u8 bit = static_cast<u8>((code >> shift) & 1u);
            if (tree.nodes[node].child[bit] < 0) {
                const u16 created = tree.count;
                tree.nodes[created].child[0] = -1;
                tree.nodes[created].child[1] = -1;
                tree.nodes[created].symbol = -1;
                tree.nodes[node].child[bit] = static_cast<i16>(created);
                tree.count = static_cast<u16>(created + 1u);
            }
            node = static_cast<u16>(tree.nodes[node].child[bit]);
        }
        tree.nodes[node].symbol = static_cast<i16>(symbol);
    }
    return tree;
}

inline constexpr hpackHuffmanTree hpackHuffmanTreeData =
    buildHpackHuffmanTree();

inline usize hpackHuffmanEncodedSize(const char* data,
                                     usize length) noexcept {
    if (data == nullptr) {
        return 0;
    }
    u64 bits = 0;
    for (usize i = 0; i < length; ++i) {
        bits += hpackHuffmanLengths[static_cast<u8>(data[i])];
    }
    return static_cast<usize>((bits + 7u) / 8u);
}

inline hpackError hpackHuffmanDecode(const u8* data, usize length,
                                     ftl::string* out,
                                     usize maxLength) noexcept {
    if (out == nullptr) {
        return hpackError::invalidLength;
    }
    if (data == nullptr && length != 0) {
        return hpackError::truncated;
    }
    const hpackHuffmanTree& tree = hpackHuffmanTreeData;
    u16 node = 0;
    u8 pendingLength = 0;
    u32 pendingCode = 0;
    for (usize i = 0; i < length; ++i) {
        const u8 byte = data[i];
        for (u8 bitIndex = 0; bitIndex < 8; ++bitIndex) {
            const u8 shift = static_cast<u8>(7u - bitIndex);
            const u8 bit = static_cast<u8>((byte >> shift) & 1u);
            pendingCode = (pendingCode << 1) | static_cast<u32>(bit);
            ++pendingLength;
            const i16 child = tree.nodes[node].child[bit];
            if (child < 0) {
                return hpackError::invalidHuffman;
            }
            node = static_cast<u16>(child);
            const i16 symbol = tree.nodes[node].symbol;
            if (symbol >= 0) {
                if (symbol == 256) {
                    return hpackError::invalidHuffman;
                }
                if (out->size() >= maxLength) {
                    return hpackError::invalidLength;
                }
                if (!out->push_back(static_cast<char>(static_cast<u8>(symbol)))) {
                    return hpackError::outOfMemory;
                }
                node = 0;
                pendingLength = 0;
                pendingCode = 0;
            }
        }
    }
    if (pendingLength > 7u) {
        return hpackError::invalidHuffman;
    }
    if (pendingLength > 0u) {
        const u32 mask = (1u << pendingLength) - 1u;
        if ((pendingCode & mask) != mask) {
            return hpackError::invalidHuffman;
        }
    }
    return hpackError::none;
}

inline hpackError hpackHuffmanEncode(const char* data, usize length,
                                     ftl::vector<u8>* out) noexcept {
    if (out == nullptr) {
        return hpackError::invalidLength;
    }
    if (data == nullptr && length != 0) {
        return hpackError::truncated;
    }
    u64 buffer = 0;
    u8 bitCount = 0;
    for (usize i = 0; i < length; ++i) {
        const u8 symbol = static_cast<u8>(data[i]);
        const u32 code = hpackHuffmanCodes[symbol];
        const u8 codeLength = hpackHuffmanLengths[symbol];
        buffer = (buffer << codeLength) | static_cast<u64>(code);
        bitCount = static_cast<u8>(bitCount + codeLength);
        while (bitCount >= 8u) {
            bitCount = static_cast<u8>(bitCount - 8u);
            const u8 byte = static_cast<u8>((buffer >> bitCount) & 0xFFu);
            if (!out->push_back(byte)) {
                return hpackError::outOfMemory;
            }
        }
        if (bitCount == 0u) {
            buffer = 0;
        } else {
            buffer &= (static_cast<u64>(1) << bitCount) - 1u;
        }
    }
    if (bitCount > 0u) {
        const u8 remaining = static_cast<u8>(8u - bitCount);
        const u8 byte = static_cast<u8>(
            ((buffer << remaining) | ((static_cast<u64>(1) << remaining) - 1u)) &
            0xFFu);
        if (!out->push_back(byte)) {
            return hpackError::outOfMemory;
        }
    }
    return hpackError::none;
}

inline bool hpackAppendInteger(ftl::vector<u8>* out, u32 value,
                               u8 prefixBits, u8 pattern) noexcept {
    if (out == nullptr || prefixBits == 0u || prefixBits > 8u) {
        return false;
    }
    const u32 maxPrefix = (1u << prefixBits) - 1u;
    const u8 high = static_cast<u8>(pattern & static_cast<u8>(~((1u << prefixBits) - 1u)));
    if (value < maxPrefix) {
        return out->push_back(static_cast<u8>(high | static_cast<u8>(value)));
    }
    if (!out->push_back(static_cast<u8>(high | maxPrefix))) {
        return false;
    }
    u32 remaining = value - maxPrefix;
    while (remaining >= 128u) {
        if (!out->push_back(static_cast<u8>((remaining & 0x7Fu) | 0x80u))) {
            return false;
        }
        remaining >>= 7;
    }
    return out->push_back(static_cast<u8>(remaining));
}

inline hpackError hpackDecodeInteger(const u8* data, usize length,
                                     u8 prefixBits, usize* offset,
                                     u32* out) noexcept {
    if (data == nullptr || offset == nullptr || out == nullptr ||
        prefixBits == 0u || prefixBits > 8u) {
        return hpackError::invalidLength;
    }
    if (*offset >= length) {
        return hpackError::truncated;
    }
    const u32 maxPrefix = (1u << prefixBits) - 1u;
    u32 value = static_cast<u32>(data[*offset]) & maxPrefix;
    ++(*offset);
    if (value < maxPrefix) {
        *out = value;
        return hpackError::none;
    }
    u32 shift = 0;
    u64 accumulator = value;
    for (;;) {
        if (*offset >= length) {
            return hpackError::truncated;
        }
        const u8 byte = data[*offset];
        ++(*offset);
        if (shift >= 35u) {
            return hpackError::integerOverflow;
        }
        const u64 chunk = static_cast<u64>(byte & 0x7Fu);
        accumulator += chunk << shift;
        if (accumulator > 0xFFFFFFFFull) {
            return hpackError::integerOverflow;
        }
        if ((byte & 0x80u) == 0u) {
            break;
        }
        shift += 7u;
    }
    *out = static_cast<u32>(accumulator);
    return hpackError::none;
}

inline hpackError hpackDecodeString(const u8* data, usize length,
                                    usize* offset, ftl::string* out,
                                    usize maxLength) noexcept {
    if (data == nullptr || offset == nullptr || out == nullptr) {
        return hpackError::invalidLength;
    }
    if (*offset >= length) {
        return hpackError::truncated;
    }
    const bool huffman = (data[*offset] & 0x80u) != 0u;
    u32 stringLength = 0;
    const hpackError lengthError =
        hpackDecodeInteger(data, length, 7u, offset, &stringLength);
    if (lengthError != hpackError::none) {
        return lengthError;
    }
    if (stringLength > maxLength) {
        return hpackError::invalidLength;
    }
    if (static_cast<usize>(stringLength) > length - *offset) {
        return hpackError::truncated;
    }
    const u8* bytes = data + *offset;
    *offset += static_cast<usize>(stringLength);
    if (!huffman) {
        if (stringLength != 0) {
            if (out->size() > static_cast<usize>(-1) - stringLength) {
                return hpackError::invalidLength;
            }
            if (!out->append(reinterpret_cast<const char*>(bytes),
                             static_cast<usize>(stringLength))) {
                return hpackError::outOfMemory;
            }
        }
        return hpackError::none;
    }
    const hpackError error =
        hpackHuffmanDecode(bytes, static_cast<usize>(stringLength), out,
                           maxLength);
    if (error != hpackError::none) {
        return error;
    }
    if (out->size() > maxLength) {
        return hpackError::invalidLength;
    }
    return hpackError::none;
}

inline bool hpackAppendString(ftl::vector<u8>* out, const char* data,
                              usize length, bool allowHuffman) noexcept {
    if (out == nullptr) {
        return false;
    }
    if (data == nullptr && length != 0) {
        return false;
    }
    const usize huffmanSize = hpackHuffmanEncodedSize(data, length);
    const bool useHuffman =
        allowHuffman && length > 0u && huffmanSize <= length;
    const usize encodedLength = useHuffman ? huffmanSize : length;
    if (encodedLength > 0x7FFFFFFFu) {
        return false;
    }
    if (!hpackAppendInteger(out, static_cast<u32>(encodedLength), 7u,
                            static_cast<u8>(useHuffman ? 0x80u : 0x00u))) {
        return false;
    }
    if (encodedLength == 0u) {
        return true;
    }
    if (!useHuffman) {
        const usize start = out->size();
        if (!out->resize(start + length)) {
            return false;
        }
        for (usize i = 0; i < length; ++i) {
            (*out)[start + i] = static_cast<u8>(data[i]);
        }
        return true;
    }
    return hpackHuffmanEncode(data, length, out) == hpackError::none;
}

inline bool hpackEquals(const char* left, usize leftLength,
                        const char* right, usize rightLength) noexcept {
    if (leftLength != rightLength) {
        return false;
    }
    for (usize i = 0; i < leftLength; ++i) {
        if (left[i] != right[i]) {
            return false;
        }
    }
    return true;
}

inline bool hpackEqualsLiteral(const char* data, usize length,
                               const char* literal) noexcept {
    const usize literalLength = hpackTextLength(literal);
    return hpackEquals(data, length, literal, literalLength);
}

inline bool hpackIsTokenChar(char value) noexcept {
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

inline bool hpackIsUppercase(char value) noexcept {
    return value >= 'A' && value <= 'Z';
}

} // namespace hpackDetail

inline bool hpackEncodeInteger(ftl::vector<u8>* out, u32 value,
                               u8 prefixBits, u8 pattern) noexcept {
    return hpackDetail::hpackAppendInteger(out, value, prefixBits, pattern);
}

inline hpackError hpackDecodeInteger(const u8* data, usize length,
                                     u8 prefixBits, usize* offset,
                                     u32* out) noexcept {
    return hpackDetail::hpackDecodeInteger(data, length, prefixBits, offset,
                                           out);
}

inline usize hpackHuffmanEncodedSize(const char* data,
                                     usize length) noexcept {
    return hpackDetail::hpackHuffmanEncodedSize(data, length);
}

inline hpackError hpackHuffmanEncode(const char* data, usize length,
                                     ftl::vector<u8>* out) noexcept {
    return hpackDetail::hpackHuffmanEncode(data, length, out);
}

inline hpackError hpackHuffmanDecode(const u8* data, usize length,
                                     ftl::string* out,
                                     usize maxLength) noexcept {
    return hpackDetail::hpackHuffmanDecode(data, length, out, maxLength);
}

class hpackTable {
public:
    hpackTable() noexcept
        : entries_(), maxSize_(hpackDefaultTableSize), size_(0) {}

    void clear() noexcept {
        entries_.clear();
        size_ = 0;
    }

    void reset(u32 maxSize = hpackDefaultTableSize) noexcept {
        entries_.clear();
        size_ = 0;
        maxSize_ = maxSize;
    }

    [[nodiscard]] u32 maxSize() const noexcept { return maxSize_; }
    [[nodiscard]] usize size() const noexcept { return static_cast<usize>(size_); }
    [[nodiscard]] usize count() const noexcept { return entries_.size(); }

    void setMaxSize(u32 maxSize) noexcept {
        maxSize_ = maxSize;
        evictToFit(0);
    }

    bool add(const char* name, usize nameLength, const char* value,
             usize valueLength) noexcept {
        if (name == nullptr && nameLength != 0) {
            return false;
        }
        if (value == nullptr && valueLength != 0) {
            return false;
        }
        const u64 entrySize =
            static_cast<u64>(hpackEntryOverhead) +
            static_cast<u64>(nameLength) + static_cast<u64>(valueLength);
        if (entrySize > static_cast<u64>(maxSize_)) {
            clear();
            return true;
        }
        evictToFit(entrySize);
        hpackEntry entry;
        entry.name = ftl::string(name != nullptr ? name : "", nameLength);
        entry.value = ftl::string(value != nullptr ? value : "", valueLength);
        if (entry.name.size() != nameLength || entry.value.size() != valueLength) {
            return false;
        }
        if (!entries_.push_back(static_cast<hpackEntry&&>(entry))) {
            return false;
        }
        size_ += entrySize;
        return true;
    }

    [[nodiscard]] bool get(usize index, const char** name,
                           usize* nameLength, const char** value,
                           usize* valueLength) const noexcept {
        if (index == 0 || index > entries_.size()) {
            return false;
        }
        const hpackEntry& entry = entries_[entries_.size() - index];
        if (name != nullptr) {
            *name = entry.name.data();
        }
        if (nameLength != nullptr) {
            *nameLength = entry.name.size();
        }
        if (value != nullptr) {
            *value = entry.value.data();
        }
        if (valueLength != nullptr) {
            *valueLength = entry.value.size();
        }
        return true;
    }

    // Returns 1-based dynamic-table index (1 = newest), or 0 when absent.
    [[nodiscard]] usize findExact(const char* name, usize nameLength,
                                  const char* value,
                                  usize valueLength) const noexcept {
        for (usize i = 0; i < entries_.size(); ++i) {
            const hpackEntry& entry = entries_[entries_.size() - 1u - i];
            if (hpackDetail::hpackEquals(entry.name.data(), entry.name.size(),
                                         name, nameLength) &&
                hpackDetail::hpackEquals(entry.value.data(), entry.value.size(),
                                         value, valueLength)) {
                return i + 1u;
            }
        }
        return 0;
    }

    [[nodiscard]] usize findName(const char* name,
                                 usize nameLength) const noexcept {
        for (usize i = 0; i < entries_.size(); ++i) {
            const hpackEntry& entry = entries_[entries_.size() - 1u - i];
            if (hpackDetail::hpackEquals(entry.name.data(), entry.name.size(),
                                         name, nameLength)) {
                return i + 1u;
            }
        }
        return 0;
    }

private:
    struct hpackEntry {
        ftl::string name;
        ftl::string value;
    };

    void evictToFit(u64 incoming) noexcept {
        while (!entries_.empty() &&
               size_ + incoming > static_cast<u64>(maxSize_)) {
            size_ -= static_cast<u64>(hpackEntryOverhead) +
                     static_cast<u64>(entries_[0].name.size()) +
                     static_cast<u64>(entries_[0].value.size());
            (void)entries_.erase(0);
        }
    }

    ftl::vector<hpackEntry> entries_;
    u32 maxSize_ = hpackDefaultTableSize;
    u64 size_ = 0;
};

// Returns the 1-based static/combined table entry, or 0 when not found.
inline usize hpackLookupStatic(const char* name, usize nameLength,
                               const char* value,
                               usize valueLength) noexcept {
    for (usize i = 0; i < hpackStaticTableCount; ++i) {
        const hpackDetail::hpackStaticEntry& entry =
            hpackDetail::hpackStaticTable[i];
        const usize entryNameLength =
            hpackDetail::hpackTextLength(entry.name);
        const usize entryValueLength =
            hpackDetail::hpackTextLength(entry.value);
        if (hpackDetail::hpackEquals(entry.name, entryNameLength, name,
                                     nameLength) &&
            hpackDetail::hpackEquals(entry.value, entryValueLength, value,
                                     valueLength)) {
            return i + 1u;
        }
    }
    return 0;
}

inline usize hpackLookupStaticName(const char* name,
                                   usize nameLength) noexcept {
    for (usize i = 0; i < hpackStaticTableCount; ++i) {
        const hpackDetail::hpackStaticEntry& entry =
            hpackDetail::hpackStaticTable[i];
        const usize entryNameLength =
            hpackDetail::hpackTextLength(entry.name);
        if (hpackDetail::hpackEquals(entry.name, entryNameLength, name,
                                     nameLength)) {
            return i + 1u;
        }
    }
    return 0;
}

inline bool hpackGetStatic(usize index, const char** name, usize* nameLength,
                           const char** value, usize* valueLength) noexcept {
    if (index == 0 || index > hpackStaticTableCount) {
        return false;
    }
    const hpackDetail::hpackStaticEntry& entry =
        hpackDetail::hpackStaticTable[index - 1u];
    if (name != nullptr) {
        *name = entry.name;
    }
    if (nameLength != nullptr) {
        *nameLength = hpackDetail::hpackTextLength(entry.name);
    }
    if (value != nullptr) {
        *value = entry.value;
    }
    if (valueLength != nullptr) {
        *valueLength = hpackDetail::hpackTextLength(entry.value);
    }
    return true;
}

inline bool hpackTableLookup(const hpackTable& dynamicTable, u32 index,
                             const char** name, usize* nameLength,
                             const char** value,
                             usize* valueLength) noexcept {
    if (index == 0) {
        return false;
    }
    if (index <= hpackStaticTableCount) {
        return hpackGetStatic(index, name, nameLength, value, valueLength);
    }
    const usize dynamicIndex =
        static_cast<usize>(index) - hpackStaticTableCount;
    return dynamicTable.get(dynamicIndex, name, nameLength, value, valueLength);
}

inline hpackError hpackValidateHeaderList(
    const ftl::vector<hpackField>& fields, bool isRequest) noexcept;

class hpackDecoder {
public:
    hpackDecoder() noexcept
        : table_(), maxTableSizeLimit_(hpackDefaultTableSize),
          maxHeaderListSize_(64u * 1024u) {
        table_.reset(hpackDefaultTableSize);
    }

    void reset(u32 initialTableSize = hpackDefaultTableSize) noexcept {
        table_.reset(initialTableSize);
        maxTableSizeLimit_ = initialTableSize;
        maxHeaderListSize_ = 64u * 1024u;
    }

    void clear() noexcept {
        table_.clear();
    }

    void setMaxTableSizeLimit(u32 limit) noexcept {
        maxTableSizeLimit_ = limit;
    }

    [[nodiscard]] u32 maxTableSizeLimit() const noexcept {
        return maxTableSizeLimit_;
    }

    void setMaxHeaderListSize(usize limit) noexcept {
        maxHeaderListSize_ = limit;
    }

    [[nodiscard]] usize maxHeaderListSize() const noexcept {
        return maxHeaderListSize_;
    }

    [[nodiscard]] const hpackTable& table() const noexcept { return table_; }
    [[nodiscard]] hpackTable& mutableTable() noexcept { return table_; }

    hpackError decode(const u8* data, usize length,
                      ftl::vector<hpackField>* out) noexcept {
        if (out == nullptr) {
            return hpackError::invalidLength;
        }
        out->clear();
        if (length != 0 && data == nullptr) {
            return hpackError::truncated;
        }
        const usize listLimit =
            maxHeaderListSize_ == 0 ? static_cast<usize>(-1) / 2u
                                    : maxHeaderListSize_;
        const usize stringLimit = listLimit;
        usize offset = 0;
        usize totalFieldBytes = 0;
        bool sawHeader = false;
        while (offset < length) {
            const u8 first = data[offset];
            if ((first & 0x80u) != 0u) {
                u32 index = 0;
                const hpackError error = hpackDetail::hpackDecodeInteger(
                    data, length, 7u, &offset, &index);
                if (error != hpackError::none) {
                    return error;
                }
                if (index == 0) {
                    return hpackError::invalidIndex;
                }
                const char* fieldName = nullptr;
                const char* fieldValue = nullptr;
                usize fieldNameLength = 0;
                usize fieldValueLength = 0;
                if (!hpackTableLookup(table_, index, &fieldName,
                                      &fieldNameLength, &fieldValue,
                                      &fieldValueLength)) {
                    return hpackError::invalidIndex;
                }
                const hpackError appendError =
                    appendField(out, fieldName, fieldNameLength, fieldValue,
                                fieldValueLength, false, listLimit,
                                &totalFieldBytes);
                if (appendError != hpackError::none) {
                    return appendError;
                }
                sawHeader = true;
                continue;
            }
            if ((first & 0x40u) != 0u) {
                u32 nameIndex = 0;
                hpackError error = hpackDetail::hpackDecodeInteger(
                    data, length, 6u, &offset, &nameIndex);
                if (error != hpackError::none) {
                    return error;
                }
                ftl::string literalName;
                const char* fieldName = nullptr;
                usize fieldNameLength = 0;
                if (nameIndex == 0) {
                    error = hpackDetail::hpackDecodeString(
                        data, length, &offset, &literalName, stringLimit);
                    if (error != hpackError::none) {
                        return error;
                    }
                    fieldName = literalName.data();
                    fieldNameLength = literalName.size();
                } else {
                    const char* ignoredValue = nullptr;
                    usize ignoredLength = 0;
                    if (!hpackTableLookup(table_, nameIndex, &fieldName,
                                          &fieldNameLength, &ignoredValue,
                                          &ignoredLength)) {
                        return hpackError::invalidIndex;
                    }
                }
                ftl::string literalValue;
                error = hpackDetail::hpackDecodeString(
                    data, length, &offset, &literalValue, stringLimit);
                if (error != hpackError::none) {
                    return error;
                }
                if (totalFieldBytes > listLimit ||
                    static_cast<usize>(hpackEntryOverhead) +
                            fieldNameLength + literalValue.size() >
                        listLimit - totalFieldBytes) {
                    return hpackError::headerListTooLarge;
                }
                totalFieldBytes += static_cast<usize>(hpackEntryOverhead) +
                                   fieldNameLength + literalValue.size();
                hpackField field;
                field.name = ftl::string(fieldName, fieldNameLength);
                field.value = static_cast<ftl::string&&>(literalValue);
                if (field.name.size() != fieldNameLength) {
                    return hpackError::outOfMemory;
                }
                if (!table_.add(field.name.data(), field.name.size(),
                                field.value.data(), field.value.size())) {
                    return hpackError::outOfMemory;
                }
                if (!out->push_back(static_cast<hpackField&&>(field))) {
                    return hpackError::outOfMemory;
                }
                sawHeader = true;
                continue;
            }
            if ((first & 0x20u) != 0u) {
                if (sawHeader) {
                    return hpackError::tableSizeUpdateNotAtStart;
                }
                u32 newMax = 0;
                const hpackError error = hpackDetail::hpackDecodeInteger(
                    data, length, 5u, &offset, &newMax);
                if (error != hpackError::none) {
                    return error;
                }
                if (newMax > maxTableSizeLimit_) {
                    return hpackError::tableSizeTooLarge;
                }
                table_.setMaxSize(newMax);
                continue;
            }
            const bool neverIndexed = (first & 0x10u) != 0u;
            u32 nameIndex = 0;
            hpackError error = hpackDetail::hpackDecodeInteger(
                data, length, 4u, &offset, &nameIndex);
            if (error != hpackError::none) {
                return error;
            }
            ftl::string literalName;
            const char* fieldName = nullptr;
            usize fieldNameLength = 0;
            if (nameIndex == 0) {
                error = hpackDetail::hpackDecodeString(
                    data, length, &offset, &literalName, stringLimit);
                if (error != hpackError::none) {
                    return error;
                }
                fieldName = literalName.data();
                fieldNameLength = literalName.size();
            } else {
                const char* ignoredValue = nullptr;
                usize ignoredLength = 0;
                if (!hpackTableLookup(table_, nameIndex, &fieldName,
                                      &fieldNameLength, &ignoredValue,
                                      &ignoredLength)) {
                    return hpackError::invalidIndex;
                }
            }
            ftl::string literalValue;
            error = hpackDetail::hpackDecodeString(
                data, length, &offset, &literalValue, stringLimit);
            if (error != hpackError::none) {
                return error;
            }
            hpackField field;
            field.name = ftl::string(fieldName, fieldNameLength);
            field.value = static_cast<ftl::string&&>(literalValue);
            field.sensitive = neverIndexed;
            if (field.name.size() != fieldNameLength) {
                return hpackError::outOfMemory;
            }
            if (totalFieldBytes > listLimit ||
                static_cast<usize>(hpackEntryOverhead) + field.name.size() +
                        field.value.size() >
                    listLimit - totalFieldBytes) {
                return hpackError::headerListTooLarge;
            }
            totalFieldBytes += static_cast<usize>(hpackEntryOverhead) +
                               field.name.size() + field.value.size();
            if (!out->push_back(static_cast<hpackField&&>(field))) {
                return hpackError::outOfMemory;
            }
            sawHeader = true;
        }
        return hpackError::none;
    }

    hpackError decodeRequest(const u8* data, usize length,
                             ftl::vector<hpackField>* out) noexcept;
    hpackError decodeResponse(const u8* data, usize length,
                              ftl::vector<hpackField>* out) noexcept;

private:
    static hpackError appendField(ftl::vector<hpackField>* out,
                                  const char* name, usize nameLength,
                                  const char* value, usize valueLength,
                                  bool sensitive, usize listLimit,
                                  usize* totalFieldBytes) noexcept {
        if (*totalFieldBytes > listLimit ||
            static_cast<usize>(hpackEntryOverhead) + nameLength +
                    valueLength >
                listLimit - *totalFieldBytes) {
            return hpackError::headerListTooLarge;
        }
        *totalFieldBytes += static_cast<usize>(hpackEntryOverhead) +
                            nameLength + valueLength;
        hpackField field;
        field.name = ftl::string(name, nameLength);
        field.value = ftl::string(value, valueLength);
        field.sensitive = sensitive;
        if (field.name.size() != nameLength ||
            field.value.size() != valueLength) {
            return hpackError::outOfMemory;
        }
        if (!out->push_back(static_cast<hpackField&&>(field))) {
            return hpackError::outOfMemory;
        }
        return hpackError::none;
    }

    hpackTable table_;
    u32 maxTableSizeLimit_ = hpackDefaultTableSize;
    usize maxHeaderListSize_ = 64u * 1024u;
};

class hpackEncoder {
public:
    hpackEncoder() noexcept
        : table_(), huffman_(true), pendingUpdate_(false),
          pendingMin_(0), pendingFinal_(0) {}

    void reset(u32 initialTableSize = hpackDefaultTableSize) noexcept {
        table_.reset(initialTableSize);
        pendingUpdate_ = false;
        pendingMin_ = 0;
        pendingFinal_ = 0;
    }

    void clear() noexcept { table_.clear(); }

    void setHuffman(bool enabled) noexcept { huffman_ = enabled; }
    [[nodiscard]] bool huffman() const noexcept { return huffman_; }

    void setMaxTableSize(u32 maxSize) noexcept {
        table_.setMaxSize(maxSize);
        if (!pendingUpdate_) {
            pendingUpdate_ = true;
            pendingMin_ = maxSize;
            pendingFinal_ = maxSize;
        } else {
            pendingFinal_ = maxSize;
            if (maxSize < pendingMin_) {
                pendingMin_ = maxSize;
            }
        }
    }

    [[nodiscard]] const hpackTable& table() const noexcept { return table_; }
    [[nodiscard]] hpackTable& mutableTable() noexcept { return table_; }
    [[nodiscard]] u32 tableMaxSize() const noexcept {
        return table_.maxSize();
    }

    bool encodeField(const hpackFieldView& field,
                     hpackRepresentation representation,
                     ftl::vector<u8>* out) noexcept {
        if (out == nullptr || !isValidFieldView(field)) {
            return false;
        }
        if (!emitPendingUpdate(out)) {
            return false;
        }
        const char* value = field.value != nullptr ? field.value : "";
        if (representation == hpackRepresentation::indexed) {
            const usize index = findExactIndex(field.name, field.nameLength,
                                               value, field.valueLength);
            if (index == 0) {
                return false;
            }
            return hpackDetail::hpackAppendInteger(out,
                                                   static_cast<u32>(index), 7u,
                                                   0x80u);
        }
        u8 pattern = 0x40u;
        u8 prefix = 6u;
        if (representation == hpackRepresentation::literalWithoutIndexing) {
            pattern = 0x00u;
            prefix = 4u;
        } else if (representation ==
                   hpackRepresentation::literalNeverIndexed) {
            pattern = 0x10u;
            prefix = 4u;
        }
        u32 nameIndex = 0;
        if (representation == hpackRepresentation::literalIncremental ||
            representation == hpackRepresentation::literalWithoutIndexing ||
            representation == hpackRepresentation::literalNeverIndexed) {
            nameIndex = static_cast<u32>(findNameIndex(field.name, field.nameLength));
        }
        if (!hpackDetail::hpackAppendInteger(out, nameIndex, prefix, pattern)) {
            return false;
        }
        if (nameIndex == 0) {
            if (!hpackDetail::hpackAppendString(out, field.name,
                                                field.nameLength, huffman_)) {
                return false;
            }
        }
        if (!hpackDetail::hpackAppendString(out, value, field.valueLength,
                                            huffman_)) {
            return false;
        }
        if (representation == hpackRepresentation::literalIncremental) {
            if (!table_.add(field.name, field.nameLength, value,
                            field.valueLength)) {
                return false;
            }
        }
        return true;
    }

    bool encodeField(const hpackFieldView& field,
                     ftl::vector<u8>* out) noexcept {
        if (out == nullptr || !isValidFieldView(field)) {
            return false;
        }
        if (field.sensitive) {
            return encodeField(field, hpackRepresentation::literalNeverIndexed,
                               out);
        }
        const char* value = field.value != nullptr ? field.value : "";
        const usize index = findExactIndex(field.name, field.nameLength, value,
                                           field.valueLength);
        if (index != 0) {
            if (!emitPendingUpdate(out)) {
                return false;
            }
            return hpackDetail::hpackAppendInteger(
                out, static_cast<u32>(index), 7u, 0x80u);
        }
        return encodeField(field, hpackRepresentation::literalIncremental, out);
    }

    bool encode(const hpackFieldView* fields, usize count,
                ftl::vector<u8>* out) noexcept {
        if (out == nullptr || count > hpackMaxFieldCount) {
            return false;
        }
        if (count != 0 && fields == nullptr) {
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            if (!isValidFieldView(fields[i])) {
                return false;
            }
        }
        out->clear();
        if (!emitPendingUpdate(out)) {
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            const hpackFieldView& field = fields[i];
            if (field.sensitive) {
                if (!encodeFieldNoUpdate(field,
                                         hpackRepresentation::literalNeverIndexed,
                                         out)) {
                    return false;
                }
                continue;
            }
            const char* value = field.value != nullptr ? field.value : "";
            const usize index = findExactIndex(
                field.name, field.nameLength, value, field.valueLength);
            if (index != 0) {
                if (!hpackDetail::hpackAppendInteger(
                        out, static_cast<u32>(index), 7u, 0x80u)) {
                    return false;
                }
                continue;
            }
            if (!encodeFieldNoUpdate(field,
                                     hpackRepresentation::literalIncremental,
                                     out)) {
                return false;
            }
        }
        return true;
    }

    bool encode(const hpackField* fields, usize count,
                ftl::vector<u8>* out) noexcept {
        if (out == nullptr || count > hpackMaxFieldCount) {
            return false;
        }
        if (count != 0 && fields == nullptr) {
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            const hpackField& field = fields[i];
            hpackFieldView view;
            view.name = field.name.data();
            view.nameLength = field.name.size();
            view.value = field.value.data();
            view.valueLength = field.value.size();
            view.sensitive = field.sensitive;
            if (!isValidFieldView(view)) {
                return false;
            }
        }
        out->clear();
        if (!emitPendingUpdate(out)) {
            return false;
        }
        for (usize i = 0; i < count; ++i) {
            const hpackField& field = fields[i];
            hpackFieldView view;
            view.name = field.name.data();
            view.nameLength = field.name.size();
            view.value = field.value.data();
            view.valueLength = field.value.size();
            view.sensitive = field.sensitive;
            if (view.sensitive) {
                if (!encodeFieldNoUpdate(
                        view, hpackRepresentation::literalNeverIndexed, out)) {
                    return false;
                }
                continue;
            }
            const usize index = findExactIndex(
                view.name, view.nameLength, view.value, view.valueLength);
            if (index != 0) {
                if (!hpackDetail::hpackAppendInteger(
                        out, static_cast<u32>(index), 7u, 0x80u)) {
                    return false;
                }
                continue;
            }
            if (!encodeFieldNoUpdate(
                    view, hpackRepresentation::literalIncremental, out)) {
                return false;
            }
        }
        return true;
    }

private:
    static bool isValidFieldView(const hpackFieldView& field) noexcept {
        if (field.name == nullptr || field.nameLength == 0u ||
            field.nameLength > hpackMaxFieldStringLength) {
            return false;
        }
        if (field.value == nullptr) {
            if (field.valueLength != 0u) {
                return false;
            }
        } else if (field.valueLength > hpackMaxFieldStringLength) {
            return false;
        }
        if (field.nameLength >
            static_cast<usize>(-1) - hpackEntryOverhead) {
            return false;
        }
        if (field.valueLength >
            static_cast<usize>(-1) - hpackEntryOverhead -
                field.nameLength) {
            return false;
        }
        return true;
    }

    bool emitPendingUpdate(ftl::vector<u8>* out) noexcept {
        if (!pendingUpdate_) {
            return true;
        }
        pendingUpdate_ = false;
        if (!hpackDetail::hpackAppendInteger(out, pendingMin_, 5u, 0x20u)) {
            return false;
        }
        if (pendingFinal_ != pendingMin_) {
            if (!hpackDetail::hpackAppendInteger(out, pendingFinal_, 5u,
                                                 0x20u)) {
                return false;
            }
        }
        return true;
    }

    usize findExactIndex(const char* name, usize nameLength,
                         const char* value, usize valueLength) const noexcept {
        const usize dynamicIndex =
            table_.findExact(name, nameLength, value, valueLength);
        if (dynamicIndex != 0) {
            return hpackStaticTableCount + dynamicIndex;
        }
        return hpackLookupStatic(name, nameLength, value, valueLength);
    }

    usize findNameIndex(const char* name, usize nameLength) const noexcept {
        const usize staticIndex = hpackLookupStaticName(name, nameLength);
        if (staticIndex != 0) {
            return staticIndex;
        }
        const usize dynamicIndex = table_.findName(name, nameLength);
        if (dynamicIndex != 0) {
            return hpackStaticTableCount + dynamicIndex;
        }
        return 0;
    }

    bool encodeFieldNoUpdate(const hpackFieldView& field,
                             hpackRepresentation representation,
                             ftl::vector<u8>* out) noexcept {
        if (out == nullptr || !isValidFieldView(field)) {
            return false;
        }
        u8 pattern = 0x40u;
        u8 prefix = 6u;
        if (representation == hpackRepresentation::literalWithoutIndexing) {
            pattern = 0x00u;
            prefix = 4u;
        } else if (representation ==
                   hpackRepresentation::literalNeverIndexed) {
            pattern = 0x10u;
            prefix = 4u;
        } else if (representation == hpackRepresentation::indexed) {
            return false;
        }
        const char* value = field.value != nullptr ? field.value : "";
        const u32 nameIndex = static_cast<u32>(
            findNameIndex(field.name, field.nameLength));
        if (!hpackDetail::hpackAppendInteger(out, nameIndex, prefix, pattern)) {
            return false;
        }
        if (nameIndex == 0) {
            if (!hpackDetail::hpackAppendString(out, field.name,
                                                field.nameLength, huffman_)) {
                return false;
            }
        }
        if (!hpackDetail::hpackAppendString(out, value, field.valueLength,
                                            huffman_)) {
            return false;
        }
        if (representation == hpackRepresentation::literalIncremental) {
            if (!table_.add(field.name, field.nameLength, value,
                            field.valueLength)) {
                return false;
            }
        }
        return true;
    }

    hpackTable table_;
    bool huffman_ = true;
    bool pendingUpdate_ = false;
    u32 pendingMin_ = 0;
    u32 pendingFinal_ = 0;
};

inline hpackError hpackValidateHeaderList(
    const ftl::vector<hpackField>& fields, bool isRequest) noexcept {
    bool regularSeen = false;
    bool seenMethod = false;
    bool seenScheme = false;
    bool seenAuthority = false;
    bool seenPath = false;
    bool seenStatus = false;
    const char* methodData = nullptr;
    usize methodLength = 0;
    const char* authorityData = nullptr;
    usize authorityLength = 0;
    for (usize i = 0; i < fields.size(); ++i) {
        const hpackField& field = fields[i];
        if (field.name.size() == 0) {
            return hpackError::invalidHeaderName;
        }
        const bool pseudo = field.name.data()[0] == ':';
        if (pseudo) {
            if (regularSeen) {
                return hpackError::pseudoAfterRegular;
            }
        } else {
            regularSeen = true;
        }
        for (usize j = pseudo ? 1u : 0u; j < field.name.size(); ++j) {
            const char c = field.name.data()[j];
            if (hpackDetail::hpackIsUppercase(c)) {
                return hpackError::uppercaseHeaderName;
            }
            if (!hpackDetail::hpackIsTokenChar(c)) {
                return pseudo ? hpackError::invalidPseudoHeader
                              : hpackError::invalidHeaderName;
            }
        }
        for (usize j = 0; j < field.value.size(); ++j) {
            const char c = field.value.data()[j];
            if (c == '\0' || c == '\r' || c == '\n') {
                return hpackError::invalidHeaderValue;
            }
        }
        if (field.value.size() > 0) {
            const char first = field.value.data()[0];
            const char last = field.value.data()[field.value.size() - 1u];
            if (first == ' ' || first == '\t' || last == ' ' || last == '\t') {
                return hpackError::invalidHeaderValue;
            }
        }
        if (pseudo) {
            if (!isRequest) {
                if (!hpackDetail::hpackEqualsLiteral(field.name.data(),
                                                     field.name.size(),
                                                     ":status")) {
                    return hpackError::invalidPseudoHeader;
                }
                if (seenStatus) {
                    return hpackError::duplicatePseudoHeader;
                }
                seenStatus = true;
                if (field.value.size() != 3u) {
                    return hpackError::invalidStatus;
                }
                u16 status = 0;
                for (usize j = 0; j < 3u; ++j) {
                    const char c = field.value.data()[j];
                    if (c < '0' || c > '9') {
                        return hpackError::invalidStatus;
                    }
                    status = static_cast<u16>(
                        status * 10u + static_cast<u16>(c - '0'));
                }
                if (status < 100u || status > 999u) {
                    return hpackError::invalidStatus;
                }
                continue;
            }
            if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                                field.name.size(),
                                                ":method")) {
                if (seenMethod) {
                    return hpackError::duplicatePseudoHeader;
                }
                seenMethod = true;
                if (field.value.size() == 0) {
                    return hpackError::invalidPseudoHeader;
                }
                methodData = field.value.data();
                methodLength = field.value.size();
            } else if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                                       field.name.size(),
                                                       ":scheme")) {
                if (seenScheme) {
                    return hpackError::duplicatePseudoHeader;
                }
                seenScheme = true;
                if (field.value.size() == 0) {
                    return hpackError::invalidPseudoHeader;
                }
            } else if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                                       field.name.size(),
                                                       ":authority")) {
                if (seenAuthority) {
                    return hpackError::duplicatePseudoHeader;
                }
                seenAuthority = true;
                authorityData = field.value.data();
                authorityLength = field.value.size();
            } else if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                                       field.name.size(),
                                                       ":path")) {
                if (seenPath) {
                    return hpackError::duplicatePseudoHeader;
                }
                seenPath = true;
                if (field.value.size() == 0) {
                    return hpackError::invalidPseudoHeader;
                }
            } else {
                return hpackError::invalidPseudoHeader;
            }
            continue;
        }
        if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(), "connection") ||
            hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(), "keep-alive") ||
            hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(),
                                            "proxy-connection") ||
            hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(),
                                            "transfer-encoding") ||
            hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(), "upgrade")) {
            return hpackError::connectionSpecificHeader;
        }
        if (hpackDetail::hpackEqualsLiteral(field.name.data(),
                                            field.name.size(), "te")) {
            if (!hpackDetail::hpackEqualsLiteral(field.value.data(),
                                                 field.value.size(),
                                                 "trailers")) {
                return hpackError::connectionSpecificHeader;
            }
        }
    }
    if (!isRequest) {
        if (!seenStatus) {
            return hpackError::missingPseudoHeader;
        }
        return hpackError::none;
    }
    if (!seenMethod) {
        return hpackError::missingPseudoHeader;
    }
    const bool connect =
        hpackDetail::hpackEquals(methodData, methodLength, "CONNECT", 7u);
    if (connect) {
        if (!seenAuthority || authorityLength == 0) {
            return hpackError::missingPseudoHeader;
        }
        if (seenScheme || seenPath) {
            return hpackError::invalidPseudoHeader;
        }
        (void)authorityData;
        return hpackError::none;
    }
    if (!seenScheme || !seenPath) {
        return hpackError::missingPseudoHeader;
    }
    return hpackError::none;
}

inline hpackError hpackDecoder::decodeRequest(
    const u8* data, usize length, ftl::vector<hpackField>* out) noexcept {
    const hpackError error = decode(data, length, out);
    if (error != hpackError::none) {
        return error;
    }
    return hpackValidateHeaderList(*out, true);
}

inline hpackError hpackDecoder::decodeResponse(
    const u8* data, usize length, ftl::vector<hpackField>* out) noexcept {
    const hpackError error = decode(data, length, out);
    if (error != hpackError::none) {
        return error;
    }
    return hpackValidateHeaderList(*out, false);
}

} // namespace ftl::protocol
