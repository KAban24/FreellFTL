#include "protocol/http2.hpp"

#include <dirent.h>
#include <sys/stat.h>
#include <sys/wait.h>
#include <unistd.h>

#include <atomic>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>
#include <string>
#include <thread>
#include <type_traits>
#include <utility>
#include <vector>

using namespace ftl;
using namespace ftl::protocol;

namespace {

int gChecks = 0;
int gFailures = 0;

void removeTree(const std::string& path) noexcept {
    DIR* dir = ::opendir(path.c_str());
    if (dir != nullptr) {
        struct dirent* entry = nullptr;
        while ((entry = ::readdir(dir)) != nullptr) {
            const char* name = entry->d_name;
            if (std::strcmp(name, ".") == 0 || std::strcmp(name, "..") == 0) {
                continue;
            }
            const std::string child = path + "/" + name;
            struct stat info {};
            if (::lstat(child.c_str(), &info) == 0 && S_ISDIR(info.st_mode)) {
                removeTree(child);
            } else {
                (void)::unlink(child.c_str());
            }
        }
        (void)::closedir(dir);
    }
    (void)::rmdir(path.c_str());
}

class tempDirectory {
public:
    tempDirectory() noexcept = default;
    ~tempDirectory() noexcept { cleanup(); }
    tempDirectory(const tempDirectory&) = delete;
    tempDirectory& operator=(const tempDirectory&) = delete;

    bool create() noexcept {
        char pattern[] = "/tmp/ftl_http2_test_XXXXXX";
        char* created = ::mkdtemp(pattern);
        if (created == nullptr) {
            return false;
        }
        path_ = created;
        return true;
    }

    void cleanup() noexcept {
        if (path_.empty()) {
            return;
        }
        removeTree(path_);
        path_.clear();
    }

    const std::string& path() const noexcept { return path_; }

private:
    std::string path_;
};

tempDirectory gTempDir;

std::string tempPath(const std::string& name) {
    return gTempDir.path() + "/" + name;
}

std::size_t countOccurrences(const std::string& text,
                             const std::string& needle) {
    std::size_t count = 0;
    std::size_t position = 0;
    while ((position = text.find(needle, position)) != std::string::npos) {
        ++count;
        position += needle.size();
    }
    return count;
}

static_assert(
    std::is_const_v<std::remove_reference_t<
        decltype(std::declval<http2Server&>().set.value())>>,
    "http2ServerSettings::value() must be read-only");

void check(bool condition, const char* expression, int line) {
    ++gChecks;
    if (!condition) {
        ++gFailures;
        std::fprintf(stderr, "CHECK failed %s:%d: %s\n", __FILE__, line,
                     expression);
    }
}

#define CHECK(condition) check((condition), #condition, __LINE__)

using pairList = std::vector<std::pair<std::string, std::string>>;
using rawPairs = std::initializer_list<std::pair<const char*, const char*>>;

pairList makePairs(rawPairs items) {
    pairList result;
    for (const auto& item : items) {
        result.emplace_back(item.first, item.second);
    }
    return result;
}

std::string ftlToString(const ftl::string& text) {
    return std::string(text.data(), text.size());
}

std::string ftlHex(const ftl::vector<ftl::u8>& bytes) {
    static const char digits[] = "0123456789abcdef";
    std::string result;
    result.reserve(bytes.size() * 2u);
    for (usize i = 0; i < bytes.size(); ++i) {
        const u8 byte = bytes[i];
        result.push_back(digits[byte >> 4u]);
        result.push_back(digits[byte & 0x0Fu]);
    }
    return result;
}

std::vector<std::uint8_t> hexToBytes(const char* text) {
    std::vector<std::uint8_t> result;
    int high = -1;
    for (const char* p = text; p != nullptr && *p != '\0'; ++p) {
        const char c = *p;
        if (c == ' ' || c == '\t' || c == '\n') {
            continue;
        }
        int value = -1;
        if (c >= '0' && c <= '9') {
            value = c - '0';
        } else if (c >= 'a' && c <= 'f') {
            value = c - 'a' + 10;
        } else if (c >= 'A' && c <= 'F') {
            value = c - 'A' + 10;
        }
        if (value < 0) {
            continue;
        }
        if (high < 0) {
            high = value;
        } else {
            result.push_back(static_cast<std::uint8_t>((high << 4) | value));
            high = -1;
        }
    }
    return result;
}


void addField(ftl::vector<hpackField>& fields, const char* name,
              const char* value, bool sensitive = false) {
    hpackField field;
    field.name = ftl::string(name, std::strlen(name));
    field.value = ftl::string(value, std::strlen(value));
    field.sensitive = sensitive;
    (void)fields.push_back(static_cast<hpackField&&>(field));
}

std::string encodeExact(hpackEncoder& encoder, rawPairs items) {
    ftl::vector<hpackField> fields;
    for (const auto& item : items) {
        addField(fields, item.first, item.second, false);
    }
    ftl::vector<u8> bytes;
    const bool ok = encoder.encode(fields.data(), fields.size(), &bytes);
    CHECK(ok);
    return ftlHex(bytes);
}

bool checkDecodedPairs(const char* label, hpackDecoder& decoder,
                       const char* hex, rawPairs expectedPairs) {
    const std::vector<std::uint8_t> bytes = hexToBytes(hex);
    ftl::vector<hpackField> fields;
    const hpackError error =
        decoder.decode(bytes.data(), bytes.size(), &fields);
    if (error != hpackError::none) {
        std::fprintf(stderr, "%s: decode error %s\n", label,
                     hpackErrorName(error));
        CHECK(error == hpackError::none);
        return false;
    }
    const pairList expected = makePairs(expectedPairs);
    if (fields.size() != expected.size()) {
        std::fprintf(stderr, "%s: field count %lu != %lu\n", label,
                     static_cast<unsigned long>(fields.size()),
                     static_cast<unsigned long>(expected.size()));
        CHECK(fields.size() == expected.size());
        return false;
    }
    bool ok = true;
    for (usize i = 0; i < fields.size(); ++i) {
        const std::string name = ftlToString(fields[i].name);
        const std::string value = ftlToString(fields[i].value);
        if (name != expected[i].first || value != expected[i].second) {
            std::fprintf(stderr, "%s: field %lu mismatch: %s: %s\n", label,
                         static_cast<unsigned long>(i), name.c_str(),
                         value.c_str());
            ok = false;
        }
    }
    CHECK(ok);
    return ok;
}

bool contains(const std::string& text, const std::string& needle) {
    return text.find(needle) != std::string::npos;
}

void testHpackIntegers() {
    {
        ftl::vector<u8> out;
        CHECK(hpackDetail::hpackAppendInteger(&out, 10u, 5u, 0u));
        CHECK(out.size() == 1u && out[0] == 0x0Au);
        usize offset = 0;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(out.data(), out.size(), 5u,
                                              &offset, &value) ==
              hpackError::none);
        CHECK(value == 10u && offset == 1u);
    }
    {
        ftl::vector<u8> out;
        CHECK(hpackDetail::hpackAppendInteger(&out, 1337u, 5u, 0u));
        CHECK(ftlHex(out) == "1f9a0a");
        usize offset = 0;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(out.data(), out.size(), 5u,
                                              &offset, &value) ==
              hpackError::none);
        CHECK(value == 1337u && offset == 3u);
    }
    {
        ftl::vector<u8> out;
        CHECK(hpackDetail::hpackAppendInteger(&out, 42u, 8u, 0u));
        CHECK(out.size() == 1u && out[0] == 0x2Au);
        usize offset = 0;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(out.data(), out.size(), 8u,
                                              &offset, &value) ==
              hpackError::none);
        CHECK(value == 42u);
    }
    {
        const u32 values[] = {0u, 1u, 30u, 31u, 127u, 128u, 255u, 256u,
                              65535u, 0x7FFFFFFFu, 0xFFFFFFFFu};
        for (const u32 expected : values) {
            ftl::vector<u8> out;
            CHECK(hpackDetail::hpackAppendInteger(&out, expected, 5u, 0x20u));
            usize offset = 0;
            u32 decoded = 0;
            CHECK(hpackDetail::hpackDecodeInteger(out.data(), out.size(), 5u,
                                                  &offset, &decoded) ==
                  hpackError::none);
            CHECK(decoded == expected && offset == out.size());
            CHECK(out.size() != 0u && (out[0] & 0xE0u) == 0x20u);
        }
    }
    {
        const std::uint8_t truncated[] = {0x1F, 0x80};
        usize offset = 0;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(truncated, sizeof(truncated), 5u,
                                              &offset, &value) ==
              hpackError::truncated);
    }
    {
        const std::uint8_t overflow[] = {0x1F, 0xFF, 0xFF, 0xFF, 0xFF, 0x7F};
        usize offset = 0;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(overflow, sizeof(overflow), 5u,
                                              &offset, &value) ==
              hpackError::integerOverflow);
    }
    {
        const std::uint8_t empty[1] = {0};
        usize offset = 1;
        u32 value = 0;
        CHECK(hpackDetail::hpackDecodeInteger(empty, 1u, 5u, &offset,
                                              &value) == hpackError::truncated);
    }
}

void testHpackHuffman() {
    {
        const char* text = "www.example.com";
        ftl::vector<u8> out;
        CHECK(hpackDetail::hpackHuffmanEncode(text, 15u, &out) ==
              hpackError::none);
        CHECK(ftlHex(out) == "f1e3c2e5f23a6ba0ab90f4ff");
        ftl::string decoded;
        CHECK(hpackDetail::hpackHuffmanDecode(out.data(), out.size(), &decoded, 64u) ==
              hpackError::none);
        CHECK(std::string(decoded.data(), decoded.size()) ==
              "www.example.com");
        CHECK(hpackDetail::hpackHuffmanEncodedSize(text, 15u) == out.size());
    }
    {
        ftl::string decoded;
        const std::uint8_t invalidPad[] = {0xFF};
        CHECK(hpackDetail::hpackHuffmanDecode(invalidPad, 1u, &decoded, 64u) ==
              hpackError::invalidHuffman);
        const std::uint8_t invalidZeroPad[] = {0x00};
        CHECK(hpackDetail::hpackHuffmanDecode(invalidZeroPad, 1u, &decoded, 64u) ==
              hpackError::invalidHuffman);
        const std::uint8_t eosBytes[] = {0xFF, 0xFF, 0xFF, 0xFF};
        CHECK(hpackDetail::hpackHuffmanDecode(eosBytes, sizeof(eosBytes), &decoded, 64u) ==
              hpackError::invalidHuffman);
    }
    {
        const char* text = "www.example.com";
        ftl::vector<u8> out;
        CHECK(hpackDetail::hpackHuffmanEncode(text, 15u, &out) ==
              hpackError::none);
        ftl::string decoded;
        CHECK(hpackDetail::hpackHuffmanDecode(out.data(), out.size(), &decoded, 5u) ==
              hpackError::invalidLength);
    }
    {
        ftl::vector<u8> raw;
        CHECK(hpackDetail::hpackAppendString(&raw, "abc", 3u, false));
        CHECK(ftlHex(raw) == "03616263");
        ftl::vector<u8> packed;
        CHECK(hpackDetail::hpackAppendString(&packed, "www.example.com", 15u,
                                             true));
        CHECK(ftlHex(packed) == "8cf1e3c2e5f23a6ba0ab90f4ff");
        usize offset = 0;
        ftl::string decoded;
        CHECK(hpackDetail::hpackDecodeString(packed.data(), packed.size(),
                                             &offset, &decoded, 64u) ==
              hpackError::none);
        CHECK(offset == packed.size() &&
              std::string(decoded.data(), decoded.size()) ==
                  "www.example.com");
    }
}

