#pragma once

// Windows test shims shared by the SF test files.
//
// 1. Child process capture: POSIX tests fork()/pipe()/waitpid() to isolate
//    trap behavior. Windows has no fork()/waitpid() even under MinGW, so the
//    child re-runs the test executable with "--ftl-child <rva>"; the function
//    address travels as an image-base-relative RVA, which stays valid under
//    ASLR because parent and child load the same image.
// 2. pthread/sched_yield shims for MSVC (MinGW ships winpthreads and its own
//    pthread.h/sched.h; MSVC ships neither).
//
// POSIX builds get an empty file; including it unconditionally keeps the test
// sources uniform.

#if !defined(_WIN32)
// Nothing to provide.

#else

#ifndef WIN32_LEAN_AND_MEAN
#  define WIN32_LEAN_AND_MEAN 1
#endif
#ifndef NOMINMAX
#  define NOMINMAX 1
#endif
#ifndef _WIN32_WINNT
#  define _WIN32_WINNT 0x0A00
#endif
#include <windows.h>
#include <io.h>
#include <fcntl.h>
#include <process.h>

#include <cerrno>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <cstddef>
#include <thread>

namespace ftl_test_child {

// Image-base-relative RVA of a function inside the executable image.
inline unsigned long long ImageRva(const void* address) noexcept {
    const unsigned long long base =
        reinterpret_cast<unsigned long long>(::GetModuleHandleA(nullptr));
    const unsigned long long target =
        reinterpret_cast<unsigned long long>(address);
    return target >= base ? target - base : 0;
}

struct ChildHandle {
    int readFd = -1;
    HANDLE process = nullptr;
    HANDLE thread = nullptr;
};

struct ExitStatus {
    bool launched = false;
    bool timedOut = false;
    bool crashed = false;
    bool exited = false;
    int exitCode = -1;
};

// Launches the current executable as the child; stdout+stderr are attached to
// an anonymous pipe. The caller reads the pipe with ReadAll and then Waits.
inline ChildHandle Spawn(const void* entry) noexcept {
    ChildHandle handle;
    int pipeEnds[2] = {-1, -1};
    if (::_pipe(pipeEnds, 4096, _O_BINARY) != 0) {
        return handle;
    }
    std::fflush(nullptr);
    const HANDLE writeHandle =
        reinterpret_cast<HANDLE>(::_get_osfhandle(pipeEnds[1]));
    SECURITY_ATTRIBUTES security{};
    security.nLength = sizeof(security);
    security.bInheritHandle = TRUE;
    STARTUPINFOA startup{};
    startup.cb = sizeof(startup);
    startup.hStdError = writeHandle;
    startup.hStdOutput = writeHandle;
    startup.dwFlags = STARTF_USESTDHANDLES;
    char command[2048];
    char* cursor = command;
    *cursor++ = '"';
    const unsigned nameLength = ::GetModuleFileNameA(
        nullptr, cursor, sizeof(command) - 64u);
    if (nameLength == 0 || nameLength >= sizeof(command) - 64u) {
        ::_close(pipeEnds[0]);
        ::_close(pipeEnds[1]);
        return handle;
    }
    cursor += nameLength;
    *cursor++ = '"';
    const unsigned long long rva = ImageRva(entry);
    const int written = std::snprintf(
        cursor, sizeof(command) - static_cast<size_t>(cursor - command),
        " --ftl-child %llu", rva);
    if (written <= 0) {
        ::_close(pipeEnds[0]);
        ::_close(pipeEnds[1]);
        return handle;
    }
    PROCESS_INFORMATION process{};
    if (!::CreateProcessA(nullptr, command, nullptr, nullptr, TRUE, 0,
                          nullptr, nullptr, &startup, &process)) {
        ::_close(pipeEnds[0]);
        ::_close(pipeEnds[1]);
        return handle;
    }
    handle.readFd = pipeEnds[0];
    handle.process = process.hProcess;
    handle.thread = process.hThread;
    ::_close(pipeEnds[1]);
    return handle;
}

// Reads the pipe until EOF or error; NUL-terminates the buffer.
inline void ReadAll(int readFd, char* out, unsigned capacity,
                    std::size_t* length) noexcept {
    for (;;) {
        char chunk[512];
        const int count = ::_read(readFd, chunk,
                                  static_cast<unsigned>(sizeof(chunk)));
        if (count > 0) {
            const std::size_t received = static_cast<std::size_t>(count);
            const std::size_t room = capacity - 1u - *length;
            const std::size_t copy = received < room ? received : room;
            if (copy != 0) {
                std::memcpy(out + *length, chunk, copy);
                *length += copy;
            }
        } else if (count == 0) {
            break;
        } else if (errno != EINTR) {
            break;
        }
    }
    out[*length] = '\0';
}

// Waits for the child, maps its exit code, closes handles. Exit codes below
// 0x80000000 are clean _exit values; NTSTATUS crash codes (>= 0x80000000,
// e.g. EXCEPTION_ILLEGAL_INSTRUCTION from __builtin_trap) report as crashed.
inline ExitStatus Wait(ChildHandle& handle, unsigned timeoutMs) noexcept {
    ExitStatus status;
    if (handle.process == nullptr) {
        return status;
    }
    status.launched = true;
    const DWORD waitResult = ::WaitForSingleObject(handle.process, timeoutMs);
    if (waitResult == WAIT_TIMEOUT) {
        ::TerminateProcess(handle.process, 124);
        ::WaitForSingleObject(handle.process, INFINITE);
        status.timedOut = true;
        status.crashed = true;
        status.exitCode = 124;
    } else {
        DWORD exitCode = 0;
        if (::GetExitCodeProcess(handle.process, &exitCode) != 0) {
            if (exitCode >= 0x80000000u) {
                status.crashed = true;
                status.exitCode = -1;
            } else {
                status.exited = true;
                status.exitCode = static_cast<int>(exitCode);
            }
        }
    }
    if (handle.thread != nullptr) {
        ::CloseHandle(handle.thread);
    }
    ::CloseHandle(handle.process);
    if (handle.readFd >= 0) {
        ::_close(handle.readFd);
    }
    handle = ChildHandle{};
    return status;
}

// Child entry: parses the --ftl-child argument and runs the target function.
inline void RunEntry(const char* rvaText) noexcept {
    unsigned long long rva = 0;
    for (const char* cursor = rvaText; *cursor != '\0'; ++cursor) {
        const char digit = *cursor;
        if (digit < '0' || digit > '9') {
            break;
        }
        rva = rva * 10u + static_cast<unsigned long long>(
                              static_cast<unsigned>(digit) - '0');
    }
    const unsigned long long base =
        reinterpret_cast<unsigned long long>(::GetModuleHandleA(nullptr));
    using EntryFunction = void (*)();
    const auto function = reinterpret_cast<EntryFunction>(base + rva);
    function();
    ::_exit(0);
}

} // namespace ftl_test_child

