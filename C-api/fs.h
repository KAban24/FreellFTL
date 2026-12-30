#ifndef FTL_C_FS_H
#define FTL_C_FS_H

#include "types.h"

#ifdef __cplusplus
extern "C" {
#endif

typedef struct ftlFileInfo {
    uint64_t size;
    uint32_t mode;
    int isDirectory;
    int isRegular;
} ftlFileInfo;

ftlStatus ftlFsReadFile(const char* path, void* outBuffer, size_t capacity,
                        size_t* outRead);
ftlStatus ftlFsWriteFile(const char* path, const void* data, size_t size);
ftlStatus ftlFsAppendFile(const char* path, const void* data, size_t size);
ftlStatus ftlFsExists(const char* path, int* outExists);
ftlStatus ftlFsStat(const char* path, ftlFileInfo* outInfo);
ftlStatus ftlFsRemove(const char* path);
ftlStatus ftlFsRename(const char* fromPath, const char* toPath);
ftlStatus ftlFsMkdir(const char* path);

#ifdef __cplusplus
}
#endif

#endif