void testHpackTablesAndValidation() {
    CHECK(hpackStaticTableCount == 61u);
    const char* name = nullptr;
    const char* value = nullptr;
    usize nameLength = 0;
    usize valueLength = 0;
    CHECK(hpackGetStatic(1u, &name, &nameLength, &value, &valueLength));
    CHECK(std::string(name, nameLength) == ":authority" && valueLength == 0u);
    CHECK(hpackGetStatic(2u, &name, &nameLength, &value, &valueLength));
    CHECK(std::string(name, nameLength) == ":method" &&
          std::string(value, valueLength) == "GET");
    CHECK(hpackGetStatic(16u, &name, &nameLength, &value, &valueLength));
    CHECK(std::string(value, valueLength) == "gzip, deflate");
    CHECK(hpackGetStatic(61u, &name, &nameLength, &value, &valueLength));
    CHECK(std::string(name, nameLength) == "www-authenticate");
    CHECK(!hpackGetStatic(0u, nullptr, nullptr, nullptr, nullptr));
    CHECK(!hpackGetStatic(62u, nullptr, nullptr, nullptr, nullptr));
    CHECK(hpackLookupStatic(":method", 7u, "GET", 3u) == 2u);
    CHECK(hpackLookupStaticName("cache-control", 13u) == 24u);

    {
        hpackTable table;
        CHECK(table.maxSize() == 4096u && table.count() == 0u);
        CHECK(table.add("custom-key", 10u, "custom-header", 13u));
        CHECK(table.size() == 55u && table.count() == 1u);
        CHECK(table.findExact("custom-key", 10u, "custom-header", 13u) == 1u);
        CHECK(table.findName("custom-key", 10u) == 1u);
        CHECK(table.findExact("missing", 7u, "x", 1u) == 0u);
        CHECK(table.add("a", 1u, "b", 1u));
        CHECK(table.size() == 89u && table.count() == 2u);
        table.setMaxSize(64u);
        CHECK(table.count() == 1u && table.size() == 34u);
        CHECK(table.get(1u, &name, &nameLength, &value, &valueLength));
        CHECK(std::string(name, nameLength) == "a" &&
              std::string(value, valueLength) == "b");
        table.setMaxSize(0u);
        CHECK(table.count() == 0u && table.size() == 0u);
        CHECK(table.add("x", 1u, "y", 1u));
        CHECK(table.count() == 0u);
    }
    {
        hpackEncoder encoder;
        CHECK(encoder.tableMaxSize() == 4096u);
        encoder.setMaxTableSize(256u);
        const std::string encoded =
            encodeExact(encoder, {{":method", "GET"}});
        CHECK(encoded == "3fe10182");
        hpackDecoder decoder;
        CHECK(decoder.maxTableSizeLimit() == 4096u);
        checkDecodedPairs("size-update", decoder, encoded.c_str(),
                          {{":method", "GET"}});
        CHECK(decoder.table().maxSize() == 256u);
    }
    {
        hpackEncoder encoder;
        encoder.setMaxTableSize(50u);
        encoder.setMaxTableSize(200u);
        encoder.setHuffman(false);
        const std::string encoded =
            encodeExact(encoder, {{"x", "y"}});
        CHECK(encoded.substr(0u, 2u) == "3f");
        hpackDecoder decoder;
        checkDecodedPairs("size-update-dual", decoder, encoded.c_str(),
                          {{"x", "y"}});
        CHECK(decoder.table().maxSize() == 200u);
    }
    {
        hpackDecoder decoder;
        decoder.reset(256u);
        CHECK(decoder.table().maxSize() == 256u);
        decoder.setMaxTableSizeLimit(256u);
        CHECK(checkDecodedPairs("table-reset", decoder, "82",
                                {{":method", "GET"}}));
        ftl::vector<u8> update;
        CHECK(hpackDetail::hpackAppendInteger(&update, 257u, 5u, 0x20u));
        ftl::vector<hpackField> fields;
        CHECK(decoder.decode(update.data(), update.size(), &fields) ==
              hpackError::tableSizeTooLarge);
        ftl::vector<u8> wrongOrder;
        wrongOrder.push_back(0x82u);
        CHECK(hpackDetail::hpackAppendInteger(&wrongOrder, 0u, 5u, 0x20u));
        CHECK(decoder.decode(wrongOrder.data(), wrongOrder.size(), &fields) ==
              hpackError::tableSizeUpdateNotAtStart);
    }
    {
        hpackDecoder decoder;
        decoder.setMaxHeaderListSize(42u);
        const std::uint8_t block[] = {0x82};
        ftl::vector<hpackField> fields;
        CHECK(decoder.decode(block, sizeof(block), &fields) ==
              hpackError::none);
        decoder.setMaxHeaderListSize(41u);
        CHECK(decoder.decode(block, sizeof(block), &fields) ==
              hpackError::headerListTooLarge);
    }
    {
        hpackEncoder encoder;
        encoder.setHuffman(false);
        ftl::vector<u8> out;
        hpackFieldView view{"custom-key", 10u, "custom-header", 13u, false};
        CHECK(encoder.encodeField(view,
                                  hpackRepresentation::literalIncremental,
                                  &out));
        CHECK(ftlHex(out) == "400a637573746f6d2d6b65790d637573746f6d2d686561646572");
    }
    {
        hpackEncoder encoder;
        encoder.setHuffman(false);
        ftl::vector<u8> out;
        hpackFieldView view{":path", 5u, "/sample/path", 12u, false};
        CHECK(encoder.encodeField(
            view, hpackRepresentation::literalWithoutIndexing, &out));
        CHECK(ftlHex(out) == "040c2f73616d706c652f70617468");
    }
    {
        hpackEncoder encoder;
        encoder.setHuffman(false);
        ftl::vector<u8> out;
        hpackFieldView view{"password", 8u, "secret", 6u, true};
        CHECK(encoder.encodeField(
            view, hpackRepresentation::literalNeverIndexed, &out));
        CHECK(ftlHex(out) == "100870617373776f726406736563726574");
        hpackDecoder decoder;
        ftl::vector<hpackField> fields;
        CHECK(decoder.decode(out.data(), out.size(), &fields) ==
              hpackError::none);
        CHECK(fields.size() == 1u && fields[0].sensitive);
        CHECK(ftlToString(fields[0].name) == "password");
        CHECK(decoder.table().count() == 0u);
    }
    {
        hpackEncoder encoder;
        ftl::vector<u8> out;
        hpackFieldView view{":method", 7u, "GET", 3u, false};
        CHECK(encoder.encodeField(view, hpackRepresentation::indexed, &out));
        CHECK(ftlHex(out) == "82");
        hpackFieldView missing{":method", 7u, "DELETE", 6u, false};
        ftl::vector<u8> missingOut;
        CHECK(!encoder.encodeField(missing, hpackRepresentation::indexed,
                                   &missingOut));
    }

    {
        ftl::vector<hpackField> fields;
        addField(fields, ":method", "GET");
        addField(fields, ":scheme", "http");
        addField(fields, ":path", "/");
        addField(fields, "x-test", "ok");
        CHECK(hpackValidateHeaderList(fields, true) == hpackError::none);
        fields[3].name = ftl::string("X-Test");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::uppercaseHeaderName);
    }
    {
        ftl::vector<hpackField> fields;
        addField(fields, "x-test", "ok");
        addField(fields, ":method", "GET");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::pseudoAfterRegular);
    }
    {
        ftl::vector<hpackField> fields;
        addField(fields, ":method", "GET");
        addField(fields, ":method", "POST");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::duplicatePseudoHeader);
        ftl::vector<hpackField> missing;
        addField(missing, ":method", "GET");
        addField(missing, ":scheme", "http");
        CHECK(hpackValidateHeaderList(missing, true) ==
              hpackError::missingPseudoHeader);
    }
    {
        ftl::vector<hpackField> fields;
        addField(fields, ":status", "200");
        addField(fields, "content-type", "text/plain");
        CHECK(hpackValidateHeaderList(fields, false) == hpackError::none);
        fields[0].value = ftl::string("20");
        CHECK(hpackValidateHeaderList(fields, false) ==
              hpackError::invalidStatus);
        fields[0].name = ftl::string(":method");
        fields[0].value = ftl::string("GET");
        CHECK(hpackValidateHeaderList(fields, false) ==
              hpackError::invalidPseudoHeader);
    }
    {
        ftl::vector<hpackField> fields;
        addField(fields, ":method", "GET");
        addField(fields, ":scheme", "http");
        addField(fields, ":path", "/");
        addField(fields, "connection", "keep-alive");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::connectionSpecificHeader);
        fields[3].name = ftl::string("te");
        fields[3].value = ftl::string("gzip");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::connectionSpecificHeader);
        fields[3].value = ftl::string("trailers");
        CHECK(hpackValidateHeaderList(fields, true) == hpackError::none);
        fields[3].name = ftl::string("x-test");
        fields[3].value = ftl::string(" bad");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::invalidHeaderValue);
    }
    {
        ftl::vector<hpackField> fields;
        addField(fields, ":method", "CONNECT");
        addField(fields, ":authority", "example.com:443");
        CHECK(hpackValidateHeaderList(fields, true) == hpackError::none);
        addField(fields, ":scheme", "https");
        CHECK(hpackValidateHeaderList(fields, true) ==
              hpackError::invalidPseudoHeader);
    }
}

void testHpackBatchValidation() {
    hpackEncoder encoder;
    hpackFieldView views[2];
    views[0].name = ":method";
    views[0].nameLength = 7u;
    views[0].value = "GET";
    views[0].valueLength = 3u;
    views[0].sensitive = false;
    views[1].name = "x-a";
    views[1].nameLength = 3u;
    views[1].value = "1";
    views[1].valueLength = 1u;
    views[1].sensitive = false;
    ftl::vector<u8> out;
    CHECK(encoder.encode(views, 2u, &out));
    CHECK(out.size() != 0u);
    hpackDecoder decoder;
    ftl::vector<hpackField> decoded;
    CHECK(decoder.decode(out.data(), out.size(), &decoded) == hpackError::none);
    CHECK(decoded.size() == 2u);
    if (decoded.size() == 2u) {
        CHECK(ftlToString(decoded[0].name) == ":method");
        CHECK(ftlToString(decoded[1].name) == "x-a");
        CHECK(ftlToString(decoded[1].value) == "1");
    }

    hpackFieldView badValue{"x-bad", 5u, nullptr, 5u, false};
    CHECK(!encoder.encode(&badValue, 1u, &out));
    CHECK(!encoder.encodeField(badValue, &out));
    hpackFieldView badNullName{nullptr, 3u, "v", 1u, false};
    CHECK(!encoder.encode(&badNullName, 1u, &out));
    hpackFieldView badEmptyName{"", 0u, "v", 1u, false};
    CHECK(!encoder.encode(&badEmptyName, 1u, &out));
    hpackFieldView allNull{nullptr, 0u, nullptr, 5u, false};
    CHECK(!encoder.encode(&allNull, 1u, &out));
    hpackFieldView tooLongValue{"x", 1u, "v",
                                hpackMaxFieldStringLength + 1u, false};
    CHECK(!encoder.encode(&tooLongValue, 1u, &out));
    hpackFieldView tooLongName{"x", hpackMaxFieldStringLength + 1u, "v", 1u,
                               false};
    CHECK(!encoder.encode(&tooLongName, 1u, &out));

    const usize tableBefore = encoder.table().count();
    hpackFieldView mixed[2] = {views[0], badValue};
    ftl::vector<u8> sentinel;
    sentinel.push_back(0xAAu);
    CHECK(!encoder.encode(mixed, 2u, &sentinel));
    CHECK(sentinel.size() == 1u && sentinel[0] == 0xAAu);
    CHECK(encoder.table().count() == tableBefore);
    CHECK(!encoder.encode(static_cast<const hpackFieldView*>(nullptr), 1u,
                          &out));

    ftl::vector<hpackField> fields;
    hpackField emptyName;
    emptyName.value = ftl::string("v");
    (void)fields.push_back(static_cast<hpackField&&>(emptyName));
    CHECK(!encoder.encode(fields.data(), fields.size(), &out));
    hpackField nullValueField;
    nullValueField.name = ftl::string("x-null-value");
    (void)fields.push_back(static_cast<hpackField&&>(nullValueField));
    CHECK(!encoder.encode(fields.data(), fields.size(), &out));
}

void testResponseHeaderValidation() {
    http2Response response;
    CHECK(!response.header("Bad-Name", "x"));
    CHECK(!response.header("bad\r\nname", "x"));
    CHECK(!response.header("bad name", "x"));
    CHECK(!response.header("bad:name", "x"));
    CHECK(!response.header(":status", "200"));
    CHECK(!response.header("", "x"));
    CHECK(!response.header("x-ok", "bad\r\nvalue"));
    CHECK(!response.header("x-ok", " value"));
    CHECK(!response.header("x-ok", "value "));
    CHECK(!response.header("x-ok", "\tvalue"));
    CHECK(!response.header("x-ok", "value\t"));
    CHECK(!response.header("x-ok", "a\nb"));
    CHECK(!response.header("x-ok", "a\rb"));
    CHECK(!response.header("x-ok", 4u, "a\0b", 3u));
    CHECK(!response.header("x-ok", 4u, "a\x01" "b", 3u));
    CHECK(!response.header("x-ok", 4u, "a\x7f" "b", 3u));
    CHECK(!response.header("x-ok", static_cast<const char*>(nullptr)));
    CHECK(response.headerCount() == 0u);
    CHECK(response.header("x-ok", "good value"));
    CHECK(response.header("x-empty", ""));
    CHECK(response.header("x-token", "abc-123_!"));
    CHECK(response.header("x-tab", "a\tb"));
    CHECK(response.headerCount() == 4u);
    if (response.headerCount() == 4u) {
        CHECK(ftlToString(response.headerName(0)) == "x-ok");
        CHECK(ftlToString(response.headerValue(0)) == "good value");
        CHECK(ftlToString(response.headerName(2)) == "x-token");
        CHECK(ftlToString(response.headerName(3)) == "x-tab");
        CHECK(ftlToString(response.headerValue(3)) == "a\tb");
    }
}

