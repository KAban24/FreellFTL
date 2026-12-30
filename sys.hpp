#pragma once

// Thin OS ABI layer over raw Linux syscalls with POSIX/Win32 fallbacks.
// Тонкий слой ABI ОС поверх сырых системных вызовов Linux.

#include "types.hpp"

// Hosted POSIX builds may include <errno.h> from any translation unit before
// or after this header. Include it first so the macro redirection below owns
// the definitions and later includes keep the same kE* mapping.
#if !defined(_WIN32) && !defined(FTL_SYS_FREESTANDING) && \
    (!defined(__STDC_HOSTED__) || (__STDC_HOSTED__ == 1))
#  include <errno.h>
#  define FTL_SYS_HAS_ERRNO 1
#else
#  define FTL_SYS_HAS_ERRNO 0
#endif

#if defined(_WIN32)
#  ifndef WIN32_LEAN_AND_MEAN
#    define WIN32_LEAN_AND_MEAN 1
#  endif
#  ifndef NOMINMAX
#    define NOMINMAX 1
#  endif
#  ifndef _WIN32_WINNT
#    define _WIN32_WINNT 0x0A00
#  endif
#  include <windows.h>
#endif
#if defined(_MSC_VER)
#  include <intrin.h>
#endif

#if defined(__SANITIZE_THREAD__)
#  define FTL_SYS_TSAN 1
#elif defined(__has_feature)
#  if __has_feature(thread_sanitizer)
#    define FTL_SYS_TSAN 1
#  else
#    define FTL_SYS_TSAN 0
#  endif
#else
#  define FTL_SYS_TSAN 0
#endif

