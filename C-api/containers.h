#ifndef FTL_C_CONTAINERS_H
#define FTL_C_CONTAINERS_H

#include "types.h"
#include "buffer.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ftlVector ftlVector;
typedef struct ftlHashMap ftlHashMap;
typedef struct ftlRingBuffer ftlRingBuffer;

typedef void (*ftlElementCopyFn)(void* destination, const void* source, void* context);
typedef void (*ftlElementDestroyFn)(void* element, void* context);

ftlVector* ftlVectorCreate(size_t elementSize, ftlElementCopyFn copyFn,
                           ftlElementDestroyFn destroyFn, void* context);
void ftlVectorDestroy(ftlVector* vector);
ftlStatus ftlVectorReserve(ftlVector* vector, size_t count);
ftlStatus ftlVectorPushBack(ftlVector* vector, const void* element);
ftlStatus ftlVectorPopBack(ftlVector* vector);
void* ftlVectorAt(ftlVector* vector, size_t index);
const void* ftlVectorAtConst(const ftlVector* vector, size_t index);
void* ftlVectorData(ftlVector* vector);
const void* ftlVectorDataConst(const ftlVector* vector);
size_t ftlVectorSize(const ftlVector* vector);
size_t ftlVectorCapacity(const ftlVector* vector);
size_t ftlVectorElementSize(const ftlVector* vector);
void ftlVectorClear(ftlVector* vector);

ftlHashMap* ftlHashMapCreate(void);
void ftlHashMapDestroy(ftlHashMap* map);
ftlStatus ftlHashMapSet(ftlHashMap* map, const char* key, const char* value);
ftlStatus ftlHashMapSetN(ftlHashMap* map, const char* key, size_t keySize,
                         const char* value, size_t valueSize);
ftlStatus ftlHashMapGet(const ftlHashMap* map, const char* key, ftlBuffer* outValue);
ftlStatus ftlHashMapGetN(const ftlHashMap* map, const char* key, size_t keySize,
                         ftlBuffer* outValue);
int ftlHashMapContains(const ftlHashMap* map, const char* key);
int ftlHashMapContainsN(const ftlHashMap* map, const char* key, size_t keySize);
ftlStatus ftlHashMapRemove(ftlHashMap* map, const char* key);
ftlStatus ftlHashMapRemoveN(ftlHashMap* map, const char* key, size_t keySize);
size_t ftlHashMapSize(const ftlHashMap* map);
void ftlHashMapClear(ftlHashMap* map);

typedef int (*ftlHashMapVisitFn)(const char* key, size_t keySize,
                                 const char* value, size_t valueSize,
                                 void* user);
ftlStatus ftlHashMapForEach(const ftlHashMap* map, ftlHashMapVisitFn visitor,
                            void* user);

ftlRingBuffer* ftlRingBufferCreate(size_t capacity);
void ftlRingBufferDestroy(ftlRingBuffer* ring);
size_t ftlRingBufferCapacity(const ftlRingBuffer* ring);
size_t ftlRingBufferSize(const ftlRingBuffer* ring);
int ftlRingBufferEmpty(const ftlRingBuffer* ring);
int ftlRingBufferFull(const ftlRingBuffer* ring);
void ftlRingBufferClear(ftlRingBuffer* ring);
int ftlRingBufferTryPush(ftlRingBuffer* ring, uint8_t value);
int ftlRingBufferTryPop(ftlRingBuffer* ring, uint8_t* outValue);
size_t ftlRingBufferPush(ftlRingBuffer* ring, const void* data, size_t size);
size_t ftlRingBufferPop(ftlRingBuffer* ring, void* out, size_t capacity);

#ifdef __cplusplus
}
#endif

#endif