void testHpackRfcVectors() {
    {
        hpackDecoder decoder;
        checkDecodedPairs("C.2.1", decoder,
                          "400a637573746f6d2d6b65790d637573746f6d2d686561646572",
                          {{"custom-key", "custom-header"}});
        CHECK(decoder.table().count() == 1u && decoder.table().size() == 55u);
    }
    {
        hpackDecoder decoder;
        checkDecodedPairs("C.2.2", decoder,
                          "040c2f73616d706c652f70617468",
                          {{":path", "/sample/path"}});
        CHECK(decoder.table().count() == 0u);
    }
    {
        hpackDecoder decoder;
        checkDecodedPairs("C.2.3", decoder,
                          "100870617373776f726406736563726574",
                          {{"password", "secret"}});
        CHECK(decoder.table().count() == 0u);
    }
    {
        hpackDecoder decoder;
        checkDecodedPairs("C.2.4", decoder, "82", {{":method", "GET"}});
    }

    hpackEncoder encoder;
    encoder.setHuffman(false);
    CHECK(encodeExact(encoder, {{":method", "GET"},
                                {":scheme", "http"},
                                {":path", "/"},
                                {":authority", "www.example.com"}}) ==
          "828684410f7777772e6578616d706c652e636f6d");
    CHECK(encodeExact(encoder, {{":method", "GET"},
                                {":scheme", "http"},
                                {":path", "/"},
                                {":authority", "www.example.com"},
                                {"cache-control", "no-cache"}}) ==
          "828684be58086e6f2d6361636865");
    CHECK(encodeExact(encoder, {{":method", "GET"},
                                {":scheme", "https"},
                                {":path", "/index.html"},
                                {":authority", "www.example.com"},
                                {"custom-key", "custom-value"}}) ==
          "828785bf400a637573746f6d2d6b65790c637573746f6d2d76616c7565");

    hpackEncoder huffmanEncoder;
    huffmanEncoder.setHuffman(true);
    CHECK(encodeExact(huffmanEncoder, {{":method", "GET"},
                                       {":scheme", "http"},
                                       {":path", "/"},
                                       {":authority", "www.example.com"}}) ==
          "828684418cf1e3c2e5f23a6ba0ab90f4ff");
    CHECK(encodeExact(huffmanEncoder, {{":method", "GET"},
                                       {":scheme", "http"},
                                       {":path", "/"},
                                       {":authority", "www.example.com"},
                                       {"cache-control", "no-cache"}}) ==
          "828684be5886a8eb10649cbf");
    CHECK(encodeExact(huffmanEncoder, {{":method", "GET"},
                                       {":scheme", "https"},
                                       {":path", "/index.html"},
                                       {":authority", "www.example.com"},
                                       {"custom-key", "custom-value"}}) ==
          "828785bf408825a849e95ba97d7f8925a849e95bb8e8b4bf");

    {
        hpackDecoder decoder;
        checkDecodedPairs(
            "C.3.1", decoder, "828684410f7777772e6578616d706c652e636f6d",
            {{":method", "GET"},
             {":scheme", "http"},
             {":path", "/"},
             {":authority", "www.example.com"}});
        CHECK(decoder.table().count() == 1u && decoder.table().size() == 57u);
        checkDecodedPairs(
            "C.3.2", decoder, "828684be58086e6f2d6361636865",
            {{":method", "GET"},
             {":scheme", "http"},
             {":path", "/"},
             {":authority", "www.example.com"},
             {"cache-control", "no-cache"}});
        CHECK(decoder.table().count() == 2u && decoder.table().size() == 110u);
        checkDecodedPairs(
            "C.3.3", decoder,
            "828785bf400a637573746f6d2d6b65790c637573746f6d2d76616c7565",
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/index.html"},
             {":authority", "www.example.com"},
             {"custom-key", "custom-value"}});
        CHECK(decoder.table().count() == 3u && decoder.table().size() == 164u);
    }
    {
        hpackDecoder decoder;
        checkDecodedPairs(
            "C.4.1", decoder, "828684418cf1e3c2e5f23a6ba0ab90f4ff",
            {{":method", "GET"},
             {":scheme", "http"},
             {":path", "/"},
             {":authority", "www.example.com"}});
        checkDecodedPairs(
            "C.4.2", decoder, "828684be5886a8eb10649cbf",
            {{":method", "GET"},
             {":scheme", "http"},
             {":path", "/"},
             {":authority", "www.example.com"},
             {"cache-control", "no-cache"}});
        checkDecodedPairs(
            "C.4.3", decoder,
            "828785bf408825a849e95ba97d7f8925a849e95bb8e8b4bf",
            {{":method", "GET"},
             {":scheme", "https"},
             {":path", "/index.html"},
             {":authority", "www.example.com"},
             {"custom-key", "custom-value"}});
    }

    hpackEncoder responseEncoder;
    responseEncoder.reset(256u);
    responseEncoder.setHuffman(false);
    CHECK(encodeExact(responseEncoder,
                      {{":status", "302"},
                       {"cache-control", "private"},
                       {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                       {"location", "https://www.example.com"}}) ==
          "4803333032580770726976617465611d4d6f6e2c203231204f637420323031332032303a31333a323120474d546e1768747470733a2f2f7777772e6578616d706c652e636f6d");
    CHECK(encodeExact(responseEncoder,
                      {{":status", "307"},
                       {"cache-control", "private"},
                       {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                       {"location", "https://www.example.com"}}) ==
          "4803333037c1c0bf");
    CHECK(encodeExact(
              responseEncoder,
              {{":status", "200"},
               {"cache-control", "private"},
               {"date", "Mon, 21 Oct 2013 20:13:22 GMT"},
               {"location", "https://www.example.com"},
               {"content-encoding", "gzip"},
               {"set-cookie",
                "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"}}) ==
          "88c1611d4d6f6e2c203231204f637420323031332032303a31333a323220474d54c05a04677a69707738666f6f3d4153444a4b48514b425a584f5157454f50495541585157454f49553b206d61782d6167653d333630303b2076657273696f6e3d31");

    hpackEncoder responseHuffmanEncoder;
    responseHuffmanEncoder.reset(256u);
    responseHuffmanEncoder.setHuffman(true);
    CHECK(encodeExact(responseHuffmanEncoder,
                      {{":status", "302"},
                       {"cache-control", "private"},
                       {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                       {"location", "https://www.example.com"}}) ==
          "488264025885aec3771a4b6196d07abe941054d444a8200595040b8166e082a62d1bff6e919d29ad171863c78f0b97c8e9ae82ae43d3");
    CHECK(encodeExact(responseHuffmanEncoder,
                      {{":status", "307"},
                       {"cache-control", "private"},
                       {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                       {"location", "https://www.example.com"}}) ==
          "4883640effc1c0bf");
    CHECK(encodeExact(
              responseHuffmanEncoder,
              {{":status", "200"},
               {"cache-control", "private"},
               {"date", "Mon, 21 Oct 2013 20:13:22 GMT"},
               {"location", "https://www.example.com"},
               {"content-encoding", "gzip"},
               {"set-cookie",
                "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"}}) ==
          "88c16196d07abe941054d444a8200595040b8166e084a62d1bffc05a839bd9ab77ad94e7821dd7f2e6c7b335dfdfcd5b3960d5af27087f3672c1ab270fb5291f9587316065c003ed4ee5b1063d5007");

    {
        hpackDecoder decoder;
        decoder.reset(256u);
        checkDecodedPairs(
            "C.5.1", decoder,
            "4803333032580770726976617465611d4d6f6e2c203231204f637420323031332032303a31333a323120474d546e1768747470733a2f2f7777772e6578616d706c652e636f6d",
            {{":status", "302"},
             {"cache-control", "private"},
             {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
             {"location", "https://www.example.com"}});
        CHECK(decoder.table().count() == 4u && decoder.table().size() == 222u);
        checkDecodedPairs("C.5.2", decoder, "4803333037c1c0bf",
                          {{":status", "307"},
                           {"cache-control", "private"},
                           {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                           {"location", "https://www.example.com"}});
        CHECK(decoder.table().count() == 4u && decoder.table().size() == 222u);
        checkDecodedPairs(
            "C.5.3", decoder,
            "88c1611d4d6f6e2c203231204f637420323031332032303a31333a323220474d54c05a04677a69707738666f6f3d4153444a4b48514b425a584f5157454f50495541585157454f49553b206d61782d6167653d333630303b2076657273696f6e3d31",
            {{":status", "200"},
             {"cache-control", "private"},
             {"date", "Mon, 21 Oct 2013 20:13:22 GMT"},
             {"location", "https://www.example.com"},
             {"content-encoding", "gzip"},
             {"set-cookie",
              "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"}});
        CHECK(decoder.table().count() == 3u && decoder.table().size() == 215u);
    }
    {
        hpackDecoder decoder;
        decoder.reset(256u);
        checkDecodedPairs(
            "C.6.1", decoder,
            "488264025885aec3771a4b6196d07abe941054d444a8200595040b8166e082a62d1bff6e919d29ad171863c78f0b97c8e9ae82ae43d3",
            {{":status", "302"},
             {"cache-control", "private"},
             {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
             {"location", "https://www.example.com"}});
        checkDecodedPairs("C.6.2", decoder, "4883640effc1c0bf",
                          {{":status", "307"},
                           {"cache-control", "private"},
                           {"date", "Mon, 21 Oct 2013 20:13:21 GMT"},
                           {"location", "https://www.example.com"}});
        checkDecodedPairs(
            "C.6.3", decoder,
            "88c16196d07abe941054d444a8200595040b8166e084a62d1bffc05a839bd9ab77ad94e7821dd7f2e6c7b335dfdfcd5b3960d5af27087f3672c1ab270fb5291f9587316065c003ed4ee5b1063d5007",
            {{":status", "200"},
             {"cache-control", "private"},
             {"date", "Mon, 21 Oct 2013 20:13:22 GMT"},
             {"location", "https://www.example.com"},
             {"content-encoding", "gzip"},
             {"set-cookie",
              "foo=ASDJKHQKBZXOQWEOPIUAXQWEOIU; max-age=3600; version=1"}});
        CHECK(decoder.table().count() == 3u && decoder.table().size() == 215u);
    }
}

void testFrameHelpers() {
    u8 header[9];
    CHECK(http2EncodeFrameHeader(header, sizeof(header), 0x010203u,
                                 http2FrameType::headers, 0x25u,
                                 0x80000005u) == 9u);
    CHECK(header[3] == static_cast<u8>(http2FrameType::headers));
    http2FrameHeader decoded;
    CHECK(http2DecodeFrameHeader(header, sizeof(header), &decoded));
    CHECK(decoded.length == 0x010203u && decoded.flags == 0x25u);
    CHECK(decoded.streamId == 5u);
    CHECK(http2EncodeFrameHeader(header, sizeof(header), 0x01000000u,
                                 http2FrameType::data, 0, 1) == 0u);
    CHECK(http2EncodeFrameHeader(header, 8u, 0u, http2FrameType::data, 0, 1) ==
          0u);

    u8 raw[13];
    CHECK(http2EncodeFrameHeader(raw, 9u, 4u, http2FrameType::settings, 0u,
                                 0u) == 9u);
    raw[9] = 0xABu;
    raw[10] = 0xCDu;
    raw[11] = 0xEFu;
    raw[12] = 0x01u;
    http2Frame frame;
    usize consumed = 0;
    http2Error error = http2Error::protocolError;
    CHECK(http2ParseFrame(raw, sizeof(raw), 16384u, &frame, &consumed,
                          &error));
    CHECK(error == http2Error::none && consumed == sizeof(raw));
    CHECK(frame.header.type == http2FrameType::settings &&
          frame.payload.Length == 4u && frame.payload.Data[0] == 0xABu);
    CHECK(!http2ParseFrame(raw, 12u, 16384u, &frame, &consumed, &error));
    CHECK(error == http2Error::none);
    CHECK(!http2ParseFrame(raw, sizeof(raw), 3u, &frame, &consumed, &error));
    CHECK(error == http2Error::frameSizeError);
    CHECK(std::string(http2FrameTypeName(http2FrameType::settings)) ==
          "settings");
    CHECK(std::string(http2ErrorName(http2Error::compressionError)) ==
          "compression_error");
}

struct rawFrame {
    std::uint8_t type = 0;
    std::uint8_t flags = 0;
    std::uint32_t streamId = 0;
    std::vector<std::uint8_t> payload;
};

void appendFrameBytes(std::vector<std::uint8_t>& out, http2FrameType type,
                      std::uint8_t flags, std::uint32_t streamId,
                      const std::uint8_t* payload, std::size_t length) {
    u8 header[9];
    CHECK(http2EncodeFrameHeader(header, sizeof(header),
                                 static_cast<u32>(length), type, flags,
                                 streamId) == 9u);
    out.insert(out.end(), header, header + 9);
    if (length != 0 && payload != nullptr) {
        out.insert(out.end(), payload, payload + length);
    }
}

void appendFrameBytes(std::vector<std::uint8_t>& out, http2FrameType type,
                      std::uint8_t flags, std::uint32_t streamId,
                      const std::vector<std::uint8_t>& payload) {
    appendFrameBytes(out, type, flags, streamId, payload.data(),
                     payload.size());
}

std::vector<rawFrame> parseFrames(const std::vector<std::uint8_t>& data) {
    std::vector<rawFrame> frames;
    std::size_t offset = 0;
    while (offset + 9u <= data.size()) {
        const std::size_t length =
            (static_cast<std::size_t>(data[offset]) << 16u) |
            (static_cast<std::size_t>(data[offset + 1u]) << 8u) |
            static_cast<std::size_t>(data[offset + 2u]);
        if (offset + 9u + length > data.size()) {
            CHECK(false);
            break;
        }
        rawFrame frame;
        frame.type = data[offset + 3u];
        frame.flags = data[offset + 4u];
        frame.streamId =
            (static_cast<std::uint32_t>(data[offset + 5u] & 0x7Fu) << 24u) |
            (static_cast<std::uint32_t>(data[offset + 6u]) << 16u) |
            (static_cast<std::uint32_t>(data[offset + 7u]) << 8u) |
            static_cast<std::uint32_t>(data[offset + 8u]);
        frame.payload.assign(data.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 9u),
                             data.begin() +
                                 static_cast<std::ptrdiff_t>(offset + 9u +
                                                             length));
        frames.push_back(std::move(frame));
        offset += 9u + length;
    }
    CHECK(offset == data.size());
    return frames;
}

std::vector<rawFrame> takeFrames(http2Session& session) {
    std::vector<std::uint8_t> bytes(session.outputSize());
    if (!bytes.empty()) {
        std::memcpy(bytes.data(), session.outputData(), bytes.size());
    }
    session.consumeOutput(bytes.size());
    return parseFrames(bytes);
}

std::vector<std::uint8_t> makeSettingsPayload(
    std::initializer_list<std::pair<std::uint16_t, std::uint32_t>> entries) {
    std::vector<std::uint8_t> payload;
    for (const auto& entry : entries) {
        u8 item[6];
        http2WriteU16(item, entry.first);
        http2WriteU32(item + 2, entry.second);
        payload.insert(payload.end(), item, item + 6);
    }
    return payload;
}

std::vector<std::uint8_t> windowUpdatePayload(std::uint32_t increment) {
    std::vector<std::uint8_t> payload(4u);
    http2WriteU32(payload.data(), increment & 0x7FFFFFFFu);
    return payload;
}

struct echoContext {
    int calls = 0;
    std::string method;
    std::string path;
    std::string authority;
    pairList headers;
    std::string body;
    std::vector<std::uint8_t> big;
    std::vector<std::uint8_t> leaseBody;
    int leaseReleases = 0;
    u64 leaseArg0 = 0;
    u64 leaseArg1 = 0;
};

void testLeaseRelease(void* context, u64 arg0, u64 arg1) noexcept {
    echoContext* state = static_cast<echoContext*>(context);
    ++state->leaseReleases;
    state->leaseArg0 = arg0;
    state->leaseArg1 = arg1;
}

void testHandler(const http2Request& request, http2Response& response,
                 void* context) noexcept {
    echoContext* state = static_cast<echoContext*>(context);
    ++state->calls;
    state->method = ftlToString(request.method);
    state->path = ftlToString(request.path);
    state->authority = ftlToString(request.authority);
    state->headers.clear();
    for (usize i = 0; i < request.headers.size(); ++i) {
        state->headers.emplace_back(ftlToString(request.headers[i].name),
                                    ftlToString(request.headers[i].value));
    }
    state->body.clear();
    if (request.bodySize() != 0 && request.bodyData() != nullptr) {
        state->body.assign(
            reinterpret_cast<const char*>(request.bodyData()),
            request.bodySize());
    }
    if (request.pathEquals("/big")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        response.body(state->big.data(), state->big.size());
    } else if (request.pathEquals("/echo")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        response.body(request.bodyData(), request.bodySize());
    } else if (request.pathEquals("/headers")) {
        const ftl::string* value = request.header("x-custom");
        response.status(200u);
        response.header("x-echo", value != nullptr ? value->c_str() : "none");
        response.body("ok");
    } else if (request.pathEquals("/badheaders")) {
        (void)response.header("bad\r\nname", "x");
        (void)response.header("Upper-Case", "x");
        (void)response.header(" bad", "x");
        (void)response.header("x-ok", "bad\r\nvalue");
        (void)response.header("x-ok", " value");
        (void)response.header("x-ok", "\tvalue");
        (void)response.header(":status", "999");
        (void)response.header("x-good", "yes");
        response.status(200u);
        response.body("ok");
    } else if (request.pathEquals("/tab")) {
        response.status(200u);
        response.header("x-tab", "a\tb");
        response.body("tabok");
    } else if (request.pathEquals("/badcl")) {
        response.status(200u);
        response.header("content-length", "999");
        response.header("content-length", "888");
        response.header("x-cl", "yes");
        response.body("abc");
    } else if (request.pathEquals("/badcl204")) {
        response.status(204u);
        response.header("content-length", "999");
        response.header("x-cl", "no");
        response.body("abc");
    } else if (request.pathEquals("/created")) {
        response.status(201u);
        response.body("created");
    } else if (request.pathEquals("/empty")) {
        response.status(204u);
    } else if (request.pathEquals("/lease")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        if (!state->leaseBody.empty()) {
            response.body(state->leaseBody.data(), state->leaseBody.size());
        }
        http2BodyLease lease;
        lease.arm(state, 1u, 2u, &testLeaseRelease);
        response.setBodyLease(static_cast<http2BodyLease&&>(lease));
    } else {
        response.status(404u);
        response.header("content-type", "text/plain");
        response.body("not found");
    }
}

void beginSession(http2Session& session, echoContext& context,
                  const http2SessionConfig& config,
                  const std::vector<std::uint8_t>& settingsPayload = {},
                  std::vector<rawFrame>* serverSettings = nullptr) {
    session.configure(config);
    session.setRequestHandler(testHandler, &context);
    session.start();
    std::vector<rawFrame> initial = takeFrames(session);
    CHECK(initial.size() == 1u);
    if (!initial.empty()) {
        CHECK(initial[0].type ==
              static_cast<std::uint8_t>(http2FrameType::settings));
        CHECK(initial[0].flags == 0u && initial[0].streamId == 0u);
        CHECK(initial[0].payload.size() >= 6u);
    }
    if (serverSettings != nullptr) {
        *serverSettings = initial;
    }
    std::vector<std::uint8_t> input;
    const char* preface = http2ConnectionPreface;
    input.insert(input.end(), preface, preface + http2ConnectionPrefaceLength);
    appendFrameBytes(input, http2FrameType::settings, 0u, 0u,
                     settingsPayload);
    session.onInput(input.data(), input.size());
    std::vector<rawFrame> ack = takeFrames(session);
    CHECK(ack.size() == 1u);
    if (!ack.empty()) {
        CHECK(ack[0].type ==
              static_cast<std::uint8_t>(http2FrameType::settings));
        CHECK((ack[0].flags & http2FlagAck) != 0u);
        CHECK(ack[0].streamId == 0u && ack[0].payload.empty());
    }
}

struct requestSpec {
    const char* method = "GET";
    const char* scheme = "http";
    const char* path = "/";
    const char* authority = "127.0.0.1";
    const char* extraName = nullptr;
    const char* extraValue = nullptr;
};

std::vector<std::uint8_t> encodeRequest(hpackEncoder& encoder,
                                        const requestSpec& spec) {
    ftl::vector<hpackField> fields;
    addField(fields, ":method", spec.method);
    addField(fields, ":scheme", spec.scheme);
    addField(fields, ":path", spec.path);
    addField(fields, ":authority", spec.authority);
    if (spec.extraName != nullptr && spec.extraValue != nullptr) {
        addField(fields, spec.extraName, spec.extraValue);
    }
    ftl::vector<u8> bytes;
    CHECK(encoder.encode(fields.data(), fields.size(), &bytes));
    return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
}

std::vector<std::uint8_t> encodeRequestWithHeaders(
    hpackEncoder& encoder, const requestSpec& spec, rawPairs extraHeaders) {
    ftl::vector<hpackField> fields;
    addField(fields, ":method", spec.method);
    addField(fields, ":scheme", spec.scheme);
    addField(fields, ":path", spec.path);
    addField(fields, ":authority", spec.authority);
    for (const auto& item : extraHeaders) {
        addField(fields, item.first, item.second);
    }
    ftl::vector<u8> bytes;
    CHECK(encoder.encode(fields.data(), fields.size(), &bytes));
    return std::vector<std::uint8_t>(bytes.begin(), bytes.end());
}

bool extractResponseHeaders(const std::vector<rawFrame>& frames,
                            std::uint32_t streamId, hpackDecoder& decoder,
                            pairList* headers, bool* endStream) {
    std::vector<std::uint8_t> block;
    bool started = false;
    bool ended = false;
    std::uint8_t firstFlags = 0;
    for (const rawFrame& frame : frames) {
        if (!started) {
            if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::headers) &&
                frame.streamId == streamId) {
                started = true;
                firstFlags = frame.flags;
                block.insert(block.end(), frame.payload.begin(),
                             frame.payload.end());
                if ((frame.flags & http2FlagEndHeaders) != 0u) {
                    ended = true;
                }
            }
        } else if (frame.type ==
                       static_cast<std::uint8_t>(
                           http2FrameType::continuation) &&
                   frame.streamId == streamId) {
            block.insert(block.end(), frame.payload.begin(),
                         frame.payload.end());
            if ((frame.flags & http2FlagEndHeaders) != 0u) {
                ended = true;
            }
        }
    }
    CHECK(started);
    CHECK(ended);
    if (!started || !ended) {
        return false;
    }
    ftl::vector<hpackField> fields;
    const hpackError error =
        decoder.decode(block.data(), block.size(), &fields);
    CHECK(error == hpackError::none);
    if (error != hpackError::none) {
        return false;
    }
    headers->clear();
    for (usize i = 0; i < fields.size(); ++i) {
        headers->emplace_back(ftlToString(fields[i].name),
                              ftlToString(fields[i].value));
    }
    if (endStream != nullptr) {
        *endStream = (firstFlags & http2FlagEndStream) != 0u;
    }
    return true;
}

void collectStreamData(const std::vector<rawFrame>& frames,
                       std::uint32_t streamId, std::vector<std::uint8_t>* data,
                       bool* sawEndStream, std::size_t* frameCount = nullptr) {
    for (const rawFrame& frame : frames) {
        if (frame.type == static_cast<std::uint8_t>(http2FrameType::data) &&
            frame.streamId == streamId) {
            data->insert(data->end(), frame.payload.begin(),
                         frame.payload.end());
            if (frameCount != nullptr) {
                ++(*frameCount);
            }
            if ((frame.flags & http2FlagEndStream) != 0u &&
                sawEndStream != nullptr) {
                *sawEndStream = true;
            }
        }
    }
}

bool findGoAway(const std::vector<rawFrame>& frames, std::uint32_t* errorCode,
                std::uint32_t* lastStreamId = nullptr) {
    for (const rawFrame& frame : frames) {
        if (frame.type == static_cast<std::uint8_t>(http2FrameType::goaway) &&
            frame.streamId == 0u && frame.payload.size() >= 8u) {
            if (lastStreamId != nullptr) {
                *lastStreamId =
                    http2ReadU32(frame.payload.data()) & 0x7FFFFFFFu;
            }
            if (errorCode != nullptr) {
                *errorCode = http2ReadU32(frame.payload.data() + 4u);
            }
            return true;
        }
    }
    return false;
}

bool findRstStream(const std::vector<rawFrame>& frames,
                   std::uint32_t streamId, http2Error* errorCode) {
    for (const rawFrame& frame : frames) {
        if (frame.type ==
                static_cast<std::uint8_t>(http2FrameType::rstStream) &&
            frame.streamId == streamId && frame.payload.size() == 4u) {
            if (errorCode != nullptr) {
                *errorCode = static_cast<http2Error>(
                    http2ReadU32(frame.payload.data()));
            }
            return true;
        }
    }
    return false;
}


void testSessionHandshakeAndControl() {
    http2Session session;
    echoContext context;
    std::vector<rawFrame> serverSettings;
    beginSession(session, context, http2SessionConfig(), {}, &serverSettings);
    CHECK(session.isStarted() && !session.isClosed());
    CHECK(serverSettings.size() == 1u);

    // Server SETTINGS advertises the configured values.
    if (!serverSettings.empty()) {
        bool sawConcurrent = false;
        bool sawInitialWindow = false;
        bool sawMaxFrame = false;
        bool sawHeaderList = false;
        bool sawHeaderTable = false;
        const std::vector<std::uint8_t>& payload = serverSettings[0].payload;
        for (std::size_t offset = 0; offset + 6u <= payload.size();
             offset += 6u) {
            const u16 id = http2ReadU16(payload.data() + offset);
            const u32 value = http2ReadU32(payload.data() + offset + 2u);
            if (id == 0x1u && value == 4096u) {
                sawHeaderTable = true;
            } else if (id == 0x3u && value == 100u) {
                sawConcurrent = true;
            } else if (id == 0x4u && value == 65535u) {
                sawInitialWindow = true;
            } else if (id == 0x5u && value == 16384u) {
                sawMaxFrame = true;
            } else if (id == 0x6u && value == 65536u) {
                sawHeaderList = true;
            }
        }
        CHECK(sawHeaderTable && sawConcurrent && sawInitialWindow &&
              sawMaxFrame && sawHeaderList);
    }

    // Client ACK of the server SETTINGS is accepted silently.
    {
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::settings, http2FlagAck, 0u,
                         nullptr, 0u);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
        CHECK(!session.isClosed());
    }
    // PING ping -> ACK echo.
    {
        const std::uint8_t ping[8] = {1, 2, 3, 4, 5, 6, 7, 8};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::ping, 0u, 0u, ping, 8u);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(frames.size() == 1u);
        if (!frames.empty()) {
            CHECK(frames[0].type ==
                  static_cast<std::uint8_t>(http2FrameType::ping));
            CHECK((frames[0].flags & http2FlagAck) != 0u);
            CHECK(frames[0].payload.size() == 8u);
            CHECK(std::memcmp(frames[0].payload.data(), ping, 8u) == 0);
        }
    }
    // PING ACK is ignored.
    {
        const std::uint8_t ping[8] = {8, 7, 6, 5, 4, 3, 2, 1};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::ping, http2FlagAck, 0u, ping,
                         8u);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
    }
    // Unknown frame types are ignored.
    {
        const std::uint8_t data[3] = {0xAAu, 0xBBu, 0xCCu};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input,
                         static_cast<http2FrameType>(0x42u), 0x7Fu, 0u, data,
                         3u);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
    }
    // PRIORITY is accepted and ignored (non-self dependency).
    {
        std::vector<std::uint8_t> payload(5u);
        http2WriteU32(payload.data(), 0u);
        payload[4] = 15u;
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::priority, 0u, 1u, payload);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
    }
    // PRIORITY self dependency -> RST_STREAM PROTOCOL_ERROR.
    {
        std::vector<std::uint8_t> payload(5u);
        http2WriteU32(payload.data(), 1u);
        payload[4] = 16u;
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::priority, 0u, 1u, payload);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(frames.size() == 1u);
        if (!frames.empty()) {
            CHECK(frames[0].type ==
                  static_cast<std::uint8_t>(http2FrameType::rstStream));
            CHECK(frames[0].streamId == 1u);
            CHECK(http2ReadU32(frames[0].payload.data()) ==
                  static_cast<u32>(http2Error::protocolError));
        }
    }
    // RST_STREAM on idle stream -> GOAWAY PROTOCOL_ERROR.
    {
        std::vector<std::uint8_t> payload(4u);
        http2WriteU32(payload.data(),
                      static_cast<u32>(http2Error::cancel));
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::rstStream, 0u, 7u, payload);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
        CHECK(session.isClosed() && session.closeRequested());
    }
}