namespace ftl::sys {

#if defined(__linux__) && defined(__x86_64__)
#define FTL_SYS_RAW_LINUX 1
inline constexpr bool kRawLinux = true;
inline constexpr long kSysRead = 0;
inline constexpr long kSysWrite = 1;
inline constexpr long kSysClose = 3;
inline constexpr long kSysExitGroup = 231;
inline constexpr long kSysMmap = 9;
inline constexpr long kSysMprotect = 10;
inline constexpr long kSysMunmap = 11;
inline constexpr long kSysIoctl = 16;
inline constexpr long kSysSchedYield = 24;
inline constexpr long kSysMadvise = 28;
inline constexpr long kSysNanosleep = 35;
inline constexpr long kSysGetpid = 39;
inline constexpr long kSysGettid = 186;
inline constexpr long kSysFutex = 202;
inline constexpr long kSysClockGettime = 228;
inline constexpr long kSysOpenat = 257;
inline constexpr long kSysGetrandom = 318;
#elif defined(__linux__) && defined(__aarch64__)
#define FTL_SYS_RAW_LINUX 1
inline constexpr bool kRawLinux = true;
inline constexpr long kSysRead = 63;
inline constexpr long kSysWrite = 64;
inline constexpr long kSysClose = 57;
inline constexpr long kSysExitGroup = 94;
inline constexpr long kSysMmap = 222;
inline constexpr long kSysMprotect = 226;
inline constexpr long kSysMunmap = 215;
inline constexpr long kSysIoctl = 29;
inline constexpr long kSysSchedYield = 124;
inline constexpr long kSysMadvise = 233;
inline constexpr long kSysNanosleep = 101;
inline constexpr long kSysGetpid = 172;
inline constexpr long kSysGettid = 178;
inline constexpr long kSysFutex = 98;
inline constexpr long kSysClockGettime = 113;
inline constexpr long kSysOpenat = 56;
inline constexpr long kSysGetrandom = 278;
#else
#define FTL_SYS_RAW_LINUX 0
inline constexpr bool kRawLinux = false;
#endif

struct Timespec {
    Int64 Seconds;
    Int64 Nanoseconds;
};

#if defined(FTL_SYS_FREESTANDING)
inline long RawSyscall(long, long = 0, long = 0, long = 0, long = 0,
                       long = 0, long = 0) noexcept {
    return -38;
}
#elif defined(__linux__) && defined(__x86_64__)
inline long RawSyscall(long number, long a0 = 0, long a1 = 0, long a2 = 0,
                       long a3 = 0, long a4 = 0, long a5 = 0) noexcept {
    long result = 0;
    register long r10 __asm__("r10") = a3;
    register long r8 __asm__("r8") = a4;
    register long r9 __asm__("r9") = a5;
    __asm__ volatile("syscall"
                     : "=a"(result)
                     : "a"(number), "D"(a0), "S"(a1), "d"(a2), "r"(r10),
                       "r"(r8), "r"(r9)
                     : "rcx", "r11", "memory");
    return result;
}
#elif defined(__linux__) && defined(__aarch64__)
inline long RawSyscall(long number, long a0 = 0, long a1 = 0, long a2 = 0,
                       long a3 = 0, long a4 = 0, long a5 = 0) noexcept {
    register long x8 __asm__("x8") = number;
    register long x0 __asm__("x0") = a0;
    register long x1 __asm__("x1") = a1;
    register long x2 __asm__("x2") = a2;
    register long x3 __asm__("x3") = a3;
    register long x4 __asm__("x4") = a4;
    register long x5 __asm__("x5") = a5;
    __asm__ volatile("svc #0"
                     : "+r"(x0)
                     : "r"(x8), "r"(x1), "r"(x2), "r"(x3), "r"(x4), "r"(x5)
                     : "memory", "cc");
    return x0;
}
#elif !defined(_WIN32)
extern "C" long syscall(long number, ...) noexcept;
inline long RawSyscall(long number, long a0 = 0, long a1 = 0, long a2 = 0,
                       long a3 = 0, long a4 = 0, long a5 = 0) noexcept {
    return syscall(number, a0, a1, a2, a3, a4, a5);
}
#else
inline long RawSyscall(long, long = 0, long = 0, long = 0,
                       long = 0, long = 0, long = 0) noexcept {
    return -40;
}
#endif

#if FTL_SYS_HAS_ERRNO
// Hosted POSIX: take the values from the platform <errno.h> before the
// redirection below replaces the bare E* macros with the kE* aliases.
inline constexpr int kEPERM = EPERM;
inline constexpr int kENOENT = ENOENT;
inline constexpr int kESRCH = ESRCH;
inline constexpr int kEINTR = EINTR;
inline constexpr int kEIO = EIO;
inline constexpr int kENXIO = ENXIO;
inline constexpr int kE2BIG = E2BIG;
inline constexpr int kENOEXEC = ENOEXEC;
inline constexpr int kEBADF = EBADF;
inline constexpr int kECHILD = ECHILD;
inline constexpr int kEAGAIN = EAGAIN;
inline constexpr int kEWOULDBLOCK = EWOULDBLOCK;
inline constexpr int kENOMEM = ENOMEM;
inline constexpr int kEACCES = EACCES;
inline constexpr int kEFAULT = EFAULT;
inline constexpr int kEBUSY = EBUSY;
inline constexpr int kEEXIST = EEXIST;
inline constexpr int kEXDEV = EXDEV;
inline constexpr int kENODEV = ENODEV;
inline constexpr int kENOTDIR = ENOTDIR;
inline constexpr int kEISDIR = EISDIR;
inline constexpr int kEINVAL = EINVAL;
inline constexpr int kENFILE = ENFILE;
inline constexpr int kEMFILE = EMFILE;
inline constexpr int kENOTTY = ENOTTY;
inline constexpr int kETXTBSY = ETXTBSY;
inline constexpr int kEFBIG = EFBIG;
inline constexpr int kENOSPC = ENOSPC;
inline constexpr int kESPIPE = ESPIPE;
inline constexpr int kEROFS = EROFS;
inline constexpr int kEMLINK = EMLINK;
inline constexpr int kEPIPE = EPIPE;
inline constexpr int kEDOM = EDOM;
inline constexpr int kERANGE = ERANGE;
inline constexpr int kEDEADLK = EDEADLK;
inline constexpr int kENAMETOOLONG = ENAMETOOLONG;
inline constexpr int kENOLCK = ENOLCK;
inline constexpr int kENOSYS = ENOSYS;
inline constexpr int kENOTEMPTY = ENOTEMPTY;
inline constexpr int kELOOP = ELOOP;
inline constexpr int kENOMSG = ENOMSG;
#if defined(ENODATA)
inline constexpr int kENODATA = ENODATA;
#else
inline constexpr int kENODATA = -1;
#endif
#if defined(ETIME)
inline constexpr int kETIME = ETIME;
#else
inline constexpr int kETIME = -1;
#endif
inline constexpr int kEBADMSG = EBADMSG;
inline constexpr int kEOVERFLOW = EOVERFLOW;
inline constexpr int kEILSEQ = EILSEQ;
inline constexpr int kENOTSOCK = ENOTSOCK;
inline constexpr int kEDESTADDRREQ = EDESTADDRREQ;
inline constexpr int kEMSGSIZE = EMSGSIZE;
inline constexpr int kEPROTOTYPE = EPROTOTYPE;
inline constexpr int kENOPROTOOPT = ENOPROTOOPT;
inline constexpr int kEPROTONOSUPPORT = EPROTONOSUPPORT;
#if defined(ESOCKTNOSUPPORT)
inline constexpr int kESOCKTNOSUPPORT = ESOCKTNOSUPPORT;
#else
inline constexpr int kESOCKTNOSUPPORT = -1;
#endif
#if defined(EOPNOTSUPP)
inline constexpr int kEOPNOTSUPP = EOPNOTSUPP;
#else
inline constexpr int kEOPNOTSUPP = ENOTSUP;
#endif
#if defined(EPFNOSUPPORT)
inline constexpr int kEPFNOSUPPORT = EPFNOSUPPORT;
#else
inline constexpr int kEPFNOSUPPORT = -1;
#endif
inline constexpr int kEAFNOSUPPORT = EAFNOSUPPORT;
inline constexpr int kEADDRINUSE = EADDRINUSE;
inline constexpr int kEADDRNOTAVAIL = EADDRNOTAVAIL;
inline constexpr int kENETDOWN = ENETDOWN;
inline constexpr int kENETUNREACH = ENETUNREACH;
inline constexpr int kENETRESET = ENETRESET;
inline constexpr int kECONNABORTED = ECONNABORTED;
inline constexpr int kECONNRESET = ECONNRESET;
inline constexpr int kENOBUFS = ENOBUFS;
inline constexpr int kEISCONN = EISCONN;
inline constexpr int kENOTCONN = ENOTCONN;
#if defined(ESHUTDOWN)
inline constexpr int kESHUTDOWN = ESHUTDOWN;
#else
inline constexpr int kESHUTDOWN = -1;
#endif
#if defined(ETOOMANYREFS)
inline constexpr int kETOOMANYREFS = ETOOMANYREFS;
#else
inline constexpr int kETOOMANYREFS = -1;
#endif
inline constexpr int kETIMEDOUT = ETIMEDOUT;
inline constexpr int kECONNREFUSED = ECONNREFUSED;
#if defined(EHOSTDOWN)
inline constexpr int kEHOSTDOWN = EHOSTDOWN;
#else
inline constexpr int kEHOSTDOWN = -1;
#endif
inline constexpr int kEHOSTUNREACH = EHOSTUNREACH;
inline constexpr int kEALREADY = EALREADY;
inline constexpr int kEINPROGRESS = EINPROGRESS;
inline constexpr int kESTALE = ESTALE;
inline constexpr int kECANCELED = ECANCELED;
#if defined(ENOTSUP)
inline constexpr int kENOTSUP = ENOTSUP;
#else
inline constexpr int kENOTSUP = EOPNOTSUPP;
#endif
#if defined(EDEADLOCK)
inline constexpr int kEDEADLOCK = EDEADLOCK;
#else
inline constexpr int kEDEADLOCK = EDEADLK;
#endif
inline constexpr int kEDQUOT = EDQUOT;
#if defined(EOWNERDEAD)
inline constexpr int kEOWNERDEAD = EOWNERDEAD;
#else
inline constexpr int kEOWNERDEAD = -1;
#endif
#if defined(ENOTRECOVERABLE)
inline constexpr int kENOTRECOVERABLE = ENOTRECOVERABLE;
#else
inline constexpr int kENOTRECOVERABLE = -1;
#endif
#elif defined(__linux__)
inline constexpr int kEPERM = 1;
inline constexpr int kENOENT = 2;
inline constexpr int kESRCH = 3;
inline constexpr int kEINTR = 4;
inline constexpr int kEIO = 5;
inline constexpr int kENXIO = 6;
inline constexpr int kE2BIG = 7;
inline constexpr int kENOEXEC = 8;
inline constexpr int kEBADF = 9;
inline constexpr int kECHILD = 10;
inline constexpr int kEAGAIN = 11;
inline constexpr int kEWOULDBLOCK = 11;
inline constexpr int kENOMEM = 12;
inline constexpr int kEACCES = 13;
inline constexpr int kEFAULT = 14;
inline constexpr int kEBUSY = 16;
inline constexpr int kEEXIST = 17;
inline constexpr int kEXDEV = 18;
inline constexpr int kENODEV = 19;
inline constexpr int kENOTDIR = 20;
inline constexpr int kEISDIR = 21;
inline constexpr int kEINVAL = 22;
inline constexpr int kENFILE = 23;
inline constexpr int kEMFILE = 24;
inline constexpr int kENOTTY = 25;
inline constexpr int kETXTBSY = 26;
inline constexpr int kEFBIG = 27;
inline constexpr int kENOSPC = 28;
inline constexpr int kESPIPE = 29;
inline constexpr int kEROFS = 30;
inline constexpr int kEMLINK = 31;
inline constexpr int kEPIPE = 32;
inline constexpr int kEDOM = 33;
inline constexpr int kERANGE = 34;
inline constexpr int kEDEADLK = 35;
inline constexpr int kENAMETOOLONG = 36;
inline constexpr int kENOLCK = 37;
inline constexpr int kENOSYS = 38;
inline constexpr int kENOTEMPTY = 39;
inline constexpr int kELOOP = 40;
inline constexpr int kENOMSG = 42;
inline constexpr int kENODATA = 61;
inline constexpr int kETIME = 62;
inline constexpr int kEBADMSG = 74;
inline constexpr int kEOVERFLOW = 75;
inline constexpr int kEILSEQ = 84;
inline constexpr int kENOTSOCK = 88;
inline constexpr int kEDESTADDRREQ = 89;
inline constexpr int kEMSGSIZE = 90;
inline constexpr int kEPROTOTYPE = 91;
inline constexpr int kENOPROTOOPT = 92;
inline constexpr int kEPROTONOSUPPORT = 93;
inline constexpr int kESOCKTNOSUPPORT = 94;
inline constexpr int kEOPNOTSUPP = 95;
inline constexpr int kEPFNOSUPPORT = 96;
inline constexpr int kEAFNOSUPPORT = 97;
inline constexpr int kEADDRINUSE = 98;
inline constexpr int kEADDRNOTAVAIL = 99;
inline constexpr int kENETDOWN = 100;
inline constexpr int kENETUNREACH = 101;
inline constexpr int kENETRESET = 102;
inline constexpr int kECONNABORTED = 103;
inline constexpr int kECONNRESET = 104;
inline constexpr int kENOBUFS = 105;
inline constexpr int kEISCONN = 106;
inline constexpr int kENOTCONN = 107;
inline constexpr int kESHUTDOWN = 108;
inline constexpr int kETOOMANYREFS = 109;
inline constexpr int kETIMEDOUT = 110;
inline constexpr int kECONNREFUSED = 111;
inline constexpr int kEHOSTDOWN = 112;
inline constexpr int kEHOSTUNREACH = 113;
inline constexpr int kEALREADY = 114;
inline constexpr int kEINPROGRESS = 115;
inline constexpr int kESTALE = 116;
inline constexpr int kECANCELED = 125;
inline constexpr int kENOTSUP = ftl::sys::kEOPNOTSUPP;
inline constexpr int kEDEADLOCK = ftl::sys::kEDEADLK;
inline constexpr int kEDQUOT = 122;
inline constexpr int kEOWNERDEAD = 130;
inline constexpr int kENOTRECOVERABLE = 131;
#elif defined(__EMSCRIPTEN__)
// Freestanding Emscripten fallback: WASI libc base values (1..76) plus the
// Emscripten-only codes above the WASI range (100+).
inline constexpr int kEPERM = 63;
inline constexpr int kENOENT = 44;
inline constexpr int kESRCH = 71;
inline constexpr int kEINTR = 27;
inline constexpr int kEIO = 29;
inline constexpr int kENXIO = 60;
inline constexpr int kE2BIG = 1;
inline constexpr int kENOEXEC = 45;
inline constexpr int kEBADF = 8;
inline constexpr int kECHILD = 12;
inline constexpr int kEAGAIN = 6;
inline constexpr int kEWOULDBLOCK = 6;
inline constexpr int kENOMEM = 48;
inline constexpr int kEACCES = 2;
inline constexpr int kEFAULT = 21;
inline constexpr int kEBUSY = 10;
inline constexpr int kEEXIST = 20;
inline constexpr int kEXDEV = 75;
inline constexpr int kENODEV = 43;
inline constexpr int kENOTDIR = 54;
inline constexpr int kEISDIR = 31;
inline constexpr int kEINVAL = 28;
inline constexpr int kENFILE = 41;
inline constexpr int kEMFILE = 33;
inline constexpr int kENOTTY = 59;
inline constexpr int kETXTBSY = 74;
inline constexpr int kEFBIG = 22;
inline constexpr int kENOSPC = 51;
inline constexpr int kESPIPE = 70;
inline constexpr int kEROFS = 69;
inline constexpr int kEMLINK = 34;
inline constexpr int kEPIPE = 64;
inline constexpr int kEDOM = 18;
inline constexpr int kERANGE = 68;
inline constexpr int kEDEADLK = 16;
inline constexpr int kENAMETOOLONG = 37;
inline constexpr int kENOLCK = 46;
inline constexpr int kENOSYS = 52;
inline constexpr int kENOTEMPTY = 55;
inline constexpr int kELOOP = 32;
inline constexpr int kENOMSG = 49;
inline constexpr int kENODATA = 116;
inline constexpr int kETIME = 117;
inline constexpr int kEBADMSG = 9;
inline constexpr int kEOVERFLOW = 61;
inline constexpr int kEILSEQ = 25;
inline constexpr int kENOTSOCK = 57;
inline constexpr int kEDESTADDRREQ = 17;
inline constexpr int kEMSGSIZE = 35;
inline constexpr int kEPROTOTYPE = 67;
inline constexpr int kENOPROTOOPT = 50;
inline constexpr int kEPROTONOSUPPORT = 66;
inline constexpr int kESOCKTNOSUPPORT = 137;
inline constexpr int kEOPNOTSUPP = 138;
inline constexpr int kEPFNOSUPPORT = 139;
inline constexpr int kEAFNOSUPPORT = 5;
inline constexpr int kEADDRINUSE = 3;
inline constexpr int kEADDRNOTAVAIL = 4;
inline constexpr int kENETDOWN = 38;
inline constexpr int kENETUNREACH = 40;
inline constexpr int kENETRESET = 39;
inline constexpr int kECONNABORTED = 13;
inline constexpr int kECONNRESET = 15;
inline constexpr int kENOBUFS = 42;
inline constexpr int kEISCONN = 30;
inline constexpr int kENOTCONN = 53;
inline constexpr int kESHUTDOWN = 140;
inline constexpr int kETOOMANYREFS = 141;
inline constexpr int kETIMEDOUT = 73;
inline constexpr int kECONNREFUSED = 14;
inline constexpr int kEHOSTDOWN = 142;
inline constexpr int kEHOSTUNREACH = 23;
inline constexpr int kEALREADY = 7;
inline constexpr int kEINPROGRESS = 26;
inline constexpr int kESTALE = 72;
inline constexpr int kECANCELED = 11;
inline constexpr int kENOTSUP = ftl::sys::kEOPNOTSUPP;
inline constexpr int kEDEADLOCK = ftl::sys::kEDEADLK;
inline constexpr int kEDQUOT = 19;
inline constexpr int kEOWNERDEAD = 62;
inline constexpr int kENOTRECOVERABLE = 56;
#elif defined(__WASI__) || defined(__wasi__) || defined(__wasip1__)
// Freestanding WASI-libc fallback: base errno values 1..76. Codes without a
// WASI equivalent (ENODATA/ETIME and legacy socket errors) fall back to -1.
inline constexpr int kEPERM = 63;
inline constexpr int kENOENT = 44;
inline constexpr int kESRCH = 71;
inline constexpr int kEINTR = 27;
inline constexpr int kEIO = 29;
inline constexpr int kENXIO = 60;
inline constexpr int kE2BIG = 1;
inline constexpr int kENOEXEC = 45;
inline constexpr int kEBADF = 8;
inline constexpr int kECHILD = 12;
inline constexpr int kEAGAIN = 6;
inline constexpr int kEWOULDBLOCK = 6;
inline constexpr int kENOMEM = 48;
inline constexpr int kEACCES = 2;
inline constexpr int kEFAULT = 21;
inline constexpr int kEBUSY = 10;
inline constexpr int kEEXIST = 20;
inline constexpr int kEXDEV = 75;
inline constexpr int kENODEV = 43;
inline constexpr int kENOTDIR = 54;
inline constexpr int kEISDIR = 31;
inline constexpr int kEINVAL = 28;
inline constexpr int kENFILE = 41;
inline constexpr int kEMFILE = 33;
inline constexpr int kENOTTY = 59;
inline constexpr int kETXTBSY = 74;
inline constexpr int kEFBIG = 22;
inline constexpr int kENOSPC = 51;
inline constexpr int kESPIPE = 70;
inline constexpr int kEROFS = 69;
inline constexpr int kEMLINK = 34;
inline constexpr int kEPIPE = 64;
inline constexpr int kEDOM = 18;
inline constexpr int kERANGE = 68;
inline constexpr int kEDEADLK = 16;
inline constexpr int kENAMETOOLONG = 37;
inline constexpr int kENOLCK = 46;
inline constexpr int kENOSYS = 52;
inline constexpr int kENOTEMPTY = 55;
inline constexpr int kELOOP = 32;
inline constexpr int kENOMSG = 49;
inline constexpr int kENODATA = -1;
inline constexpr int kETIME = -1;
inline constexpr int kEBADMSG = 9;
inline constexpr int kEOVERFLOW = 61;
inline constexpr int kEILSEQ = 25;
inline constexpr int kENOTSOCK = 57;
inline constexpr int kEDESTADDRREQ = 17;
inline constexpr int kEMSGSIZE = 35;
inline constexpr int kEPROTOTYPE = 67;
inline constexpr int kENOPROTOOPT = 50;
inline constexpr int kEPROTONOSUPPORT = 66;
inline constexpr int kESOCKTNOSUPPORT = -1;
inline constexpr int kEOPNOTSUPP = 58;
inline constexpr int kEPFNOSUPPORT = -1;
inline constexpr int kEAFNOSUPPORT = 5;
inline constexpr int kEADDRINUSE = 3;
inline constexpr int kEADDRNOTAVAIL = 4;
inline constexpr int kENETDOWN = 38;
inline constexpr int kENETUNREACH = 40;
inline constexpr int kENETRESET = 39;
inline constexpr int kECONNABORTED = 13;
inline constexpr int kECONNRESET = 15;
inline constexpr int kENOBUFS = 42;
inline constexpr int kEISCONN = 30;
inline constexpr int kENOTCONN = 53;
inline constexpr int kESHUTDOWN = -1;
inline constexpr int kETOOMANYREFS = -1;
inline constexpr int kETIMEDOUT = 73;
inline constexpr int kECONNREFUSED = 14;
inline constexpr int kEHOSTDOWN = -1;
inline constexpr int kEHOSTUNREACH = 23;
inline constexpr int kEALREADY = 7;
inline constexpr int kEINPROGRESS = 26;
inline constexpr int kESTALE = 72;
inline constexpr int kECANCELED = 11;
inline constexpr int kENOTSUP = ftl::sys::kEOPNOTSUPP;
inline constexpr int kEDEADLOCK = ftl::sys::kEDEADLK;
inline constexpr int kEDQUOT = 19;
inline constexpr int kEOWNERDEAD = 62;
inline constexpr int kENOTRECOVERABLE = 56;
#elif !defined(_WIN32) && (defined(__APPLE__) || defined(__FreeBSD__) || \
    defined(__DragonFly__) || defined(__NetBSD__) || defined(__OpenBSD__))
