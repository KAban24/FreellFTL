#define _XOPEN_SOURCE 700

#include "ftl.hpp"

#include <stdlib.h>
#include <signal.h>
#include <limits.h>
#if defined(_WIN32)
#  ifndef PATH_MAX
#    define PATH_MAX _MAX_PATH
#  endif
#endif

using namespace ftl::net;
using ftl::fs::File;
using ftl::fs::FileStat;
using ftl::fs::OpenMode;
using ftl::fs::Error;

namespace {

constexpr usize kMaxHeaderBytes = 16384;
constexpr usize kMaxBodyBytes = 65536;
constexpr usize kMaxTargetBytes = 1023;
constexpr usize kMaxPathBytes = 512;
constexpr usize kMaxFileBytes = 16u * 1024u * 1024u;
constexpr usize kMaxConnections = 128;
constexpr u32 kMaxWorkers = 256;
constexpr u64 kHeaderTimeoutMs = 1500;
constexpr u64 kBodyTimeoutMs = 2000;
constexpr u64 kWriteTimeoutMs = 2000;
constexpr u64 kIdleTimeoutMs = 1500;
constexpr u64 kProcessingTimeoutMs = 5000;
constexpr usize kBenchmarkJsonCapacity = 32768;

volatile sig_atomic_t gStopFlag = 0;

void HandleStopSignal(int) {
    gStopFlag = 1;
}

u64 MonotonicMs() noexcept {
    return ftl::time::now_ns() / 1000000ull;
}

struct ServerContext {
    char Root[PATH_MAX];
    u16 Port;
    u32 Workers;
    char Benchmarks[kBenchmarkJsonCapacity];
    usize BenchmarksLength;
};

bool EqualsNoCase(const char* left, usize leftLen, const char* right) noexcept {
    const usize rightLen = ftl::cstr::Len(right);
    if (leftLen != rightLen) {
        return false;
    }
    for (usize i = 0; i < leftLen; ++i) {
        char a = left[i];
        char b = right[i];
        if (a >= 'A' && a <= 'Z') {
            a = static_cast<char>(a - 'A' + 'a');
        }
        if (b >= 'A' && b <= 'Z') {
            b = static_cast<char>(b - 'A' + 'a');
        }
        if (a != b) {
            return false;
        }
    }
    return true;
}

int HexDigit(char value) noexcept {
    if (value >= '0' && value <= '9') {
        return value - '0';
    }
    if (value >= 'a' && value <= 'f') {
        return value - 'a' + 10;
    }
    if (value >= 'A' && value <= 'F') {
        return value - 'A' + 10;
    }
    return -1;
}

bool ParseUnsignedArg(const char* text, u64 maxValue, u64* out) noexcept {
    if (text == nullptr || out == nullptr || *text == '\0') {
        return false;
    }
    u64 value = 0;
    for (const char* p = text; *p != '\0'; ++p) {
        if (*p < '0' || *p > '9') {
            return false;
        }
        const u64 digit = static_cast<u64>(*p - '0');
        if (value > (maxValue - digit) / 10u) {
            return false;
        }
        value = value * 10u + digit;
    }
    *out = value;
    return true;
}

struct HeaderBuilder {
    char Data[768];
    usize Len;

    HeaderBuilder() noexcept : Data{}, Len(0) {}

    void Add(const char* text) noexcept {
        if (text == nullptr) {
            return;
        }
        const usize textLen = ftl::cstr::Len(text);
        const usize room = sizeof(Data) - 1u - Len;
        const usize copy = textLen < room ? textLen : room;
        if (copy != 0) {
            ftl::mem::Copy(Data + Len, text, copy);
            Len += copy;
        }
        Data[Len] = '\0';
    }