void testSessionRequestResponse() {
    http2Session session;
    echoContext context;
    beginSession(session, context, http2SessionConfig());
    hpackEncoder requestEncoder;
    requestEncoder.setHuffman(true);
    hpackDecoder responseDecoder;

    // First request: GET /headers with x-custom, sent byte-by-byte.
    {
        requestSpec spec;
        spec.path = "/headers";
        spec.extraName = "x-custom";
        spec.extraValue = "abc123";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        for (std::size_t i = 0; i < input.size(); ++i) {
            session.onInput(&input[i], 1u);
        }
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 1);
        CHECK(context.method == "GET" && context.path == "/headers");
        CHECK(context.authority == "127.0.0.1");
        bool hasCustom = false;
        for (const auto& header : context.headers) {
            if (header.first == "x-custom" && header.second == "abc123") {
                hasCustom = true;
            }
        }
        CHECK(hasCustom);
        pairList responseHeaders;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder,
                                     &responseHeaders, &headerEndStream));
        CHECK(!headerEndStream);
        bool sawStatus = false;
        bool sawEcho = false;
        for (const auto& header : responseHeaders) {
            if (header.first == ":status" && header.second == "200") {
                sawStatus = true;
            }
            if (header.first == "x-echo" && header.second == "abc123") {
                sawEcho = true;
            }
        }
        CHECK(sawStatus && sawEcho);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 1u, &data, &endStream);
        CHECK(endStream);
        CHECK(std::string(data.begin(), data.end()) == "ok");
    }

    // Second request on stream 3: POST /echo with CONTINUATION and padded DATA.
    {
        requestSpec spec;
        spec.method = "POST";
        spec.path = "/echo";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        CHECK(block.size() >= 2u);
        const std::size_t split = block.size() / 2u;
        const std::vector<std::uint8_t> firstPart(block.begin(),
                                                  block.begin() +
                                                      static_cast<std::ptrdiff_t>(
                                                          split));
        const std::vector<std::uint8_t> secondPart(
            block.begin() + static_cast<std::ptrdiff_t>(split), block.end());
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, 0u, 3u, firstPart);
        appendFrameBytes(input, http2FrameType::continuation,
                         http2FlagEndHeaders, 3u, secondPart);
        const std::uint8_t padded[] = {3u, 'h', 'e', 'l', 'l', 'o', 0u, 0u,
                                       0u};
        appendFrameBytes(input, http2FrameType::data, http2FlagPadded, 3u,
                         padded, sizeof(padded));
        const std::uint8_t world[] = {'w', 'o', 'r', 'l', 'd'};
        appendFrameBytes(input, http2FrameType::data, http2FlagEndStream, 3u,
                         world, sizeof(world));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 2);
        CHECK(context.method == "POST" && context.path == "/echo");
        CHECK(context.body == "helloworld");
        // Flow-control updates were emitted for the received DATA payloads.
        bool sawConnectionUpdate = false;
        bool sawStreamUpdate = false;
        for (const rawFrame& frame : frames) {
            if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::windowUpdate) &&
                frame.streamId == 0u) {
                sawConnectionUpdate = true;
            }
            if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::windowUpdate) &&
                frame.streamId == 3u) {
                sawStreamUpdate = true;
            }
        }
        CHECK(sawConnectionUpdate && sawStreamUpdate);
        pairList responseHeaders;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder,
                                     &responseHeaders, &headerEndStream));
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 3u, &data, &endStream);
        CHECK(endStream);
        CHECK(std::string(data.begin(), data.end()) == "helloworld");
    }

    // Third request: handler tries invalid response headers; only valid ones
    // reach HPACK and the peer.
    {
        requestSpec spec;
        spec.path = "/badheaders";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         5u, block);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 3);
        pairList responseHeaders;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 5u, responseDecoder,
                                     &responseHeaders, &headerEndStream));
        bool sawStatus = false;
        bool sawGood = false;
        for (const auto& header : responseHeaders) {
            if (header.first == ":status" && header.second == "200") {
                sawStatus = true;
            }
            if (header.first == "x-good" && header.second == "yes") {
                sawGood = true;
            }
            CHECK(header.first.find('\r') == std::string::npos);
            CHECK(header.first.find('\n') == std::string::npos);
            CHECK(header.first.find(' ') == std::string::npos);
            CHECK(header.second.find('\r') == std::string::npos);
            CHECK(header.second.find('\n') == std::string::npos);
            CHECK(header.second.find('\t') == std::string::npos);
            if (!header.first.empty() && header.first[0] != ':') {
                for (const char c : header.first) {
                    CHECK(!(c >= 'A' && c <= 'Z'));
                }
            }
        }
        CHECK(sawStatus && sawGood);
        CHECK(responseHeaders.size() == 2u);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 5u, &data, &endStream);
        CHECK(endStream);
        CHECK(std::string(data.begin(), data.end()) == "ok");
    }
}

