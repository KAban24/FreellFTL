#pragma once

#include "types.h"

#include "../types.hpp"
#include "../placement.hpp"
#include "../mt.hpp"
#include "../cstr.hpp"

namespace ftlCapi {

template <typename T, typename... Args>
inline T* createObject(Args&&... args) noexcept {
    void* storage = ftl::mt::alloc(sizeof(T), alignof(T));
    if (storage == nullptr) {
        return nullptr;
    }
    return ::new (ftl::Place, storage) T(ftl::Forward<Args>(args)...);
}

template <typename T>
inline void destroyObject(T* object) noexcept {
    if (object == nullptr) {
        return;
    }
    object->~T();
    ftl::mt::dealloc(static_cast<void*>(object));
}

inline bool validText(const char* text) noexcept {
    return text != nullptr;
}

inline ftl::Size textLength(const char* text) noexcept {
    return text == nullptr ? 0u : ftl::cstr::Len(text);
}

} // namespace ftlCapi
