#ifndef FTL_C_BUFFER_H
#define FTL_C_BUFFER_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ftlBuffer ftlBuffer;
typedef struct ftlString ftlString;

ftlBuffer* ftlBufferCreate(size_t reserve);
void ftlBufferDestroy(ftlBuffer* buffer);
void ftlBufferClear(ftlBuffer* buffer);
ftlStatus ftlBufferReserve(ftlBuffer* buffer, size_t capacity);
ftlStatus ftlBufferResize(ftlBuffer* buffer, size_t size);
ftlStatus ftlBufferAppend(ftlBuffer* buffer, const void* data, size_t size);
ftlStatus ftlBufferAppendByte(ftlBuffer* buffer, uint8_t value);
const uint8_t* ftlBufferData(const ftlBuffer* buffer);
uint8_t* ftlBufferMutableData(ftlBuffer* buffer);
size_t ftlBufferSize(const ftlBuffer* buffer);
size_t ftlBufferCapacity(const ftlBuffer* buffer);
int ftlBufferEmpty(const ftlBuffer* buffer);

ftlString* ftlStringCreate(const char* text);
ftlString* ftlStringCreateN(const char* data, size_t size);
void ftlStringDestroy(ftlString* text);
ftlStatus ftlStringSet(ftlString* text, const char* value);
ftlStatus ftlStringSetN(ftlString* text, const char* data, size_t size);
ftlStatus ftlStringAppend(ftlString* text, const char* value);
ftlStatus ftlStringAppendN(ftlString* text, const char* data, size_t size);
ftlStatus ftlStringAppendByte(ftlString* text, char value);
const char* ftlStringCStr(const ftlString* text);
const char* ftlStringData(const ftlString* text);
size_t ftlStringSize(const ftlString* text);
size_t ftlStringCapacity(const ftlString* text);
int ftlStringEmpty(const ftlString* text);
void ftlStringClear(ftlString* text);

#ifdef __cplusplus
}
#endif

#endif
