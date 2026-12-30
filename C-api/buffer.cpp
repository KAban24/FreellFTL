#include "buffer.h"
#include "internal.hpp"

#include "../core/vector.hpp"
#include "../core/string.hpp"

struct ftlBuffer {
    ftl::vector<ftl::Uint8> storage;
};

struct ftlString {
    ftl::string storage;
};

namespace {

ftlStatus appendBytes(ftl::string& target, const char* data, size_t size) {
    if (data == nullptr && size != 0u) {
        return ftlStatusInvalidArgument;
    }
    if (size == 0u) {
        return ftlStatusOk;
    }
    const ftl::Size oldSize = target.size();
    if (!target.append(data, static_cast<ftl::Size>(size)) ||
        target.size() != oldSize + static_cast<ftl::Size>(size)) {
        return ftlStatusOutOfMemory;
    }
    return ftlStatusOk;
}

} // namespace

extern "C" {

ftlBuffer* ftlBufferCreate(size_t reserve) {
    ftlBuffer* buffer = ftlCapi::createObject<ftlBuffer>();
    if (buffer == nullptr) {
        return nullptr;
    }
    if (reserve != 0u &&
        !buffer->storage.reserve(static_cast<ftl::Size>(reserve))) {
        ftlCapi::destroyObject(buffer);
        return nullptr;
    }
    return buffer;
}

void ftlBufferDestroy(ftlBuffer* buffer) {
    ftlCapi::destroyObject(buffer);
}

void ftlBufferClear(ftlBuffer* buffer) {
    if (buffer != nullptr) {
        buffer->storage.clear();
    }
}

ftlStatus ftlBufferReserve(ftlBuffer* buffer, size_t capacity) {
    if (buffer == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return buffer->storage.reserve(static_cast<ftl::Size>(capacity))
               ? ftlStatusOk
               : ftlStatusOutOfMemory;
}

ftlStatus ftlBufferResize(ftlBuffer* buffer, size_t size) {
    if (buffer == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return buffer->storage.resize(static_cast<ftl::Size>(size))
               ? ftlStatusOk
               : ftlStatusOutOfMemory;
}

ftlStatus ftlBufferAppend(ftlBuffer* buffer, const void* data, size_t size) {
    if (buffer == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    if (size == 0u) {
        return ftlStatusOk;
    }
    const ftl::Uint8* bytes = static_cast<const ftl::Uint8*>(data);
    const ftl::Uint8* base = buffer->storage.data();
    if (base != nullptr) {
        const ftl::UintPtr sourceAddress =
            reinterpret_cast<ftl::UintPtr>(bytes);
        const ftl::UintPtr baseAddress =
            reinterpret_cast<ftl::UintPtr>(base);
        const ftl::Size capacity = buffer->storage.capacity();
        if (sourceAddress >= baseAddress &&
            sourceAddress - baseAddress < capacity) {
            const ftl::Size offset =
                static_cast<ftl::Size>(sourceAddress - baseAddress);
            if (offset > buffer->storage.size() ||
                size > buffer->storage.size() - offset) {
                return ftlStatusInvalidArgument;
            }
            ftl::vector<ftl::Uint8> temporary;
            if (!temporary.reserve(static_cast<ftl::Size>(size))) {
                return ftlStatusOutOfMemory;
            }
            for (size_t i = 0; i < size; ++i) {
                if (!temporary.push_back(bytes[i])) {
                    return ftlStatusOutOfMemory;
                }
            }
            for (size_t i = 0; i < size; ++i) {
                if (!buffer->storage.push_back(temporary[i])) {
                    return ftlStatusOutOfMemory;
                }
            }
            return ftlStatusOk;
        }
    }
    for (size_t i = 0; i < size; ++i) {
        if (!buffer->storage.push_back(bytes[i])) {
            return ftlStatusOutOfMemory;
        }
    }
    return ftlStatusOk;
}

ftlStatus ftlBufferAppendByte(ftlBuffer* buffer, uint8_t value) {
    if (buffer == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return buffer->storage.push_back(static_cast<ftl::Uint8>(value))
               ? ftlStatusOk
               : ftlStatusOutOfMemory;
}

const uint8_t* ftlBufferData(const ftlBuffer* buffer) {
    if (buffer == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<const uint8_t*>(buffer->storage.data());
}

uint8_t* ftlBufferMutableData(ftlBuffer* buffer) {
    if (buffer == nullptr) {
        return nullptr;
    }
    return reinterpret_cast<uint8_t*>(buffer->storage.data());
}

size_t ftlBufferSize(const ftlBuffer* buffer) {
    return buffer == nullptr ? 0u : static_cast<size_t>(buffer->storage.size());
}

size_t ftlBufferCapacity(const ftlBuffer* buffer) {
    return buffer == nullptr ? 0u
                             : static_cast<size_t>(buffer->storage.capacity());
}

int ftlBufferEmpty(const ftlBuffer* buffer) {
    return buffer == nullptr || buffer->storage.empty() ? 1 : 0;
}

ftlString* ftlStringCreate(const char* text) {
    ftlString* object = ftlCapi::createObject<ftlString>();
    if (object == nullptr) {
        return nullptr;
    }
    if (text != nullptr) {
        const ftl::Size length = ftlCapi::textLength(text);
        object->storage = ftl::string(text, length);
        if (length != 0u && object->storage.size() != length) {
            ftlCapi::destroyObject(object);
            return nullptr;
        }
    }
    return object;
}

ftlString* ftlStringCreateN(const char* data, size_t size) {
    if (data == nullptr && size != 0u) {
        return nullptr;
    }
    ftlString* object = ftlCapi::createObject<ftlString>();
    if (object == nullptr) {
        return nullptr;
    }
    if (size != 0u) {
        object->storage = ftl::string(data, static_cast<ftl::Size>(size));
        if (object->storage.size() != static_cast<ftl::Size>(size)) {
            ftlCapi::destroyObject(object);
            return nullptr;
        }
    }
    return object;
}

void ftlStringDestroy(ftlString* text) {
    ftlCapi::destroyObject(text);
}

ftlStatus ftlStringSet(ftlString* text, const char* value) {
    if (text == nullptr || value == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return ftlStringSetN(text, value, ftlCapi::textLength(value));
}

ftlStatus ftlStringSetN(ftlString* text, const char* data, size_t size) {
    if (text == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::string fresh;
    if (size != 0u) {
        fresh = ftl::string(data, static_cast<ftl::Size>(size));
        if (fresh.size() != static_cast<ftl::Size>(size)) {
            return ftlStatusOutOfMemory;
        }
    }
    text->storage.swap(fresh);
    return ftlStatusOk;
}

ftlStatus ftlStringAppend(ftlString* text, const char* value) {
    if (text == nullptr || value == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return appendBytes(text->storage, value, ftlCapi::textLength(value));
}

ftlStatus ftlStringAppendN(ftlString* text, const char* data, size_t size) {
    if (text == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return appendBytes(text->storage, data, size);
}

ftlStatus ftlStringAppendByte(ftlString* text, char value) {
    if (text == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return text->storage.push_back(value) ? ftlStatusOk : ftlStatusOutOfMemory;
}

const char* ftlStringCStr(const ftlString* text) {
    return text == nullptr ? nullptr : text->storage.c_str();
}

const char* ftlStringData(const ftlString* text) {
    return text == nullptr ? nullptr : text->storage.data();
}

size_t ftlStringSize(const ftlString* text) {
    return text == nullptr ? 0u : static_cast<size_t>(text->storage.size());
}

size_t ftlStringCapacity(const ftlString* text) {
    return text == nullptr ? 0u
                           : static_cast<size_t>(text->storage.capacity());
}

int ftlStringEmpty(const ftlString* text) {
    return text == nullptr || text->storage.empty() ? 1 : 0;
}

void ftlStringClear(ftlString* text) {
    if (text != nullptr) {
        text->storage.clear();
    }
}

} // extern "C"
