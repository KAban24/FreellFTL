#include "containers.h"
#include "internal.hpp"

#include "../core/hash_map.hpp"
#include "../core/ring_buffer.hpp"
#include "../core/string.hpp"

struct ftlVector {
    ftl::Uint8* data = nullptr;
    size_t size = 0u;
    size_t capacity = 0u;
    size_t elementSize = 0u;
    ftlElementCopyFn copyFn = nullptr;
    ftlElementDestroyFn destroyFn = nullptr;
    void* context = nullptr;
};

struct ftlHashMap {
    ftl::hashMap<ftl::string, ftl::string> storage;
};

struct ftlRingBuffer {
    ftl::ringBuffer<ftl::Uint8> storage;
    explicit ftlRingBuffer(ftl::Size capacity) noexcept : storage(capacity) {}
};

namespace {

void copyElement(const ftlVector& vector, void* destination,
                 const void* source) noexcept {
    if (vector.copyFn != nullptr) {
        vector.copyFn(destination, source, vector.context);
    } else {
        ftl::mem::Copy(destination, source, vector.elementSize);
    }
}

void destroyElement(const ftlVector& vector, void* element) noexcept {
    if (vector.destroyFn != nullptr) {
        vector.destroyFn(element, vector.context);
    }
}

} // namespace