void testSessionFlowControlAndSettings() {
    // Large response with default 64K windows: DATA stops at 65535 and resumes
    // after connection + stream WINDOW_UPDATE.
    {
        http2Session session;
        echoContext context;
        context.big.resize(200000u);
        for (std::size_t i = 0; i < context.big.size(); ++i) {
            context.big[i] = static_cast<std::uint8_t>((i * 31u + 7u) & 0xFFu);
        }
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestEncoder.setHuffman(true);
        hpackDecoder responseDecoder;
        requestSpec spec;
        spec.path = "/big";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(input.data(), input.size());
        std::vector<rawFrame> frames = takeFrames(session);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder, &headers,
                                     &headerEndStream));
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 1u, &data, &endStream);
        CHECK(data.size() == 65535u);
        CHECK(!endStream && !headerEndStream);
        for (const rawFrame& frame : frames) {
            if (frame.type ==
                static_cast<std::uint8_t>(http2FrameType::data)) {
                CHECK(frame.payload.size() <= 16384u);
            }
        }
        for (int round = 0; round < 8 && data.size() < context.big.size();
             ++round) {
            std::vector<std::uint8_t> updateInput;
            appendFrameBytes(updateInput, http2FrameType::windowUpdate, 0u,
                             0u, windowUpdatePayload(65535u));
            appendFrameBytes(updateInput, http2FrameType::windowUpdate, 0u,
                             1u, windowUpdatePayload(65535u));
            session.onInput(updateInput.data(), updateInput.size());
            frames = takeFrames(session);
            collectStreamData(frames, 1u, &data, &endStream);
            for (const rawFrame& frame : frames) {
                if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::data)) {
                    CHECK(frame.payload.size() <= 16384u);
                }
            }
        }
        CHECK(endStream);
        CHECK(data.size() == context.big.size());
        CHECK(std::memcmp(data.data(), context.big.data(),
                          context.big.size()) == 0);
    }

    // Client INITIAL_WINDOW_SIZE and MAX_FRAME_SIZE are honored.
    {
        http2Session session;
        echoContext context;
        context.big.resize(200000u);
        for (std::size_t i = 0; i < context.big.size(); ++i) {
            context.big[i] = static_cast<std::uint8_t>((i * 17u + 3u) & 0xFFu);
        }
        const std::vector<std::uint8_t> settings = makeSettingsPayload(
            {{0x4u, 1024u}, {0x5u, 20000u}, {0x1u, 128u}, {0x2u, 0u},
             {0x3u, 16u}, {0x6u, 4096u}});
        beginSession(session, context, http2SessionConfig(), settings);
        hpackEncoder requestEncoder;
        hpackDecoder responseDecoder;
        requestSpec spec;
        spec.path = "/big";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(input.data(), input.size());
        std::vector<rawFrame> frames = takeFrames(session);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder, &headers,
                                     &headerEndStream));
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 1u, &data, &endStream);
        CHECK(data.size() == 1024u);
        std::vector<std::uint8_t> updateInput;
        appendFrameBytes(updateInput, http2FrameType::windowUpdate, 0u, 1u,
                         windowUpdatePayload(25000u));
        session.onInput(updateInput.data(), updateInput.size());
        frames = takeFrames(session);
        std::size_t maxDataFrame = 0;
        for (const rawFrame& frame : frames) {
            if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::data) &&
                frame.streamId == 1u) {
                if (frame.payload.size() > maxDataFrame) {
                    maxDataFrame = frame.payload.size();
                }
            }
        }
        CHECK(maxDataFrame == 20000u);
    }

    // Invalid SETTINGS values are rejected with the right connection error.
    {
        struct invalidCase {
            std::vector<std::uint8_t> payload;
            http2Error expected;
        };
        std::vector<invalidCase> cases;
        cases.push_back({makeSettingsPayload({{0x5u, 100u}}),
                         http2Error::protocolError});
        cases.push_back({makeSettingsPayload({{0x4u, 0x80000000u}}),
                         http2Error::flowControlError});
        cases.push_back({makeSettingsPayload({{0x2u, 2u}}),
                         http2Error::protocolError});
        cases.push_back({std::vector<std::uint8_t>{0, 1, 2, 3, 4},
                         http2Error::frameSizeError});
        for (const invalidCase& item : cases) {
            http2Session session;
            echoContext context;
            session.configure(http2SessionConfig());
            session.setRequestHandler(testHandler, &context);
            session.start();
            (void)takeFrames(session);
            std::vector<std::uint8_t> input;
            const char* preface = http2ConnectionPreface;
            input.insert(input.end(), preface,
                         preface + http2ConnectionPrefaceLength);
            appendFrameBytes(input, http2FrameType::settings, 0u, 0u,
                             item.payload);
            session.onInput(input.data(), input.size());
            const std::vector<rawFrame> frames = takeFrames(session);
            std::uint32_t error = 0;
            CHECK(findGoAway(frames, &error));
            CHECK(error == static_cast<std::uint32_t>(item.expected));
            CHECK(session.lastError() == item.expected);
            CHECK(session.isClosed() && session.closeRequested());
        }
    }
}