// Freestanding BSD/Darwin fallback (no <errno.h>): shared POSIX/BSD
// numbers below, with platform-specific extended values after them.
inline constexpr int kEPERM = 1;
inline constexpr int kENOENT = 2;
inline constexpr int kESRCH = 3;
inline constexpr int kEINTR = 4;
inline constexpr int kEIO = 5;
inline constexpr int kENXIO = 6;
inline constexpr int kE2BIG = 7;
inline constexpr int kENOEXEC = 8;
inline constexpr int kEBADF = 9;
inline constexpr int kECHILD = 10;
inline constexpr int kEAGAIN = 35;
inline constexpr int kEWOULDBLOCK = 35;
inline constexpr int kENOMEM = 12;
inline constexpr int kEACCES = 13;
inline constexpr int kEFAULT = 14;
inline constexpr int kEBUSY = 16;
inline constexpr int kEEXIST = 17;
inline constexpr int kEXDEV = 18;
inline constexpr int kENODEV = 19;
inline constexpr int kENOTDIR = 20;
inline constexpr int kEISDIR = 21;
inline constexpr int kEINVAL = 22;
inline constexpr int kENFILE = 23;
inline constexpr int kEMFILE = 24;
inline constexpr int kENOTTY = 25;
inline constexpr int kETXTBSY = 26;
inline constexpr int kEFBIG = 27;
inline constexpr int kENOSPC = 28;
inline constexpr int kESPIPE = 29;
inline constexpr int kEROFS = 30;
inline constexpr int kEMLINK = 31;
inline constexpr int kEPIPE = 32;
inline constexpr int kEDOM = 33;
inline constexpr int kERANGE = 34;
inline constexpr int kEDEADLK = 11;
inline constexpr int kENAMETOOLONG = 63;
inline constexpr int kENOLCK = 77;
inline constexpr int kENOSYS = 78;
inline constexpr int kENOTEMPTY = 66;
inline constexpr int kELOOP = 62;
inline constexpr int kENOTSOCK = 38;
inline constexpr int kEDESTADDRREQ = 39;
inline constexpr int kEMSGSIZE = 40;
inline constexpr int kEPROTOTYPE = 41;
inline constexpr int kENOPROTOOPT = 42;
inline constexpr int kEPROTONOSUPPORT = 43;
inline constexpr int kESOCKTNOSUPPORT = 44;
inline constexpr int kEPFNOSUPPORT = 46;
inline constexpr int kEAFNOSUPPORT = 47;
inline constexpr int kEADDRINUSE = 48;
inline constexpr int kEADDRNOTAVAIL = 49;
inline constexpr int kENETDOWN = 50;
inline constexpr int kENETUNREACH = 51;
inline constexpr int kENETRESET = 52;
inline constexpr int kECONNABORTED = 53;
inline constexpr int kECONNRESET = 54;
inline constexpr int kENOBUFS = 55;
inline constexpr int kEISCONN = 56;
inline constexpr int kENOTCONN = 57;
inline constexpr int kESHUTDOWN = 58;
inline constexpr int kETOOMANYREFS = 59;
inline constexpr int kETIMEDOUT = 60;
inline constexpr int kECONNREFUSED = 61;
inline constexpr int kEHOSTDOWN = 64;
inline constexpr int kEHOSTUNREACH = 65;
inline constexpr int kEALREADY = 37;
inline constexpr int kEINPROGRESS = 36;
inline constexpr int kESTALE = 70;
inline constexpr int kEDEADLOCK = ftl::sys::kEDEADLK;
inline constexpr int kEDQUOT = 69;
#if defined(__APPLE__)
// Darwin/macOS extended errno values.
inline constexpr int kENOMSG = 91;
inline constexpr int kENODATA = 96;
inline constexpr int kETIME = 101;
inline constexpr int kEBADMSG = 94;
inline constexpr int kEOVERFLOW = 84;
inline constexpr int kEILSEQ = 92;
inline constexpr int kEOPNOTSUPP = 102;
inline constexpr int kENOTSUP = 45;
inline constexpr int kECANCELED = 89;
inline constexpr int kEOWNERDEAD = 105;
inline constexpr int kENOTRECOVERABLE = 104;
#elif defined(__FreeBSD__)
// FreeBSD extended errno values.
inline constexpr int kENOMSG = 83;
inline constexpr int kENODATA = -1;
inline constexpr int kETIME = -1;
inline constexpr int kEBADMSG = 89;
inline constexpr int kEOVERFLOW = 84;
inline constexpr int kEILSEQ = 86;
inline constexpr int kEOPNOTSUPP = 45;
inline constexpr int kENOTSUP = 45;
inline constexpr int kECANCELED = 85;
inline constexpr int kEOWNERDEAD = 96;
inline constexpr int kENOTRECOVERABLE = 95;
#elif defined(__DragonFly__)
// DragonFly BSD extended errno values.
inline constexpr int kENOMSG = 83;
inline constexpr int kENODATA = -1;
inline constexpr int kETIME = -1;
inline constexpr int kEBADMSG = 89;
inline constexpr int kEOVERFLOW = 84;
inline constexpr int kEILSEQ = 86;
inline constexpr int kEOPNOTSUPP = 45;
inline constexpr int kENOTSUP = 45;
inline constexpr int kECANCELED = 85;
inline constexpr int kEOWNERDEAD = 95;
inline constexpr int kENOTRECOVERABLE = 94;
#elif defined(__NetBSD__)
// NetBSD extended errno values.
inline constexpr int kENOMSG = 83;
inline constexpr int kENODATA = 89;
inline constexpr int kETIME = 92;
inline constexpr int kEBADMSG = 88;
inline constexpr int kEOVERFLOW = 84;
inline constexpr int kEILSEQ = 85;
inline constexpr int kEOPNOTSUPP = 45;
inline constexpr int kENOTSUP = 86;
inline constexpr int kECANCELED = 87;
inline constexpr int kEOWNERDEAD = 97;
inline constexpr int kENOTRECOVERABLE = 98;
#else
// OpenBSD extended errno values.
inline constexpr int kENOMSG = 90;
inline constexpr int kENODATA = -1;
inline constexpr int kETIME = -1;
inline constexpr int kEBADMSG = 92;
inline constexpr int kEOVERFLOW = 87;
inline constexpr int kEILSEQ = 84;
inline constexpr int kEOPNOTSUPP = 45;
inline constexpr int kENOTSUP = 91;
inline constexpr int kECANCELED = 88;
inline constexpr int kEOWNERDEAD = 94;
inline constexpr int kENOTRECOVERABLE = 93;
#endif
#elif !defined(_WIN32)
// Unknown non-Windows freestanding fallback: Linux/musl-like values.
inline constexpr int kEPERM = 1;
inline constexpr int kENOENT = 2;
inline constexpr int kESRCH = 3;
inline constexpr int kEINTR = 4;
inline constexpr int kEIO = 5;
inline constexpr int kENXIO = 6;
inline constexpr int kE2BIG = 7;
inline constexpr int kENOEXEC = 8;
inline constexpr int kEBADF = 9;
inline constexpr int kECHILD = 10;
inline constexpr int kEAGAIN = 11;
inline constexpr int kEWOULDBLOCK = 11;
inline constexpr int kENOMEM = 12;
inline constexpr int kEACCES = 13;
inline constexpr int kEFAULT = 14;
inline constexpr int kEBUSY = 16;
inline constexpr int kEEXIST = 17;
inline constexpr int kEXDEV = 18;
inline constexpr int kENODEV = 19;
inline constexpr int kENOTDIR = 20;
inline constexpr int kEISDIR = 21;
inline constexpr int kEINVAL = 22;
inline constexpr int kENFILE = 23;
inline constexpr int kEMFILE = 24;
inline constexpr int kENOTTY = 25;
inline constexpr int kETXTBSY = 26;
inline constexpr int kEFBIG = 27;
inline constexpr int kENOSPC = 28;
inline constexpr int kESPIPE = 29;
inline constexpr int kEROFS = 30;
inline constexpr int kEMLINK = 31;
inline constexpr int kEPIPE = 32;
inline constexpr int kEDOM = 33;
inline constexpr int kERANGE = 34;
inline constexpr int kEDEADLK = 35;
inline constexpr int kENAMETOOLONG = 36;
inline constexpr int kENOLCK = 37;
inline constexpr int kENOSYS = 38;
inline constexpr int kENOTEMPTY = 39;
inline constexpr int kELOOP = 40;
inline constexpr int kENOMSG = 42;
inline constexpr int kENODATA = 61;
inline constexpr int kETIME = 62;
inline constexpr int kEBADMSG = 74;
inline constexpr int kEOVERFLOW = 75;
inline constexpr int kEILSEQ = 84;
inline constexpr int kENOTSOCK = 88;
inline constexpr int kEDESTADDRREQ = 89;
inline constexpr int kEMSGSIZE = 90;
inline constexpr int kEPROTOTYPE = 91;
inline constexpr int kENOPROTOOPT = 92;
inline constexpr int kEPROTONOSUPPORT = 93;
inline constexpr int kESOCKTNOSUPPORT = 94;
inline constexpr int kEOPNOTSUPP = 95;
inline constexpr int kEPFNOSUPPORT = 96;
inline constexpr int kEAFNOSUPPORT = 97;
inline constexpr int kEADDRINUSE = 98;
inline constexpr int kEADDRNOTAVAIL = 99;
inline constexpr int kENETDOWN = 100;
inline constexpr int kENETUNREACH = 101;
inline constexpr int kENETRESET = 102;
inline constexpr int kECONNABORTED = 103;
inline constexpr int kECONNRESET = 104;
inline constexpr int kENOBUFS = 105;
inline constexpr int kEISCONN = 106;
inline constexpr int kENOTCONN = 107;
inline constexpr int kESHUTDOWN = 108;
inline constexpr int kETOOMANYREFS = 109;
inline constexpr int kETIMEDOUT = 110;
inline constexpr int kECONNREFUSED = 111;
inline constexpr int kEHOSTDOWN = 112;
inline constexpr int kEHOSTUNREACH = 113;
inline constexpr int kEALREADY = 114;
inline constexpr int kEINPROGRESS = 115;
inline constexpr int kESTALE = 116;
inline constexpr int kECANCELED = 125;
inline constexpr int kENOTSUP = ftl::sys::kEOPNOTSUPP;
inline constexpr int kEDEADLOCK = ftl::sys::kEDEADLK;
inline constexpr int kEDQUOT = 122;
inline constexpr int kEOWNERDEAD = 130;
inline constexpr int kENOTRECOVERABLE = 131;
#endif