extern "C" {

ftlVector* ftlVectorCreate(size_t elementSize, ftlElementCopyFn copyFn,
                           ftlElementDestroyFn destroyFn, void* context) {
    if (elementSize == 0u) {
        return nullptr;
    }
    ftlVector* vector = ftlCapi::createObject<ftlVector>();
    if (vector == nullptr) {
        return nullptr;
    }
    vector->elementSize = elementSize;
    vector->copyFn = copyFn;
    vector->destroyFn = destroyFn;
    vector->context = context;
    return vector;
}

void ftlVectorDestroy(ftlVector* vector) {
    if (vector == nullptr) {
        return;
    }
    ftlVectorClear(vector);
    if (vector->data != nullptr) {
        ftl::mt::dealloc(vector->data);
        vector->data = nullptr;
    }
    vector->capacity = 0u;
    ftlCapi::destroyObject(vector);
}

ftlStatus ftlVectorReserve(ftlVector* vector, size_t count) {
    if (vector == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (count <= vector->capacity) {
        return ftlStatusOk;
    }
    if (count > static_cast<size_t>(-1) / vector->elementSize) {
        return ftlStatusInvalidArgument;
    }
    const size_t bytes = count * vector->elementSize;
    ftl::Uint8* fresh = static_cast<ftl::Uint8*>(
        ftl::mt::alloc(static_cast<ftl::Size>(bytes),
                       ftl::kAllocAlignment));
    if (fresh == nullptr) {
        return ftlStatusOutOfMemory;
    }
    for (size_t i = 0u; i < vector->size; ++i) {
        ftl::Uint8* destination = fresh + i * vector->elementSize;
        const ftl::Uint8* source =
            vector->data + i * vector->elementSize;
        copyElement(*vector, destination, source);
        destroyElement(*vector, const_cast<ftl::Uint8*>(source));
    }
    if (vector->data != nullptr) {
        ftl::mt::dealloc(vector->data);
    }
    vector->data = fresh;
    vector->capacity = count;
    return ftlStatusOk;
}

ftlStatus ftlVectorPushBack(ftlVector* vector, const void* element) {
    if (vector == nullptr || element == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::Uint8* staged = nullptr;
    const ftl::Uint8* source = static_cast<const ftl::Uint8*>(element);
    if (vector->data != nullptr) {
        const ftl::UintPtr sourceAddress =
            reinterpret_cast<ftl::UintPtr>(element);
        const ftl::UintPtr dataAddress =
            reinterpret_cast<ftl::UintPtr>(vector->data);
        const size_t storageBytes = vector->capacity * vector->elementSize;
        if (sourceAddress >= dataAddress &&
            sourceAddress - dataAddress < storageBytes) {
            staged = static_cast<ftl::Uint8*>(
                ftl::mt::alloc(static_cast<ftl::Size>(vector->elementSize),
                               ftl::kAllocAlignment));
            if (staged == nullptr) {
                return ftlStatusOutOfMemory;
            }
            copyElement(*vector, staged, element);
            source = staged;
        }
    }
    if (vector->size == vector->capacity) {
        const size_t grown = vector->capacity == 0u ? 8u : vector->capacity * 2u;
        const ftlStatus status = ftlVectorReserve(vector, grown);
        if (status != ftlStatusOk) {
            if (staged != nullptr) {
                destroyElement(*vector, staged);
                ftl::mt::dealloc(staged);
            }
            return status;
        }
    }
    ftl::Uint8* destination =
        vector->data + vector->size * vector->elementSize;
    copyElement(*vector, destination, source);
    if (staged != nullptr) {
        destroyElement(*vector, staged);
        ftl::mt::dealloc(staged);
    }
    ++vector->size;
    return ftlStatusOk;
}

ftlStatus ftlVectorPopBack(ftlVector* vector) {
    if (vector == nullptr) {
        return ftlStatusInvalidArgument;
    }
    if (vector->size == 0u) {
        return ftlStatusNotFound;
    }
    --vector->size;
    destroyElement(*vector,
                   vector->data + vector->size * vector->elementSize);
    return ftlStatusOk;
}

void* ftlVectorAt(ftlVector* vector, size_t index) {
    if (vector == nullptr || index >= vector->size) {
        return nullptr;
    }
    return vector->data + index * vector->elementSize;
}

const void* ftlVectorAtConst(const ftlVector* vector, size_t index) {
    if (vector == nullptr || index >= vector->size) {
        return nullptr;
    }
    return vector->data + index * vector->elementSize;
}

void* ftlVectorData(ftlVector* vector) {
    return vector == nullptr ? nullptr : vector->data;
}

const void* ftlVectorDataConst(const ftlVector* vector) {
    return vector == nullptr ? nullptr : vector->data;
}

size_t ftlVectorSize(const ftlVector* vector) {
    return vector == nullptr ? 0u : vector->size;
}

size_t ftlVectorCapacity(const ftlVector* vector) {
    return vector == nullptr ? 0u : vector->capacity;
}

size_t ftlVectorElementSize(const ftlVector* vector) {
    return vector == nullptr ? 0u : vector->elementSize;
}

void ftlVectorClear(ftlVector* vector) {
    if (vector == nullptr) {
        return;
    }
    for (size_t i = 0u; i < vector->size; ++i) {
        destroyElement(*vector,
                       vector->data + i * vector->elementSize);
    }
    vector->size = 0u;
}

ftlHashMap* ftlHashMapCreate(void) {
    return ftlCapi::createObject<ftlHashMap>();
}

void ftlHashMapDestroy(ftlHashMap* map) {
    ftlCapi::destroyObject(map);
}

ftlStatus ftlHashMapSet(ftlHashMap* map, const char* key, const char* value) {
    if (map == nullptr || key == nullptr || value == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return ftlHashMapSetN(map, key, ftlCapi::textLength(key), value,
                          ftlCapi::textLength(value));
}

ftlStatus ftlHashMapSetN(ftlHashMap* map, const char* key, size_t keySize,
                         const char* value, size_t valueSize) {
    if (map == nullptr || (key == nullptr && keySize != 0u) ||
        (value == nullptr && valueSize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::string keyString(key, static_cast<ftl::Size>(keySize));
    ftl::string valueString(value, static_cast<ftl::Size>(valueSize));
    if (keyString.size() != static_cast<ftl::Size>(keySize) ||
        valueString.size() != static_cast<ftl::Size>(valueSize)) {
        return ftlStatusOutOfMemory;
    }
    if (!map->storage.insert(keyString, valueString)) {
        return ftlStatusOutOfMemory;
    }
    return ftlStatusOk;
}

ftlStatus ftlHashMapGet(const ftlHashMap* map, const char* key,
                        ftlBuffer* outValue) {
    if (key == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return ftlHashMapGetN(map, key, ftlCapi::textLength(key), outValue);
}

ftlStatus ftlHashMapGetN(const ftlHashMap* map, const char* key, size_t keySize,
                         ftlBuffer* outValue) {
    if (map == nullptr || outValue == nullptr ||
        (key == nullptr && keySize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::string keyString(key, static_cast<ftl::Size>(keySize));
    if (keyString.size() != static_cast<ftl::Size>(keySize)) {
        return ftlStatusOutOfMemory;
    }
    const ftl::string* value = map->storage.find(keyString);
    if (value == nullptr) {
        return ftlStatusNotFound;
    }
    ftlBufferClear(outValue);
    return ftlBufferAppend(outValue, value->data(), value->size());
}

int ftlHashMapContains(const ftlHashMap* map, const char* key) {
    if (key == nullptr) {
        return 0;
    }
    return ftlHashMapContainsN(map, key, ftlCapi::textLength(key));
}

int ftlHashMapContainsN(const ftlHashMap* map, const char* key, size_t keySize) {
    if (map == nullptr || (key == nullptr && keySize != 0u)) {
        return 0;
    }
    ftl::string keyString(key, static_cast<ftl::Size>(keySize));
    if (keyString.size() != static_cast<ftl::Size>(keySize)) {
        return 0;
    }
    return map->storage.find(keyString) != nullptr ? 1 : 0;
}

ftlStatus ftlHashMapRemove(ftlHashMap* map, const char* key) {
    if (key == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return ftlHashMapRemoveN(map, key, ftlCapi::textLength(key));
}

ftlStatus ftlHashMapRemoveN(ftlHashMap* map, const char* key, size_t keySize) {
    if (map == nullptr || (key == nullptr && keySize != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::string keyString(key, static_cast<ftl::Size>(keySize));
    if (keyString.size() != static_cast<ftl::Size>(keySize)) {
        return ftlStatusOutOfMemory;
    }
    return map->storage.erase(keyString) ? ftlStatusOk : ftlStatusNotFound;
}

size_t ftlHashMapSize(const ftlHashMap* map) {
    return map == nullptr ? 0u : static_cast<size_t>(map->storage.size());
}

void ftlHashMapClear(ftlHashMap* map) {
    if (map != nullptr) {
        map->storage.clear();
    }
}

ftlStatus ftlHashMapForEach(const ftlHashMap* map, ftlHashMapVisitFn visitor,
                            void* user) {
    if (map == nullptr || visitor == nullptr) {
        return ftlStatusInvalidArgument;
    }
    for (auto it = map->storage.begin(); it != map->storage.end(); ++it) {
        if (visitor(it->key.data(), it->key.size(), it->value.data(),
                    it->value.size(), user) == 0) {
            break;
        }
    }
    return ftlStatusOk;
}

ftlRingBuffer* ftlRingBufferCreate(size_t capacity) {
    if (capacity == 0u) {
        return nullptr;
    }
    return ftlCapi::createObject<ftlRingBuffer>(
        static_cast<ftl::Size>(capacity));
}

void ftlRingBufferDestroy(ftlRingBuffer* ring) {
    ftlCapi::destroyObject(ring);
}

size_t ftlRingBufferCapacity(const ftlRingBuffer* ring) {
    return ring == nullptr ? 0u : static_cast<size_t>(ring->storage.capacity());
}

size_t ftlRingBufferSize(const ftlRingBuffer* ring) {
    return ring == nullptr ? 0u : static_cast<size_t>(ring->storage.size());
}

int ftlRingBufferEmpty(const ftlRingBuffer* ring) {
    return ring == nullptr || ring->storage.empty() ? 1 : 0;
}

int ftlRingBufferFull(const ftlRingBuffer* ring) {
    return ring != nullptr && ring->storage.full() ? 1 : 0;
}

void ftlRingBufferClear(ftlRingBuffer* ring) {
    if (ring != nullptr) {
        ring->storage.clear();
    }
}

int ftlRingBufferTryPush(ftlRingBuffer* ring, uint8_t value) {
    if (ring == nullptr) {
        return 0;
    }
    return ring->storage.try_push(static_cast<ftl::Uint8>(value)) ? 1 : 0;
}

int ftlRingBufferTryPop(ftlRingBuffer* ring, uint8_t* outValue) {
    if (ring == nullptr || outValue == nullptr) {
        return 0;
    }
    ftl::Uint8 value = 0u;
    if (!ring->storage.try_pop(value)) {
        return 0;
    }
    *outValue = static_cast<uint8_t>(value);
    return 1;
}

size_t ftlRingBufferPush(ftlRingBuffer* ring, const void* data, size_t size) {
    if (ring == nullptr || (data == nullptr && size != 0u)) {
        return 0u;
    }
    const ftl::Uint8* bytes = static_cast<const ftl::Uint8*>(data);
    size_t pushed = 0u;
    while (pushed < size && ring->storage.try_push(bytes[pushed])) {
        ++pushed;
    }
    return pushed;
}

size_t ftlRingBufferPop(ftlRingBuffer* ring, void* out, size_t capacity) {
    if (ring == nullptr || (out == nullptr && capacity != 0u)) {
        return 0u;
    }
    ftl::Uint8* bytes = static_cast<ftl::Uint8*>(out);
    size_t popped = 0u;
    ftl::Uint8 value = 0u;
    while (popped < capacity && ring->storage.try_pop(value)) {
        bytes[popped++] = value;
    }
    return popped;
}

} // extern "C"