void testSessionErrorsAndLimits() {
    // Malformed HPACK -> GOAWAY COMPRESSION_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        const std::uint8_t badBlock[] = {0x80u};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, badBlock, sizeof(badBlock));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(
                            http2Error::compressionError));
        CHECK(session.lastError() == http2Error::compressionError);
    }
    // Oversized frame header -> GOAWAY FRAME_SIZE_ERROR without payload bytes.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        u8 header[9];
        CHECK(http2EncodeFrameHeader(header, sizeof(header), 16385u,
                                     http2FrameType::data, 0u, 1u) == 9u);
        session.onInput(header, sizeof(header));
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::frameSizeError));
        CHECK(session.lastError() == http2Error::frameSizeError);
    }
    // Semantic header error is a stream error; connection stays usable.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        hpackEncoder badEncoder;
        ftl::vector<hpackField> badFields;
        addField(badFields, ":method", "GET");
        addField(badFields, ":scheme", "http");
        addField(badFields, ":path", "/headers");
        addField(badFields, ":authority", "127.0.0.1");
        addField(badFields, "X-Test", "bad");
        ftl::vector<u8> badBlock;
        CHECK(badEncoder.encode(badFields.data(), badFields.size(),
                                &badBlock));
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, std::vector<std::uint8_t>(badBlock.begin(),
                                                       badBlock.end()));
        session.onInput(input.data(), input.size());
        std::vector<rawFrame> frames = takeFrames(session);
        CHECK(frames.size() == 1u);
        if (!frames.empty()) {
            CHECK(frames[0].type ==
                  static_cast<std::uint8_t>(http2FrameType::rstStream));
            CHECK(frames[0].streamId == 1u);
            CHECK(http2ReadU32(frames[0].payload.data()) ==
                  static_cast<u32>(http2Error::protocolError));
        }
        CHECK(!session.isClosed());
        CHECK(context.calls == 0);
        requestSpec spec;
        spec.path = "/headers";
        const std::vector<std::uint8_t> goodBlock =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> second;
        appendFrameBytes(second, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         3u, goodBlock);
        session.onInput(second.data(), second.size());
        frames = takeFrames(session);
        CHECK(context.calls == 1);
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder,
                                     &responseHeaders, nullptr));
    }
    // PUSH_PROMISE from client -> connection PROTOCOL_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        const std::uint8_t payload[] = {0, 0, 0, 2, 0x82u};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::pushPromise,
                         http2FlagEndHeaders, 1u, payload, sizeof(payload));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    // HEADERS without END_HEADERS interrupted by PING -> GOAWAY PROTOCOL_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        std::vector<std::uint8_t> input;
        const std::uint8_t fragment[] = {0x82u};
        appendFrameBytes(input, http2FrameType::headers, 0u, 1u, fragment,
                         sizeof(fragment));
        const std::uint8_t ping[8] = {0};
        appendFrameBytes(input, http2FrameType::ping, 0u, 0u, ping, 8u);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    // CONTINUATION without preceding HEADERS -> GOAWAY PROTOCOL_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        const std::uint8_t fragment[] = {0x82u};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::continuation,
                         http2FlagEndHeaders, 1u, fragment, sizeof(fragment));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    // RST_STREAM on an open stream cancels it and connection remains usable.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec postSpec;
        postSpec.method = "POST";
        postSpec.path = "/echo";
        const std::vector<std::uint8_t> postBlock =
            encodeRequest(requestEncoder, postSpec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, http2FlagEndHeaders,
                         1u, postBlock);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
        std::vector<std::uint8_t> rst(4u);
        http2WriteU32(rst.data(), static_cast<u32>(http2Error::cancel));
        std::vector<std::uint8_t> cancelInput;
        appendFrameBytes(cancelInput, http2FrameType::rstStream, 0u, 1u, rst);
        session.onInput(cancelInput.data(), cancelInput.size());
        CHECK(takeFrames(session).empty());
        CHECK(session.stats().resets == 1u);
        CHECK(context.calls == 0);
        requestSpec getSpec;
        getSpec.path = "/headers";
        const std::vector<std::uint8_t> getBlock =
            encodeRequest(requestEncoder, getSpec);
        std::vector<std::uint8_t> second;
        appendFrameBytes(second, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         3u, getBlock);
        session.onInput(second.data(), second.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 1);
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder,
                                     &responseHeaders, nullptr));
    }
    // Invalid padding and zero WINDOW_UPDATE -> connection errors.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec postSpec;
        postSpec.method = "POST";
        postSpec.path = "/echo";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, postSpec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, http2FlagEndHeaders,
                         1u, block);
        const std::uint8_t badPadded[] = {5u, 'a', 'b'};
        appendFrameBytes(input, http2FrameType::data, http2FlagPadded, 1u,
                         badPadded, sizeof(badPadded));
        session.onInput(input.data(), input.size());
        std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::windowUpdate, 0u, 0u,
                         windowUpdatePayload(0u));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::windowUpdate, 0u, 0u,
                         windowUpdatePayload(0x7FFFFFFFu));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error ==
              static_cast<std::uint32_t>(http2Error::flowControlError));
    }
    // Invalid PING payload length -> GOAWAY FRAME_SIZE_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        const std::uint8_t ping[7] = {0};
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::ping, 0u, 0u, ping,
                         sizeof(ping));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::frameSizeError));
    }
    // Even client stream id -> GOAWAY PROTOCOL_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/headers";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         2u, block);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    // Reusing a closed stream id -> GOAWAY PROTOCOL_ERROR.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/headers";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> first;
        appendFrameBytes(first, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(first.data(), first.size());
        (void)takeFrames(session);
        CHECK(context.calls == 1);
        std::vector<std::uint8_t> reuse;
        appendFrameBytes(reuse, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(reuse.data(), reuse.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 0;
        CHECK(findGoAway(frames, &error));
        CHECK(error == static_cast<std::uint32_t>(http2Error::protocolError));
    }
    // Graceful GOAWAY drains active streams and refuses new ones.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec postSpec;
        postSpec.method = "POST";
        postSpec.path = "/echo";
        const std::vector<std::uint8_t> postBlock =
            encodeRequest(requestEncoder, postSpec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, http2FlagEndHeaders,
                         1u, postBlock);
        session.onInput(input.data(), input.size());
        CHECK(takeFrames(session).empty());
        session.shutdown();
        std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 1;
        std::uint32_t lastStreamId = 0;
        CHECK(findGoAway(frames, &error, &lastStreamId));
        CHECK(error == 0u && lastStreamId == 1u);
        CHECK(!session.closeRequested());
        requestSpec getSpec;
        getSpec.path = "/headers";
        const std::vector<std::uint8_t> getBlock =
            encodeRequest(requestEncoder, getSpec);
        std::vector<std::uint8_t> refusedInput;
        appendFrameBytes(refusedInput, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         3u, getBlock);
        session.onInput(refusedInput.data(), refusedInput.size());
        frames = takeFrames(session);
        CHECK(frames.size() == 1u);
        if (!frames.empty()) {
            CHECK(frames[0].type ==
                  static_cast<std::uint8_t>(http2FrameType::rstStream));
            CHECK(frames[0].streamId == 3u);
            CHECK(http2ReadU32(frames[0].payload.data()) ==
                  static_cast<u32>(http2Error::refusedStream));
        }
        CHECK(context.calls == 0);
        std::vector<std::uint8_t> endInput;
        appendFrameBytes(endInput, http2FrameType::data, http2FlagEndStream,
                         1u, nullptr, 0u);
        session.onInput(endInput.data(), endInput.size());
        frames = takeFrames(session);
        CHECK(context.calls == 1);
        CHECK(session.closeRequested());
    }
    // Stream receive window overflow -> RST_STREAM FLOW_CONTROL_ERROR.
    {
        http2Session session;
        echoContext context;
        http2SessionConfig config;
        config.initialWindowSize = 8u;
        beginSession(session, context, config);
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.method = "POST";
        spec.path = "/echo";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, http2FlagEndHeaders,
                         1u, block);
        const std::uint8_t data[10] = {0};
        appendFrameBytes(input, http2FrameType::data, 0u, 1u, data,
                         sizeof(data));
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        bool sawReset = false;
        for (const rawFrame& frame : frames) {
            if (frame.type ==
                    static_cast<std::uint8_t>(http2FrameType::rstStream) &&
                frame.streamId == 1u) {
                sawReset = true;
                CHECK(http2ReadU32(frame.payload.data()) ==
                      static_cast<u32>(http2Error::flowControlError));
            }
        }
        CHECK(sawReset);
        CHECK(!session.isClosed());
    }
    // Request body limit -> 413 response.
    {
        http2Session session;
        echoContext context;
        http2SessionConfig config;
        config.maxBodyBytes = 8u;
        beginSession(session, context, config);
        hpackEncoder requestEncoder;
        requestSpec postSpec;
        postSpec.method = "POST";
        postSpec.path = "/echo";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, postSpec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers, http2FlagEndHeaders,
                         1u, block);
        const std::uint8_t chunk[] = "0123456789";
        appendFrameBytes(input, http2FrameType::data, http2FlagEndStream, 1u,
                         chunk, 10u);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 0);
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder,
                                     &responseHeaders, nullptr));
        bool saw413 = false;
        for (const auto& header : responseHeaders) {
            if (header.first == ":status" && header.second == "413") {
                saw413 = true;
            }
        }
        CHECK(saw413);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 1u, &data, &endStream);
        CHECK(endStream && contains(std::string(data.begin(), data.end()),
                                    "413"));
    }
    // GOAWAY graceful shutdown.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        session.shutdown();
        const std::vector<rawFrame> frames = takeFrames(session);
        std::uint32_t error = 1;
        CHECK(findGoAway(frames, &error));
        CHECK(error == 0u);
        CHECK(session.closeRequested());
    }
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        std::vector<std::uint8_t> payload(8u);
        http2WriteU32(payload.data(), 0u);
        http2WriteU32(payload.data() + 4u, 0u);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::goaway, 0u, 0u, payload);
        session.onInput(input.data(), input.size());
        CHECK(session.closeRequested());
        CHECK(!session.isClosed());
    }
}

void checkContentLengthCase(const char* label, const char* method,
                            const char* path, rawPairs extraHeaders,
                            std::initializer_list<const char*> chunks,
                            bool splitHeaders, bool expectDispatch,
                            bool expectReset, const char* expectedBody) {
    (void)label;
    http2Session session;
    echoContext context;
    beginSession(session, context, http2SessionConfig());
    hpackEncoder requestEncoder;
    requestSpec spec;
    spec.method = method;
    spec.path = path;
    const std::vector<std::uint8_t> block =
        encodeRequestWithHeaders(requestEncoder, spec, extraHeaders);
    std::vector<std::uint8_t> input;
    bool hasData = chunks.size() != 0u;
    if (splitHeaders) {
        const std::size_t split = block.size() > 1u ? block.size() / 2u : 1u;
        const std::vector<std::uint8_t> first(
            block.begin(),
            block.begin() + static_cast<std::ptrdiff_t>(split));
        const std::vector<std::uint8_t> second(
            block.begin() + static_cast<std::ptrdiff_t>(split), block.end());
        const std::uint8_t firstFlags =
            hasData ? static_cast<std::uint8_t>(0u)
                    : static_cast<std::uint8_t>(http2FlagEndStream);
        appendFrameBytes(input, http2FrameType::headers, firstFlags, 1u,
                         first);
        appendFrameBytes(input, http2FrameType::continuation,
                         http2FlagEndHeaders, 1u, second);
    } else {
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(
                             http2FlagEndHeaders |
                             (hasData ? 0u : http2FlagEndStream)),
                         1u, block);
    }
    std::size_t index = 0;
    for (const char* chunk : chunks) {
        ++index;
        const bool last = index == chunks.size();
        const std::size_t length = std::strlen(chunk);
        appendFrameBytes(input, http2FrameType::data,
                         static_cast<std::uint8_t>(
                             last ? http2FlagEndStream : 0u),
                         1u,
                         reinterpret_cast<const std::uint8_t*>(chunk), length);
    }
    session.onInput(input.data(), input.size());
    const std::vector<rawFrame> frames = takeFrames(session);
    http2Error resetCode = http2Error::none;
    const bool sawReset = findRstStream(frames, 1u, &resetCode);
    CHECK(sawReset == expectReset);
    if (expectReset) {
        CHECK(resetCode == http2Error::protocolError);
    }
    CHECK(context.calls == (expectDispatch ? 1 : 0));
    if (expectDispatch) {
        CHECK(context.body == expectedBody);
    }
}

void testContentLengthValidation() {
    checkContentLengthCase("cl5-zero-headers", "POST", "/echo",
                           {{"content-length", "5"}}, {}, false, false, true,
                           "");
    checkContentLengthCase("cl5-zero-data", "POST", "/echo",
                           {{"content-length", "5"}}, {""}, false, false,
                           true, "");
    checkContentLengthCase("cl5-four", "POST", "/echo",
                           {{"content-length", "5"}}, {"abcd"}, false, false,
                           true, "");
    checkContentLengthCase("cl5-five", "POST", "/echo",
                           {{"content-length", "5"}}, {"abcde"}, false, true,
                           false, "abcde");
    checkContentLengthCase("cl5-six", "POST", "/echo",
                           {{"content-length", "5"}}, {"abcdef"}, false,
                           false, true, "");
    checkContentLengthCase("cl-nonnumeric", "POST", "/echo",
                           {{"content-length", "abc"}}, {}, false, false,
                           true, "");
    checkContentLengthCase("cl-negative", "POST", "/echo",
                           {{"content-length", "-1"}}, {}, false, false,
                           true, "");
    checkContentLengthCase("cl-overflow", "POST", "/echo",
                           {{"content-length", "184467440737095516160"}}, {},
                           false, false, true, "");
    checkContentLengthCase("cl-duplicate-different", "POST", "/echo",
                           {{"content-length", "5"},
                            {"content-length", "6"}},
                           {"abcde"}, false, false, true, "");
    checkContentLengthCase("cl5-continuation", "POST", "/echo",
                           {{"content-length", "5"}}, {"abcde"}, true, true,
                           false, "abcde");
    checkContentLengthCase("no-cl-split-data", "POST", "/echo", {},
                           {"ab", "cde"}, false, true, false, "abcde");

    // Stream 1 has mismatched content-length; stream 3 on the same connection
    // is valid and must still be dispatched.
    {
        http2Session session;
        echoContext context;
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.method = "POST";
        spec.path = "/echo";
        const std::vector<std::uint8_t> badBlock =
            encodeRequestWithHeaders(requestEncoder, spec,
                                     {{"content-length", "5"}});
        std::vector<std::uint8_t> first;
        appendFrameBytes(first, http2FrameType::headers, http2FlagEndHeaders,
                         1u, badBlock);
        const std::uint8_t shortBody[4] = {'a', 'b', 'c', 'd'};
        appendFrameBytes(first, http2FrameType::data, http2FlagEndStream, 1u,
                         shortBody, sizeof(shortBody));
        session.onInput(first.data(), first.size());
        std::vector<rawFrame> frames = takeFrames(session);
        http2Error resetCode = http2Error::none;
        CHECK(findRstStream(frames, 1u, &resetCode));
        CHECK(resetCode == http2Error::protocolError);
        CHECK(context.calls == 0);
        CHECK(!session.isClosed());

        const std::vector<std::uint8_t> goodBlock =
            encodeRequestWithHeaders(requestEncoder, spec,
                                     {{"content-length", "5"}});
        std::vector<std::uint8_t> second;
        appendFrameBytes(second, http2FrameType::headers, http2FlagEndHeaders,
                         3u, goodBlock);
        const std::uint8_t exactBody[5] = {'a', 'b', 'c', 'd', 'e'};
        appendFrameBytes(second, http2FrameType::data, http2FlagEndStream, 3u,
                         exactBody, sizeof(exactBody));
        session.onInput(second.data(), second.size());
        frames = takeFrames(session);
        CHECK(context.calls == 1);
        CHECK(context.body == "abcde");
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder,
                                     &responseHeaders, nullptr));
    }
}

