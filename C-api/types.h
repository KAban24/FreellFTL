#ifndef FTL_C_TYPES_H
#define FTL_C_TYPES_H

#include <stddef.h>
#include <stdint.h>

#ifdef __cplusplus
extern "C" {
#endif

#define FTL_C_API_VERSION_MAJOR 0u
#define FTL_C_API_VERSION_MINOR 7u
#define FTL_C_API_VERSION_PATCH 0u

typedef enum ftlStatus {
    ftlStatusOk = 0,
    ftlStatusInvalidArgument = 1,
    ftlStatusNotSupported = 2,
    ftlStatusOutOfMemory = 3,
    ftlStatusAlreadyRunning = 4,
    ftlStatusNotRunning = 5,
    ftlStatusNotConnected = 6,
    ftlStatusTimeout = 7,
    ftlStatusWouldBlock = 8,
    ftlStatusClosed = 9,
    ftlStatusIoError = 10,
    ftlStatusCryptoError = 11,
    ftlStatusProtocolError = 12,
    ftlStatusNotFound = 13,
    ftlStatusMessageTooLarge = 14,
    ftlStatusBusy = 15,
    ftlStatusNotImplemented = 16,
    ftlStatusRejected = 17,
    ftlStatusStopped = 18,
    ftlStatusEndOfFile = 19,
    ftlStatusPermissionDenied = 20,
    ftlStatusBufferTooSmall = 21
} ftlStatus;

const char* ftlStatusName(ftlStatus value);
uint32_t ftlApiVersionMajor(void);
uint32_t ftlApiVersionMinor(void);
uint32_t ftlApiVersionPatch(void);

#ifdef __cplusplus
}
#endif

#endif