    void AddUnsigned(u64 value) noexcept {
        char buffer[32];
        ftl::fmt::TextBuilder builder(buffer, sizeof(buffer));
        builder.AppendUint(value);
        Add(builder.CStr());
    }
};

const char* ReasonPhrase(int status) noexcept {
    switch (status) {
        case 200: return "OK";
        case 304: return "Not Modified";
        case 400: return "Bad Request";
        case 403: return "Forbidden";
        case 404: return "Not Found";
        case 405: return "Method Not Allowed";
        case 413: return "Payload Too Large";
        case 500: return "Internal Server Error";
        case 503: return "Service Unavailable";
        default: return "Error";
    }
}

const char* LastChar(const char* text, char value) noexcept {
    const char* found = nullptr;
    for (const char* cursor = text; *cursor != '\0'; ++cursor) {
        if (*cursor == value) {
            found = cursor;
        }
    }
    return found;
}

const char* MimeTypeForPath(const char* path) noexcept {
    const char* slash = LastChar(path, '/');
    const char* name = slash != nullptr ? slash + 1 : path;
    const char* dot = LastChar(name, '.');
    if (dot == nullptr) {
        return "application/octet-stream";
    }
    const char* ext = dot + 1;
    const usize extLen = ftl::cstr::Len(ext);
    if (EqualsNoCase(ext, extLen, "html") || EqualsNoCase(ext, extLen, "htm")) {
        return "text/html; charset=utf-8";
    }
    if (EqualsNoCase(ext, extLen, "css")) {
        return "text/css; charset=utf-8";
    }
    if (EqualsNoCase(ext, extLen, "js") || EqualsNoCase(ext, extLen, "mjs")) {
        return "text/javascript; charset=utf-8";
    }
    if (EqualsNoCase(ext, extLen, "json")) {
        return "application/json; charset=utf-8";
    }
    if (EqualsNoCase(ext, extLen, "svg")) {
        return "image/svg+xml";
    }
    if (EqualsNoCase(ext, extLen, "png")) {
        return "image/png";
    }
    if (EqualsNoCase(ext, extLen, "ico")) {
        return "image/x-icon";
    }
    if (EqualsNoCase(ext, extLen, "txt")) {
        return "text/plain; charset=utf-8";
    }
    if (EqualsNoCase(ext, extLen, "wasm")) {
        return "application/wasm";
    }
    if (EqualsNoCase(ext, extLen, "jpg") || EqualsNoCase(ext, extLen, "jpeg")) {
        return "image/jpeg";
    }
    if (EqualsNoCase(ext, extLen, "webp")) {
        return "image/webp";
    }
    if (EqualsNoCase(ext, extLen, "woff2")) {
        return "font/woff2";
    }
    if (EqualsNoCase(ext, extLen, "xml")) {
        return "application/xml; charset=utf-8";
    }
    return "application/octet-stream";
}

u64 Fnv1a64Update(u64 hash, const u8* data, usize size) noexcept {
    if (data == nullptr) {
        return hash;
    }
    for (usize i = 0; i < size; ++i) {
        hash ^= static_cast<u64>(data[i]);
        hash *= 1099511628211ull;
    }
    return hash;
}

void AppendHex16(ftl::fmt::TextBuilder& builder, u64 value) noexcept {
    const char digits[] = "0123456789abcdef";
    char text[16];
    for (int i = 15; i >= 0; --i) {
        text[i] = digits[value & 0x0Fu];
        value >>= 4;
    }
    builder.Append(text, sizeof(text));
}

void FormatEtag(char* out, usize capacity, u64 size, u64 hash) noexcept {
    if (capacity == 0) {
        return;
    }
    ftl::fmt::TextBuilder builder(out, capacity);
    builder.AppendChar('"');
    builder.Append("fnv1a-");
    builder.AppendUint(size);
    builder.AppendChar('-');
    AppendHex16(builder, hash);
    builder.AppendChar('"');
}

bool EtagMatches(const char* headerValue, const char* etag) noexcept {
    if (headerValue == nullptr || headerValue[0] == '\0' || etag == nullptr) {
        return false;
    }
    const usize etagLen = ftl::cstr::Len(etag);
    const char* cursor = headerValue;
    while (*cursor != '\0') {
        const char* comma = ftl::cstr::FindChar(cursor, ',');
        const char* end = comma != nullptr ? comma : cursor + ftl::cstr::Len(cursor);
        const char* token = cursor;
        const char* tokenEnd = end;
        while (token < tokenEnd && (*token == ' ' || *token == '\t')) {
            ++token;
        }
        while (tokenEnd > token && (tokenEnd[-1] == ' ' || tokenEnd[-1] == '\t')) {
            --tokenEnd;
        }
        if (tokenEnd - token == 1 && token[0] == '*') {
            return true;
        }
        if (tokenEnd - token >= 2 && token[0] == 'W' && token[1] == '/') {
            token += 2;
        }
        const usize tokenLen = static_cast<usize>(tokenEnd - token);
        if (tokenLen == etagLen && ftl::mem::Compare(token, etag, etagLen) == 0) {
            return true;
        }
        if (comma == nullptr) {
            break;
        }
        cursor = comma + 1;
    }
    return false;
}

bool StripQuery(const char* target, char* out, usize capacity) noexcept {
    const usize targetLen = ftl::cstr::Len(target);
    usize cut = targetLen;
    for (usize i = 0; i < targetLen; ++i) {
        if (target[i] == '?' || target[i] == '#') {
            cut = i;
            break;
        }
    }
    if (cut + 1u > capacity) {
        return false;
    }
    ftl::mem::Copy(out, target, cut);
    out[cut] = '\0';
    return true;
}

bool IsContainedPath(const char* root, const char* resolved) noexcept {
    const usize rootLen = ftl::cstr::Len(root);
    if (rootLen == 0) {
        return false;
    }
    if (rootLen == 1u && root[0] == '/') {
        return resolved[0] == '/';
    }
    if (ftl::cstr::CompareN(resolved, root, rootLen) != 0) {
        return false;
    }
    return resolved[rootLen] == '\0' || resolved[rootLen] == '/';
}

enum class ResolveStatus {
    Ok,
    BadRequest,
    Forbidden,
    NotFound
};

ResolveStatus ResolveStaticPath(const ServerContext& context, const char* target,
                                char* resolvedOut) noexcept {
    if (target == nullptr || target[0] != '/') {
        return ResolveStatus::BadRequest;
    }
    const usize targetLen = ftl::cstr::Len(target);
    if (targetLen == 0 || targetLen > kMaxTargetBytes) {
        return ResolveStatus::BadRequest;
    }
    usize cut = targetLen;
    for (usize i = 0; i < targetLen; ++i) {
        if (target[i] == '?' || target[i] == '#') {
            cut = i;
            break;
        }
    }
    char decoded[1024];
    usize decodedLen = 0;
    for (usize i = 0; i < cut; ++i) {
        unsigned char byte = static_cast<unsigned char>(target[i]);
        if (byte == '%') {
            if (i + 2u >= cut) {
                return ResolveStatus::BadRequest;
            }
            const int high = HexDigit(target[i + 1u]);
            const int low = HexDigit(target[i + 2u]);
            if (high < 0 || low < 0) {
                return ResolveStatus::BadRequest;
            }
            const int value = (high << 4) | low;
            if (value == 0 || value < 0x20 || value == 0x7f || value == '\\') {
                return ResolveStatus::Forbidden;
            }
            byte = static_cast<unsigned char>(value);
            i += 2u;
        } else if (byte == 0 || byte < 0x20 || byte == 0x7f || byte == '\\') {
            return ResolveStatus::Forbidden;
        }
        if (decodedLen + 1u >= sizeof(decoded)) {
            return ResolveStatus::BadRequest;
        }
        decoded[decodedLen++] = static_cast<char>(byte);
    }
    decoded[decodedLen] = '\0';
    if (decodedLen == 0 || decoded[0] != '/') {
        return ResolveStatus::BadRequest;
    }
    const bool trailingSlash = decoded[decodedLen - 1u] == '/';
    char relative[kMaxPathBytes + 16];
    usize relativeLen = 0;
    usize pos = 0;
    while (pos < decodedLen) {
        while (pos < decodedLen && decoded[pos] == '/') {
            ++pos;
        }
        if (pos >= decodedLen) {
            break;
        }
        usize end = pos;
        while (end < decodedLen && decoded[end] != '/') {
            ++end;
        }
        const usize segLen = end - pos;
        const bool isDot = segLen == 1u && decoded[pos] == '.';
        const bool isDotDot = segLen == 2u && decoded[pos] == '.' &&
                              decoded[pos + 1u] == '.';
        if (isDotDot) {
            return ResolveStatus::Forbidden;
        }
        if (!isDot) {
            if (relativeLen + segLen + 2u >= sizeof(relative)) {
                return ResolveStatus::BadRequest;
            }
            if (relativeLen != 0) {
                relative[relativeLen++] = '/';
            }
            ftl::mem::Copy(relative + relativeLen, decoded + pos, segLen);
            relativeLen += segLen;
        }
        pos = end;
    }
    relative[relativeLen] = '\0';
    if (relativeLen == 0) {
        const char* indexName = "index.html";
        const usize indexLen = ftl::cstr::Len(indexName);
        ftl::mem::Copy(relative, indexName, indexLen + 1u);
        relativeLen = indexLen;
    } else if (trailingSlash) {
        const char* suffix = "/index.html";
        const usize suffixLen = ftl::cstr::Len(suffix);
        if (relativeLen + suffixLen + 1u >= sizeof(relative)) {
            return ResolveStatus::BadRequest;
        }
        ftl::mem::Copy(relative + relativeLen, suffix, suffixLen + 1u);
        relativeLen += suffixLen;
    }
    const usize rootLen = ftl::cstr::Len(context.Root);
    const bool rootSlash = rootLen != 0 && context.Root[rootLen - 1u] == '/';
    const usize needed = rootLen + (rootSlash ? 0u : 1u) + relativeLen + 1u;
    if (needed > PATH_MAX) {
        return ResolveStatus::BadRequest;
    }
    char candidate[PATH_MAX];
    ftl::fmt::TextBuilder candidateBuilder(candidate, sizeof(candidate));
    candidateBuilder.Append(context.Root);
    if (!rootSlash) {
        candidateBuilder.AppendChar('/');
    }
    candidateBuilder.Append(relative);
    if (!candidateBuilder.Ok()) {
        return ResolveStatus::BadRequest;
    }
    ftl::sys::Errno() = 0;
    char resolved[PATH_MAX];
#if defined(_WIN32)
    if (_fullpath(resolved, candidate, PATH_MAX) == nullptr) {
        if (ftl::sys::Errno() == ftl::sys::EACCES ||
            ftl::sys::Errno() == ftl::sys::EPERM) {
            return ResolveStatus::Forbidden;
        }
        if (ftl::sys::Errno() == ftl::sys::ENAMETOOLONG) {
            return ResolveStatus::BadRequest;
        }
        return ResolveStatus::NotFound;
    }
#else
    if (::realpath(candidate, resolved) == nullptr) {
        if (ftl::sys::Errno() == ftl::sys::EACCES ||
            ftl::sys::Errno() == ftl::sys::EPERM) {
            return ResolveStatus::Forbidden;
        }
        if (ftl::sys::Errno() == ftl::sys::ENAMETOOLONG) {
            return ResolveStatus::BadRequest;
        }
        return ResolveStatus::NotFound;
    }
#endif
    if (!IsContainedPath(context.Root, resolved)) {
        return ResolveStatus::Forbidden;
    }
    FileStat statInfo{};
    if (ftl::fs::Stat(resolved, &statInfo) != Error::None) {
        return ResolveStatus::NotFound;
    }
    if (statInfo.IsDirectory) {
        const char* suffix = "/index.html";
        const usize suffixLen = ftl::cstr::Len(suffix);
        const usize resolvedLen = ftl::cstr::Len(resolved);
        if (resolvedLen + suffixLen + 1u > PATH_MAX) {
            return ResolveStatus::BadRequest;
        }
        char indexCandidate[PATH_MAX];
        ftl::fmt::TextBuilder indexBuilder(indexCandidate, sizeof(indexCandidate));
        indexBuilder.Append(resolved);
        indexBuilder.Append(suffix);
        if (!indexBuilder.Ok()) {
            return ResolveStatus::BadRequest;
        }
        ftl::sys::Errno() = 0;
        char indexResolved[PATH_MAX];
#if defined(_WIN32)
        if (_fullpath(indexResolved, indexCandidate, PATH_MAX) == nullptr) {
            return ResolveStatus::NotFound;
        }
#else
        if (::realpath(indexCandidate, indexResolved) == nullptr) {
            return ResolveStatus::NotFound;
        }
#endif
        if (!IsContainedPath(context.Root, indexResolved)) {
            return ResolveStatus::Forbidden;
        }
        FileStat indexStat{};
        if (ftl::fs::Stat(indexResolved, &indexStat) != Error::None) {
            return ResolveStatus::NotFound;
        }
        if (!indexStat.IsRegular) {
            return ResolveStatus::Forbidden;
        }
        const usize len = ftl::cstr::Len(indexResolved);
        if (len + 1u > PATH_MAX) {
            return ResolveStatus::BadRequest;
        }
        ftl::mem::Copy(resolvedOut, indexResolved, len + 1u);
        return ResolveStatus::Ok;
    }
    if (!statInfo.IsRegular) {
        return ResolveStatus::Forbidden;
    }
    const usize len = ftl::cstr::Len(resolved);
    if (len + 1u > PATH_MAX) {
        return ResolveStatus::BadRequest;
    }
    ftl::mem::Copy(resolvedOut, resolved, len + 1u);
    return ResolveStatus::Ok;
}

void AppendRaw(char* out, usize capacity, usize* length, const char* text) noexcept {
    const usize textLen = ftl::cstr::Len(text);
    const usize room = capacity - 1u - *length;
    const usize copy = textLen < room ? textLen : room;
    if (copy != 0) {
        ftl::mem::Copy(out + *length, text, copy);
        *length += copy;
    }
    out[*length] = '\0';
}

void AppendJsonEscaped(char* out, usize capacity, usize* length, const char* text) noexcept {
    usize pos = *length;
    const char* p = text != nullptr ? text : "";
    while (*p != '\0' && pos + 7u < capacity) {
        const unsigned char c = static_cast<unsigned char>(*p++);
        if (c == '"' || c == '\\') {
            out[pos++] = '\\';
            out[pos++] = static_cast<char>(c);
        } else if (c == '\n') {
            out[pos++] = '\\';
            out[pos++] = 'n';
        } else if (c == '\r') {
            out[pos++] = '\\';
            out[pos++] = 'r';
        } else if (c == '\t') {
            out[pos++] = '\\';
            out[pos++] = 't';
        } else if (c < 0x20) {
            const char hex[] = "0123456789abcdef";
            out[pos++] = '\\';
            out[pos++] = 'u';
            out[pos++] = '0';
            out[pos++] = '0';
            out[pos++] = hex[(c >> 4) & 0x0Fu];
            out[pos++] = hex[c & 0x0Fu];
        } else {
            out[pos++] = static_cast<char>(c);
        }
    }
    out[pos] = '\0';
    *length = pos;
}

void AppendJsonString(char* out, usize capacity, usize* length, const char* text) noexcept {
    AppendRaw(out, capacity, length, "\"");
    AppendJsonEscaped(out, capacity, length, text);
    AppendRaw(out, capacity, length, "\"");
}

void AppendUnsignedValue(char* out, usize capacity, usize* length, u64 value) noexcept {
    char buffer[32];
    ftl::fmt::TextBuilder builder(buffer, sizeof(buffer));
    builder.AppendUint(value);
    AppendRaw(out, capacity, length, builder.CStr());
}

void ReadCpuModel(char* out, usize capacity) noexcept {
    const char* fallback = "unknown";
    const usize fallbackLen = ftl::cstr::Len(fallback);
    if (capacity == 0) {
        return;
    }
    if (capacity <= fallbackLen) {
        ftl::mem::Copy(out, fallback, capacity - 1u);
        out[capacity - 1u] = '\0';
        return;
    }
    ftl::mem::Copy(out, fallback, fallbackLen + 1u);
    File file;
    if (file.Open("/proc/cpuinfo", OpenMode::Read) != Error::None) {
        return;
    }
    char buffer[4096];
    usize got = 0;
    if (file.Read(buffer, sizeof(buffer) - 1u, &got) != Error::None || got == 0) {
        return;
    }
    buffer[got] = '\0';
    const char* cursor = buffer;
    while (*cursor != '\0') {
        const char* lineEnd = ftl::cstr::FindChar(cursor, '\n');
        const usize lineLen = lineEnd != nullptr
                                  ? static_cast<usize>(lineEnd - cursor)
                                  : ftl::cstr::Len(cursor);
        if (lineLen > 10u && ftl::cstr::CompareN(cursor, "model name", 10u) == 0) {
            const char* colon = static_cast<const char*>(
                ftl::mem::FindByte(cursor, ':', lineLen));
            if (colon != nullptr) {
                const char* value = colon + 1;
                const char* end = cursor + lineLen;
                while (value < end && (*value == ' ' || *value == '\t')) {
                    ++value;
                }
                while (end > value && (end[-1] == ' ' || end[-1] == '\t' || end[-1] == '\r')) {
                    --end;
                }
                const usize valueLen = static_cast<usize>(end - value);
                const usize copy = valueLen < capacity - 1u ? valueLen : capacity - 1u;
                if (copy != 0) {
                    ftl::mem::Copy(out, value, copy);
                    out[copy] = '\0';
                }
                return;
            }
        }
        if (lineEnd == nullptr) {
            break;
        }
        cursor = lineEnd + 1;
    }
}

const char* CompilerName() noexcept {
#if defined(__clang__)
    return "Clang " __clang_version__;
#elif defined(__GNUC__)
    return "GCC " __VERSION__;
#else
    return "unknown";
#endif
}

const char* ArchName() noexcept {
#if defined(__x86_64__) || defined(_M_X64)
    return "x86_64";
#elif defined(__aarch64__) || defined(_M_ARM64)
    return "aarch64";
#elif defined(__i386__) || defined(_M_IX86)
    return "x86";
#else
    return "unknown";
#endif
}

const char* OsName() noexcept {
#if defined(__linux__)
    return "Linux";
#elif defined(__APPLE__)
    return "macOS";
#elif defined(_WIN32)
    return "Windows";
#else
    return "unknown";
#endif
}

void BuildBenchmarksJson(ServerContext& context) noexcept {
    char cpu[160];
    ReadCpuModel(cpu, sizeof(cpu));
    const u32 cores = ftl::mt::ThisThread::hardware_concurrency();
    char* out = context.Benchmarks;
    const usize capacity = sizeof(context.Benchmarks);
    usize len = 0;
    out[0] = '\0';

    AppendRaw(out, capacity, &len, "{\"schema\":\"ftl-benchmarks-v2\",\"measured\":false,\"recorded\":true,\"live_measured\":false,");
    AppendRaw(out, capacity, &len, "\"provenance\":{\"kind\":\"recorded-site-run\",\"source\":\"site/app.js BENCH current-run constants\",");
    AppendRaw(out, capacity, &len, "\"note\":\"Recorded one-host best-of-N values mirrored from the static site; this endpoint does not re-run benchmarks at startup.\",\"anchor_workers\":4},");
    AppendRaw(out, capacity, &len, "\"host\":{\"cpu\":");
    AppendJsonString(out, capacity, &len, cpu);
    AppendRaw(out, capacity, &len, ",\"arch\":");
    AppendJsonString(out, capacity, &len, ArchName());
    AppendRaw(out, capacity, &len, ",\"os\":");
    AppendJsonString(out, capacity, &len, OsName());
    AppendRaw(out, capacity, &len, ",\"compiler\":");
    AppendJsonString(out, capacity, &len, CompilerName());
    AppendRaw(out, capacity, &len, ",\"cores\":");
    AppendUnsignedValue(out, capacity, &len, cores);
    AppendRaw(out, capacity, &len, ",\"workers\":");
    AppendUnsignedValue(out, capacity, &len, context.Workers);
    AppendRaw(out, capacity, &len, "},");
    AppendRaw(out, capacity, &len, "\"recorded_host\":{\"cpu\":\"AMD Ryzen 9 7845HX (12C/24T)\",\"os\":\"Linux x86-64\",\"compiler\":\"GCC 16.2 / Clang 23\",\"workers\":4,\"note\":\"noisy-host best-of-N run recorded in site/app.js\"},");
    AppendRaw(out, capacity, &len, "\"architecture\":{\"core_release\":\"ftl.hpp + ftl_core (zero SF checks, contracts or logs)\",\"sf_layer\":\"ftl_sf.hpp + ftl optional SF (Debug fail-fast trap + layer advisor, Release soft containment stability)\",\"containers\":\"core lowercase-first ftl::vector/linear/string/deque/list/hashMap/optional/array/span/ringBuffer; 16 B ftl::string squeeze keeps ABI/layout (single-ctz inline size, one-store <10000 decimal, single-multiply small-word hash, FingerprintByte bits 13..19, append 9..15 fast path); hash_map full 64-bit fingerprint + fast small-string hash; core/linear.hpp contiguous 2D/3D specializations (uniform zero-descriptor, ragged promotion, compact); SF lowercase aliases + legacy Pascal names\",\"layer_advisor\":\"advice.hpp Debug SF-LAYER-01..12 for 12 module categories; Release compiles guard/hint out\",\"safety_compile\":\"FTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1, runs ftl_safety_compile memory ASan+UBSan+LSan and threads TSan nested Debug HARD builds with 54 tests each (FTL_BUILD_PROTOCOL_TESTS=OFF; no_crt_audit excluded in sanitizer builds; default Linux CTest has 69 tests = 55 base + 14 POSIX protocol tests)\",\"examples_projects\":\"Examples/Calculator.cpp core-only cold-start expression calc (48 smoke checks, ~499 ns/op GCC Release) and Examples/Battleship.cpp playable console Battleship (FTL 2484 ns/game vs STL 4435 ns/game ~1.79x, mostly RNG, 0 hot-loop alloc); CMake calculator/battleship link ftl_core\",\"stress_summary\":\"STRESS_REPORT.md final 2026-12-31 median ns/op entity_sim/command_parse/vector_churn/map_churn: FTL core 29.23/40.05/4.06/9.37; STL release 86.67/52.11/4.25/19.05; Abseil 41.31/47.10/4.59/13.28; Boost 35.07/41.31/4.38/10.96; Rust 118.07/54.27/4.14/22.03; FTL wins 4/4 vs STL/Abseil/Rust, command_parse vs Boost parity/slight edge within ±5% noise, geomean 1.69x STL / 1.28x Abseil / 1.12x Boost / 1.90x Rust; Rust SipHash-1-3 caveat, EASTL not measured; historical 2026-12-30 matrix: FTL 35.76/54.82/3.98/9.74, STL 85.70/50.03/4.36/19.06, Abseil 41.55/46.71/4.57/13.49, Boost 34.92/40.75/4.30/10.86, Rust 116.19/53.91/4.19/22.16; historical 2026-12-20 7-variant: FTL core 43.04/49.38/4.143/10.75, SF LIGHT/MEDIUM/HARD 43.39/46.92/46.60 etc, STL 84.11, assertions 88.65, _GLIBCXX_DEBUG 543.31; one noisy host, ASan misses FTL core mmap redzones\",\"external_compare\":\"2026-12-31: FTL core vs STL/Abseil/Boost/Rust (median 7 trials ns/op entity_sim 29.23/86.67/41.31/35.07/118.07; command_parse 40.05/52.11/47.10/41.31/54.27; vector_churn 4.06/4.25/4.59/4.38/4.14; map_churn 9.37/19.05/13.28/10.96/22.03; allocator batch FTL 5.25 vs malloc 12.58 vs mimalloc 6.95; single FTL 5.87 vs malloc 5.70 vs mimalloc 6.52; BenchAsio median 3: 4c/2w Asio 266620 vs FTL 253049, 8c/4w FTL 406493 vs Asio 379488, response checksum 0xd6ce69e12164b29d; BenchNetScale separate-process loopback 3x1500ms errors=0 checksum 0x7a4f9eebdb6f59ef idle 0%: 2w/4ct/128c/p8 FTL epoll 2957301 vs Asio 2522912 (1.17x), io_uring 3231995 (1.28x); 4w 1979216 vs 1986624 parity; 8w 889420 vs 878046 parity; 16w/p32 21022656 vs 20828757 parity (io_uring 20874698); 1.5x target NOT reached, 2.5-3.3M RPS target reached; caveats loopback same host client CPU 230-560%, core async io_uring not mirrored in SF, Windows Select single-worker, core/reactor_iocp.hpp experimental unintegrated; Boost uses boost::container::vector<T>, Abseil absl::InlinedVector<T,8>, Rust StressCompare reuses buffers, Rust std HashMap SipHash-1-3 caveat, EASTL not measured; 2026-12-30 matrix historical), full table STRESS_REPORT.md section 11, Tools/run_external_compare.sh, Tools/run_net_scale.sh\",\"benchmarks_note\":\"recorded v0.6.2-beta benchmark updates BenchTiered GCC -O3 -march=native: J_vs_J 3/6 (1.898x), S_vs_S 4/6 (1.152x), O_vs_O 5/6 (1.004x, hashMap 1.505x, sort 1.101x); sniper sleep 42ns p50 vs 52721ns STL, FastNowNs 6.877ns vs 17.140ns steady_clock; expanded freestanding osdev/ kit; final 34-case extreme core run (15 trials): 33/34 wins, geomean 1.540x, arithmetic 1.668x, min 0.984x, max 4.330x, checksums OK, threshold PASS; parallel 24 workers minParallelCount default 4096 with override and FTL-MT-06 dedup; math/algorithms/parallel final tables in README.md/STRESS_REPORT.md; historical 33-case matrix retained\",\"simd\":\"default runtime-dispatched AVX2 256-bit max with CPUID and scalar/SSE2 fallbacks so one binary runs on older/newer x86-64 CPUs; CMake FTL_SIMD_LEVEL=SCALAR|SSE2|AVX2 (default AVX2); AVX-512 never emitted automatically, only explicit FTL_SIMD_FUN_512/ALL_512 function annotations opt in; per-function macros FTL_SIMD_FUN_128/256/512/ALL/ALL_512 in vectorize.hpp\",\"network_reactor\":\"core hot/cold Connection <=256B, per-event FastNowNs, one recv per visit, sendmsg/writev batching up to 16 iovecs, direct send when output empty, batched atomic request counters, keepalive/slowloris fast paths; async io_uring completion path in core (kAsyncIo, HighloadWorker::RunAsync, generation tokens, accept slots, readiness fallback), root SF reactor/network mirror is readiness-only; Windows SelectBackend single worker max 2046 conns/worker wake UDP pair functional under MinGW/Wine; core/reactor_iocp.hpp standalone experimental unintegrated; SetExclusiveAddressUse policy reusePort on Windows NotSupported; max connections clamped by CapacityValue()-1; platform errno tables Linux/Android/Emscripten/WASI/Darwin/BSD/Windows; async io_uring core vs SF readiness limitation documented\",\"protocol_layer\":\"integrated experimental v0.6.3-beta protocol/ stack: HTTP/1.1 server/client, HTTP/2 (h2c + h2 over TLS ALPN), HTTP/3/QUIC, TLS 1.3 (Ed25519/X25519), WebSocket/WSS, DNS, Redis RESP2/RESP3 (parseDouble fixed), MQTT 3.1.1; lowercase-first APIs (httpServer, httpsServer, http2Server, http3Server, wsServer, wssServer, tlsServerSession, httpClient, dnsResolver, redisClient, mqttClient) with legacy Pascal aliases; POSIX-only tests (if(UNIX), FTL_BUILD_PROTOCOL_TESTS=ON default): GCC 16.2.1/Clang 23.1.6 Release 69/69 with 0 warnings (55 base + 14 POSIX protocol tests), ASan+UBSan smoke over protocol tests, audits/freestanding PASS, curl/OpenSSL/Node interop and RFC vectors; FTL_SAFETY_COMPILE nested passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; TLS chain enforces BasicConstraints CA/pathLen, KeyUsage keyCertSign/digitalSignature, EKU serverAuth/clientAuth/any on leaf/intermediate/trust anchor, validity/hostname/SAN, readClosed rejects data after close_notify; WS strict host/handshake, WSS strict 101/Upgrade/Connection/subprotocol and unmasked server frames; HTTP/2 static buffers bounded (maxH2FileBytes=4 MiB, maxH2TotalBufferedBytes=16 MiB, maxH2ConcurrentLargeResponses=4, maxConcurrentStreams=16, 413/429/503, lease until send/reset, keepAlive via GOAWAY/RST REFUSED_STREAM/close), httpServer::stop() hard-closes active h2/TLS without graceful GOAWAY/close_notify drain; QUIC/HTTP3 single event loop (workers>1 rejected, start()==false), Initial>=1200 + 3x anti-amplification, onConnected/STREAM only after ClientFinished/1-RTT, unique flow control, 256 streams (100 bidi + 100 uni advertised), HTTP/3 stream table 256 unknown-uni cleanup, QPACK decoderMaxCapacity/base<=insertCount/post-base literals/delta base, control/QPACK uniqueness, SETTINGS-first, decoded MAX_FIELD_SECTION_SIZE, app errors 0x1d, PTO repeats original datagram; limits: TLS 1.3 Ed25519/X25519/SHA-256 only/no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR, HTTP chunked->501/no Range/finite SSE, HTTP/2 no push/streaming response/client, QUIC no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT and no HTTP/3 client, Redis no TLS/cluster/Sentinel/RESP3 streamed, MQTT no 5/WS/TLS and synchronous keep-alive, TSan full matrix has pre-existing core/network races, MinGW new-module runtime unverified; not externally audited; no protocol throughput claims\"},");
    AppendRaw(out, capacity, &len, "\"allocator\":{\"metric\":\"64 B alloc/free pair vs new/delete\",\"speedup\":1.87,\"current\":1.87,\"current_ns\":5.63,\"new_delete_ns\":10.56,\"earlier_min\":1.8,\"earlier_max\":2.1,\"previous\":1.8},");
    AppendRaw(out, capacity, &len, "\"vector\":{\"metric\":\"push_back 300k int vs st" "d::vector\",\"speedup\":1.12,\"current\":1.12,\"current_ns_per_elem\":5.13,\"std_ns_per_elem\":5.75,\"earlier_min\":6.0,\"earlier_max\":8.0,\"previous\":11.36},");
    AppendRaw(out, capacity, &len, "\"hashmap\":{\"metric\":\"insert + find 100k keys vs st" "d::unordered_map\",\"speedup\":0.73,\"current\":0.73,\"current_ns_per_elem\":44.76,\"std_ns_per_elem\":32.58,\"earlier_min\":1.5,\"earlier_max\":2.3,\"previous\":1.74},");
    AppendRaw(out, capacity, &len, "\"shared_ptr\":{\"metric\":\"copy + destroy vs st" "d::shared_ptr\",\"speedup\":1.67,\"current\":1.67,\"current_ns\":4.27,\"std_ns\":7.15,\"earlier_min\":1.4,\"earlier_max\":1.6,\"previous\":1.52},");
    AppendRaw(out, capacity, &len, "\"string\":{\"sizeof\":16,\"mt_size\":32,\"sso\":15,\"sso15_ratio\":3.60,\"sso15_ns\":6.81,\"std_sso15_ns\":24.53,\"sso15_earlier_min\":0.67,\"sso15_earlier_max\":0.88,\"sso15_earlier_ratio\":0.67,\"sso15_previous_ratio\":0.88,\"sso255_ratio\":0.43,\"sso255_ns\":46.48,\"std_sso255_ns\":19.76,\"sso255_earlier_min\":0.49,\"sso255_earlier_ratio\":0.96,\"sso255_previous_ratio\":0.49},");
    AppendRaw(out, capacity, &len, "\"parallel\":{\"workers\":24,\"threads\":24,\"min_parallel_count\":4096,\"override\":true,\"FTL_MT_06_dedup_per_callsite\":true,");
    AppendRaw(out, capacity, &len, "\"heavy_10m\":{\"static\":8.78,\"dynamic\":11.91,\"guided\":11.36,\"previous_static\":8.88,\"previous_dynamic\":11.9,\"previous_guided\":12.06,\"historical_workers\":4},");
    AppendRaw(out, capacity, &len, "\"light\":{\"static\":1.97,\"dynamic\":2.32,\"guided\":2.26,\"previous_static\":2.54,\"previous_dynamic\":2.55,\"previous_guided\":3.04},");
    AppendRaw(out, capacity, &len, "\"light_10m\":{\"static\":1.97,\"dynamic\":2.32,\"guided\":2.26,\"previous_static\":2.54,\"previous_dynamic\":2.55,\"previous_guided\":3.04},");
    AppendRaw(out, capacity, &len, "\"light_100m\":{\"static\":0.92,\"dynamic\":0.94,\"guided\":0.91,\"note\":\"memory-bound honest loss\",\"previous_static\":1.04,\"previous_dynamic\":1.07,\"previous_guided\":1.07},");
    AppendRaw(out, capacity, &len, "\"reduce\":1.6,");
    AppendRaw(out, capacity, &len, "\"reduce_10m\":1.6,");
    AppendRaw(out, capacity, &len, "\"reduce_100m\":1.03,");
    AppendRaw(out, capacity, &len, "\"reduce_earlier\":2.22,");
    AppendRaw(out, capacity, &len, "\"reduce_previous\":2.6,");
    AppendRaw(out, capacity, &len, "\"reduce_100m_previous\":1.07,");
    AppendRaw(out, capacity, &len, "\"pool_start_stop_ms\":{\"p50\":0.072,\"p99\":0.094,\"previous_p50\":0.079,\"previous_p99\":0.099,\"previous_workers\":4},");
    AppendRaw(out, capacity, &len, "\"pool_start_stop_p50_ms\":0.072,");
    AppendRaw(out, capacity, &len, "\"pool_start_stop_p99_ms\":0.094,");
    AppendRaw(out, capacity, &len, "\"pool_start_stop_p50_us\":72.0,");
    AppendRaw(out, capacity, &len, "\"pool_start_stop_p99_us\":94.0,");
    AppendRaw(out, capacity, &len, "\"earlier_pool_start_stop_p50_us\":79.0,");
    AppendRaw(out, capacity, &len, "\"earlier_pool_start_stop_p99_us\":99.0,");
    AppendRaw(out, capacity, &len, "\"previous_pool_start_stop_p50_us\":202.0,");
    AppendRaw(out, capacity, &len, "\"previous_pool_start_stop_p99_us\":449.0,");
    AppendRaw(out, capacity, &len, "\"small_array_loop_ns\":20.0,");
    AppendRaw(out, capacity, &len, "\"small_array_parallel_1_64_ns\":30.0,");
    AppendRaw(out, capacity, &len, "\"small_array_1024_us\":0.09,");
    AppendRaw(out, capacity, &len, "\"small_array_4096_us\":30.116,");
    AppendRaw(out, capacity, &len, "\"small_array_10000_us\":31.459,");
    AppendRaw(out, capacity, &len, "\"small_array_inline_ratios\":[1.5,1.5,1.5,1.2,1.11,1.07,1.04],\"dispatch_cliff_4096_ratio\":103.49},");
    AppendRaw(out, capacity, &len, "\"crypto\":{\"sha256_mbps\":2416.0,\"sha\":2416.0,\"blake3_mbps\":3460.0,\"blake2_mbps\":1131.0,\"blake2\":1131.0,\"chacha20_mbps\":3410.0,\"chacha\":3410.0,\"poly1305_mbps\":7253.0,\"aes128_ctr_mbps\":13413.0,\"aes256_ctr_mbps\":10095.0,\"aes_gcm_mbps\":4584.0,\"aes_gcm\":4584.0,\"aes_gcm_open_mbps\":4695.0,\"aes256_gcm_mbps\":4093.0,\"aes256_gcm_open_mbps\":4196.0,\"pbkdf2_1000_ns_per_iter\":111.084,\"note\":\"recorded v0.6.2-beta benchmark: fixed CryptoBench (verified decrypt + pbkdf2 midstate); 64 KiB-1 MiB buffers, hardware AES-NI/PCLMUL/SHA-NI/AVX2; CryptoVectorTest 172304 checks pass (SIMD + scalar + SW AES); experimental and not externally audited\"},");
    AppendRaw(out, capacity, &len, "\"network\":{\"frame_us\":1.45534,\"frame_codec_us\":1.45534,\"frame_ns_per_op\":1455.34,\"frame_gbps\":0.35,\"earlier_frame_us\":1.45,\"previous_frame_us\":1.76,\"payload_bytes\":256,\"includes_checksum\":true},");
    AppendRaw(out, capacity, &len, "\"clock\":{\"source\":\"Tests/FrameworkBench.cpp\",\"tsc_ns\":28.28,\"steady_ns\":25.25,\"ratio\":0.89,\"calibration_ms\":5,\"earlier_tsc_min_ns\":17.0,\"earlier_tsc_max_ns\":28.0,\"earlier_steady_min_ns\":17.0,\"earlier_steady_max_ns\":40.0,\"note\":\"one noisy host, measured, not a guarantee\"},");
    AppendRaw(out, capacity, &len, "\"native\":{\"source\":\"Tests/NtBench.cpp\",\"provenance\":\"same one noisy host, measured, not a guarantee\",\"gettid_raw_ns\":211.0,\"gettid_glibc_ns\":227.0,\"gettid_gain_pct\":7.0,\"gettid_previous_raw_ns\":212.0,\"gettid_previous_glibc_ns\":228.0,\"mmap_4k_us\":[4.236,4.266],\"mmap_64k_us\":[4.148,4.256],\"mmap_1m_us\":[5.621,5.66],\"mmap_4k_libc_ns\":4266.0,\"mmap_4k_raw_ns\":4236.0,\"mmap_64k_libc_ns\":4148.0,\"mmap_64k_raw_ns\":4256.0,\"mmap_1m_libc_ns\":5621.0,\"mmap_1m_raw_ns\":5660.0,\"mmap_within_noise\":true,\"clock_gettime_raw_ns\":266.75,\"clock_gettime_vdso_ns\":15.54,\"clock_raw_over_vdso\":17.16,\"mutex\":{\"verdict\":\"roughly comparable\",\"wins_threads\":2,\"wins_threads_max\":4,\"loses_threads\":8,\"uncontended_ns\":{\"nt\":3.11,\"mt\":3.08,\"std\":4.7},\"contended_mops\":{\"2t\":{\"nt\":132.64,\"mt\":126.15,\"std\":107.64},\"4t\":{\"nt\":92.94,\"mt\":88.47,\"std\":67.41},\"8t\":{\"nt\":43.64,\"mt\":44.29,\"std\":29.65}}},\"allocator\":{\"nativealloc_ns\":19.7,\"nativealloc_ns_min\":19.5,\"nativealloc_ns_max\":19.9,\"ftl_mt_alloc_ns_min\":2.59,\"ftl_mt_alloc_ns_max\":2.95,\"malloc_ns_min\":4.54,\"malloc_ns_max\":11.49,\"large_blocks\":\"slower\",\"large_64k_ns\":{\"nt\":4344.0,\"mt\":10.76,\"malloc\":12.13},\"large_1m_ns\":{\"nt\":4071.0,\"mt\":12.9,\"malloc\":10.95},\"four_thread_mops\":{\"block64b\":{\"nt\":13.2,\"mt\":1153.0,\"malloc\":823.0},\"block1024b\":{\"nt\":12.64,\"mt\":1086.0,\"malloc\":807.0}}},\"verdict\":\"bypassing libc is not generally faster; use ftl::nt for direct OS control and portability, keep ftl::mt::alloc on hot allocation paths\"},");
    AppendRaw(out, capacity, &len, "\"math\":{\"source\":\"Tests/MathBench.cpp\",\"dispatch\":\"runtime_avx2\",\"dot\":1.0,\"cross\":2.59,\"normalize\":9.12,\"transform\":1.36,\"mat4\":2.02,\"ray_aabb\":5.02,\"ray_triangle\":3.78,\"perlin\":13.04,\"fbm\":22.2,\"pbr\":2.94,\"note\":\"final 2026-12-31 GCC Release runtime AVX2; dot 1.00x GCC L2-bound (Clang earlier 3.58x); Perlin/Fbm batch bit-exact scalar incl FMA contraction builds, scalar fallback; DotBlocks tests added; one noisy host, measured, not a guarantee\"},");
    AppendRaw(out, capacity, &len, "\"algorithms\":{\"source\":\"Tests/AlgorithmsBench.cpp\",\"sort_1k\":1.73,\"sort_10k\":3.89,\"sort_100k\":3.44,\"avx2_sum\":8.03,\"note\":\"final 2026-12-31 sort speedup vs standard sort with stack-LSD radix for small integral Sort; avx2_sum speedup vs plain loop; one noisy host, measured\"},");
    AppendRaw(out, capacity, &len, "\"time\":{\"source\":\"Tests/TimeSleepTest.cpp\",\"nano_fast_clock_ns\":221.0,\"nano_external_wall_ns\":591.0,\"overshoot_1ms_us\":4.0,\"overshoot_20ms_us\":15.0,\"overshoot_100ms_us\":11.8,\"sleep_50ms_cpu_us\":5.0,\"four_threads_2ms_ms\":2.15,\"hwclock_calibration_ms\":5.0,\"note\":\"median nano(100) and overshoot; one noisy host, measured\"},");
    AppendRaw(out, capacity, &len, "\"highload\":{\"source\":\"Tests/ReactorBench.cpp\",\"schema\":\"reactor_bench_v2\",\"measured\":false,\"recorded\":true,\"provenance\":\"recorded one-host 3s/case run from Tests/ReactorBench.cpp; this endpoint does not re-run or measure the serving host; not a guarantee\",\"recorded_host\":\"AMD Ryzen 9 7845HX (12C/24T) Linux x86-64\",\"measure_ms\":3000,\"hardware_threads\":24,\"all_workers\":8,\"client_threads\":8,\"same_process_loopback\":true,\"recorded_native_io_uring\":true,\"recorded_fallback\":false,\"recorded_backend\":\"io_uring\",\"all_cases_fallback\":false,\"all_cases_backend_mode\":\"native\",");
    AppendRaw(out, capacity, &len, "\"c1k_1w_epoll\":{\"backend\":\"epoll\",\"configured_backend\":\"epoll\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":1,\"connections\":1024,\"completed_requests\":422232,\"connect_ms\":65,\"rps\":140692,\"p50_us\":7117,\"p99_us\":9494,\"p999_us\":11139,\"rss_kb\":13104,\"rss_delta_kb\":8860,\"cpu_pct\":160,\"previous_rps\":160555},");
    AppendRaw(out, capacity, &len, "\"c1k_allw_epoll\":{\"backend\":\"epoll\",\"configured_backend\":\"epoll\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":8,\"connections\":1024,\"completed_requests\":2863387,\"connect_ms\":4,\"rps\":953955,\"p50_us\":1019,\"p99_us\":2335,\"p999_us\":3567,\"rss_kb\":18108,\"rss_delta_kb\":5168,\"cpu_pct\":994,\"previous_rps\":1002623,\"note\":\"may include client/loopback contribution\"},");
    AppendRaw(out, capacity, &len, "\"c1k_1w_poll\":{\"backend\":\"poll\",\"configured_backend\":\"poll\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":1,\"connections\":1024,\"completed_requests\":450563,\"connect_ms\":3,\"rps\":150131,\"p50_us\":3337,\"p99_us\":4657,\"p999_us\":5162,\"rss_kb\":18412,\"rss_delta_kb\":656,\"cpu_pct\":165,\"previous_rps\":169337,\"note\":\"poll backend capacity limited to 1024 fds\"},");
    AppendRaw(out, capacity, &len, "\"c10k_1w_epoll\":{\"backend\":\"epoll\",\"configured_backend\":\"epoll\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":1,\"connections\":10000,\"completed_requests\":348022,\"connect_ms\":1089,\"rps\":115964,\"p50_us\":84960,\"p99_us\":101248,\"p999_us\":109536,\"rss_kb\":26792,\"rss_delta_kb\":8612,\"cpu_pct\":153,\"previous_rps\":124470},");
    AppendRaw(out, capacity, &len, "\"c10k_allw_epoll\":{\"backend\":\"epoll\",\"configured_backend\":\"epoll\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":8,\"connections\":10000,\"completed_requests\":2205300,\"connect_ms\":37,\"rps\":734521,\"p50_us\":13519,\"p99_us\":17378,\"p999_us\":19720,\"rss_kb\":38876,\"rss_delta_kb\":12300,\"cpu_pct\":947,\"previous_rps\":755243},");
    AppendRaw(out, capacity, &len, "\"c10k_allw_best\":{\"backend\":\"io_uring\",\"configured_backend\":\"best\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":8,\"connections\":10000,\"completed_requests\":2169094,\"connect_ms\":38,\"rps\":722668,\"p50_us\":13739,\"p99_us\":17265,\"p999_us\":20500,\"rss_kb\":46012,\"rss_delta_kb\":8184,\"cpu_pct\":936,\"note\":\"auto-selected native io_uring; no prior separate best case\"},");
    AppendRaw(out, capacity, &len, "\"c10k_allw_io_uring\":{\"backend\":\"io_uring\",\"configured_backend\":\"io_uring\",\"backend_mode\":\"native\",\"fallback\":false,\"workers\":8,\"connections\":10000,\"completed_requests\":2182767,\"connect_ms\":40,\"rps\":726902,\"p50_us\":13650,\"p99_us\":17139,\"p999_us\":19184,\"rss_kb\":46060,\"rss_delta_kb\":1264,\"cpu_pct\":939,\"previous_rps\":747718},");
    AppendRaw(out, capacity, &len, "\"client_server_same_process\":true,\"poll_fd_limit\":1024,\"not_hardware_limit\":true,\"historical_date\":\"2026-12-30\",\"historical_note\":\"same-process ReactorBench numbers above are historical (2026-12-30); current scalable network result is net_scale\",\"net_scale\":{\"source\":\"Tests/Bench/BenchNetScale.cpp + Tools/run_net_scale.sh\",\"measured\":true,\"date\":\"2026-12-31\",\"separate_processes\":true,\"loopback\":true,\"ms_per_trial\":1500,\"trials\":3,\"errors\":0,\"checksum\":\"0x7a4f9eebdb6f59ef\",\"idle_pct\":0.0,\"configs\":{\"2w_4ct_128c_p8\":{\"epoll_rps\":2957301,\"asio_rps\":2522912,\"epoll_vs_asio\":1.17,\"io_uring_rps\":3231995,\"io_uring_min_rps\":3221403,\"io_uring_max_rps\":3338235,\"io_uring_vs_asio\":1.28,\"epoll_p50_us\":305.67,\"epoll_p99_us\":669.74,\"io_uring_p50_us\":287.87,\"io_uring_p99_us\":524.03,\"asio_p50_us\":386.1,\"asio_p99_us\":654.48,\"server_cpu_pct\":125.2,\"client_cpu_pct\":229.7},\"4w_4ct_128c_p4\":{\"epoll_rps\":1979216,\"asio_rps\":1986624,\"note\":\"Asio +0.4%, parity\"},\"8w_8ct_1024c_p1\":{\"epoll_rps\":889420,\"asio_rps\":878046,\"note\":\"FTL +1.3%, parity\"},\"16w_8ct_512c_p32\":{\"epoll_rps\":21022656,\"asio_rps\":20828757,\"io_uring_rps\":20874698,\"io_uring_trials\":2,\"note\":\"parity\"}},\"target_1_5x_over_asio_reached\":false,\"max_edge\":1.28,\"target_2_5_3_3m_rps_reached\":true,\"caveats\":\"same-host loopback; client CPU ~230-560%; not hardware limit; core async io_uring not mirrored in SF readiness; Windows Select single-worker; core/reactor_iocp.hpp experimental/unintegrated\"},\"note\":\"Historical 2026-12-30 same-process ReactorBench values; current BenchNetScale separate-process results are in net_scale. This endpoint does not measure the serving host; numbers vary run-to-run on the noisy host (previous run C10K 8w epoll 755243 / io_uring 747718 RPS, C1K 8w 1002623 RPS); client+server same process; C1K 8w may include client/loopback contribution; poll limited to 1024 fds; not a hardware limit\"},");
    AppendRaw(out, capacity, &len, "\"security_status\":\"crypto experimental (no external audit); CryptoVectorTest 172304 checks pass (SIMD + forced scalar + forced SW AES), AesGcmHashPowers wiped, Poly1305 public hasData_ flag, HmacSha256 precomputed midstates; CRYPTO_AUDIT.md\"}");
    context.BenchmarksLength = len;
}

const char kRoadmapJson[] =
    "{\"schema\":\"ftl-roadmap-v2\",\"source\":\"site/app.js ROADMAP\",\"items\":["
    "{\"name\":\"base\",\"status\":\"ok\",\"label\":\"In tree · allocator tests pass on Linux\"},"
    "{\"name\":\"beta\",\"status\":\"ok\",\"label\":\"In tree · v0.6.3-beta FTL umbrella, QuickStart and repository references\"},"
    "{\"name\":\"core_release\",\"status\":\"ok\",\"label\":\"In tree · core ftl.hpp + ftl_core with zero SF headers/checks/logs; audit_core_no_sf.sh and CoreContainersTest/CoreNetworkTest/CoreCryptoTest\"},"
    "{\"name\":\"sf_optional_stability\",\"status\":\"ok\",\"label\":\"In tree · optional ftl_sf.hpp + ftl SF layer; Debug fail-fast trap, Release soft containment keeps the program alive\"},"
    "{\"name\":\"layer_advisor\",\"status\":\"ok\",\"label\":\"In tree · Debug SF layer/namespace advisor advice.hpp: SF-LAYER-01..12 for 12 module categories; Release compiles guard/hint out; LayerAdviceTest.cpp\"},"
    "{\"name\":\"safety_compile_flag\",\"status\":\"ok\",\"label\":\"In tree · CMake FTL_SAFETY_COMPILE=ON forces SF_SAFETY_LEVEL_HARD, defines FTL_SAFETY_COMPILE=1, runs ftl_safety_compile memory ASan+UBSan+LSan and threads TSan nested Debug HARD builds with 54 tests each (FTL_BUILD_PROTOCOL_TESTS=OFF; no_crt_audit excluded in sanitizer builds; default Linux CTest has 69 tests = 55 base + 14 POSIX protocol tests)\"},"
    "{\"name\":\"examples_projects\",\"status\":\"ok\",\"label\":\"In tree · Examples/Calculator.cpp (48 smoke checks, --eval/--bench, ~499 ns/op GCC Release) and Examples/Battleship.cpp (FTL 2484 ns/game vs STL 4435 ns/game ~1.79x; 0 hot-loop alloc) on ftl_core; CMake calculator/battleship/battleship_stl\"},"
    "{\"name\":\"stress_report\",\"status\":\"ok\",\"label\":\"In tree · STRESS_REPORT.md 7-variant matrix (historical) + safety probes; final 2026-12-31 StressCompare: FTL wins 4/4 vs STL/Abseil/Rust, command_parse vs Boost parity/slight edge ±5% noise, geomean 1.69x STL/1.28x Abseil/1.12x Boost/1.90x Rust; Rust 1.100.1 SipHash-1-3 caveat, EASTL not measured; BenchNetScale 2w/p8 2.96M epoll/3.23M io_uring vs Asio 2.52M (1.17x/1.28x), 1.5x target not reached; historical 2026-12-30 matrix retained\"},"
    "{\"name\":\"linear_containers\",\"status\":\"ok\",\"label\":\"In tree · core/linear.hpp contiguous 2D/3D ftl::vector specializations and ftl::linear<T, 2|3> (uniform/ragged/compact); linearTest passes GCC/Clang/ASan/freestanding\"},"
    "{\"name\":\"tiered_benchmarks\",\"status\":\"ok\",\"label\":\"In tree · Tests/Bench/BenchTiered.cpp 3-tier suite (junior/standard/optimized) with J_vs_O torture matrix and tuned STL baseline\"},"
    "{\"name\":\"msvc_guards\",\"status\":\"in-validation\",\"label\":\"In tree · MSVC portability guards in core/vector.hpp, algorithms.hpp and BenchTiered.cpp; native cl.exe build pending\"},"
    "{\"name\":\"core_containers_lowercase\",\"status\":\"ok\",\"label\":\"In tree · core ftl::vector/linear/string/deque/list/hashMap/optional/array/span/ringBuffer; lowercase SF aliases and legacy Pascal names kept\"},"
    "{\"name\":\"random_convert_time\",\"status\":\"ok\",\"label\":\"In tree · Random, conv and time helpers tested; no heap per numeric call\"},"
    "{\"name\":\"stl_free\",\"status\":\"ok\",\"label\":\"In tree · NoStlTest and audit_no_stl.sh zero undefined libc symbols\"},"
    "{\"name\":\"mt\",\"status\":\"ok\",\"label\":\"In tree · tested\"},"
    "{\"name\":\"sf\",\"status\":\"ok\",\"label\":\"In tree · named LIGHT/MEDIUM/HARD tiers, contract engine, covered by CTest and sanitizer runs\"},"
    "{\"name\":\"native_nt\",\"status\":\"ok\",\"label\":\"In tree · tested; bypassing libc not generally faster; measured on one noisy host\"},"
    "{\"name\":\"containers\",\"status\":\"ok\",\"label\":\"In tree · tested\"},"
    "{\"name\":\"parallel\",\"status\":\"in-validation\",\"label\":\"In tree · validation continues\"},"
    "{\"name\":\"math\",\"status\":\"in-validation\",\"label\":\"In tree · tests exist, validation continues\"},"
    "{\"name\":\"network\",\"status\":\"ok\",\"label\":\"In tree · POSIX Linux verified\"},"
    "{\"name\":\"reactor_facade\",\"status\":\"ok\",\"label\":\"In tree · Reactor facade Linux epoll/io_uring/poll/select verified; core async io_uring completion; Windows Select single-worker works under MinGW/Wine; kqueue compile-guarded; core/reactor_iocp.hpp experimental/unintegrated\"},"
    "{\"name\":\"highload\",\"status\":\"ok\",\"label\":\"In tree · BenchNetScale 2026-12-31 separate-process loopback 2w/p8 epoll 2957301 / io_uring 3231995 RPS vs Asio 2522912 (1.17x/1.28x); 4/8/16w parity; 1.5x target not reached, 2.5-3.3M RPS target reached; historical 2026-12-30 same-process C10K epoll 734521 / io_uring 726902 RPS retained; core async io_uring not mirrored in SF; Windows Select single-worker MinGW/Wine compat; IOCP experimental\"},"
    "{\"name\":\"network_codec\",\"status\":\"experimental\",\"label\":\"In tree · experimental ftl::nw packet codec\",\"note\":\"Not TLS; no key exchange. Separate integrated v0.6.3-beta protocol/ stack adds HTTP/1.1, HTTP/2, HTTP/3/QUIC, TLS 1.3 with BasicConstraints/KeyUsage/EKU chain checks, WebSocket/WSS, DNS, Redis, MQTT (14 POSIX protocol tests in 69 default CTest targets; experimental)\"},"
    "{\"name\":\"protocol_layer\",\"status\":\"experimental\",\"label\":\"In tree · integrated experimental v0.6.3-beta HTTP/1.1, HTTP/2 (h2c + h2 ALPN), HTTP/3/QUIC, TLS 1.3 (BasicConstraints/KeyUsage/EKU chain checks, readClosed), WebSocket/WSS (strict host/handshake), DNS, Redis (parseDouble fixed), MQTT; lowercase-first APIs; 69 default CTest targets (14 POSIX protocol), nested safety passes 54 tests each with FTL_BUILD_PROTOCOL_TESTS=OFF; GCC/Clang Release 69/69, ASan+UBSan smoke, curl/OpenSSL/Node interop + RFC vectors; HTTP/2 bounded static buffers (4 MiB/16 MiB/4/16, 413/429/503), stop() hard-closes h2/TLS; QUIC single event loop (workers>1 rejected), Initial>=1200 + 3x anti-amplification, ClientFinished/1-RTT gate, 256 streams, QPACK hardening; limits: TLS 1.3 Ed25519/X25519/SHA-256 only, no RSA/ECDSA/TLS1.2/PSK/OCSP/CRL/HRR, HTTP chunked->501, HTTP/2 no push/streaming/client, QUIC no Retry/0-RTT/stateless reset/migration/key update/push/datagrams/trailers/CONNECT and no HTTP/3 client, Redis no TLS/cluster/Sentinel/RESP3 streamed, MQTT no 5/WS/TLS; TSan full matrix has pre-existing core/network races; MinGW runtime for new modules unverified; not externally audited; no protocol throughput claims\"},"
    "{\"name\":\"crypto\",\"status\":\"experimental\",\"label\":\"In tree · CryptoVectorTest 172304 checks · unaudited\",\"note\":\"CRYPTO_AUDIT.md; no external audit or hardware side-channel proof\"},"
    "{\"name\":\"os\",\"status\":\"ok\",\"label\":\"POSIX Linux verified; other ports guarded\"},"
    "{\"name\":\"kernel\",\"status\":\"unverified\",\"label\":\"Examples/kernel + entry.hpp macros · not verified in CI\"},"
    "{\"name\":\"graphics\",\"status\":\"planned\",\"label\":\"Only in plans / experiments\"},"
    "{\"name\":\"game_engine\",\"status\":\"experimental-demo\",\"label\":\"Only in plans / experiments\",\"note\":\"Examples/MiniGame.cpp is a small demo experiment, not an engine\"}"
    "],\"progress\":[\"C++20 integration and API stabilization\",\"Allocator hardening and PGO\",\"Crypto audit preparation and new primitives\",\"Protocol layer audit and remaining hardening (TLS/protocol audit, MinGW qualification, QUIC workers)\",\"Deeper RTOS and WASM validation\",\"OS port validation\",\"Kernel and driver validation\"],"
    "\"planned\":[\"Advanced algorithms\",\"Hypervisors\",\"Firmware and embedded\",\"Kernel and driver expansion\",\"Protocol hardening (TLS audit, RSA/ECDSA/TLS1.2, HTTP/2 push/streaming, HTTP/3 client, MQTT5/TLS, Redis TLS/cluster)\",\"OS ports\"],"
    "\"only\":[\"Graphics framework\",\"Game engine (Examples/MiniGame.cpp demo only)\"]}";

enum class MethodKind {
    Get,
    Head,
    Other
};

struct ParsedRequest {
    MethodKind Method;
    bool KeepAlive;
    u64 ContentLength;
    char Target[kMaxTargetBytes + 1];
    char IfNoneMatch[192];
};

bool FindCrlf(const u8* data, usize begin, usize end, usize* crlfPos) noexcept {
    if (end < begin || end - begin < 2u) {
        return false;
    }
    for (usize i = begin; i + 1u < end; ++i) {
        if (data[i] == '\r' && data[i + 1u] == '\n') {
            *crlfPos = i;
            return true;
        }
    }
    return false;
}

bool IsTokenChar(unsigned char c) noexcept {
    if ((c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z') ||
        (c >= '0' && c <= '9')) {
        return true;
    }
    return c == '!' || c == '#' || c == '$' || c == '%' || c == '&' ||
           c == '\'' || c == '*' || c == '+' || c == '-' || c == '.' ||
           c == '^' || c == '_' || c == '`' || c == '|' || c == '~';
}

bool ParseHeaderBlock(const u8* data, usize headerLen, ParsedRequest* out,
                      int* errorStatus) noexcept {
    *errorStatus = 400;
    if (headerLen < 4u) {
        return false;
    }
    usize lineEnd = 0;
    if (!FindCrlf(data, 0, headerLen, &lineEnd)) {
        return false;
    }
    usize firstSp = ftl::net::kInvalidIndex;
    usize secondSp = ftl::net::kInvalidIndex;
    for (usize i = 0; i < lineEnd; ++i) {
        if (data[i] == ' ') {
            if (firstSp == ftl::net::kInvalidIndex) {
                firstSp = i;
            } else if (secondSp == ftl::net::kInvalidIndex) {
                secondSp = i;
            } else {
                return false;
            }
        }
    }
    if (firstSp == ftl::net::kInvalidIndex || secondSp == ftl::net::kInvalidIndex ||
        firstSp == 0 || secondSp <= firstSp + 1u || secondSp >= lineEnd) {
        return false;
    }
    const usize methodLen = firstSp;
    const usize targetLen = secondSp - firstSp - 1u;
    const usize versionLen = lineEnd - secondSp - 1u;
    if (methodLen > 16u || targetLen == 0 || targetLen > kMaxTargetBytes) {
        return false;
    }
    for (usize i = 0; i < methodLen; ++i) {
        const unsigned char c = data[i];
        if (!((c >= 'A' && c <= 'Z') || c == '-')) {
            return false;
        }
    }
    for (usize i = firstSp + 1u; i < secondSp; ++i) {
        const unsigned char c = data[i];
        if (c <= 0x20 || c == 0x7f) {
            return false;
        }
    }
    if (versionLen != 8u) {
        return false;
    }
    const char* version = reinterpret_cast<const char*>(data + secondSp + 1u);
    bool http11 = false;
    if (ftl::mem::Compare(version, "HTTP/1.1", 8u) == 0) {
        http11 = true;
    } else if (ftl::mem::Compare(version, "HTTP/1.0", 8u) != 0) {
        return false;
    }
    if (EqualsNoCase(reinterpret_cast<const char*>(data), methodLen, "GET")) {
        out->Method = MethodKind::Get;
    } else if (EqualsNoCase(reinterpret_cast<const char*>(data), methodLen, "HEAD")) {
        out->Method = MethodKind::Head;
    } else {
        out->Method = MethodKind::Other;
    }
    ftl::mem::Copy(out->Target, data + firstSp + 1u, targetLen);
    out->Target[targetLen] = '\0';
    out->IfNoneMatch[0] = '\0';

    bool connectionClose = false;
    bool connectionKeep = false;
    bool contentLengthSeen = false;
    u64 contentLength = 0;
    bool transferEncodingSeen = false;
    bool headersDone = false;
    usize pos = lineEnd + 2u;
    while (pos < headerLen) {
        usize currentEnd = 0;
        if (!FindCrlf(data, pos, headerLen, &currentEnd)) {
            return false;
        }
        const usize lineLen = currentEnd - pos;
        if (lineLen == 0) {
            headersDone = true;
            pos = currentEnd + 2u;
            break;
        }
        usize colon = ftl::net::kInvalidIndex;
        for (usize i = 0; i < lineLen; ++i) {
            if (data[pos + i] == ':') {
                colon = i;
                break;
            }
        }
        if (colon == ftl::net::kInvalidIndex || colon == 0) {
            return false;
        }
        for (usize i = 0; i < colon; ++i) {
            if (!IsTokenChar(data[pos + i])) {
                return false;
            }
        }
        usize valueBegin = pos + colon + 1u;
        usize valueEnd = currentEnd;
        while (valueBegin < valueEnd &&
               (data[valueBegin] == ' ' || data[valueBegin] == '\t')) {
            ++valueBegin;
        }
        while (valueEnd > valueBegin &&
               (data[valueEnd - 1u] == ' ' || data[valueEnd - 1u] == '\t')) {
            --valueEnd;
        }
        const char* name = reinterpret_cast<const char*>(data + pos);
        const char* value = reinterpret_cast<const char*>(data + valueBegin);
        const usize valueLen = valueEnd - valueBegin;
        if (EqualsNoCase(name, colon, "content-length")) {
            if (valueLen == 0) {
                return false;
            }
            u64 parsed = 0;
            for (usize i = 0; i < valueLen; ++i) {
                const char c = value[i];
                if (c < '0' || c > '9') {
                    return false;
                }
                const u64 digit = static_cast<u64>(c - '0');
                if (parsed > (0xFFFFFFFFFFull - digit) / 10u) {
                    *errorStatus = 413;
                    return false;
                }
                parsed = parsed * 10u + digit;
            }
            if (contentLengthSeen && parsed != contentLength) {
                return false;
            }
            contentLengthSeen = true;
            contentLength = parsed;
        } else if (EqualsNoCase(name, colon, "transfer-encoding")) {
            if (valueLen != 0) {
                transferEncodingSeen = true;
            }
        } else if (EqualsNoCase(name, colon, "connection")) {
            usize tokenStart = 0;
            while (tokenStart <= valueLen) {
                usize tokenEnd = tokenStart;
                while (tokenEnd < valueLen && value[tokenEnd] != ',') {
                    ++tokenEnd;
                }
                usize trimStart = tokenStart;
                usize trimEnd = tokenEnd;
                while (trimStart < trimEnd &&
                       (value[trimStart] == ' ' || value[trimStart] == '\t')) {
                    ++trimStart;
                }
                while (trimEnd > trimStart &&
                       (value[trimEnd - 1u] == ' ' || value[trimEnd - 1u] == '\t')) {
                    --trimEnd;
                }
                const char* token = value + trimStart;
                const usize tokenLen = trimEnd - trimStart;
                if (EqualsNoCase(token, tokenLen, "close")) {
                    connectionClose = true;
                } else if (EqualsNoCase(token, tokenLen, "keep-alive")) {
                    connectionKeep = true;
                }
                if (tokenEnd >= valueLen) {
                    break;
                }
                tokenStart = tokenEnd + 1u;
            }
        } else if (EqualsNoCase(name, colon, "if-none-match")) {
            if (out->IfNoneMatch[0] == '\0' && valueLen != 0) {
                usize copyLen = valueLen;
                if (copyLen >= sizeof(out->IfNoneMatch)) {
                    copyLen = sizeof(out->IfNoneMatch) - 1u;
                }
                ftl::mem::Copy(out->IfNoneMatch, value, copyLen);
                out->IfNoneMatch[copyLen] = '\0';
            }
        }
        pos = currentEnd + 2u;
    }
    if (!headersDone || pos != headerLen) {
        return false;
    }
    if (transferEncodingSeen) {
        return false;
    }
    if (contentLength > kMaxBodyBytes) {
        *errorStatus = 413;
        return false;
    }
    out->ContentLength = contentLength;
    out->KeepAlive = http11 ? !connectionClose
                            : (connectionKeep && !connectionClose);
    if (connectionClose) {
        out->KeepAlive = false;
    }
    return true;
}


bool SendTextResponse(Connection& conn, int status, const char* reason,
                      const char* body, usize bodyLen, const char* contentType,
                      bool head, bool closeConn, bool noStore,
                      const char* extraHeaders, usize* outBodySize) noexcept {
    HeaderBuilder header;
    header.Add("HTTP/1.1 ");
    header.AddUnsigned(static_cast<u64>(status));
    header.Add(" ");
    header.Add(reason);
    header.Add("\r\n");
    if (contentType != nullptr && contentType[0] != '\0') {
        header.Add("Content-Type: ");
        header.Add(contentType);
        header.Add("\r\n");
    }
    header.Add("Content-Length: ");
    header.AddUnsigned(static_cast<u64>(bodyLen));
    header.Add("\r\n");
    header.Add(noStore ? "Cache-Control: no-store\r\n"
                       : "Cache-Control: no-cache\r\n");
    header.Add("X-Content-Type-Options: nosniff\r\n");
    if (extraHeaders != nullptr) {
        header.Add(extraHeaders);
    }
    header.Add(closeConn ? "Connection: close\r\n" : "Connection: keep-alive\r\n");
    header.Add("\r\n");
    bool ok = conn.Send(ByteSpan(header.Data, header.Len));
    if (ok && !head && body != nullptr && bodyLen != 0) {
        ok = conn.Send(ByteSpan(body, bodyLen));
    }
    if (closeConn) {
        conn.Close();
    }
    if (outBodySize != nullptr) {
        *outBodySize = head ? 0u : bodyLen;
    }
    return ok && !closeConn;
}

bool SendErrorResponse(Connection& conn, int status, bool head, bool closeConn,
                       const char* extraHeaders, usize* outBodySize) noexcept {
    const char* reason = ReasonPhrase(status);
    char body[128];
    ftl::fmt::TextBuilder bodyBuilder(body, sizeof(body));
    bodyBuilder.AppendInt(status);
    bodyBuilder.AppendChar(' ');
    bodyBuilder.Append(reason);
    bodyBuilder.AppendChar('\n');
    const usize rawLen = bodyBuilder.Length();
    const usize bodyLen = rawLen < sizeof(body) ? rawLen : sizeof(body) - 1u;
    return SendTextResponse(conn, status, reason, body, bodyLen,
                            "text/plain; charset=utf-8", head, closeConn, true,
                            extraHeaders, outBodySize);
}

bool SendNotModifiedResponse(Connection& conn, const char* etag,
                             bool keepAlive, usize* outBodySize) noexcept {
    HeaderBuilder header;
    header.Add("HTTP/1.1 304 Not Modified\r\nETag: ");
    header.Add(etag);
    header.Add("\r\nCache-Control: no-cache\r\n");
    header.Add("X-Content-Type-Options: nosniff\r\n");
    header.Add(keepAlive ? "Connection: keep-alive\r\n"
                         : "Connection: close\r\n");
    header.Add("\r\n");
    const bool ok = conn.Send(ByteSpan(header.Data, header.Len));
    if (!keepAlive) {
        conn.Close();
    }
    if (outBodySize != nullptr) {
        *outBodySize = 0;
    }
    return ok && keepAlive;
}

bool SendStaticResponse(Connection& conn, const char* resolved,
                        const ParsedRequest& request, int* outStatus,
                        usize* outBodySize, u64 workStartMs,
                        u64 workTimeoutMs) noexcept {
    const bool head = request.Method == MethodKind::Head;
    const bool keepAlive = request.KeepAlive;
    const u64 deadlineMs =
        workTimeoutMs == 0 ? 0 : workStartMs + workTimeoutMs;
    auto ProcessingExpired = [deadlineMs]() noexcept {
        return deadlineMs != 0 && MonotonicMs() >= deadlineMs;
    };
    auto SendTimeout503 = [&]() noexcept -> bool {
        usize bodySize = 0;
        (void)SendErrorResponse(conn, 503, head, true, nullptr, &bodySize);
        conn.CloseAfterWrite(CloseReason::ProcessingTimeout);
        if (outStatus != nullptr) {
            *outStatus = 503;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return false;
    };
    File file;
    const Error openError = file.Open(resolved, OpenMode::Read);
    if (openError != Error::None) {
        const int status = openError == Error::PermissionDenied ? 403 : 404;
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, status, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = status;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    u64 fileSize = 0;
    if (file.Size(&fileSize) != Error::None) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 500, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 500;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (fileSize > kMaxFileBytes) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 413, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 413;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    const usize fullSize = static_cast<usize>(fileSize);
    if (ProcessingExpired()) {
        return SendTimeout503();
    }
    u64 hash = 1469598103934665603ull;
    u64 remaining = fileSize;
    while (remaining > 0) {
        if (ProcessingExpired()) {
            return SendTimeout503();
        }
        u8 buffer[4096];
        const usize want = remaining < static_cast<u64>(sizeof(buffer))
                               ? static_cast<usize>(remaining)
                               : sizeof(buffer);
        usize got = 0;
        const Error readError = file.Read(buffer, want, &got);
        if (readError != Error::None || got == 0) {
            usize bodySize = 0;
            const bool keep = SendErrorResponse(conn, 500, head, !keepAlive,
                                                nullptr, &bodySize);
            if (outStatus != nullptr) {
                *outStatus = 500;
            }
            if (outBodySize != nullptr) {
                *outBodySize = bodySize;
            }
            return keep;
        }
        hash = Fnv1a64Update(hash, buffer, got);
        remaining -= static_cast<u64>(got);
        if (ProcessingExpired()) {
            return SendTimeout503();
        }
    }
    if (ProcessingExpired()) {
        return SendTimeout503();
    }
    char etag[64];
    FormatEtag(etag, sizeof(etag), fileSize, hash);
    if (EtagMatches(request.IfNoneMatch, etag)) {
        usize bodySize = 0;
        const bool keep = SendNotModifiedResponse(conn, etag, keepAlive,
                                                  &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 304;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (ProcessingExpired()) {
        return SendTimeout503();
    }
    const char* mime = MimeTypeForPath(resolved);
    HeaderBuilder header;
    header.Add("HTTP/1.1 200 OK\r\n");
    header.Add("Content-Type: ");
    header.Add(mime);
    header.Add("\r\nContent-Length: ");
    header.AddUnsigned(fileSize);
    header.Add("\r\nCache-Control: no-cache\r\nETag: ");
    header.Add(etag);
    header.Add("\r\nX-Content-Type-Options: nosniff\r\n");
    header.Add(keepAlive ? "Connection: keep-alive\r\n"
                         : "Connection: close\r\n");
    header.Add("\r\n");
    bool ok = conn.Send(ByteSpan(header.Data, header.Len));
    bool midBodyTimeout = false;
    if (ok && !head && fileSize > 0) {
        if (file.Seek(0) != Error::None) {
            conn.CloseNow(CloseReason::Error);
            ok = false;
        } else {
            u64 left = fileSize;
            while (left > 0) {
                if (ProcessingExpired()) {
                    conn.CloseAfterWrite(CloseReason::ProcessingTimeout);
                    ok = false;
                    midBodyTimeout = true;
                    break;
                }
                u8 buffer[4096];
                const usize want = left < static_cast<u64>(sizeof(buffer))
                                       ? static_cast<usize>(left)
                                       : sizeof(buffer);
                usize got = 0;
                const Error readError = file.Read(buffer, want, &got);
                if (readError != Error::None || got == 0) {
                    conn.CloseNow(CloseReason::Error);
                    ok = false;
                    break;
                }
                if (!conn.Send(ByteSpan(buffer, got))) {
                    ok = false;
                    break;
                }
                left -= static_cast<u64>(got);
            }
        }
    }
    if (midBodyTimeout) {
        if (outStatus != nullptr) {
            *outStatus = 200;
        }
        if (outBodySize != nullptr) {
            *outBodySize = 0;
        }
        return false;
    }
    if (!keepAlive) {
        conn.Close();
    }
    if (outStatus != nullptr) {
        *outStatus = 200;
    }
    if (outBodySize != nullptr) {
        *outBodySize = head ? 0u : fullSize;
    }
    return ok && keepAlive;
}

bool SendSiteResponse(Connection& conn, const ServerContext& context,
                      const ParsedRequest& request, int* outStatus,
                      usize* outBodySize, u64 workStartMs,
                      u64 workTimeoutMs) noexcept {
    const bool head = request.Method == MethodKind::Head;
    const bool keepAlive = request.KeepAlive;
    char target[kMaxTargetBytes + 1];
    if (!StripQuery(request.Target, target, sizeof(target))) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 400, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 400;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (ftl::cstr::Cmp(target, "/api/health") == 0) {
        const char body[] = "{\"status\":\"ok\"}";
        usize bodySize = 0;
        const bool keep = SendTextResponse(
            conn, 200, "OK", body, sizeof(body) - 1u,
            "application/json; charset=utf-8", head, !keepAlive, true, nullptr,
            &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 200;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (ftl::cstr::Cmp(target, "/api/benchmarks") == 0) {
        usize bodySize = 0;
        const bool keep = SendTextResponse(
            conn, 200, "OK", context.Benchmarks, context.BenchmarksLength,
            "application/json; charset=utf-8", head, !keepAlive, true, nullptr,
            &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 200;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (ftl::cstr::Cmp(target, "/api/roadmap") == 0) {
        usize bodySize = 0;
        const bool keep = SendTextResponse(
            conn, 200, "OK", kRoadmapJson, sizeof(kRoadmapJson) - 1u,
            "application/json; charset=utf-8", head, !keepAlive, true, nullptr,
            &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 200;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (ftl::cstr::CompareN(target, "/api/", 5u) == 0) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 404, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 404;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    char resolved[PATH_MAX];
    const ResolveStatus status = ResolveStaticPath(context, request.Target, resolved);
    if (status == ResolveStatus::BadRequest) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 400, head, true, nullptr,
                                            &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 400;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (status == ResolveStatus::Forbidden) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 403, head, true, nullptr,
                                            &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 403;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    if (status == ResolveStatus::NotFound) {
        usize bodySize = 0;
        const bool keep = SendErrorResponse(conn, 404, head, !keepAlive,
                                            nullptr, &bodySize);
        if (outStatus != nullptr) {
            *outStatus = 404;
        }
        if (outBodySize != nullptr) {
            *outBodySize = bodySize;
        }
        return keep;
    }
    return SendStaticResponse(conn, resolved, request, outStatus, outBodySize,
                              workStartMs, workTimeoutMs);
}

void SendBusyResponse(Socket& socket) noexcept {
    TcpStream stream(static_cast<Socket&&>(socket));
    const char body[] = "503 Service Unavailable\n";
    HeaderBuilder header;
    header.Add("HTTP/1.1 503 Service Unavailable\r\n");
    header.Add("Content-Type: text/plain; charset=utf-8\r\nContent-Length: ");
    header.AddUnsigned(static_cast<u64>(sizeof(body) - 1u));
    header.Add("\r\nCache-Control: no-store\r\nConnection: close\r\n\r\n");
    header.Add(body);
    (void)stream.SendAll(header.Data, header.Len, 100);
    u8 drain[512];
    for (int i = 0; i < 8; ++i) {
        const SocketIoResult ignored = stream.Handle().Recv(drain, sizeof(drain));
        if (ignored.Error != SocketError::None || ignored.Bytes == 0) {
            break;
        }
    }
    (void)stream.Shutdown(ShutdownMode::Send);
    (void)stream.Close();
}

struct SiteConnState {
    u64 BodyRemaining;
    bool HeaderStarted;
    bool Closing;
    ParsedRequest Pending{};

    SiteConnState() noexcept
        : BodyRemaining(0), HeaderStarted(false), Closing(false) {}
};

bool ProcessSiteRequest(WorkerContext& worker, Connection& conn,
                        const ParsedRequest& parsed,
                        const ServerContext& context) noexcept {
    conn.MarkRequestComplete();
    conn.SetPhase(ConnectionPhase::Processing);
    const u64 workStartMs = MonotonicMs();
    const u64 workTimeoutMs = worker.Config().ProcessingTimeoutMs;
    int responseStatus = 500;
    usize responseBody = 0;
    const bool keepOpen = SendSiteResponse(conn, context, parsed, &responseStatus,
                                           &responseBody, workStartMs,
                                           workTimeoutMs);
    ftl::print("http", parsed.Method == MethodKind::Head ? "HEAD" : "GET",
               parsed.Target, responseStatus, responseBody);
    if (!keepOpen) {
        return false;
    }
    conn.SetPhase(ConnectionPhase::Header);
    return true;
}

struct SiteHandler {
    SiteConnState* States = nullptr;
    usize StateCount = 0;

    SiteHandler() noexcept = default;
    ~SiteHandler() noexcept { FreeStates(); }
    SiteHandler(const SiteHandler&) = delete;
    SiteHandler& operator=(const SiteHandler&) = delete;

    void FreeStates() noexcept {
        if (States != nullptr) {
            ftl::mt::dealloc(States);
            States = nullptr;
            StateCount = 0;
        }
    }

    void OnWorkerStart(WorkerContext& worker) noexcept {
        const usize count = worker.Config().MaxConnectionsPerWorker;
        if (count == 0) {
            return;
        }
        void* raw = ftl::mt::alloc(sizeof(SiteConnState) * count,
                                   alignof(SiteConnState));
        if (raw == nullptr) {
            return;
        }
        States = static_cast<SiteConnState*>(raw);
        StateCount = count;
        for (usize i = 0; i < count; ++i) {
            ::new (ftl::Place, States + i) SiteConnState();
        }
    }

    void OnWorkerStop(WorkerContext&) noexcept { FreeStates(); }

    void OnOpen(WorkerContext&, Connection& conn) noexcept {
        if (States != nullptr && static_cast<usize>(conn.Index()) < StateCount) {
            SiteConnState& state = States[conn.Index()];
            state.BodyRemaining = 0;
            state.HeaderStarted = false;
            state.Closing = false;
            state.Pending = ParsedRequest{};
        }
        conn.SetPhase(ConnectionPhase::Header);
    }

    void OnClose(WorkerContext&, Connection& conn, CloseReason) noexcept {
        if (States != nullptr && static_cast<usize>(conn.Index()) < StateCount) {
            SiteConnState& state = States[conn.Index()];
            state.BodyRemaining = 0;
            state.HeaderStarted = false;
            state.Closing = false;
        }
    }

    void OnReject(WorkerContext&, Socket& socket) noexcept {
        SendBusyResponse(socket);
    }

    usize OnData(WorkerContext& worker, Connection& conn,
                 ByteSpan data) noexcept {
        const ServerContext& context =
            *static_cast<const ServerContext*>(worker.Config().Context);
        if (States == nullptr || static_cast<usize>(conn.Index()) >= StateCount) {
            return data.Length;
        }
        SiteConnState& state = States[conn.Index()];
        if (state.Closing) {
            return data.Length;
        }
        usize consumedTotal = 0;
        while (consumedTotal < data.Length) {
            if (state.BodyRemaining > 0) {
                const usize available = data.Length - consumedTotal;
                const u64 consume64 =
                    state.BodyRemaining < static_cast<u64>(available)
                        ? state.BodyRemaining
                        : static_cast<u64>(available);
                const usize consume = static_cast<usize>(consume64);
                state.BodyRemaining -= consume;
                consumedTotal += consume;
                if (state.BodyRemaining == 0) {
                    state.HeaderStarted = false;
                    if (!ProcessSiteRequest(worker, conn, state.Pending,
                                            context)) {
                        state.Closing = true;
                        return data.Length;
                    }
                }
                continue;
            }
            const u8* current = data.Data + consumedTotal;
            const usize currentLen = data.Length - consumedTotal;
            usize headerEnd = ftl::net::kInvalidIndex;
            for (usize i = 0; i + 3u < currentLen; ++i) {
                if (current[i] == '\r' && current[i + 1u] == '\n' &&
                    current[i + 2u] == '\r' && current[i + 3u] == '\n') {
                    headerEnd = i + 4u;
                    break;
                }
            }
            if (headerEnd == ftl::net::kInvalidIndex) {
                if (currentLen >= kMaxHeaderBytes) {
                    usize bodySize = 0;
                    (void)SendErrorResponse(conn, 413, false, true, nullptr,
                                            &bodySize);
                    state.Closing = true;
                    return data.Length;
                }
                if (!state.HeaderStarted) {
                    state.HeaderStarted = true;
                    conn.SetPhase(ConnectionPhase::Header);
                }
                return consumedTotal;
            }
            ParsedRequest parsed{};
            int errorStatus = 400;
            if (!ParseHeaderBlock(current, headerEnd, &parsed, &errorStatus)) {
                usize bodySize = 0;
                (void)SendErrorResponse(conn, errorStatus, false, true, nullptr,
                                        &bodySize);
                state.Closing = true;
                return data.Length;
            }
            if (parsed.Method == MethodKind::Other) {
                usize bodySize = 0;
                (void)SendErrorResponse(conn, 405, false, true,
                                        "Allow: GET, HEAD\r\n", &bodySize);
                state.Closing = true;
                return data.Length;
            }
            consumedTotal += headerEnd;
            state.HeaderStarted = false;
            if (parsed.ContentLength > 0) {
                state.Pending = parsed;
                state.BodyRemaining = parsed.ContentLength;
                conn.SetPhase(ConnectionPhase::Body);
                continue;
            }
            if (!ProcessSiteRequest(worker, conn, parsed, context)) {
                state.Closing = true;
                return data.Length;
            }
        }
        return consumedTotal;
    }
};

}

int main(int argc, char** argv) {
    char rootInput[PATH_MAX];
    char bindText[64];
    ftl::mem::Copy(rootInput, "site", 5u);
    ftl::mem::Copy(bindText, "127.0.0.1", 10u);
    u16 port = 8080;
    u32 workers = 0;

    for (int i = 1; i < argc; ++i) {
        const char* arg = argv[i];
        const bool hasValue = i + 1 < argc;
        if (ftl::cstr::Cmp(arg, "--help") == 0) {
            ftl::print("usage: server [--root dir] [--bind addr] [--port n] [--workers n]");
            return 0;
        }
        if (ftl::cstr::Cmp(arg, "--root") == 0) {
            if (!hasValue) {
                ftl::print("error", "missing value for --root");
                return 2;
            }
            const char* value = argv[++i];
            if (ftl::cstr::Len(value) >= sizeof(rootInput)) {
                ftl::print("error", "root path too long");
                return 2;
            }
            ftl::mem::Copy(rootInput, value, ftl::cstr::Len(value) + 1u);
        } else if (ftl::cstr::Cmp(arg, "--bind") == 0) {
            if (!hasValue) {
                ftl::print("error", "missing value for --bind");
                return 2;
            }
            const char* value = argv[++i];
            if (ftl::cstr::Len(value) >= sizeof(bindText)) {
                ftl::print("error", "bind address too long");
                return 2;
            }
            ftl::mem::Copy(bindText, value, ftl::cstr::Len(value) + 1u);
        } else if (ftl::cstr::Cmp(arg, "--port") == 0) {
            if (!hasValue) {
                ftl::print("error", "missing value for --port");
                return 2;
            }
            u64 portValue = 0;
            if (!ParseUnsignedArg(argv[++i], 65535u, &portValue)) {
                ftl::print("error", "invalid port");
                return 2;
            }
            port = static_cast<u16>(portValue);
        } else if (ftl::cstr::Cmp(arg, "--workers") == 0) {
            if (!hasValue) {
                ftl::print("error", "missing value for --workers");
                return 2;
            }
            u64 workerValue = 0;
            if (!ParseUnsignedArg(argv[++i], kMaxWorkers, &workerValue)) {
                ftl::print("error", "invalid workers");
                return 2;
            }
            workers = static_cast<u32>(workerValue);
        } else {
            ftl::print("error", "unknown argument", arg);
            return 2;
        }
    }

    static ServerContext context{};
    char canonicalRoot[PATH_MAX];
    ftl::sys::Errno() = 0;
#if defined(_WIN32)
    if (_fullpath(canonicalRoot, rootInput, PATH_MAX) == nullptr) {
        ftl::print("error", "cannot resolve root", rootInput);
        return 1;
    }
#else
    if (::realpath(rootInput, canonicalRoot) == nullptr) {
        ftl::print("error", "cannot resolve root", rootInput);
        return 1;
    }
#endif
    FileStat rootStat{};
    if (ftl::fs::Stat(canonicalRoot, &rootStat) != Error::None ||
        !rootStat.IsDirectory) {
        ftl::print("error", "root is not a directory", canonicalRoot);
        return 1;
    }
    ftl::mem::Copy(context.Root, canonicalRoot,
                   ftl::cstr::Len(canonicalRoot) + 1u);
    context.Port = port;
    u32 resolvedWorkers = workers;
    if (resolvedWorkers == 0) {
        resolvedWorkers = ftl::mt::Thread::hardware_concurrency();
        if (resolvedWorkers == 0) {
            resolvedWorkers = 1;
        }
        if (resolvedWorkers > kMaxWorkers) {
            resolvedWorkers = kMaxWorkers;
        }
    }
    context.Workers = resolvedWorkers;

    if (ftl::cstr::Cmp(bindText, "localhost") == 0) {
        ftl::mem::Copy(bindText, "127.0.0.1", 10u);
    }
    Address bindAddress;
    if (!ParseIpv4(bindText, &bindAddress, context.Port)) {
        if (!ParseIpv6(bindText, &bindAddress, context.Port)) {
            ftl::print("error", "invalid bind address", bindText);
            return 1;
        }
    }

    BuildBenchmarksJson(context);

    ServerConfig config;
    config.BindAddress = bindAddress;
    config.Port = context.Port;
    config.Workers = resolvedWorkers;
    config.Backlog = 128;
    config.MaxConnectionsPerWorker = kMaxConnections;
    config.BufferBlockSize = kMaxHeaderBytes;
    config.BufferPoolBlocks = 1160;
    config.MaxInputBytes = kMaxHeaderBytes;
    config.MaxOutputBytes = 0;
    config.HeaderTimeoutMs = kHeaderTimeoutMs;
    config.BodyTimeoutMs = kBodyTimeoutMs;
    config.WriteTimeoutMs = kWriteTimeoutMs;
    config.IdleTimeoutMs = kIdleTimeoutMs;
    config.ProcessingTimeoutMs = kProcessingTimeoutMs;
    config.ReadTimeoutMs = 0;
    config.SlowlorisTimeoutMs = 0;
    config.KeepAliveMaxRequests = 0;
    config.ReusePort = true;
    config.TcpNoDelay = true;
    config.EnableFrameCodec = false;
    config.Context = &context;

    HighloadServer<SiteHandler> server(config);
    const ReactorError startError = server.Start();
    if (startError != ReactorError::None) {
        ftl::print("error", "server start failed",
                   ftl::os::ErrorName(startError));
        return 1;
    }
    const u16 actualPort = server.Port();
    context.Port = actualPort;
    Address boundAddress = bindAddress;
    (void)boundAddress.SetPort(actualPort);
    ftl::print("FTL site server listening on", boundAddress.ToString().CStr(),
               "root", context.Root, "workers", context.Workers);

    static_cast<void>(::signal(SIGINT, HandleStopSignal));
    static_cast<void>(::signal(SIGTERM, HandleStopSignal));
#ifdef SIGPIPE
    static_cast<void>(::signal(SIGPIPE, SIG_IGN));
#endif

    gStopFlag = 0;
    while (gStopFlag == 0) {
        ftl::sys::SleepNs(1000000);
    }
    (void)server.Stop();
    ftl::print("FTL site server stopped");
    return 0;
}