void testBodyLeaseAndRequestLimit() {
    // A lease attached to a pending response body stays held until the stream
    // is reset, completes, or the session is torn down.
    {
        http2Session session;
        echoContext context;
        context.leaseBody.resize(100000u);
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/lease";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(input.data(), input.size());
        std::vector<rawFrame> frames = takeFrames(session);
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder,
                                     &responseHeaders, nullptr));
        CHECK(context.calls == 1);
        CHECK(context.leaseReleases == 0);
        std::vector<std::uint8_t> rst(4u);
        http2WriteU32(rst.data(), static_cast<u32>(http2Error::cancel));
        std::vector<std::uint8_t> cancelInput;
        appendFrameBytes(cancelInput, http2FrameType::rstStream, 0u, 1u, rst);
        session.onInput(cancelInput.data(), cancelInput.size());
        CHECK(context.leaseReleases == 1);
        CHECK(context.leaseArg0 == 1u && context.leaseArg1 == 2u);
        (void)takeFrames(session);

        context.leaseBody.assign(5u, 0x41u);
        const std::vector<std::uint8_t> smallBlock =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> smallInput;
        appendFrameBytes(smallInput, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         3u, smallBlock);
        session.onInput(smallInput.data(), smallInput.size());
        frames = takeFrames(session);
        CHECK(context.calls == 2);
        CHECK(context.leaseReleases == 1);
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder,
                                     &responseHeaders, nullptr));
        std::vector<std::uint8_t> updateInput;
        appendFrameBytes(updateInput, http2FrameType::windowUpdate, 0u, 0u,
                         windowUpdatePayload(65535u));
        session.onInput(updateInput.data(), updateInput.size());
        frames = takeFrames(session);
        CHECK(context.leaseReleases == 2);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 3u, &data, &endStream);
        CHECK(endStream && data.size() == 5u);
    }
    {
        http2Session session;
        echoContext context;
        context.leaseBody.resize(100000u);
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/lease";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(input.data(), input.size());
        CHECK(context.leaseReleases == 0);
        session.reset();
        CHECK(context.leaseReleases == 1);
    }
    {
        http2Session session;
        echoContext context;
        context.leaseBody.resize(100000u);
        beginSession(session, context, http2SessionConfig());
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/lease";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        session.onInput(input.data(), input.size());
        CHECK(context.leaseReleases == 0);
        session.shutdown(http2Error::cancel);
        CHECK(context.leaseReleases == 1);
    }

    // maxRequests = 1: first response completes, GOAWAY(no_error) is sent,
    // and a second stream in the same connection is refused.
    {
        http2Session session;
        echoContext context;
        http2SessionConfig config;
        config.maxRequests = 1u;
        beginSession(session, context, config);
        hpackEncoder requestEncoder;
        requestSpec spec;
        spec.path = "/created";
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         1u, block);
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         3u, block);
        session.onInput(input.data(), input.size());
        const std::vector<rawFrame> frames = takeFrames(session);
        CHECK(context.calls == 1);
        std::uint32_t goAwayError = 1u;
        std::uint32_t lastStreamId = 0u;
        CHECK(findGoAway(frames, &goAwayError, &lastStreamId));
        CHECK(goAwayError == 0u && lastStreamId == 1u);
        http2Error resetCode = http2Error::none;
        CHECK(findRstStream(frames, 3u, &resetCode));
        CHECK(resetCode == http2Error::refusedStream);
        CHECK(session.closeRequested());
        CHECK(session.lastError() == http2Error::none);
        hpackDecoder responseDecoder;
        pairList responseHeaders;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder,
                                     &responseHeaders, nullptr));
        bool saw201 = false;
        for (const auto& header : responseHeaders) {
            if (header.first == ":status" && header.second == "201") {
                saw201 = true;
            }
        }
        CHECK(saw201);
    }
}

void testResponseHeadersAndContentLength() {
    http2Session session;
    echoContext context;
    beginSession(session, context, http2SessionConfig());
    hpackEncoder requestEncoder;
    hpackDecoder responseDecoder;
    const auto exchange = [&](std::uint32_t streamId,
                              const requestSpec& spec) {
        const std::vector<std::uint8_t> block =
            encodeRequest(requestEncoder, spec);
        std::vector<std::uint8_t> input;
        appendFrameBytes(input, http2FrameType::headers,
                         static_cast<std::uint8_t>(http2FlagEndHeaders |
                                                   http2FlagEndStream),
                         streamId, block);
        session.onInput(input.data(), input.size());
        return takeFrames(session);
    };

    {
        requestSpec spec;
        spec.path = "/tab";
        const std::vector<rawFrame> frames = exchange(1u, spec);
        CHECK(context.calls == 1);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 1u, responseDecoder, &headers,
                                     &headerEndStream));
        bool sawTab = false;
        for (const auto& header : headers) {
            if (header.first == "x-tab" && header.second == "a\tb") {
                sawTab = true;
            }
        }
        CHECK(sawTab);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 1u, &data, &endStream);
        CHECK(endStream && std::string(data.begin(), data.end()) == "tabok");
    }
    {
        requestSpec spec;
        spec.path = "/badcl";
        const std::vector<rawFrame> frames = exchange(3u, spec);
        CHECK(context.calls == 2);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 3u, responseDecoder, &headers,
                                     &headerEndStream));
        usize contentLengthCount = 0;
        bool sawContentLength = false;
        for (const auto& header : headers) {
            if (header.first == "content-length") {
                ++contentLengthCount;
                if (header.second == "3") {
                    sawContentLength = true;
                }
            }
        }
        CHECK(contentLengthCount == 1u && sawContentLength);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 3u, &data, &endStream);
        CHECK(endStream && std::string(data.begin(), data.end()) == "abc");
    }
    {
        requestSpec spec;
        spec.path = "/badcl204";
        const std::vector<rawFrame> frames = exchange(5u, spec);
        CHECK(context.calls == 3);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 5u, responseDecoder, &headers,
                                     &headerEndStream));
        CHECK(headerEndStream);
        bool sawNoBody = false;
        bool sawNoContentLength = true;
        for (const auto& header : headers) {
            if (header.first == ":status" && header.second == "204") {
                sawNoBody = true;
            }
            if (header.first == "content-length") {
                sawNoContentLength = false;
            }
        }
        CHECK(sawNoBody && sawNoContentLength);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 5u, &data, &endStream);
        CHECK(data.empty() && !endStream);
    }
    {
        requestSpec spec;
        spec.method = "HEAD";
        spec.path = "/badcl";
        const std::vector<rawFrame> frames = exchange(7u, spec);
        CHECK(context.calls == 4);
        pairList headers;
        bool headerEndStream = false;
        CHECK(extractResponseHeaders(frames, 7u, responseDecoder, &headers,
                                     &headerEndStream));
        CHECK(headerEndStream);
        usize contentLengthCount = 0;
        bool sawContentLength = false;
        for (const auto& header : headers) {
            if (header.first == "content-length") {
                ++contentLengthCount;
                if (header.second == "3") {
                    sawContentLength = true;
                }
            }
        }
        CHECK(contentLengthCount == 1u && sawContentLength);
        std::vector<std::uint8_t> data;
        bool endStream = false;
        collectStreamData(frames, 7u, &data, &endStream);
        CHECK(data.empty() && !endStream);
    }
}

struct serverContext {
    std::vector<std::uint8_t> big;
    std::atomic<int> calls{0};
};

void serverHandler(const http2Request& request, http2Response& response,
                   void* context) noexcept {
    serverContext* state = static_cast<serverContext*>(context);
    state->calls.fetch_add(1);
    if (request.pathEquals("/get")) {
        response.status(200u);
        response.header("x-test", "yes");
        response.header("content-type", "text/plain");
        response.body("hello");
    } else if (request.pathEquals("/echo")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        response.body(request.bodyData(), request.bodySize());
    } else if (request.pathEquals("/big")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        response.body(state->big.data(), state->big.size());
    } else if (request.pathEquals("/headers")) {
        const ftl::string* value = request.header("x-custom");
        response.status(200u);
        response.header("x-echo", value != nullptr ? value->c_str() : "none");
        response.body("ok");
    } else if (request.pathEquals("/tab")) {
        response.status(200u);
        response.header("x-tab", "a\tb");
        response.body("tabok");
    } else if (request.pathEquals("/badcl")) {
        response.status(200u);
        response.header("content-length", "999");
        response.header("content-length", "888");
        response.header("x-cl", "yes");
        response.body("abc");
    } else if (request.pathEquals("/badcl204")) {
        response.status(204u);
        response.header("content-length", "999");
        response.header("x-cl", "no");
        response.body("abc");
    } else if (request.pathEquals("/created")) {
        response.status(201u);
        response.body("created");
    } else if (request.pathEquals("/head")) {
        response.status(200u);
        response.header("content-length", "5");
        response.body("hello");
    } else {
        response.status(404u);
        response.header("content-type", "text/plain");
        response.body("not found");
    }
}

void alternateHandler(const http2Request& request, http2Response& response,
                      void* context) noexcept {
    serverContext* state = static_cast<serverContext*>(context);
    state->calls.fetch_add(1);
    if (request.pathEquals("/get")) {
        response.status(200u);
        response.header("x-handler", "b");
        response.body("alt");
    } else if (request.pathEquals("/echo")) {
        response.status(200u);
        response.header("content-type", "application/octet-stream");
        response.body(request.bodyData(), request.bodySize());
    } else {
        response.status(404u);
        response.body("alt404");
    }
}

std::string readFileText(const std::string& path) {
    std::FILE* file = std::fopen(path.c_str(), "rb");
    if (file == nullptr) {
        return std::string();
    }
    std::string content;
    char buffer[4096];
    for (;;) {
        const std::size_t read =
            std::fread(buffer, 1u, sizeof(buffer), file);
        if (read == 0u) {
            break;
        }
        content.append(buffer, read);
    }
    std::fclose(file);
    return content;
}

bool writeFileBinary(const std::string& path,
                     const std::vector<std::uint8_t>& data) {
    std::FILE* file = std::fopen(path.c_str(), "wb");
    if (file == nullptr) {
        return false;
    }
    const std::size_t written =
        data.empty() ? 0u : std::fwrite(data.data(), 1u, data.size(), file);
    std::fclose(file);
    return written == data.size();
}

int runCurl(const std::string& command, std::string* output = nullptr) {
    const std::string fullCommand =
        "cd " + gTempDir.path() + " && " + command;
    std::FILE* pipe = ::popen(fullCommand.c_str(), "r");
    if (pipe == nullptr) {
        return -1;
    }
    char chunk[256];
    while (std::fgets(chunk, sizeof(chunk), pipe) != nullptr) {
        if (output != nullptr) {
            output->append(chunk);
        }
    }
    const int status = ::pclose(pipe);
    if (WIFEXITED(status)) {
        return WEXITSTATUS(status);
    }
    return -1;
}

int configuredWorkers() {
    const char* env = std::getenv("HTTP2_TEST_WORKERS");
    if (env != nullptr) {
        const int value = std::atoi(env);
        if (value >= 1 && value <= 8) {
            return value;
        }
    }
    return 2;
}