// msvcrt's signal.h exposes only the base signals without _POSIX; the tests
// use these as timeout/trap/kill markers.
#ifndef SIGALRM
#  define SIGALRM 14
#endif
#ifndef SIGTRAP
#  define SIGTRAP 5
#endif
#ifndef SIGKILL
#  define SIGKILL 9
#endif
#ifndef SIGPIPE
#  define SIGPIPE 13
#endif

#endif // _WIN32

// MSVC has no pthread.h and no sched.h; provide the small subset the tests
// use. MinGW ships winpthreads, so the real headers win there.
#if defined(_WIN32) && !defined(__MINGW32__) && !defined(__MINGW64__)

class pthread_t {
public:
    pthread_t() = default;

    void Join() noexcept {
        if (thread_.joinable()) {
            thread_.join();
        }
        thread_ = std::thread();
    }

    template <typename Function>
    void Start(Function function) {
        thread_ = std::thread(function);
    }

private:
    std::thread thread_;
};

inline int pthread_create(pthread_t* out, void*,
                          void* (*entry)(void*), void* argument) noexcept {
    out->Start([entry, argument]() { (void)entry(argument); });
    return 0;
}

inline int pthread_join(pthread_t& handle, void*) noexcept {
    handle.Join();
    return 0;
}

inline int sched_yield() noexcept {
    if (!::SwitchToThread()) {
        ::Sleep(0);
    }
    return 0;
}

#endif // MSVC pthread shim
