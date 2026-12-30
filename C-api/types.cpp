#include "types.h"

extern "C" {

const char* ftlStatusName(ftlStatus value) {
    switch (value) {
        case ftlStatusOk: return "ok";
        case ftlStatusInvalidArgument: return "invalidArgument";
        case ftlStatusNotSupported: return "notSupported";
        case ftlStatusOutOfMemory: return "outOfMemory";
        case ftlStatusAlreadyRunning: return "alreadyRunning";
        case ftlStatusNotRunning: return "notRunning";
        case ftlStatusNotConnected: return "notConnected";
        case ftlStatusTimeout: return "timeout";
        case ftlStatusWouldBlock: return "wouldBlock";
        case ftlStatusClosed: return "closed";
        case ftlStatusIoError: return "ioError";
        case ftlStatusCryptoError: return "cryptoError";
        case ftlStatusProtocolError: return "protocolError";
        case ftlStatusNotFound: return "notFound";
        case ftlStatusMessageTooLarge: return "messageTooLarge";
        case ftlStatusBusy: return "busy";
        case ftlStatusNotImplemented: return "notImplemented";
        case ftlStatusRejected: return "rejected";
        case ftlStatusStopped: return "stopped";
        case ftlStatusEndOfFile: return "endOfFile";
        case ftlStatusPermissionDenied: return "permissionDenied";
        case ftlStatusBufferTooSmall: return "bufferTooSmall";
    }
    return "unknown";
}

uint32_t ftlApiVersionMajor(void) { return FTL_C_API_VERSION_MAJOR; }
uint32_t ftlApiVersionMinor(void) { return FTL_C_API_VERSION_MINOR; }
uint32_t ftlApiVersionPatch(void) { return FTL_C_API_VERSION_PATCH; }

} // extern "C"