void testServerE2E() {
    serverContext context;
    context.big.resize(200000u);
    for (std::size_t i = 0; i < context.big.size(); ++i) {
        context.big[i] = static_cast<std::uint8_t>((i * 31u + 7u) & 0xFFu);
    }
    std::vector<std::uint8_t> postBody(100000u);
    for (std::size_t i = 0; i < postBody.size(); ++i) {
        postBody[i] = static_cast<std::uint8_t>((i * 13u + 5u) & 0xFFu);
    }
    std::vector<std::uint8_t> tooBig(200000u);
    for (std::size_t i = 0; i < tooBig.size(); ++i) {
        tooBig[i] = static_cast<std::uint8_t>((i * 7u + 1u) & 0xFFu);
    }
    CHECK(writeFileBinary(tempPath("e2e_post.bin"), postBody));
    CHECK(writeFileBinary(tempPath("e2e_too_big.bin"), tooBig));

    const int workerCount = configuredWorkers();
    http2Server server;
    server.set.bind("127.0.0.1", 0)
        .workers(static_cast<u32>(workerCount))
        .backlog(128)
        .maxConnections(16)
        .maxBody(150000)
        .maxHeaderList(16384)
        .maxFrameSize(16384)
        .maxConcurrentStreams(32)
        .idleTimeoutMs(20000)
        .headerTimeoutMs(5000)
        .readTimeoutMs(20000)
        .writeTimeoutMs(10000);
    server.onRequest(serverHandler, &context);
    const ftl::net::ReactorError startError = server.start();
    CHECK(startError == ftl::net::ReactorError::None);
    if (startError != ftl::net::ReactorError::None) {
        std::fprintf(stderr, "server start failed: %d\n",
                     static_cast<int>(startError));
        return;
    }
    CHECK(server.isRunning());
    CHECK(server.port() != 0u);
    CHECK(server.workerCount() == static_cast<u32>(workerCount));
    const std::string base = "http://127.0.0.1:" +
                             std::to_string(server.port());

    // GET
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -sv --max-time 15 "
            "-D e2e_get.hdr -o e2e_get.out -w '%{http_code}' " +
                base + "/get 2> curl_get.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        CHECK(readFileText(tempPath("e2e_get.out")) == "hello");
        const std::string headers = readFileText(tempPath("e2e_get.hdr"));
        CHECK(contains(headers, "HTTP/2 200") ||
              contains(headers, "HTTP/2 200"));
        CHECK(contains(headers, "x-test: yes"));
        CHECK(contains(headers, "content-type: text/plain"));
        const std::string log = readFileText(tempPath("curl_get.log"));
        CHECK(contains(log, "using HTTP/2") || contains(log, "HTTP/2"));
    }
    // POST binary body echo (large but below maxBody).
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 20 "
            "--data-binary @e2e_post.bin -o e2e_post.out "
            "-D e2e_post.hdr -w '%{http_code}' " +
                base + "/echo 2> curl_post.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        const std::string body = readFileText(tempPath("e2e_post.out"));
        CHECK(body.size() == postBody.size());
        CHECK(std::memcmp(body.data(), postBody.data(), postBody.size()) == 0);
        CHECK(contains(readFileText(tempPath("e2e_post.hdr")), "HTTP/2 200"));
    }
    // Large response > single flow-control window.
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -sv --max-time 20 "
            "-o e2e_big.out -D e2e_big.hdr -w '%{http_code}' " +
                base + "/big 2> curl_big.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        const std::string body = readFileText(tempPath("e2e_big.out"));
        CHECK(body.size() == context.big.size());
        CHECK(std::memcmp(body.data(), context.big.data(),
                          context.big.size()) == 0);
        CHECK(contains(readFileText(tempPath("e2e_big.hdr")), "content-type: "
                                                   "application/octet-stream"));
    }
    // Request header echo (curl HPACK Huffman request headers included).
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-H 'x-custom: abc123' -D e2e_headers.hdr "
            "-o e2e_headers.out -w '%{http_code}' " +
                base + "/headers 2> curl_headers.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        CHECK(readFileText(tempPath("e2e_headers.out")) == "ok");
        CHECK(contains(readFileText(tempPath("e2e_headers.hdr")), "x-echo: abc123"));
    }
    // Internal HTAB value and rewritten content-length reach curl intact.
    {
        std::string output;
        int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-D e2e_tab.hdr -o e2e_tab.out -w '%{http_code}' " +
                base + "/tab 2> curl_tab.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        CHECK(readFileText(tempPath("e2e_tab.out")) == "tabok");
        CHECK(contains(readFileText(tempPath("e2e_tab.hdr")), "x-tab: a\tb"));
        output.clear();
        exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-D e2e_badcl.hdr -o e2e_badcl.out -w '%{http_code}' " +
                base + "/badcl 2> curl_badcl.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        CHECK(readFileText(tempPath("e2e_badcl.out")) == "abc");
        const std::string clHeaders = readFileText(tempPath("e2e_badcl.hdr"));
        CHECK(contains(clHeaders, "content-length: 3"));
        CHECK(countOccurrences(clHeaders, "content-length:") == 1u);
        CHECK(!contains(clHeaders, "999"));
        CHECK(!contains(clHeaders, "888"));
    }
    // Non-200 status.
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-o e2e_created.out -w '%{http_code}' " +
                base + "/created 2> curl_created.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "201");
        CHECK(readFileText(tempPath("e2e_created.out")) == "created");
    }
    // 404
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-o e2e_404.out -w '%{http_code}' " +
                base + "/missing 2> curl_404.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "404");
        CHECK(readFileText(tempPath("e2e_404.out")) == "not found");
    }
    // 413 (body above maxBody).
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 20 "
            "--data-binary @e2e_too_big.bin -o e2e_413.out "
            "-w '%{http_code}' " +
                base + "/echo 2> curl_413.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "413");
        CHECK(contains(readFileText(tempPath("e2e_413.out")), "413"));
    }
    // HEAD (headers with END_STREAM, no body DATA).
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --max-time 15 --head "
            "-D e2e_head.hdr -o e2e_head.out -w '%{http_code}' " +
                base + "/head 2> curl_head.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(output == "200");
        const std::string headers = readFileText(tempPath("e2e_head.hdr"));
        CHECK(contains(headers, "HTTP/2 200"));
        CHECK(contains(headers, "content-length: 5"));
        CHECK(readFileText(tempPath("e2e_head.out")).find("hello") ==
              std::string::npos);
    }
    // Parallel curl transfers (multiple connections/streams by curl).
    {
        std::string output;
        const int exitCode = runCurl(
            "curl --http2-prior-knowledge -s --parallel --parallel-max 4 "
            "--max-time 25 -w '%{http_code}\\n' "
            "-o e2e_par1.out " +
                base + "/get -o e2e_par2.out " + base +
                "/created -o e2e_par3.out " + base +
                "/missing -o e2e_par4.out " + base +
                "/big 2> curl_parallel.log",
            &output);
        CHECK(exitCode == 0);
        CHECK(contains(output, "200"));
        CHECK(contains(output, "201"));
        CHECK(contains(output, "404"));
        CHECK(readFileText(tempPath("e2e_par1.out")) == "hello");
        CHECK(readFileText(tempPath("e2e_par2.out")) == "created");
        CHECK(readFileText(tempPath("e2e_par3.out")) == "not found");
        const std::string big = readFileText(tempPath("e2e_par4.out"));
        CHECK(big.size() == context.big.size());
        CHECK(std::memcmp(big.data(), context.big.data(),
                          context.big.size()) == 0);
    }
    // Multiple independent raw curl connections in parallel.
    {
        std::string output;
        const int exitCode = runCurl(
            "for i in 1 2 3 4; do "
            "curl --http2-prior-knowledge -s --max-time 15 "
            "-o e2e_multi_$i.out -w '%{http_code}\\n' " +
                base +
                "/headers -H 'x-custom: multi' > e2e_multi_$i.code 2>&1 & "
                "done; wait; cat e2e_multi_*.code",
            &output);
        CHECK(exitCode == 0);
        CHECK(contains(output, "200"));
        for (int i = 1; i <= 4; ++i) {
            CHECK(readFileText(tempPath("e2e_multi_" + std::to_string(i) + ".out")) ==
                  "ok");
        }
        CHECK(contains(readFileText(tempPath("e2e_multi_1.out")), "ok"));
    }

    const http2ServerStats stats = server.stats();
    CHECK(stats.requests >= 10u);
    CHECK(stats.responses >= 10u);
    CHECK(stats.bytesReceived > 0u);
    CHECK(stats.bytesSent >= context.big.size());
    CHECK(stats.notFound >= 2u);
    CHECK(stats.payloadTooLarge >= 1u);
    CHECK(context.calls.load() >= 10);
    const ftl::net::ReactorError stopError = server.stop();
    CHECK(stopError == ftl::net::ReactorError::None);
    CHECK(!server.isRunning());
    CHECK(server.port() == 0u);
}

void testServerLifecycleFreeze() {
    serverContext contextA;
    serverContext contextB;
    std::vector<std::uint8_t> postBody(200u, 0x5Au);
    CHECK(writeFileBinary(tempPath("e2e_freeze_200.bin"), postBody));

    const int workerCount = configuredWorkers();
    http2Server server;
    server.set.bind("127.0.0.1", 0)
        .workers(static_cast<u32>(workerCount))
        .backlog(128)
        .maxConnections(16)
        .maxBody(128)
        .maxConcurrentStreams(8)
        .maxFrameSize(16384)
        .idleTimeoutMs(15000)
        .readTimeoutMs(15000)
        .writeTimeoutMs(10000);
    CHECK(server.set.value().maxBodyBytes == 128u);
    CHECK(server.set.value().maxConcurrentStreams == 8u);
    server.onRequest(serverHandler, &contextA);
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.isRunning());
    const u16 firstPort = server.port();
    CHECK(firstPort != 0u);
    CHECK(server.options().maxBodyBytes == 128u);
    CHECK(server.options().maxConcurrentStreams == 8u);

    std::atomic<bool> stopMutator{false};
    std::thread mutator([&server, &stopMutator, &contextB, firstPort]() {
        const u16 bogusPort = firstPort == 65535u
                                  ? static_cast<u16>(1u)
                                  : static_cast<u16>(firstPort + 1u);
        while (!stopMutator.load(std::memory_order_relaxed)) {
            (void)server.set.maxBody(100000u);
            (void)server.set.maxConcurrentStreams(0u);
            (void)server.set.port(bogusPort);
            (void)server.set.headerTableSize(0u);
            (void)server.onRequest(alternateHandler, &contextB);
        }
    });
    const std::string base = "http://127.0.0.1:" +
                             std::to_string(firstPort);
    std::string output;
    int exitCode = runCurl(
        "curl --http2-prior-knowledge -s --max-time 15 "
        "-o e2e_freeze_get.out -w '%{http_code}' " +
            base + "/get 2> curl_freeze_get.log",
        &output);
    CHECK(exitCode == 0);
    CHECK(output == "200");
    CHECK(readFileText(tempPath("e2e_freeze_get.out")) == "hello");
    output.clear();
    exitCode = runCurl(
        "curl --http2-prior-knowledge -s --max-time 15 "
        "--data-binary @e2e_freeze_200.bin -o e2e_freeze_post.out "
        "-w '%{http_code}' " +
            base + "/echo 2> curl_freeze_post.log",
        &output);
    CHECK(exitCode == 0);
    CHECK(output == "413");
    CHECK(contains(readFileText(tempPath("e2e_freeze_post.out")), "413"));
    stopMutator.store(true, std::memory_order_relaxed);
    mutator.join();

    CHECK(server.options().maxBodyBytes == 128u);
    CHECK(server.options().maxConcurrentStreams == 8u);
    CHECK(server.options().port == 0u);
    CHECK(server.set.value().maxBodyBytes == 128u);
    CHECK(server.set.value().maxConcurrentStreams == 8u);
    CHECK(server.set.value().port == 0u);
    CHECK(server.port() == firstPort);
    CHECK(contextB.calls.load() == 0);
    CHECK(contextA.calls.load() >= 1);

    CHECK(server.stop() == ftl::net::ReactorError::None);
    CHECK(!server.isRunning());
    CHECK(server.port() == 0u);

    server.set.maxBody(100000).maxConcurrentStreams(4).port(0);
    server.onRequest(alternateHandler, &contextB);
    CHECK(server.options().maxBodyBytes == 100000u);
    CHECK(server.options().maxConcurrentStreams == 4u);
    CHECK(server.set.value().maxBodyBytes == 100000u);
    CHECK(server.set.value().maxConcurrentStreams == 4u);
    CHECK(server.start() == ftl::net::ReactorError::None);
    CHECK(server.isRunning());
    const u16 secondPort = server.port();
    CHECK(secondPort != 0u);
    const std::string base2 = "http://127.0.0.1:" +
                              std::to_string(secondPort);
    output.clear();
    exitCode = runCurl(
        "curl --http2-prior-knowledge -s --max-time 15 "
        "-o e2e_freeze_restart_get.out -w '%{http_code}' " +
            base2 + "/get 2> curl_freeze_restart_get.log",
        &output);
    CHECK(exitCode == 0);
    CHECK(output == "200");
    CHECK(readFileText(tempPath("e2e_freeze_restart_get.out")) == "alt");
    output.clear();
    exitCode = runCurl(
        "curl --http2-prior-knowledge -s --max-time 15 "
        "--data-binary @e2e_freeze_200.bin "
        "-o e2e_freeze_restart_post.out -w '%{http_code}' " +
            base2 + "/echo 2> curl_freeze_restart_post.log",
        &output);
    CHECK(exitCode == 0);
    CHECK(output == "200");
    const std::string echoed =
        readFileText(tempPath("e2e_freeze_restart_post.out"));
    CHECK(echoed.size() == postBody.size());
    CHECK(std::memcmp(echoed.data(), postBody.data(), postBody.size()) == 0);
    CHECK(contextB.calls.load() == 2);
    CHECK(server.stop() == ftl::net::ReactorError::None);
    CHECK(!server.isRunning());
}

} // namespace

int main() {
    if (!gTempDir.create()) {
        std::fprintf(stderr, "mkdtemp failed\n");
        return 1;
    }
    testHpackIntegers();
    testHpackHuffman();
    testHpackTablesAndValidation();
    testHpackBatchValidation();
    testResponseHeaderValidation();
    testHpackRfcVectors();
    testFrameHelpers();
    testSessionHandshakeAndControl();
    testSessionRequestResponse();
    testSessionFlowControlAndSettings();
    testSessionErrorsAndLimits();
    testContentLengthValidation();
    testBodyLeaseAndRequestLimit();
    testResponseHeadersAndContentLength();
    testServerE2E();
    testServerLifecycleFreeze();
    gTempDir.cleanup();
    std::printf("Http2Test: checks=%d failures=%d\n", gChecks, gFailures);
    return gFailures == 0 ? 0 : 1;
}