#if defined(__linux__) && !defined(_WIN32)
static_assert(kEAGAIN == 11 && kEWOULDBLOCK == 11 && kEINPROGRESS == 115 &&
              kECONNREFUSED == 111 && kEADDRINUSE == 98 &&
              kETIMEDOUT == 110 && kENOTEMPTY == 39 && kEOPNOTSUPP == 95 &&
              kEDEADLK == 35,
              "Linux errno ABI mismatch");
#elif defined(__APPLE__) && !defined(_WIN32)
static_assert(kEAGAIN == 35 && kEWOULDBLOCK == 35 && kEINPROGRESS == 36 &&
              kECONNREFUSED == 61 && kEADDRINUSE == 48 &&
              kETIMEDOUT == 60 && kENOTEMPTY == 66 && kENOTSUP == 45 &&
              (kEOPNOTSUPP == 45 || kEOPNOTSUPP == 102) && kEDEADLK == 11,
              "Darwin errno ABI mismatch");
#elif defined(__EMSCRIPTEN__) && !defined(_WIN32)
static_assert(kEAGAIN == 6 && kEWOULDBLOCK == 6 && kEDEADLK == 16 &&
              kEDEADLOCK == 16 && kENOTEMPTY == 55 && kENOTSOCK == 57 &&
              kEOPNOTSUPP == 138 && kENOTSUP == 138 &&
              kEADDRINUSE == 3 && kETIMEDOUT == 73 &&
              kECONNREFUSED == 14 && kEINPROGRESS == 26 &&
              kENODATA == 116 && kETIME == 117 &&
              kESOCKTNOSUPPORT == 137 && kEPFNOSUPPORT == 139 &&
              kESHUTDOWN == 140 && kETOOMANYREFS == 141 &&
              kEHOSTDOWN == 142 && kEDQUOT == 19 &&
              kECANCELED == 11 && kEOWNERDEAD == 62 &&
              kENOTRECOVERABLE == 56,
              "Emscripten errno ABI mismatch");
#elif (defined(__WASI__) || defined(__wasi__) || defined(__wasip1__)) && \
    !defined(_WIN32)
static_assert(kEAGAIN == 6 && kEWOULDBLOCK == 6 && kEDEADLK == 16 &&
              kEDEADLOCK == 16 && kENOTEMPTY == 55 && kENOTSOCK == 57 &&
              kEOPNOTSUPP == 58 && kENOTSUP == 58 &&
              kEADDRINUSE == 3 && kETIMEDOUT == 73 &&
              kECONNREFUSED == 14 && kEINPROGRESS == 26 &&
              kENODATA == -1 && kETIME == -1 &&
              kESOCKTNOSUPPORT == -1 && kEPFNOSUPPORT == -1 &&
              kESHUTDOWN == -1 && kETOOMANYREFS == -1 &&
              kEHOSTDOWN == -1 && kEDQUOT == 19 &&
              kECANCELED == 11 && kEOWNERDEAD == 62 &&
              kENOTRECOVERABLE == 56,
              "WASI errno ABI mismatch");
#elif defined(__FreeBSD__) && !defined(_WIN32)
static_assert(kEAGAIN == 35 && kEWOULDBLOCK == 35 && kEINPROGRESS == 36 &&
              kECONNREFUSED == 61 && kEADDRINUSE == 48 &&
              kETIMEDOUT == 60 && kENOTEMPTY == 66 && kENOTSUP == 45 &&
              kEOPNOTSUPP == 45 && kEDEADLK == 11 && kENOMSG == 83 &&
              kEOVERFLOW == 84 && kECANCELED == 85 && kEILSEQ == 86 &&
              kEBADMSG == 89 && kENOTRECOVERABLE == 95 && kEOWNERDEAD == 96,
              "FreeBSD errno ABI mismatch");
#elif defined(__DragonFly__) && !defined(_WIN32)
static_assert(kEAGAIN == 35 && kEWOULDBLOCK == 35 && kEINPROGRESS == 36 &&
              kECONNREFUSED == 61 && kEADDRINUSE == 48 &&
              kETIMEDOUT == 60 && kENOTEMPTY == 66 && kENOTSUP == 45 &&
              kEOPNOTSUPP == 45 && kEDEADLK == 11 && kENOMSG == 83 &&
              kEOVERFLOW == 84 && kECANCELED == 85 && kEILSEQ == 86 &&
              kEBADMSG == 89 && kENOTRECOVERABLE == 94 && kEOWNERDEAD == 95,
              "DragonFly BSD errno ABI mismatch");
#elif defined(__NetBSD__) && !defined(_WIN32)
static_assert(kEAGAIN == 35 && kEWOULDBLOCK == 35 && kEINPROGRESS == 36 &&
              kECONNREFUSED == 61 && kEADDRINUSE == 48 &&
              kETIMEDOUT == 60 && kENOTEMPTY == 66 && kENOTSUP == 86 &&
              kEOPNOTSUPP == 45 && kEDEADLK == 11 && kENOMSG == 83 &&
              kEOVERFLOW == 84 && kEILSEQ == 85 && kECANCELED == 87 &&
              kEBADMSG == 88 && kENODATA == 89 && kETIME == 92 &&
              kEOWNERDEAD == 97 && kENOTRECOVERABLE == 98,
              "NetBSD errno ABI mismatch");
#elif defined(__OpenBSD__) && !defined(_WIN32)
static_assert(kEAGAIN == 35 && kEWOULDBLOCK == 35 && kEINPROGRESS == 36 &&
              kECONNREFUSED == 61 && kEADDRINUSE == 48 &&
              kETIMEDOUT == 60 && kENOTEMPTY == 66 && kENOTSUP == 91 &&
              kEOPNOTSUPP == 45 && kEDEADLK == 11 && kEOVERFLOW == 87 &&
              kEILSEQ == 84 && kECANCELED == 88 && kENOMSG == 90 &&
              kEBADMSG == 92 && kENOTRECOVERABLE == 93 && kEOWNERDEAD == 94,
              "OpenBSD errno ABI mismatch");
#endif

