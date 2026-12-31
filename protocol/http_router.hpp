#pragma once

// HTTP method router, path pattern matcher and middleware registry.

#include "http_types.hpp"

namespace ftl::http {

struct httpRoute {
    httpMethod method = httpMethod::unknown;
    ftl::string pattern;
    routeHandler handler = nullptr;
    void* context = nullptr;
};

struct httpMiddlewareEntry {
    middlewareFn function = nullptr;
    void* context = nullptr;
    ftl::string prefix;
};

namespace detail {

inline bool nextSegment(const char* text, usize length, usize* position,
                        stringRef* segment) noexcept {
    if (text == nullptr || position == nullptr || segment == nullptr) {
        return false;
    }
    usize pos = *position;
    while (pos < length && text[pos] == '/') {
        ++pos;
    }
    if (pos >= length) {
        *position = pos;
        return false;
    }
    const usize start = pos;
    while (pos < length && text[pos] != '/') {
        ++pos;
    }
    *position = pos;
    *segment = stringRef(text + start, pos - start);
    return true;
}

inline bool validParamName(const char* name, usize length) noexcept {
    if (length == 0 || length >= 24) {
        return false;
    }
    for (usize i = 0; i < length; ++i) {
        const char c = name[i];
        const bool alpha = (c >= 'a' && c <= 'z') || (c >= 'A' && c <= 'Z');
        const bool digit = c >= '0' && c <= '9';
        if (!alpha && !digit && c != '_' && c != '-') {
            return false;
        }
    }
    return true;
}

inline bool validPattern(const char* pattern, usize length) noexcept {
    if (pattern == nullptr || length == 0 || length > kMaxPathBytes ||
        pattern[0] != '/') {
        return false;
    }
    usize pos = 0;
    usize paramCount = 0;
    bool sawWildcard = false;
    stringRef segment;
    while (nextSegment(pattern, length, &pos, &segment)) {
        if (sawWildcard) {
            return false;
        }
        if (segment.length != 0 && segment.data[0] == '*') {
            if (segment.length > 1 &&
                !validParamName(segment.data + 1, segment.length - 1)) {
                return false;
            }
            sawWildcard = true;
            ++paramCount;
        } else if (segment.length != 0 && segment.data[0] == '{') {
            if (segment.length < 3 || segment.data[segment.length - 1] != '}') {
                return false;
            }
            if (!validParamName(segment.data + 1, segment.length - 2)) {
                return false;
            }
            ++paramCount;
        } else {
            for (usize i = 0; i < segment.length; ++i) {
                if (segment.data[i] == '{' || segment.data[i] == '}' ||
                    segment.data[i] == '*') {
                    return false;
                }
            }
        }
    }
    return paramCount <= kMaxParams;
}

inline bool matchPattern(const ftl::string& pattern, const char* path,
                         usize pathLength, httpRequestState* state) noexcept {
    const char* patternData = pattern.c_str();
    const usize patternLength = pattern.size();
    usize patternPos = 0;
    usize pathPos = 0;
    if (state != nullptr) {
        state->paramCount = 0;
    }
    for (;;) {
        stringRef patternSegment;
        const bool hasPattern =
            nextSegment(patternData, patternLength, &patternPos, &patternSegment);
        if (!hasPattern) {
            stringRef remaining;
            return !nextSegment(path, pathLength, &pathPos, &remaining);
        }
        if (patternSegment.length != 0 && patternSegment.data[0] == '*') {
            usize start = pathPos;
            while (start < pathLength && path[start] == '/') {
                ++start;
            }
            usize end = pathLength;
            while (end > start && path[end - 1] == '/') {
                --end;
            }
            if (state != nullptr) {
                if (state->paramCount >= kMaxParams) {
                    return false;
                }
                httpRequestState::paramEntry& entry =
                    state->params[state->paramCount];
                const char* wildcardName = "*";
                usize wildcardNameLength = 1;
                if (patternSegment.length > 1) {
                    wildcardName = patternSegment.data + 1;
                    wildcardNameLength = patternSegment.length - 1;
                }
                ftl::mem::Copy(entry.name, wildcardName, wildcardNameLength);
                entry.name[wildcardNameLength] = '\0';
                entry.nameLength = static_cast<u8>(wildcardNameLength);
                entry.value = path + start;
                entry.valueLength = static_cast<u16>(end - start);
                ++state->paramCount;
            }
            return true;
        }
        stringRef pathSegment;
        if (!nextSegment(path, pathLength, &pathPos, &pathSegment)) {
            return false;
        }
        if (patternSegment.length >= 2 && patternSegment.data[0] == '{' &&
            patternSegment.data[patternSegment.length - 1] == '}') {
            const usize nameLength = patternSegment.length - 2;
            if (state != nullptr) {
                if (state->paramCount >= kMaxParams) {
                    return false;
                }
                httpRequestState::paramEntry& entry =
                    state->params[state->paramCount];
                ftl::mem::Copy(entry.name, patternSegment.data + 1, nameLength);
                entry.name[nameLength] = '\0';
                entry.nameLength = static_cast<u8>(nameLength);
                entry.value = pathSegment.data;
                entry.valueLength = static_cast<u16>(pathSegment.length);
                ++state->paramCount;
            }
        } else if (!detail::equals(patternSegment.data, patternSegment.length,
                                  pathSegment.data, pathSegment.length)) {
            return false;
        }
    }
}

inline bool prefixMatches(const ftl::string& prefix, stringRef path) noexcept {
    if (prefix.size() == 0 || (prefix.size() == 1 && prefix.c_str()[0] == '/')) {
        return true;
    }
    const char* prefixData = prefix.c_str();
    usize prefixLength = prefix.size();
    while (prefixLength > 1 && prefixData[prefixLength - 1] == '/') {
        --prefixLength;
    }
    if (path.length < prefixLength) {
        return false;
    }
    if (!detail::equals(path.data, prefixLength, prefixData, prefixLength)) {
        return false;
    }
    return path.length == prefixLength || path.data[prefixLength] == '/';
}

} // namespace detail

class httpRouter {
public:
    httpRouter() noexcept = default;