#if !defined(_WIN32)
// Redirect hosted <errno.h> macros onto the kE* constants so qualified
// ftl::sys::E* names survive macro expansion (see the Windows note below).
#undef EPERM
#undef ENOENT
#undef ESRCH
#undef EINTR
#undef EIO
#undef ENXIO
#undef E2BIG
#undef ENOEXEC
#undef EBADF
#undef ECHILD
#undef EAGAIN
#undef EWOULDBLOCK
#undef ENOMEM
#undef EACCES
#undef EFAULT
#undef EBUSY
#undef EEXIST
#undef EXDEV
#undef ENODEV
#undef ENOTDIR
#undef EISDIR
#undef EINVAL
#undef ENFILE
#undef EMFILE
#undef ENOTTY
#undef ETXTBSY
#undef EFBIG
#undef ENOSPC
#undef ESPIPE
#undef EROFS
#undef EMLINK
#undef EPIPE
#undef EDOM
#undef ERANGE
#undef EDEADLK
#undef ENAMETOOLONG
#undef ENOLCK
#undef ENOSYS
#undef ENOTEMPTY
#undef ELOOP
#undef ENOMSG
#undef ENODATA
#undef ETIME
#undef EBADMSG
#undef EOVERFLOW
#undef EILSEQ
#undef ENOTSOCK
#undef EDESTADDRREQ
#undef EMSGSIZE
#undef EPROTOTYPE
#undef ENOPROTOOPT
#undef EPROTONOSUPPORT
#undef ESOCKTNOSUPPORT
#undef EOPNOTSUPP
#undef EPFNOSUPPORT
#undef EAFNOSUPPORT
#undef EADDRINUSE
#undef EADDRNOTAVAIL
#undef ENETDOWN
#undef ENETUNREACH
#undef ENETRESET
#undef ECONNABORTED
#undef ECONNRESET
#undef ENOBUFS
#undef EISCONN
#undef ENOTCONN
#undef ESHUTDOWN
#undef ETOOMANYREFS
#undef ETIMEDOUT
#undef ECONNREFUSED
#undef EHOSTDOWN
#undef EHOSTUNREACH
#undef EALREADY
#undef EINPROGRESS
#undef ESTALE
#undef ECANCELED
#undef ENOTSUP
#undef EDEADLOCK
#undef EDQUOT
#undef EOWNERDEAD
#undef ENOTRECOVERABLE
#define EPERM kEPERM
#define ENOENT kENOENT
#define ESRCH kESRCH
#define EINTR kEINTR
#define EIO kEIO
#define ENXIO kENXIO
#define E2BIG kE2BIG
#define ENOEXEC kENOEXEC
#define EBADF kEBADF
#define ECHILD kECHILD
#define EAGAIN kEAGAIN
#define EWOULDBLOCK kEWOULDBLOCK
#define ENOMEM kENOMEM
#define EACCES kEACCES
#define EFAULT kEFAULT
#define EBUSY kEBUSY
#define EEXIST kEEXIST
#define EXDEV kEXDEV
#define ENODEV kENODEV
#define ENOTDIR kENOTDIR
#define EISDIR kEISDIR
#define EINVAL kEINVAL
#define ENFILE kENFILE
#define EMFILE kEMFILE
#define ENOTTY kENOTTY
#define ETXTBSY kETXTBSY
#define EFBIG kEFBIG
#define ENOSPC kENOSPC
#define ESPIPE kESPIPE
#define EROFS kEROFS
#define EMLINK kEMLINK
#define EPIPE kEPIPE
#define EDOM kEDOM
#define ERANGE kERANGE
#define EDEADLK kEDEADLK
#define ENAMETOOLONG kENAMETOOLONG
#define ENOLCK kENOLCK
#define ENOSYS kENOSYS
#define ENOTEMPTY kENOTEMPTY
#define ELOOP kELOOP
#define ENOMSG kENOMSG
#define ENODATA kENODATA
#define ETIME kETIME
#define EBADMSG kEBADMSG
#define EOVERFLOW kEOVERFLOW
#define EILSEQ kEILSEQ
#define ENOTSOCK kENOTSOCK
#define EDESTADDRREQ kEDESTADDRREQ
#define EMSGSIZE kEMSGSIZE
#define EPROTOTYPE kEPROTOTYPE
#define ENOPROTOOPT kENOPROTOOPT
#define EPROTONOSUPPORT kEPROTONOSUPPORT
#define ESOCKTNOSUPPORT kESOCKTNOSUPPORT
#define EOPNOTSUPP kEOPNOTSUPP
#define EPFNOSUPPORT kEPFNOSUPPORT
#define EAFNOSUPPORT kEAFNOSUPPORT
#define EADDRINUSE kEADDRINUSE
#define EADDRNOTAVAIL kEADDRNOTAVAIL
#define ENETDOWN kENETDOWN
#define ENETUNREACH kENETUNREACH
#define ENETRESET kENETRESET
#define ECONNABORTED kECONNABORTED
#define ECONNRESET kECONNRESET
#define ENOBUFS kENOBUFS
#define EISCONN kEISCONN
#define ENOTCONN kENOTCONN
#define ESHUTDOWN kESHUTDOWN
#define ETOOMANYREFS kETOOMANYREFS
#define ETIMEDOUT kETIMEDOUT
#define ECONNREFUSED kECONNREFUSED
#define EHOSTDOWN kEHOSTDOWN
#define EHOSTUNREACH kEHOSTUNREACH
#define EALREADY kEALREADY
#define EINPROGRESS kEINPROGRESS
#define ESTALE kESTALE
#define ECANCELED kECANCELED
#define ENOTSUP kENOTSUP
#define EDEADLOCK kEDEADLOCK
#define EDQUOT kEDQUOT
#define EOWNERDEAD kEOWNERDEAD
#define ENOTRECOVERABLE kENOTRECOVERABLE

#endif

inline constexpr int ProtNone = 0;
inline constexpr int ProtRead = 1;
inline constexpr int ProtWrite = 2;
inline constexpr int ProtExec = 4;
inline constexpr int MapShared = 1;
inline constexpr int MapPrivate = 2;
inline constexpr int MapFixed = 0x10;
inline constexpr int MapAnonymous = 0x20;
inline constexpr int MapNoReserve = 0x4000;
inline constexpr int MapPopulate = 0x8000;
inline constexpr int AdvNormal = 0;
inline constexpr int AdvRandom = 1;
inline constexpr int AdvSequential = 2;
inline constexpr int AdvWillNeed = 3;
inline constexpr int AdvDontNeed = 4;
inline constexpr int AdvFree = 8;
inline constexpr int FutexWait = 0;
inline constexpr int FutexWake = 1;
inline constexpr int FutexWaitPrivate = 128;
inline constexpr int FutexWakePrivate = 129;
inline constexpr int FutexPrivateFlag = 128;
inline constexpr int ClockRealtime = 0;
#if defined(__APPLE__)
inline constexpr int ClockMonotonic = 6;
#elif defined(__FreeBSD__) || defined(__DragonFly__)
inline constexpr int ClockMonotonic = 4;
#elif defined(__NetBSD__) || defined(__OpenBSD__)
inline constexpr int ClockMonotonic = 3;
#else
inline constexpr int ClockMonotonic = 1;
#endif
inline constexpr int ClockBootTime = 7;
inline constexpr int OpenReadOnly = 0;
inline constexpr int OpenWriteOnly = 1;
inline constexpr int OpenReadWrite = 2;
inline constexpr int OpenCreate = 0x40;
inline constexpr int OpenTruncate = 0x200;
inline constexpr int OpenAppend = 0x400;
inline constexpr int OpenCloseOnExec = 0x80000;
inline constexpr int AtFdcwd = -100;
#if defined(_WIN32)
// Values follow the Windows CRT errno table (mingw errno.h / MSVC errno.h).
// Constants are prefixed kE* so the errno macros can be redirected onto them
// after the namespace closes: a bare E* macro expands to the global alias and
// ftl::sys::E* expands to ftl::sys::kE*. <windows.h> pulls <errno.h> in, so
// the macros are always present here and would otherwise shadow the qualified
// names (ftl::sys::ENOENT -> ftl::sys::2).
inline constexpr int kEPERM = 1;
inline constexpr int kENOENT = 2;
inline constexpr int kESRCH = 3;
inline constexpr int kEINTR = 4;
inline constexpr int kEIO = 5;
inline constexpr int kENXIO = 6;
inline constexpr int kE2BIG = 7;
inline constexpr int kENOEXEC = 8;
inline constexpr int kEBADF = 9;
inline constexpr int kECHILD = 10;
inline constexpr int kEAGAIN = 11;
inline constexpr int kENOMEM = 12;
inline constexpr int kEACCES = 13;
inline constexpr int kEFAULT = 14;
inline constexpr int kEBUSY = 16;
inline constexpr int kEEXIST = 17;
inline constexpr int kEXDEV = 18;
inline constexpr int kENODEV = 19;
inline constexpr int kENOTDIR = 20;
inline constexpr int kEISDIR = 21;
inline constexpr int kENFILE = 23;
inline constexpr int kEMFILE = 24;
inline constexpr int kENOTTY = 25;
inline constexpr int kEFBIG = 27;
inline constexpr int kENOSPC = 28;
inline constexpr int kESPIPE = 29;
inline constexpr int kEROFS = 30;
inline constexpr int kEMLINK = 31;
inline constexpr int kEPIPE = 32;
inline constexpr int kEDOM = 33;
inline constexpr int kERANGE = 34;
inline constexpr int kEDEADLK = 36;
inline constexpr int kENAMETOOLONG = 38;
inline constexpr int kENOLCK = 39;
inline constexpr int kENOSYS = 40;
inline constexpr int kENOTEMPTY = 41;
inline constexpr int kEINVAL = 22;
inline constexpr int kEILSEQ = 42;
inline constexpr int kEDEADLOCK = 36;
inline constexpr int kEWOULDBLOCK = 140;
inline constexpr int kENOTSUP = 129;
inline constexpr int kEOPNOTSUPP = 130;
inline constexpr int kEDQUOT = 122;
inline constexpr int kEPROTONOSUPPORT = 135;
inline constexpr int kEADDRINUSE = 100;
inline constexpr int kEADDRNOTAVAIL = 101;
inline constexpr int kEAFNOSUPPORT = 102;
inline constexpr int kEALREADY = 103;
inline constexpr int kECONNREFUSED = 107;
inline constexpr int kECONNRESET = 108;
inline constexpr int kECONNABORTED = 106;
inline constexpr int kEISCONN = 113;
inline constexpr int kEDESTADDRREQ = 109;
inline constexpr int kEMSGSIZE = 115;
inline constexpr int kENETUNREACH = 118;
inline constexpr int kENOTCONN = 126;
inline constexpr int kENOTSOCK = 128;
inline constexpr int kEHOSTUNREACH = 110;
inline constexpr int kEINPROGRESS = 112;
inline constexpr int kELOOP = 114;
inline constexpr int kETIMEDOUT = 138;
inline constexpr int kETXTBSY = 139;
inline constexpr int kEOVERFLOW = 132;

// Redirect the <errno.h> macros (pulled in by <windows.h>) onto the constants
// above. Bare E* expands to the kE* name; the qualified ftl::sys::E* expands
// to ftl::sys::kE*. Values match the Windows CRT table, so libstdc++/MSVC
// headers parsing errno comparisons after this point keep working through the
// redirected macros. The global aliases for bare uses are declared after the
// namespace closes.
#undef EPERM
#undef ENOENT
#undef ESRCH
#undef EINTR
#undef EIO
#undef ENXIO
#undef E2BIG
#undef ENOEXEC
#undef EBADF
#undef ECHILD
#undef EAGAIN
#undef ENOMEM
#undef EACCES
#undef EFAULT
#undef EBUSY
#undef EEXIST
#undef EXDEV
#undef ENODEV
#undef ENOTDIR
#undef EISDIR
#undef ENFILE
#undef EMFILE
#undef ENOTTY
#undef EFBIG
#undef ENOSPC
#undef ESPIPE
#undef EROFS
#undef EMLINK
#undef EPIPE
#undef EDOM
#undef ERANGE
#undef EDEADLK
#undef ENAMETOOLONG
#undef ENOLCK
#undef ENOSYS
#undef ENOTEMPTY
#undef EINVAL
#undef EILSEQ
#undef EDEADLOCK
#undef EWOULDBLOCK
#undef ENOTSUP
#undef EOPNOTSUPP
#undef EDQUOT
#undef EPROTONOSUPPORT
#undef EADDRINUSE
#undef EADDRNOTAVAIL
#undef EAFNOSUPPORT
#undef EALREADY
#undef ECONNREFUSED
#undef ECONNRESET
#undef ECONNABORTED
#undef EISCONN
#undef EDESTADDRREQ
#undef EMSGSIZE
#undef ENETUNREACH
#undef ENOTCONN
#undef ENOTSOCK
#undef EHOSTUNREACH
#undef EINPROGRESS
#undef ELOOP
#undef ETIMEDOUT
#undef ETXTBSY
#undef EOVERFLOW

#define EPERM kEPERM
#define ENOENT kENOENT
#define ESRCH kESRCH
#define EINTR kEINTR
#define EIO kEIO
#define ENXIO kENXIO
#define E2BIG kE2BIG
#define ENOEXEC kENOEXEC
#define EBADF kEBADF
#define ECHILD kECHILD
#define EAGAIN kEAGAIN
#define ENOMEM kENOMEM
#define EACCES kEACCES
#define EFAULT kEFAULT
#define EBUSY kEBUSY
#define EEXIST kEEXIST
#define EXDEV kEXDEV
#define ENODEV kENODEV
#define ENOTDIR kENOTDIR
#define EISDIR kEISDIR
#define ENFILE kENFILE
#define EMFILE kEMFILE
#define ENOTTY kENOTTY
#define EFBIG kEFBIG
#define ENOSPC kENOSPC
#define ESPIPE kESPIPE
#define EROFS kEROFS
#define EMLINK kEMLINK
#define EPIPE kEPIPE
#define EDOM kEDOM
#define ERANGE kERANGE
#define EDEADLK kEDEADLK
#define ENAMETOOLONG kENAMETOOLONG
#define ENOLCK kENOLCK
#define ENOSYS kENOSYS
#define ENOTEMPTY kENOTEMPTY
#define EINVAL kEINVAL
#define EILSEQ kEILSEQ
#define EDEADLOCK kEDEADLOCK
#define EWOULDBLOCK kEWOULDBLOCK
#define ENOTSUP kENOTSUP
#define EOPNOTSUPP kEOPNOTSUPP
#define EDQUOT kEDQUOT
#define EPROTONOSUPPORT kEPROTONOSUPPORT
#define EADDRINUSE kEADDRINUSE
#define EADDRNOTAVAIL kEADDRNOTAVAIL
#define EAFNOSUPPORT kEAFNOSUPPORT
#define EALREADY kEALREADY
#define ECONNREFUSED kECONNREFUSED
#define ECONNRESET kECONNRESET
#define ECONNABORTED kECONNABORTED
#define EISCONN kEISCONN
#define EDESTADDRREQ kEDESTADDRREQ
#define EMSGSIZE kEMSGSIZE
#define ENETUNREACH kENETUNREACH
#define ENOTCONN kENOTCONN
#define ENOTSOCK kENOTSOCK
#define EHOSTUNREACH kEHOSTUNREACH
#define EINPROGRESS kEINPROGRESS
#define ELOOP kELOOP
#define ETIMEDOUT kETIMEDOUT
#define ETXTBSY kETXTBSY
#define EOVERFLOW kEOVERFLOW
#endif
inline constexpr int ErrRange = ftl::sys::ERANGE;

#if defined(_WIN32)
#  if defined(_MSC_VER) && defined(_MT) && !defined(_DLL)
extern "C" int* _errno(void);
#  else
extern "C" __declspec(dllimport) int* _errno(void);
#  endif
inline int& Errno() noexcept { return *_errno(); }
#else
#  if defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || \
      defined(__OpenBSD__) || defined(__DragonFly__)
extern "C" int* __error() noexcept;
inline int& Errno() noexcept { return *__error(); }
#  elif FTL_SYS_HAS_ERRNO
inline int& Errno() noexcept { return errno; }
#  elif !defined(FTL_SYS_FREESTANDING)
extern "C" int* __errno_location() noexcept;
inline int& Errno() noexcept { return *__errno_location(); }
#  else
inline int& ErrnoStorage() noexcept {
    static int value = 0;
    return value;
}
inline int& Errno() noexcept { return ErrnoStorage(); }
#  endif
#endif