    bool add(httpMethod method, const char* pattern, routeHandler handler,
             void* context = nullptr) noexcept {
        if (!valid_ || method == httpMethod::unknown || handler == nullptr ||
            pattern == nullptr || routes_.size() >= 512) {
            valid_ = false;
            return false;
        }
        const usize length = ftl::cstr::Len(pattern);
        if (!detail::validPattern(pattern, length)) {
            valid_ = false;
            return false;
        }
        httpRoute route;
        route.method = method;
        route.pattern = pattern;
        route.handler = handler;
        route.context = context;
        if (!routes_.push_back(static_cast<httpRoute&&>(route))) {
            valid_ = false;
            return false;
        }
        return true;
    }

    bool get(const char* pattern, routeHandler handler,
             void* context = nullptr) noexcept {
        return add(httpMethod::get, pattern, handler, context);
    }
    bool post(const char* pattern, routeHandler handler,
              void* context = nullptr) noexcept {
        return add(httpMethod::post, pattern, handler, context);
    }
    bool put(const char* pattern, routeHandler handler,
             void* context = nullptr) noexcept {
        return add(httpMethod::put, pattern, handler, context);
    }
    bool patch(const char* pattern, routeHandler handler,
               void* context = nullptr) noexcept {
        return add(httpMethod::patch, pattern, handler, context);
    }
    bool del(const char* pattern, routeHandler handler,
             void* context = nullptr) noexcept {
        return add(httpMethod::del, pattern, handler, context);
    }
    bool delete_(const char* pattern, routeHandler handler,
                 void* context = nullptr) noexcept {
        return del(pattern, handler, context);
    }
    bool head(const char* pattern, routeHandler handler,
              void* context = nullptr) noexcept {
        return add(httpMethod::head, pattern, handler, context);
    }
    bool options(const char* pattern, routeHandler handler,
                 void* context = nullptr) noexcept {
        return add(httpMethod::options, pattern, handler, context);
    }

    bool use(middlewareFn function, void* context = nullptr,
             const char* prefix = "") noexcept {
        if (!valid_ || function == nullptr || middlewares_.size() >= 64) {
            valid_ = false;
            return false;
        }
        const char* prefixText = prefix != nullptr ? prefix : "";
        const usize prefixLength = ftl::cstr::Len(prefixText);
        if (prefixLength > kMaxPathBytes ||
            (prefixLength != 0 && prefixText[0] != '/')) {
            valid_ = false;
            return false;
        }
        httpMiddlewareEntry entry;
        entry.function = function;
        entry.context = context;
        entry.prefix = prefixText;
        if (!middlewares_.push_back(static_cast<httpMiddlewareEntry&&>(entry))) {
            valid_ = false;
            return false;
        }
        return true;
    }
    bool use(const middleware& item, const char* prefix = "") noexcept {
        return use(item.function, item.context, prefix);
    }

    [[nodiscard]] const httpRoute* select(httpMethod method,
                                          const httpRequestState& state,
                                          bool* pathMatched = nullptr,
                                          u32* allowMask = nullptr) const noexcept {
        if (pathMatched != nullptr) {
            *pathMatched = false;
        }
        u32 mask = 0;
        bool matched = false;
        const httpRoute* headFallback = nullptr;
        const httpRoute* exact = nullptr;
        for (usize i = 0; i < routes_.size(); ++i) {
            const httpRoute& route = routes_[i];
            if (!detail::matchPattern(route.pattern, state.path,
                                      state.pathLength, nullptr)) {
                continue;
            }
            matched = true;
            mask |= detail::methodBit(route.method);
            if (route.method == httpMethod::get) {
                mask |= detail::methodBit(httpMethod::head);
            }
            if (route.method == method) {
                exact = &route;
                break;
            }
            if (method == httpMethod::head && route.method == httpMethod::get &&
                headFallback == nullptr) {
                headFallback = &route;
            }
        }
        if (pathMatched != nullptr) {
            *pathMatched = matched;
        }
        if (allowMask != nullptr) {
            *allowMask = mask;
        }
        if (exact != nullptr) {
            return exact;
        }
        return headFallback;
    }

    bool bindParams(const httpRoute& route, httpRequestState& state) const noexcept {
        return detail::matchPattern(route.pattern, state.path, state.pathLength,
                                    &state);
    }

    [[nodiscard]] usize routeCount() const noexcept { return routes_.size(); }
    [[nodiscard]] const httpRoute* routeAt(usize index) const noexcept {
        return index < routes_.size() ? &routes_[index] : nullptr;
    }
    [[nodiscard]] usize middlewareCount() const noexcept {
        return middlewares_.size();
    }
    [[nodiscard]] const httpMiddlewareEntry* middlewareAt(usize index) const noexcept {
        return index < middlewares_.size() ? &middlewares_[index] : nullptr;
    }
    [[nodiscard]] bool valid() const noexcept { return valid_; }
    void markInvalid() noexcept { valid_ = false; }
    [[nodiscard]] bool addMiddleware(const middleware& item,
                                     const char* prefix = "") noexcept {
        return use(item, prefix);
    }

private:
    ftl::vector<httpRoute> routes_;
    ftl::vector<httpMiddlewareEntry> middlewares_;
    bool valid_ = true;
};

} // namespace ftl::http