#if defined(FTL_SYS_FREESTANDING)
inline long WriteFd(int, const void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long ReadFd(int, void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long CloseFd(int) noexcept { return -ftl::sys::ENOSYS; }
inline long OpenAt(int, const char*, int, int = 0) noexcept { return -ftl::sys::ENOSYS; }
inline long ClockGettimeRaw(int, Timespec*) noexcept { return -ftl::sys::ENOSYS; }
inline long NanosleepRaw(const Timespec*, Timespec*) noexcept { return -ftl::sys::ENOSYS; }
inline long SchedYieldRaw() noexcept { return -ftl::sys::ENOSYS; }
inline long GetpidRaw() noexcept { return -ftl::sys::ENOSYS; }
inline long GettidRaw() noexcept { return -ftl::sys::ENOSYS; }
inline long IoctlRaw(int, unsigned long, void*) noexcept { return -ftl::sys::ENOSYS; }
inline long FutexRaw(Uint32*, int, Uint32, const Timespec* = nullptr,
                     Uint32* = nullptr, Uint32 = 0) noexcept {
    return -ftl::sys::ENOSYS;
}
inline long MmapRaw(void*, Size, int, int, int, Int64) noexcept { return -ftl::sys::ENOSYS; }
inline long MunmapRaw(void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long MprotectRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long MadviseRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long GetrandomRaw(void*, Size, unsigned int = 0) noexcept { return -ftl::sys::ENOSYS; }
inline bool IsTtyFd(int) noexcept { return false; }
#elif defined(_WIN32)
inline long WriteFd(int fd, const void* data, Size size) noexcept {
    DWORD handleId = 0;
    if (fd == 1) {
        handleId = STD_OUTPUT_HANDLE;
    } else if (fd == 2) {
        handleId = STD_ERROR_HANDLE;
    } else {
        return -ftl::sys::EIO;
    }
    HANDLE handle = GetStdHandle(handleId);
    if (handle == nullptr || handle == INVALID_HANDLE_VALUE) {
        return -ftl::sys::EIO;
    }
    DWORD written = 0;
    const DWORD chunk = size > 0x7FFFFFFFu ? 0x7FFFFFFFu
                                           : static_cast<DWORD>(size);
    if (!WriteFile(handle, data, chunk, &written, nullptr)) {
        return -ftl::sys::EIO;
    }
    return static_cast<long>(written);
}
inline long ReadFd(int, void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long CloseFd(int) noexcept { return -ftl::sys::ENOSYS; }
inline long OpenAt(int, const char*, int, int = 0) noexcept { return -ftl::sys::ENOSYS; }
inline long ClockGettimeRaw(int clockId, Timespec* timestamp) noexcept {
    if (timestamp == nullptr) {
        return -ftl::sys::EINVAL;
    }
    if (clockId == ClockMonotonic || clockId == ClockBootTime) {
        LARGE_INTEGER frequency{};
        LARGE_INTEGER counter{};
        if (::QueryPerformanceFrequency(&frequency) == 0 ||
            frequency.QuadPart <= 0 ||
            ::QueryPerformanceCounter(&counter) == 0) {
            return -ftl::sys::EIO;
        }
        const Uint64 freq = static_cast<Uint64>(frequency.QuadPart);
        const Uint64 ticks = static_cast<Uint64>(counter.QuadPart);
        const Uint64 seconds = ticks / freq;
        const Uint64 remainder = ticks % freq;
        timestamp->Seconds = static_cast<Int64>(seconds);
        timestamp->Nanoseconds = static_cast<Int64>(
            (remainder * 1000000000ull) / freq);
        return 0;
    }
    if (clockId == ClockRealtime) {
        FILETIME fileTime{};
        ::GetSystemTimeAsFileTime(&fileTime);
        ULARGE_INTEGER value{};
        value.LowPart = fileTime.dwLowDateTime;
        value.HighPart = fileTime.dwHighDateTime;
        constexpr Uint64 kWindowsEpochDelta = 116444736000000000ull;
        if (value.QuadPart < kWindowsEpochDelta) {
            timestamp->Seconds = 0;
            timestamp->Nanoseconds = 0;
            return 0;
        }
        const Uint64 hundredNanoseconds = value.QuadPart - kWindowsEpochDelta;
        timestamp->Seconds =
            static_cast<Int64>(hundredNanoseconds / 10000000ull);
        timestamp->Nanoseconds =
            static_cast<Int64>((hundredNanoseconds % 10000000ull) * 100ull);
        return 0;
    }
    return -ftl::sys::EINVAL;
}
inline long NanosleepRaw(const Timespec* request,
                         Timespec* remaining = nullptr) noexcept {
    if (remaining != nullptr) {
        remaining->Seconds = 0;
        remaining->Nanoseconds = 0;
    }
    if (request == nullptr) {
        return -ftl::sys::EINVAL;
    }
    if (request->Seconds < 0 || request->Nanoseconds < 0 ||
        request->Nanoseconds >= 1000000000) {
        return -ftl::sys::EINVAL;
    }
    const Uint64 seconds = static_cast<Uint64>(request->Seconds);
    const Uint64 nanos = static_cast<Uint64>(request->Nanoseconds);
    constexpr Uint64 kMaxU64 = ~static_cast<Uint64>(0);
    Uint64 totalNs = kMaxU64;
    if (seconds <= (kMaxU64 - nanos) / 1000000000ull) {
        totalNs = seconds * 1000000000ull + nanos;
    }
    Uint64 milliseconds = totalNs / 1000000ull;
    if (totalNs % 1000000ull != 0u) {
        ++milliseconds;
    }
    // Sleep(INFINITE) blocks forever; cap each chunk at INFINITE - 1.
    constexpr Uint64 kMaxSleepMs = 0xFFFFFFFEull;
    while (milliseconds > 0) {
        const DWORD chunk = milliseconds > kMaxSleepMs
                                ? static_cast<DWORD>(kMaxSleepMs)
                                : static_cast<DWORD>(milliseconds);
        ::Sleep(chunk);
        milliseconds -= static_cast<Uint64>(chunk);
    }
    return 0;
}
inline long SchedYieldRaw() noexcept { SwitchToThread(); return 0; }
inline long GetpidRaw() noexcept { return static_cast<long>(GetCurrentProcessId()); }
inline long GettidRaw() noexcept { return static_cast<long>(GetCurrentThreadId()); }
inline long IoctlRaw(int, unsigned long, void*) noexcept { return -ftl::sys::ENOSYS; }
inline long FutexRaw(Uint32*, int, Uint32, const Timespec* = nullptr,
                     Uint32* = nullptr, Uint32 = 0) noexcept {
    return -ftl::sys::ENOSYS;
}
inline long MmapRaw(void*, Size, int, int, int, Int64) noexcept { return -ftl::sys::ENOSYS; }
inline long MunmapRaw(void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long MprotectRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long MadviseRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long GetrandomRaw(void*, Size, unsigned int = 0) noexcept { return -ftl::sys::ENOSYS; }
inline bool IsTtyFd(int) noexcept { return false; }
#elif defined(__linux__) && defined(__x86_64__) || \
      defined(__linux__) && defined(__aarch64__)
inline long WriteFd(int fd, const void* data, Size count) noexcept {
    return RawSyscall(kSysWrite, static_cast<long>(fd),
                      static_cast<long>(reinterpret_cast<IntPtr>(data)),
                      static_cast<long>(count));
}
inline long ReadFd(int fd, void* data, Size count) noexcept {
    return RawSyscall(kSysRead, static_cast<long>(fd),
                      static_cast<long>(reinterpret_cast<IntPtr>(data)),
                      static_cast<long>(count));
}
inline long CloseFd(int fd) noexcept {
    return RawSyscall(kSysClose, static_cast<long>(fd));
}
inline long OpenAt(int dirfd, const char* path, int flags, int mode = 0) noexcept {
    return RawSyscall(kSysOpenat, static_cast<long>(dirfd),
                      static_cast<long>(reinterpret_cast<IntPtr>(path)),
                      static_cast<long>(flags), static_cast<long>(mode));
}
inline long ClockGettimeRaw(int clockId, Timespec* timestamp) noexcept {
    return RawSyscall(kSysClockGettime, static_cast<long>(clockId),
                      static_cast<long>(reinterpret_cast<IntPtr>(timestamp)));
}
inline long NanosleepRaw(const Timespec* request, Timespec* remaining = nullptr) noexcept {
    return RawSyscall(kSysNanosleep,
                      static_cast<long>(reinterpret_cast<IntPtr>(request)),
                      static_cast<long>(reinterpret_cast<IntPtr>(remaining)));
}
inline long SchedYieldRaw() noexcept { return RawSyscall(kSysSchedYield); }
inline long GetpidRaw() noexcept { return RawSyscall(kSysGetpid); }
inline long GettidRaw() noexcept { return RawSyscall(kSysGettid); }
inline long IoctlRaw(int fd, unsigned long request, void* arg) noexcept {
    return RawSyscall(kSysIoctl, static_cast<long>(fd),
                      static_cast<long>(request),
                      static_cast<long>(reinterpret_cast<IntPtr>(arg)));
}
inline long FutexRaw(Uint32* address, int operation, Uint32 value,
                     const Timespec* timeout = nullptr,
                     Uint32* address2 = nullptr, Uint32 value3 = 0) noexcept {
    return RawSyscall(kSysFutex,
                      static_cast<long>(reinterpret_cast<IntPtr>(address)),
                      static_cast<long>(operation), static_cast<long>(value),
                      static_cast<long>(reinterpret_cast<IntPtr>(timeout)),
                      static_cast<long>(reinterpret_cast<IntPtr>(address2)),
                      static_cast<long>(value3));
}
inline long MmapRaw(void* address, Size length, int protection, int flags,
                    int fd, Int64 offset) noexcept {
    return RawSyscall(kSysMmap, static_cast<long>(reinterpret_cast<IntPtr>(address)),
                      static_cast<long>(length), static_cast<long>(protection),
                      static_cast<long>(flags), static_cast<long>(fd),
                      static_cast<long>(offset));
}
inline long MunmapRaw(void* address, Size length) noexcept {
    return RawSyscall(kSysMunmap,
                      static_cast<long>(reinterpret_cast<IntPtr>(address)),
                      static_cast<long>(length));
}
inline long MprotectRaw(void* address, Size length, int protection) noexcept {
    return RawSyscall(kSysMprotect,
                      static_cast<long>(reinterpret_cast<IntPtr>(address)),
                      static_cast<long>(length), static_cast<long>(protection));
}
inline long MadviseRaw(void* address, Size length, int advice) noexcept {
    return RawSyscall(kSysMadvise,
                      static_cast<long>(reinterpret_cast<IntPtr>(address)),
                      static_cast<long>(length), static_cast<long>(advice));
}
inline long GetrandomRaw(void* buffer, Size length, unsigned int flags = 0) noexcept {
    return RawSyscall(kSysGetrandom,
                      static_cast<long>(reinterpret_cast<IntPtr>(buffer)),
                      static_cast<long>(length), static_cast<long>(flags));
}
inline bool IsTtyFd(int fd) noexcept {
    unsigned char termiosBuffer[64] = {};
    return IoctlRaw(fd, 0x5401ul, termiosBuffer) == 0;
}
#else
extern "C" long read(int, void*, Size) noexcept;
extern "C" long write(int, const void*, Size) noexcept;
extern "C" int close(int) noexcept;
extern "C" void _exit(int) noexcept;
extern "C" int openat(int, const char*, int, ...) noexcept;
extern "C" int isatty(int) noexcept;
extern "C" long sysconf(int) noexcept;
extern "C" int clock_gettime(int, void*) noexcept;
extern "C" int nanosleep(const void*, void*) noexcept;
extern "C" int sched_yield(void) noexcept;
inline long WriteFd(int fd, const void* data, Size count) noexcept {
    const long result = write(fd, data, count);
    if (result < 0) {
        return -Errno();
    }
    return result;
}
inline long ReadFd(int fd, void* data, Size count) noexcept {
    const long result = read(fd, data, count);
    if (result < 0) {
        return -Errno();
    }
    return result;
}
inline long CloseFd(int fd) noexcept {
    const int result = close(fd);
    return result < 0 ? -Errno() : 0;
}
inline long OpenAt(int dirfd, const char* path, int flags, int mode = 0) noexcept {
    const int result = openat(dirfd, path, flags, mode);
    return result < 0 ? -Errno() : result;
}
inline long ClockGettimeRaw(int clockId, Timespec* timestamp) noexcept {
    const int result = clock_gettime(clockId, timestamp);
    return result < 0 ? -Errno() : 0;
}
inline long NanosleepRaw(const Timespec* request, Timespec* remaining = nullptr) noexcept {
    const int result = nanosleep(request, remaining);
    return result < 0 ? -Errno() : 0;
}
inline long SchedYieldRaw() noexcept {
    const int result = sched_yield();
    return result < 0 ? -Errno() : 0;
}
inline long GetpidRaw() noexcept { return -ftl::sys::ENOSYS; }
inline long GettidRaw() noexcept { return -ftl::sys::ENOSYS; }
inline long IoctlRaw(int, unsigned long, void*) noexcept { return -ftl::sys::ENOSYS; }
inline long FutexRaw(Uint32*, int, Uint32, const Timespec* = nullptr,
                     Uint32* = nullptr, Uint32 = 0) noexcept {
    return -ftl::sys::ENOSYS;
}
inline long MmapRaw(void*, Size, int, int, int, Int64) noexcept { return -ftl::sys::ENOSYS; }
inline long MunmapRaw(void*, Size) noexcept { return -ftl::sys::ENOSYS; }
inline long MprotectRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long MadviseRaw(void*, Size, int) noexcept { return -ftl::sys::ENOSYS; }
inline long GetrandomRaw(void*, Size, unsigned int = 0) noexcept { return -ftl::sys::ENOSYS; }
inline bool IsTtyFd(int fd) noexcept { return isatty(fd) != 0; }
#endif

inline Int64 MonotonicNs() noexcept {
    Timespec timestamp{};
    if (ClockGettimeRaw(ClockMonotonic, &timestamp) < 0) {
        return 0;
    }
    return timestamp.Seconds * 1000000000ll + timestamp.Nanoseconds;
}

inline void SleepNs(Int64 nanoseconds) noexcept {
    if (nanoseconds <= 0) {
        return;
    }
    Timespec request{};
    request.Seconds = nanoseconds / 1000000000ll;
    request.Nanoseconds = nanoseconds % 1000000000ll;
    Timespec remaining{};
    for (;;) {
        const long result = NanosleepRaw(&request, &remaining);
        if (result == -ftl::sys::EINTR) {
            request = remaining;
            continue;
        }
        break;
    }
}

inline void YieldThread() noexcept {
    const long result = SchedYieldRaw();
    (void)result;
}

#if defined(FTL_SYS_FREESTANDING)
inline const char* Getenv(const char*) noexcept { return nullptr; }
#elif defined(_WIN32)
inline const char* Getenv(const char* name) noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    static thread_local char value[4096];
    const DWORD length =
        GetEnvironmentVariableA(name, value, sizeof(value));
    if (length == 0 || length >= sizeof(value)) {
        return nullptr;
    }
    return value;
}
#elif defined(__APPLE__)
extern "C" char*** _NSGetEnviron() noexcept;
inline bool IsEnvNameMatch(const char* entry, const char* name,
                           const char* equals) noexcept {
    const char* cursor = entry;
    while (cursor < equals && *name != '\0' && *cursor == *name) {
        ++cursor;
        ++name;
    }
    return cursor == equals && *name == '\0';
}
inline const char* Getenv(const char* name) noexcept {
    if (name == nullptr) {
        return nullptr;
    }
    char** environment = *_NSGetEnviron();
    if (environment == nullptr) {
        return nullptr;
    }
    for (char** entry = environment; *entry != nullptr; ++entry) {
        const char* cursor = *entry;
        const char* equals = cursor;
        while (*equals != '\0' && *equals != '=') {
            ++equals;
        }
        if (IsEnvNameMatch(cursor, name, equals)) {
            return equals + 1;
        }
    }
    return nullptr;
}
#else
extern "C" char** environ;
inline bool IsEnvNameMatch(const char* entry, const char* name,
                           const char* equals) noexcept {
    const char* cursor = entry;
    while (cursor < equals && *name != '\0' && *cursor == *name) {
        ++cursor;
        ++name;
    }
    return cursor == equals && *name == '\0';
}
inline const char* Getenv(const char* name) noexcept {
    if (name == nullptr || environ == nullptr) {
        return nullptr;
    }
    for (char** entry = environ; *entry != nullptr; ++entry) {
        const char* cursor = *entry;
        const char* equals = cursor;
        while (*equals != '\0' && *equals != '=') {
            ++equals;
        }
        if (IsEnvNameMatch(cursor, name, equals)) {
            return equals + 1;
        }
    }
    return nullptr;
}
#endif

[[noreturn]] inline void AbortProcess() noexcept {
#if defined(_MSC_VER)
    __fastfail(1);
#elif defined(__GNUC__) || defined(__clang__)
    __builtin_trap();
#else
    for (;;) {
    }
#endif
}

[[noreturn]] inline void ExitProcess(int status) noexcept {
#if defined(FTL_SYS_FREESTANDING)
    (void)status;
    AbortProcess();
#elif FTL_SYS_RAW_LINUX
    (void)RawSyscall(kSysExitGroup, static_cast<long>(status));
    for (;;) {
    }
#elif defined(_WIN32)
    ::ExitProcess(static_cast<UINT>(status));
    for (;;) {
    }
#else
    _exit(status);
    for (;;) {
    }
#endif
}

} // namespace ftl::sys

#if !defined(_WIN32)
// Global aliases for the redirected POSIX errno macros.
using ::ftl::sys::kEPERM;
using ::ftl::sys::kENOENT;
using ::ftl::sys::kESRCH;
using ::ftl::sys::kEINTR;
using ::ftl::sys::kEIO;
using ::ftl::sys::kENXIO;
using ::ftl::sys::kE2BIG;
using ::ftl::sys::kENOEXEC;
using ::ftl::sys::kEBADF;
using ::ftl::sys::kECHILD;
using ::ftl::sys::kEAGAIN;
using ::ftl::sys::kEWOULDBLOCK;
using ::ftl::sys::kENOMEM;
using ::ftl::sys::kEACCES;
using ::ftl::sys::kEFAULT;
using ::ftl::sys::kEBUSY;
using ::ftl::sys::kEEXIST;
using ::ftl::sys::kEXDEV;
using ::ftl::sys::kENODEV;
using ::ftl::sys::kENOTDIR;
using ::ftl::sys::kEISDIR;
using ::ftl::sys::kEINVAL;
using ::ftl::sys::kENFILE;
using ::ftl::sys::kEMFILE;
using ::ftl::sys::kENOTTY;
using ::ftl::sys::kETXTBSY;
using ::ftl::sys::kEFBIG;
using ::ftl::sys::kENOSPC;
using ::ftl::sys::kESPIPE;
using ::ftl::sys::kEROFS;
using ::ftl::sys::kEMLINK;
using ::ftl::sys::kEPIPE;
using ::ftl::sys::kEDOM;
using ::ftl::sys::kERANGE;
using ::ftl::sys::kEDEADLK;
using ::ftl::sys::kENAMETOOLONG;
using ::ftl::sys::kENOLCK;
using ::ftl::sys::kENOSYS;
using ::ftl::sys::kENOTEMPTY;
using ::ftl::sys::kELOOP;
using ::ftl::sys::kENOMSG;
using ::ftl::sys::kENODATA;
using ::ftl::sys::kETIME;
using ::ftl::sys::kEBADMSG;
using ::ftl::sys::kEOVERFLOW;
using ::ftl::sys::kEILSEQ;
using ::ftl::sys::kENOTSOCK;
using ::ftl::sys::kEDESTADDRREQ;
using ::ftl::sys::kEMSGSIZE;
using ::ftl::sys::kEPROTOTYPE;
using ::ftl::sys::kENOPROTOOPT;
using ::ftl::sys::kEPROTONOSUPPORT;
using ::ftl::sys::kESOCKTNOSUPPORT;
using ::ftl::sys::kEOPNOTSUPP;
using ::ftl::sys::kEPFNOSUPPORT;
using ::ftl::sys::kEAFNOSUPPORT;
using ::ftl::sys::kEADDRINUSE;
using ::ftl::sys::kEADDRNOTAVAIL;
using ::ftl::sys::kENETDOWN;
using ::ftl::sys::kENETUNREACH;
using ::ftl::sys::kENETRESET;
using ::ftl::sys::kECONNABORTED;
using ::ftl::sys::kECONNRESET;
using ::ftl::sys::kENOBUFS;
using ::ftl::sys::kEISCONN;
using ::ftl::sys::kENOTCONN;
using ::ftl::sys::kESHUTDOWN;
using ::ftl::sys::kETOOMANYREFS;
using ::ftl::sys::kETIMEDOUT;
using ::ftl::sys::kECONNREFUSED;
using ::ftl::sys::kEHOSTDOWN;
using ::ftl::sys::kEHOSTUNREACH;
using ::ftl::sys::kEALREADY;
using ::ftl::sys::kEINPROGRESS;
using ::ftl::sys::kESTALE;
using ::ftl::sys::kECANCELED;
using ::ftl::sys::kENOTSUP;
using ::ftl::sys::kEDEADLOCK;
using ::ftl::sys::kEDQUOT;
using ::ftl::sys::kEOWNERDEAD;
using ::ftl::sys::kENOTRECOVERABLE;

#elif defined(_WIN32)
// Global aliases for the redirected errno macros: bare E* expands to kE*
// inside the ftl::sys namespace and at these global aliases outside it. The
// #undef/#define redirection itself sits right after the constant declarations.
using ::ftl::sys::kEPERM;
using ::ftl::sys::kENOENT;
using ::ftl::sys::kESRCH;
using ::ftl::sys::kEINTR;
using ::ftl::sys::kEIO;
using ::ftl::sys::kENXIO;
using ::ftl::sys::kE2BIG;
using ::ftl::sys::kENOEXEC;
using ::ftl::sys::kEBADF;
using ::ftl::sys::kECHILD;
using ::ftl::sys::kEAGAIN;
using ::ftl::sys::kENOMEM;
using ::ftl::sys::kEACCES;
using ::ftl::sys::kEFAULT;
using ::ftl::sys::kEBUSY;
using ::ftl::sys::kEEXIST;
using ::ftl::sys::kEXDEV;
using ::ftl::sys::kENODEV;
using ::ftl::sys::kENOTDIR;
using ::ftl::sys::kEISDIR;
using ::ftl::sys::kENFILE;
using ::ftl::sys::kEMFILE;
using ::ftl::sys::kENOTTY;
using ::ftl::sys::kEFBIG;
using ::ftl::sys::kENOSPC;
using ::ftl::sys::kESPIPE;
using ::ftl::sys::kEROFS;
using ::ftl::sys::kEMLINK;
using ::ftl::sys::kEPIPE;
using ::ftl::sys::kEDOM;
using ::ftl::sys::kERANGE;
using ::ftl::sys::kEDEADLK;
using ::ftl::sys::kENAMETOOLONG;
using ::ftl::sys::kENOLCK;
using ::ftl::sys::kENOSYS;
using ::ftl::sys::kENOTEMPTY;
using ::ftl::sys::kEINVAL;
using ::ftl::sys::kEILSEQ;
using ::ftl::sys::kEDEADLOCK;
using ::ftl::sys::kEWOULDBLOCK;
using ::ftl::sys::kENOTSUP;
using ::ftl::sys::kEOPNOTSUPP;
using ::ftl::sys::kEDQUOT;
using ::ftl::sys::kEPROTONOSUPPORT;
using ::ftl::sys::kEADDRINUSE;
using ::ftl::sys::kEADDRNOTAVAIL;
using ::ftl::sys::kEAFNOSUPPORT;
using ::ftl::sys::kEALREADY;
using ::ftl::sys::kECONNREFUSED;
using ::ftl::sys::kECONNRESET;
using ::ftl::sys::kECONNABORTED;
using ::ftl::sys::kEISCONN;
using ::ftl::sys::kEDESTADDRREQ;
using ::ftl::sys::kEMSGSIZE;
using ::ftl::sys::kENETUNREACH;
using ::ftl::sys::kENOTCONN;
using ::ftl::sys::kENOTSOCK;
using ::ftl::sys::kEHOSTUNREACH;
using ::ftl::sys::kEINPROGRESS;
using ::ftl::sys::kELOOP;
using ::ftl::sys::kETIMEDOUT;
using ::ftl::sys::kETXTBSY;
using ::ftl::sys::kEOVERFLOW;

#endif
