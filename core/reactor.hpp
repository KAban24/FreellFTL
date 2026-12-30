#pragma once

#ifndef FTL_REACTOR_TEST_HOOKS
#  define FTL_REACTOR_TEST_HOOKS 0
#endif

#if defined(_WIN32) && !defined(FD_SETSIZE)
#  define FD_SETSIZE 2048
#endif

// Unified static-dispatch readiness reactor: epoll, io_uring, kqueue, poll, select.
// Единый реактор готовности со статической диспетчеризацией: epoll, io_uring, kqueue, poll, select.
//
// No virtual functions, RTTI, exceptions or per-event heap allocation.
// Fixed backend tables and caller-owned ftl::span<Event> buffers only.
// Без виртуальных функций, RTTI, исключений и выделения памяти на событие.
// Только фиксированные таблицы бэкендов и буфер ftl::span<Event> вызывающего.

#include "../types.hpp"
#include "../traits.hpp"
#include "../concepts.hpp"
#include "../sys.hpp"
#include "../os/error.hpp"

#if defined(_WIN32)
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <io.h>
#endif

#if __has_include("../core/span.hpp")
#  include "../core/span.hpp"
#else
namespace ftl {
template <typename T>
class span {
public:
    using ElementType = T;
    using Iterator = T*;
    using ConstIterator = const T*;

    constexpr span() noexcept : data_(nullptr), size_(0) {}
    constexpr span(T* data, Size size) noexcept : data_(data), size_(size) {}

    constexpr T* data() const noexcept { return data_; }
    constexpr Size size() const noexcept { return size_; }
    constexpr bool empty() const noexcept { return size_ == 0; }
    constexpr T* begin() const noexcept { return data_; }
    constexpr T* end() const noexcept {
        return size_ == 0 ? data_ : data_ + size_;
    }
    constexpr T& operator[](Size index) const noexcept { return data_[index]; }

private:
    T* data_;
    Size size_;
};
} // namespace ftl
#endif


#if defined(__linux__)
#  define FTL_REACTOR_LINUX 1
#else
#  define FTL_REACTOR_LINUX 0
#endif

#if FTL_REACTOR_LINUX && (defined(__x86_64__) || defined(__aarch64__))
#  define FTL_REACTOR_RAW_LINUX 1
#else
#  define FTL_REACTOR_RAW_LINUX 0
#endif

#if defined(__APPLE__) || defined(__FreeBSD__) || defined(__NetBSD__) || \
    defined(__OpenBSD__) || defined(__DragonFly__)
#  define FTL_REACTOR_BSD 1
#else
#  define FTL_REACTOR_BSD 0
#endif

#if !defined(_WIN32)
#  include <poll.h>
#  include <sys/select.h>
#  include <unistd.h>
#  include <fcntl.h>
#endif

#if FTL_REACTOR_BSD
#  include <sys/event.h>
#endif

#if FTL_REACTOR_BSD && defined(EVFILT_USER) && defined(NOTE_TRIGGER)
#  define FTL_REACTOR_KQUEUE_USER_WAKE 1
#else
#  define FTL_REACTOR_KQUEUE_USER_WAKE 0
#endif

namespace ftl::net {

using u8 = ftl::Uint8;
using u16 = ftl::Uint16;
using u32 = ftl::Uint32;
using u64 = ftl::Uint64;
using i8 = ftl::Int8;
using i16 = ftl::Int16;
using i32 = ftl::Int32;
using i64 = ftl::Int64;
using usize = ftl::Size;
using isize = ftl::PtrDiff;
using uptr = ftl::UintPtr;
using iptr = ftl::IntPtr;
using Byte = ftl::Byte;
inline constexpr usize kInvalidIndex = static_cast<usize>(-1);

#if defined(_WIN32)
using ReactorFd = ftl::UintPtr;
#else
using ReactorFd = int;
#endif
using ReactorError = ftl::os::Error;
using ftl::os::Result;

struct ReactorToken {
    u64 UserData = 0;
    constexpr ReactorToken() noexcept = default;
    constexpr ReactorToken(u64 userData) noexcept : UserData(userData) {}
    constexpr explicit operator bool() const noexcept { return UserData != 0; }
    friend constexpr bool operator==(ReactorToken left, ReactorToken right) noexcept {
        return left.UserData == right.UserData;
    }
    friend constexpr bool operator!=(ReactorToken left, ReactorToken right) noexcept {
        return left.UserData != right.UserData;
    }
};

template <typename T>
constexpr ReactorToken MakeReactorToken(T* pointer) noexcept {
    return ReactorToken(static_cast<u64>(reinterpret_cast<ftl::UintPtr>(pointer)));
}

template <typename T>
constexpr T* TokenToPointer(ReactorToken token) noexcept {
    return reinterpret_cast<T*>(static_cast<ftl::UintPtr>(token.UserData));
}

enum class EventMask : u32 {
    None = 0,
    Readable = 1u << 0,
    Writable = 1u << 1,
    Error = 1u << 2,
    HangUp = 1u << 3,
    Invalid = 1u << 4,
    Priority = 1u << 5
};

inline constexpr EventMask operator|(EventMask left, EventMask right) noexcept {
    return static_cast<EventMask>(static_cast<u32>(left) |
                                  static_cast<u32>(right));
}
inline constexpr EventMask operator&(EventMask left, EventMask right) noexcept {
    return static_cast<EventMask>(static_cast<u32>(left) &
                                  static_cast<u32>(right));
}
inline constexpr EventMask& operator|=(EventMask& left, EventMask right) noexcept {
    left = left | right;
    return left;
}
inline constexpr bool HasEvent(EventMask set, EventMask flag) noexcept {
    return (static_cast<u32>(set) & static_cast<u32>(flag)) != 0;
}

enum class Interest : u32 {
    None = 0,
    Readable = 1u << 0,
    Writable = 1u << 1,
    EdgeTriggered = 1u << 8,
    OneShot = 1u << 9
};

inline constexpr Interest operator|(Interest left, Interest right) noexcept {
    return static_cast<Interest>(static_cast<u32>(left) |
                                 static_cast<u32>(right));
}
inline constexpr Interest operator&(Interest left, Interest right) noexcept {
    return static_cast<Interest>(static_cast<u32>(left) &
                                 static_cast<u32>(right));
}
inline constexpr Interest& operator|=(Interest& left, Interest right) noexcept {
    left = left | right;
    return left;
}
inline constexpr bool HasInterest(Interest set, Interest flag) noexcept {
    return (static_cast<u32>(set) & static_cast<u32>(flag)) != 0;
}

struct Event {
    ReactorToken Token{};
    EventMask Ready = EventMask::None;
};

struct ReadyEvents {
    ftl::span<Event> Buffer{};
    usize Count = 0;
    constexpr ReadyEvents() noexcept = default;
    constexpr ReadyEvents(ftl::span<Event> buffer, usize count = 0) noexcept
        : Buffer(buffer), Count(count) {}
    constexpr bool Empty() const noexcept { return Count == 0; }
    constexpr usize Size() const noexcept { return Count; }
    constexpr Event* begin() const noexcept {
        return Buffer.data() != nullptr ? Buffer.data() : nullptr;
    }
    constexpr Event* end() const noexcept {
        return Buffer.data() != nullptr ? Buffer.data() + Count : nullptr;
    }
    Event& operator[](usize index) const noexcept {
        return Buffer[index];
    }
};

namespace reactor_detail {

inline constexpr u64 kWakeToken = ~u64{0};

#if defined(_WIN32)
inline constexpr ReactorFd kInvalidReactorFd = ~ReactorFd{0};
inline constexpr bool IsInvalidReactorFd(ReactorFd fd) noexcept {
    return fd == kInvalidReactorFd;
}

inline constexpr ReactorError MapWinsockError(i32 code) noexcept {
    if (code == 0) {
        return ReactorError::None;
    }
    if (code == WSAEWOULDBLOCK) {
        return ReactorError::WouldBlock;
    }
    if (code == WSAEINTR) {
        return ReactorError::Interrupted;
    }
    if (code == WSAETIMEDOUT) {
        return ReactorError::TimedOut;
    }
    if (code == WSAEINVAL || code == WSAEFAULT) {
        return ReactorError::InvalidArgument;
    }
    if (code == WSAENOTSOCK || code == WSAESHUTDOWN ||
        code == WSAECONNRESET || code == WSAECONNABORTED ||
        code == WSAENOTCONN) {
        return ReactorError::Closed;
    }
    if (code == WSAEACCES) {
        return ReactorError::PermissionDenied;
    }
    if (code == WSAENOBUFS || code == WSAEMFILE) {
        return ReactorError::Busy;
    }
    if (code == WSAEADDRINUSE || code == WSAEADDRNOTAVAIL) {
        return ReactorError::Busy;
    }
    if (code == WSAEAFNOSUPPORT || code == WSAEPROTONOSUPPORT ||
        code == WSAEOPNOTSUPP) {
        return ReactorError::NotSupported;
    }
    if (code == WSAEMSGSIZE) {
        return ReactorError::Overflow;
    }
    return ReactorError::IoError;
}
#else
inline constexpr ReactorFd kInvalidReactorFd = -1;
inline constexpr bool IsInvalidReactorFd(ReactorFd fd) noexcept {
    return fd < 0;
}
#endif

inline constexpr bool RawIsError(long result) noexcept {
    return result < 0 && result >= -4095;
}

inline constexpr ReactorError MapErrno(int code) noexcept {
    if (code == 0) {
        return ReactorError::None;
    }
    if (code == ftl::sys::EINTR) {
        return ReactorError::Interrupted;
    }
    if (code == ftl::sys::EAGAIN || code == ftl::sys::EWOULDBLOCK) {
        return ReactorError::WouldBlock;
    }
    if (code == ftl::sys::EINVAL) {
        return ReactorError::InvalidArgument;
    }
    if (code == ftl::sys::ENOMEM) {
        return ReactorError::OutOfMemory;
    }
    if (code == ftl::sys::EBADF) {
        return ReactorError::InvalidArgument;
    }
    if (code == ftl::sys::ENOENT) {
        return ReactorError::NotFound;
    }
    if (code == ftl::sys::EEXIST) {
        return ReactorError::AlreadyExists;
    }
    if (code == ftl::sys::EPERM || code == ftl::sys::EACCES) {
        return ReactorError::PermissionDenied;
    }
    if (code == ftl::sys::ENOSYS || code == ftl::sys::EOPNOTSUPP) {
        return ReactorError::NotSupported;
    }
    if (code == ftl::sys::ETIMEDOUT || code == 62) {
        return ReactorError::TimedOut;
    }
    if (code == ftl::sys::EPIPE) {
        return ReactorError::BrokenPipe;
    }
    if (code == ftl::sys::EBUSY || code == ftl::sys::EMFILE ||
        code == ftl::sys::ENFILE) {
        return ReactorError::Busy;
    }
    if (code == ftl::sys::EOVERFLOW) {
        return ReactorError::Overflow;
    }
    return ReactorError::IoError;
}

inline constexpr ReactorError RawError(long result) noexcept {
    if (!RawIsError(result)) {
        return ReactorError::None;
    }
    return MapErrno(static_cast<int>(-result));
}

// Ring index accessors for the io_uring backend. WaitCompletion calls them
// outside the raw-Linux guard, and MSVC provides no __atomic builtins; the
// volatile fallback is ordering-correct on x64 Windows through TSO, and the
// Windows io_uring path is inactive at runtime anyway.
inline u32 LoadU32Acquire(const u32* address) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    return __atomic_load_n(address, __ATOMIC_ACQUIRE);
#else
    return *static_cast<const volatile u32*>(address);
#endif
}

inline void StoreU32Release(u32* address, u32 value) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    __atomic_store_n(address, value, __ATOMIC_RELEASE);
#else
    *static_cast<volatile u32*>(address) = value;
#endif
}

inline u32 ExchangeU32AcqRel(u32* address, u32 value) noexcept {
#if defined(__GNUC__) || defined(__clang__)
    return __atomic_exchange_n(address, value, __ATOMIC_ACQ_REL);
#else
    return static_cast<u32>(::InterlockedExchange(
        reinterpret_cast<volatile long*>(address),
        static_cast<long>(value)));
#endif
}

inline ReactorError Inactive(ReactorError lastError) noexcept {
    return lastError != ReactorError::None ? lastError : ReactorError::Closed;
}

inline Result<ReadyEvents> MakeReady(ftl::span<Event> buffer, usize count) noexcept {
    return Result<ReadyEvents>(ReadyEvents(buffer, count));
}

inline Result<ReadyEvents> MakeWaitError(ReactorError error) noexcept {
    return Result<ReadyEvents>(error);
}

#if !defined(_WIN32)
class WakePipe {
public:
    WakePipe() noexcept = default;
    ~WakePipe() noexcept { (void)Close(); }
    WakePipe(const WakePipe&) = delete;
    WakePipe& operator=(const WakePipe&) = delete;

    ReactorError Open() noexcept {
        if (ReadFd_ >= 0 || WriteFd_ >= 0) {
            return ReactorError::None;
        }
        int fds[2] = {-1, -1};
        if (::pipe(fds) != 0) {
            return MapErrno(ftl::sys::Errno());
        }
        for (int i = 0; i < 2; ++i) {
            const int flags = ::fcntl(fds[i], F_GETFL, 0);
            if (flags < 0 ||
                ::fcntl(fds[i], F_SETFL, flags | O_NONBLOCK) < 0 ||
                ::fcntl(fds[i], F_SETFD, FD_CLOEXEC) < 0) {
                const int error = ftl::sys::Errno();
                (void)::close(fds[0]);
                (void)::close(fds[1]);
                return MapErrno(error);
            }
        }
        ReadFd_ = fds[0];
        WriteFd_ = fds[1];
        return ReactorError::None;
    }

    ReactorError Close() noexcept {
        ReactorError result = ReactorError::None;
        if (ReadFd_ >= 0) {
            const long r = ftl::sys::CloseFd(ReadFd_);
            if (r < 0 && result == ReactorError::None) {
                result = MapErrno(static_cast<int>(-r));
            }
            ReadFd_ = -1;
        }
        if (WriteFd_ >= 0) {
            const long r = ftl::sys::CloseFd(WriteFd_);
            if (r < 0 && result == ReactorError::None) {
                result = MapErrno(static_cast<int>(-r));
            }
            WriteFd_ = -1;
        }
        return result;
    }

    ReactorError Wake() noexcept {
        if (WriteFd_ < 0) {
            return ReactorError::Closed;
        }
        const u8 byte = 1;
        for (;;) {
            const long r = ftl::sys::WriteFd(WriteFd_, &byte, 1);
            if (r == 1) {
                return ReactorError::None;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            if (r < 0) {
                return MapErrno(static_cast<int>(-r));
            }
            return ReactorError::IoError;
        }
    }

    ReactorError Drain() noexcept {
        if (ReadFd_ < 0) {
            return ReactorError::Closed;
        }
        u8 buffer[64];
        for (;;) {
            const long r = ftl::sys::ReadFd(ReadFd_, buffer, sizeof(buffer));
            if (r > 0) {
                continue;
            }
            if (r == 0) {
                return ReactorError::Closed;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            return MapErrno(static_cast<int>(-r));
        }
    }

    int ReadFd() const noexcept { return ReadFd_; }
    int WriteFd() const noexcept { return WriteFd_; }

private:
    int ReadFd_ = -1;
    int WriteFd_ = -1;
};
#else
class WakePipe {
public:
    WakePipe() noexcept = default;
    ~WakePipe() noexcept { (void)Close(); }
    WakePipe(const WakePipe&) = delete;
    WakePipe& operator=(const WakePipe&) = delete;

    ReactorError Open() noexcept {
        if (ReadSock_ != INVALID_SOCKET || WriteSock_ != INVALID_SOCKET) {
            return ReactorError::None;
        }
        if (!EnsureWinsock()) {
            return ReactorError::NotSupported;
        }
        SOCKET readSock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (readSock == INVALID_SOCKET) {
            return MapWinsockError(::WSAGetLastError());
        }
        sockaddr_in address{};
        address.sin_family = AF_INET;
        address.sin_addr.s_addr = htonl(INADDR_LOOPBACK);
        address.sin_port = 0;
        if (::bind(readSock,
                   reinterpret_cast<const sockaddr*>(&address),
                   static_cast<int>(sizeof(address))) != 0) {
            const i32 error = ::WSAGetLastError();
            (void)::closesocket(readSock);
            return MapWinsockError(error);
        }
        int addressLength = static_cast<int>(sizeof(address));
        if (::getsockname(readSock, reinterpret_cast<sockaddr*>(&address),
                          &addressLength) != 0) {
            const i32 error = ::WSAGetLastError();
            (void)::closesocket(readSock);
            return MapWinsockError(error);
        }
        SOCKET writeSock = ::socket(AF_INET, SOCK_DGRAM, IPPROTO_UDP);
        if (writeSock == INVALID_SOCKET) {
            const i32 error = ::WSAGetLastError();
            (void)::closesocket(readSock);
            return MapWinsockError(error);
        }
        if (::connect(writeSock,
                      reinterpret_cast<const sockaddr*>(&address),
                      static_cast<int>(sizeof(address))) != 0) {
            const i32 error = ::WSAGetLastError();
            (void)::closesocket(readSock);
            (void)::closesocket(writeSock);
            return MapWinsockError(error);
        }
        if (!MakeNonBlocking(readSock) || !MakeNonBlocking(writeSock)) {
            const i32 error = ::WSAGetLastError();
            (void)::closesocket(readSock);
            (void)::closesocket(writeSock);
            return MapWinsockError(error);
        }
        (void)::SetHandleInformation(reinterpret_cast<HANDLE>(readSock),
                                     HANDLE_FLAG_INHERIT, 0);
        (void)::SetHandleInformation(reinterpret_cast<HANDLE>(writeSock),
                                     HANDLE_FLAG_INHERIT, 0);
        ReadSock_ = readSock;
        WriteSock_ = writeSock;
        return ReactorError::None;
    }

    ReactorError Close() noexcept {
        if (ReadSock_ != INVALID_SOCKET) {
            (void)::closesocket(ReadSock_);
            ReadSock_ = INVALID_SOCKET;
        }
        if (WriteSock_ != INVALID_SOCKET) {
            (void)::closesocket(WriteSock_);
            WriteSock_ = INVALID_SOCKET;
        }
        return ReactorError::None;
    }

    ReactorError Wake() noexcept {
        if (WriteSock_ == INVALID_SOCKET) {
            return ReactorError::Closed;
        }
        const char byte = 1;
        for (;;) {
            const int result = ::send(WriteSock_, &byte, 1, 0);
            if (result == 1) {
                return ReactorError::None;
            }
            if (result == SOCKET_ERROR) {
                const i32 error = ::WSAGetLastError();
                if (error == WSAEINTR) {
                    continue;
                }
                if (error == WSAEWOULDBLOCK || error == WSAENOBUFS) {
                    return ReactorError::None;
                }
                return MapWinsockError(error);
            }
            return ReactorError::IoError;
        }
    }

    ReactorError Drain() noexcept {
        if (ReadSock_ == INVALID_SOCKET) {
            return ReactorError::Closed;
        }
        char buffer[64];
        for (;;) {
            const int result = ::recv(ReadSock_, buffer,
                                      static_cast<int>(sizeof(buffer)), 0);
            if (result > 0) {
                continue;
            }
            if (result == 0) {
                return ReactorError::None;
            }
            const i32 error = ::WSAGetLastError();
            if (error == WSAEWOULDBLOCK) {
                return ReactorError::None;
            }
            if (error == WSAEINTR) {
                continue;
            }
            return MapWinsockError(error);
        }
    }

    SOCKET ReadSocket() const noexcept { return ReadSock_; }
    SOCKET WriteSocket() const noexcept { return WriteSock_; }
    int ReadFd() const noexcept { return -1; }
    int WriteFd() const noexcept { return -1; }

private:
    static bool EnsureWinsock() noexcept {
        struct Runtime {
            bool Ok = false;
            Runtime() noexcept {
                WSADATA data{};
                Ok = ::WSAStartup(MAKEWORD(2, 2), &data) == 0;
            }
        };
        static const Runtime runtime;
        return runtime.Ok;
    }

    static bool MakeNonBlocking(SOCKET socket) noexcept {
        u_long mode = 1;
        return ::ioctlsocket(socket, static_cast<long>(FIONBIO), &mode) == 0;
    }

    SOCKET ReadSock_ = INVALID_SOCKET;
    SOCKET WriteSock_ = INVALID_SOCKET;
};
#endif

inline u32 PollMaskFromInterest(Interest interest) noexcept {
    u32 mask = 0;
    if (HasInterest(interest, Interest::Readable)) {
        mask |= 0x0001u;
    }
    if (HasInterest(interest, Interest::Writable)) {
        mask |= 0x0004u;
    }
    return mask;
}

inline EventMask EventMaskFromPollMask(u32 mask) noexcept {
    EventMask result = EventMask::None;
    if ((mask & 0x0001u) != 0) {
        result |= EventMask::Readable;
    }
    if ((mask & 0x0004u) != 0) {
        result |= EventMask::Writable;
    }
    if ((mask & 0x0002u) != 0) {
        result |= EventMask::Priority;
    }
    if ((mask & 0x0008u) != 0) {
        result |= EventMask::Error;
    }
    if ((mask & 0x0010u) != 0) {
        result |= EventMask::HangUp;
    }
    if ((mask & 0x0020u) != 0) {
        result |= EventMask::Invalid;
    }
    return result;
}

} // namespace reactor_detail

// ---------------------------------------------------------------------------
// Portable poll(2) fallback backend / Переносимый резервный бэкенд poll(2)
// Fixed capacity (default 1024); raise via template parameter, no heap.
// Фиксированная ёмкость (по умолчанию 1024); увеличивается параметром шаблона.
// ---------------------------------------------------------------------------
template <usize Capacity = 1024>
class PollBackend {
public:
    static_assert(Capacity > 0 && Capacity <= 65535,
                  "PollBackend capacity must fit the fixed table");
    static constexpr const char* Name() noexcept { return "poll"; }
    static constexpr bool kAsyncIo = false;
    static constexpr usize CapacityValue() noexcept { return Capacity; }
#if !defined(_WIN32)
    static constexpr bool kAvailable = true;
#else
    static constexpr bool kAvailable = false;
#endif

    PollBackend() noexcept = default;
    ~PollBackend() noexcept { (void)Close(); }
    PollBackend(const PollBackend&) = delete;
    PollBackend& operator=(const PollBackend&) = delete;

    ReactorError Init() noexcept {
#if !defined(_WIN32)
        if (Valid_) {
            return ReactorError::None;
        }
        const ReactorError error = Wake_.Open();
        if (error != ReactorError::None) {
            LastError_ = error;
            return error;
        }
        LastError_ = ReactorError::None;
        Valid_ = true;
        return ReactorError::None;
#else
        LastError_ = ReactorError::NotSupported;
        return LastError_;
#endif
    }

    ReactorError Close() noexcept {
#if !defined(_WIN32)
        (void)Wake_.Close();
#endif
        Count_ = 0;
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept { return Valid_; }
    ReactorError LastError() const noexcept { return LastError_; }
    const char* ActiveBackendName() const noexcept { return Name(); }
    bool UsingFallback() const noexcept { return false; }
    usize Count() const noexcept { return Count_; }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
        for (usize i = 0; i < Count_; ++i) {
            if (Entries_[i].Fd == fd) {
                return ReactorError::AlreadyExists;
            }
        }
        if (Count_ >= Capacity) {
            return ReactorError::Overflow;
        }
        Entries_[Count_].Fd = fd;
        Entries_[Count_].Mask = interest;
        Entries_[Count_].Token = token;
        ++Count_;
        return ReactorError::None;
    }

    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize index = Find(fd);
        if (index == Capacity) {
            return ReactorError::NotFound;
        }
        Entries_[index].Mask = interest;
        Entries_[index].Token = token;
        return ReactorError::None;
    }

    ReactorError Remove(ReactorFd fd) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize index = Find(fd);
        if (index == Capacity) {
            return ReactorError::NotFound;
        }
        --Count_;
        if (index != Count_) {
            Entries_[index] = Entries_[Count_];
        }
        Entries_[Count_] = Entry{};
        return ReactorError::None;
    }

    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        (void)timeoutMs;
        if (!Valid_) {
            return reactor_detail::MakeWaitError(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return reactor_detail::MakeWaitError(ReactorError::InvalidArgument);
        }
#if !defined(_WIN32)
        pollfd native[Capacity + 1];
        for (usize i = 0; i < Count_; ++i) {
            native[i].fd = Entries_[i].Fd;
            short events = 0;
            if (HasInterest(Entries_[i].Mask, Interest::Readable)) {
                events = static_cast<short>(events | POLLIN);
            }
            if (HasInterest(Entries_[i].Mask, Interest::Writable)) {
                events = static_cast<short>(events | POLLOUT);
            }
            native[i].events = events;
            native[i].revents = 0;
        }
        const usize wakeIndex = Count_;
        native[wakeIndex].fd = Wake_.ReadFd();
        native[wakeIndex].events = POLLIN;
        native[wakeIndex].revents = 0;
        const int waitMs = static_cast<int>(timeoutMs);
        int result = 0;
        for (;;) {
            result = ::poll(native, static_cast<nfds_t>(Count_ + 1), waitMs);
            if (result >= 0) {
                break;
            }
            const int error = ftl::sys::Errno();
            if (error == ftl::sys::EINTR) {
                return reactor_detail::MakeWaitError(ReactorError::Interrupted);
            }
            return reactor_detail::MakeWaitError(reactor_detail::MapErrno(error));
        }
        if (result == 0) {
            return reactor_detail::MakeReady(out, 0);
        }
        if (native[wakeIndex].revents != 0) {
            (void)Wake_.Drain();
        }
        ReadyEvents ready(out, 0);
        for (usize i = 0; i < Count_ && ready.Count < out.size(); ++i) {
            const short revents = native[i].revents;
            if (revents == 0) {
                continue;
            }
            EventMask mask = EventMask::None;
            if ((revents & (POLLIN | POLLRDNORM)) != 0) {
                mask |= EventMask::Readable;
            }
            if ((revents & (POLLOUT | POLLWRNORM)) != 0) {
                mask |= EventMask::Writable;
            }
            if ((revents & POLLERR) != 0) {
                mask |= EventMask::Error;
            }
            if ((revents & POLLHUP) != 0) {
                mask |= EventMask::HangUp;
            }
            if ((revents & POLLNVAL) != 0) {
                mask |= EventMask::Invalid;
            }
            if ((revents & POLLPRI) != 0) {
                mask |= EventMask::Priority;
            }
            if (mask == EventMask::None) {
                continue;
            }
            Event event;
            event.Token = Entries_[i].Token;
            event.Ready = mask;
            out[ready.Count] = event;
            ++ready.Count;
        }
        return Result<ReadyEvents>(static_cast<ReadyEvents&&>(ready));
#else
        return reactor_detail::MakeWaitError(ReactorError::NotSupported);
#endif
    }

    ReactorError Wake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return Wake_.Wake();
    }

    ReactorError DrainWake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return Wake_.Drain();
    }

private:
    struct Entry {
        ReactorFd Fd = reactor_detail::kInvalidReactorFd;
        Interest Mask = Interest::None;
        ReactorToken Token{};
    };

    usize Find(ReactorFd fd) const noexcept {
        for (usize i = 0; i < Count_; ++i) {
            if (Entries_[i].Fd == fd) {
                return i;
            }
        }
        return Capacity;
    }

    Entry Entries_[Capacity];
    usize Count_ = 0;
    reactor_detail::WakePipe Wake_;
    bool Valid_ = false;
    ReactorError LastError_ = ReactorError::None;
};

// ---------------------------------------------------------------------------
// Portable select(2) fallback backend / Переносимый резервный бэкенд select(2)
// Bounded by FD_SETSIZE (1024); descriptors >= 1024 and extra entries fail.
// Ограничен FD_SETSIZE (1024); дескрипторы >= 1024 и лишние записи отклоняются.
// ---------------------------------------------------------------------------
template <usize Capacity = 1024>
class SelectBackend {
public:
#if defined(_WIN32)
    static_assert(Capacity > 0 &&
                      Capacity <= static_cast<usize>(FD_SETSIZE) - 1,
                  "SelectBackend capacity is limited by FD_SETSIZE");
#else
    static_assert(Capacity > 0 && Capacity <= 1024,
                  "SelectBackend capacity is limited by FD_SETSIZE (1024)");
#endif
    static constexpr usize kFdSetSize = 1024;
    static constexpr const char* Name() noexcept { return "select"; }
    static constexpr bool kAsyncIo = false;
    static constexpr usize CapacityValue() noexcept { return Capacity; }
#if defined(_WIN32)
    static constexpr usize kMaxEntries =
        Capacity < (static_cast<usize>(FD_SETSIZE) - 1)
            ? Capacity
            : (static_cast<usize>(FD_SETSIZE) - 1);
#else
    static constexpr usize kMaxEntries = Capacity;
#endif
    static constexpr bool kAvailable = true;

    SelectBackend() noexcept = default;
    ~SelectBackend() noexcept { (void)Close(); }
    SelectBackend(const SelectBackend&) = delete;
    SelectBackend& operator=(const SelectBackend&) = delete;

    ReactorError Init() noexcept {
        if (Valid_) {
            return ReactorError::None;
        }
        const ReactorError error = Wake_.Open();
        if (error != ReactorError::None) {
            LastError_ = error;
            return error;
        }
#if !defined(_WIN32)
        if (Wake_.ReadFd() < 0 || Wake_.ReadFd() >= static_cast<int>(kFdSetSize) ||
            Wake_.WriteFd() < 0 || Wake_.WriteFd() >= static_cast<int>(kFdSetSize)) {
            (void)Wake_.Close();
            LastError_ = ReactorError::Overflow;
            return LastError_;
        }
#endif
        LastError_ = ReactorError::None;
        Valid_ = true;
        return ReactorError::None;
    }

    ReactorError Close() noexcept {
        (void)Wake_.Close();
        Count_ = 0;
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept { return Valid_; }
    ReactorError LastError() const noexcept { return LastError_; }
    const char* ActiveBackendName() const noexcept { return Name(); }
    bool UsingFallback() const noexcept { return false; }
    usize Count() const noexcept { return Count_; }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
#if defined(_WIN32)
        const bool isSocket = WinIsSocket(fd);
        HANDLE pipeHandle = INVALID_HANDLE_VALUE;
        if (!isSocket) {
            pipeHandle = WinCrtHandle(fd);
            if (pipeHandle == INVALID_HANDLE_VALUE) {
                return ReactorError::InvalidArgument;
            }
        }
#else
        if (fd >= static_cast<ReactorFd>(kFdSetSize)) {
            return ReactorError::InvalidArgument;
        }
#endif
        for (usize i = 0; i < Count_; ++i) {
            if (Entries_[i].Fd == fd) {
                return ReactorError::AlreadyExists;
            }
        }
        if (Count_ >= kMaxEntries) {
            return ReactorError::Overflow;
        }
        Entry& entry = Entries_[Count_];
        entry = Entry{};
        entry.Fd = fd;
        entry.Mask = interest;
        entry.Token = token;
#if defined(_WIN32)
        entry.IsSocket = isSocket;
        entry.Handle = pipeHandle;
#endif
        ++Count_;
        return ReactorError::None;
    }

    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize index = Find(fd);
        if (index == Capacity) {
            return ReactorError::NotFound;
        }
        Entries_[index].Mask = interest;
        Entries_[index].Token = token;
        return ReactorError::None;
    }

    ReactorError Remove(ReactorFd fd) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize index = Find(fd);
        if (index == Capacity) {
            return ReactorError::NotFound;
        }
        --Count_;
        if (index != Count_) {
            Entries_[index] = Entries_[Count_];
        }
        Entries_[Count_] = Entry{};
        return ReactorError::None;
    }

    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        (void)timeoutMs;
        if (!Valid_) {
            return reactor_detail::MakeWaitError(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return reactor_detail::MakeWaitError(ReactorError::InvalidArgument);
        }
#if defined(_WIN32)
        return WaitWindows(out, timeoutMs);
#else
        fd_set readSet;
        fd_set writeSet;
        fd_set exceptSet;
        FD_ZERO(&readSet);
        FD_ZERO(&writeSet);
        FD_ZERO(&exceptSet);
        const int wakeFd = Wake_.ReadFd();
        FD_SET(wakeFd, &readSet);
        int maxFd = wakeFd;
        for (usize i = 0; i < Count_; ++i) {
            const int fd = Entries_[i].Fd;
            if (fd < 0 || fd >= static_cast<int>(kFdSetSize)) {
                continue;
            }
            if (HasInterest(Entries_[i].Mask, Interest::Readable)) {
                FD_SET(fd, &readSet);
            }
            if (HasInterest(Entries_[i].Mask, Interest::Writable)) {
                FD_SET(fd, &writeSet);
            }
            FD_SET(fd, &exceptSet);
            if (fd > maxFd) {
                maxFd = fd;
            }
        }
        timeval timeout{};
        timeval* timeoutPtr = nullptr;
        if (timeoutMs >= 0) {
            timeout.tv_sec = static_cast<decltype(timeout.tv_sec)>(timeoutMs / 1000);
            timeout.tv_usec =
                static_cast<decltype(timeout.tv_usec)>((timeoutMs % 1000) * 1000);
            timeoutPtr = &timeout;
        }
        const int result = ::select(maxFd + 1, &readSet, &writeSet, &exceptSet,
                                    timeoutPtr);
        if (result < 0) {
            const int error = ftl::sys::Errno();
            if (error == ftl::sys::EINTR) {
                return reactor_detail::MakeWaitError(ReactorError::Interrupted);
            }
            return reactor_detail::MakeWaitError(reactor_detail::MapErrno(error));
        }
        if (result == 0) {
            return reactor_detail::MakeReady(out, 0);
        }
        if (FD_ISSET(wakeFd, &readSet)) {
            (void)Wake_.Drain();
        }
        ReadyEvents ready(out, 0);
        for (usize i = 0; i < Count_ && ready.Count < out.size(); ++i) {
            const int fd = Entries_[i].Fd;
            EventMask mask = EventMask::None;
            if (FD_ISSET(fd, &readSet)) {
                mask |= EventMask::Readable;
            }
            if (FD_ISSET(fd, &writeSet)) {
                mask |= EventMask::Writable;
            }
            if (FD_ISSET(fd, &exceptSet)) {
                mask |= EventMask::Error;
            }
            if (mask == EventMask::None) {
                continue;
            }
            Event& event = out[ready.Count];
            event.Token = Entries_[i].Token;
            event.Ready = mask;
            ++ready.Count;
        }
        return Result<ReadyEvents>(static_cast<ReadyEvents&&>(ready));
#endif
    }

    ReactorError Wake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return Wake_.Wake();
    }

    ReactorError DrainWake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return Wake_.Drain();
    }

private:
    struct Entry {
        ReactorFd Fd = reactor_detail::kInvalidReactorFd;
        Interest Mask = Interest::None;
        ReactorToken Token{};
#if defined(_WIN32)
        bool IsSocket = false;
        HANDLE Handle = INVALID_HANDLE_VALUE;
#endif
    };

    usize Find(ReactorFd fd) const noexcept {
        for (usize i = 0; i < Count_; ++i) {
            if (Entries_[i].Fd == fd) {
                return i;
            }
        }
        return Capacity;
    }

#if defined(_WIN32)
    static bool WinIsSocket(ReactorFd fd) noexcept {
        int type = 0;
        int typeLength = static_cast<int>(sizeof(type));
        return ::getsockopt(static_cast<SOCKET>(fd), SOL_SOCKET, SO_TYPE,
                            reinterpret_cast<char*>(&type),
                            &typeLength) == 0;
    }

    static HANDLE WinCrtHandle(ReactorFd fd) noexcept {
        if (fd > static_cast<ReactorFd>(0x7FFFFFFFu)) {
            return INVALID_HANDLE_VALUE;
        }
        const ftl::IntPtr raw = static_cast<ftl::IntPtr>(
            ::_get_osfhandle(static_cast<int>(fd)));
        if (raw == -1) {
            return INVALID_HANDLE_VALUE;
        }
        return reinterpret_cast<HANDLE>(raw);
    }

    static EventMask PipeMask(const Entry& entry) noexcept {
        EventMask mask = EventMask::None;
        if (entry.Handle == INVALID_HANDLE_VALUE ||
            entry.Handle == nullptr) {
            return mask;
        }
        if (HasInterest(entry.Mask, Interest::Readable)) {
            DWORD available = 0;
            if (::PeekNamedPipe(entry.Handle, nullptr, 0, nullptr,
                                &available, nullptr) != 0) {
                if (available > 0) {
                    mask |= EventMask::Readable;
                }
            } else {
                const DWORD error = ::GetLastError();
                if (error == ERROR_BROKEN_PIPE ||
                    error == ERROR_PIPE_NOT_CONNECTED) {
                    mask |= EventMask::Readable | EventMask::HangUp;
                }
            }
        }
        if (HasInterest(entry.Mask, Interest::Writable)) {
            mask |= EventMask::Writable;
        }
        return mask;
    }

    Result<ReadyEvents> WaitWindows(ftl::span<Event> out,
                                    i32 timeoutMs) noexcept {
        bool hasPipes = false;
        for (usize i = 0; i < Count_; ++i) {
            if (!Entries_[i].IsSocket) {
                hasPipes = true;
                break;
            }
        }
        const u64 deadlineNs =
            timeoutMs > 0
                ? static_cast<u64>(ftl::sys::MonotonicNs()) +
                      static_cast<u64>(timeoutMs) * static_cast<u64>(1000000)
                : 0;
        for (;;) {
            fd_set readSet;
            fd_set writeSet;
            fd_set exceptSet;
            FD_ZERO(&readSet);
            FD_ZERO(&writeSet);
            FD_ZERO(&exceptSet);
            const SOCKET wakeSocket = Wake_.ReadSocket();
            bool anySocket = false;
            if (wakeSocket != INVALID_SOCKET) {
                FD_SET(wakeSocket, &readSet);
                anySocket = true;
            }
            for (usize i = 0; i < Count_; ++i) {
                const Entry& entry = Entries_[i];
                if (!entry.IsSocket) {
                    continue;
                }
                const SOCKET socket = static_cast<SOCKET>(entry.Fd);
                if (HasInterest(entry.Mask, Interest::Readable)) {
                    FD_SET(socket, &readSet);
                }
                if (HasInterest(entry.Mask, Interest::Writable)) {
                    FD_SET(socket, &writeSet);
                }
                FD_SET(socket, &exceptSet);
                anySocket = true;
            }
            timeval timeout{};
            timeval* timeoutPtr = nullptr;
            if (hasPipes) {
                i32 sliceMs = 1;
                if (timeoutMs == 0) {
                    sliceMs = 0;
                } else if (timeoutMs > 0) {
                    const u64 now =
                        static_cast<u64>(ftl::sys::MonotonicNs());
                    if (now >= deadlineNs) {
                        sliceMs = 0;
                    } else {
                        const u64 remainingNs = deadlineNs - now;
                        const u64 remainingMs =
                            (remainingNs + static_cast<u64>(999999)) /
                            static_cast<u64>(1000000);
                        sliceMs = remainingMs > 1ull
                                      ? 1
                                      : static_cast<i32>(remainingMs);
                    }
                }
                timeout.tv_sec = 0;
                timeout.tv_usec =
                    static_cast<decltype(timeout.tv_usec)>(sliceMs * 1000);
                timeoutPtr = &timeout;
            } else if (timeoutMs >= 0) {
                timeout.tv_sec =
                    static_cast<decltype(timeout.tv_sec)>(timeoutMs / 1000);
                timeout.tv_usec =
                    static_cast<decltype(timeout.tv_usec)>(
                        (timeoutMs % 1000) * 1000);
                timeoutPtr = &timeout;
            }
            if (anySocket) {
                const int result = ::select(
                    0, &readSet, &writeSet, &exceptSet, timeoutPtr);
                if (result == SOCKET_ERROR) {
                    const i32 error = ::WSAGetLastError();
                    if (error == WSAEINTR) {
                        return reactor_detail::MakeWaitError(
                            ReactorError::Interrupted);
                    }
                    return reactor_detail::MakeWaitError(
                        reactor_detail::MapWinsockError(error));
                }
            }
            bool woke = false;
            if (wakeSocket != INVALID_SOCKET &&
                FD_ISSET(wakeSocket, &readSet)) {
                (void)Wake_.Drain();
                woke = true;
            }
            ReadyEvents ready(out, 0);
            for (usize i = 0; i < Count_ && ready.Count < out.size(); ++i) {
                const Entry& entry = Entries_[i];
                EventMask mask = EventMask::None;
                if (entry.IsSocket) {
                    const SOCKET socket = static_cast<SOCKET>(entry.Fd);
                    if (FD_ISSET(socket, &readSet)) {
                        mask |= EventMask::Readable;
                    }
                    if (FD_ISSET(socket, &writeSet)) {
                        mask |= EventMask::Writable;
                    }
                    if (FD_ISSET(socket, &exceptSet)) {
                        mask |= EventMask::Error;
                    }
                } else {
                    mask = PipeMask(entry);
                }
                if (mask == EventMask::None) {
                    continue;
                }
                Event& event = out[ready.Count];
                event.Token = entry.Token;
                event.Ready = mask;
                ++ready.Count;
            }
            if (ready.Count > 0 || woke) {
                return Result<ReadyEvents>(
                    static_cast<ReadyEvents&&>(ready));
            }
            if (timeoutMs == 0) {
                return reactor_detail::MakeReady(out, 0);
            }
            if (!hasPipes) {
                return reactor_detail::MakeReady(out, 0);
            }
            if (timeoutMs > 0 &&
                static_cast<u64>(ftl::sys::MonotonicNs()) >= deadlineNs) {
                return reactor_detail::MakeReady(out, 0);
            }
        }
    }
#endif

    Entry Entries_[Capacity];
    usize Count_ = 0;
    reactor_detail::WakePipe Wake_;
    bool Valid_ = false;
    ReactorError LastError_ = ReactorError::None;
};

// ---------------------------------------------------------------------------
// Linux epoll backend with raw syscalls / Бэкенд Linux epoll на сырых вызовах
// ---------------------------------------------------------------------------
class EpollBackend {
public:
    static constexpr const char* Name() noexcept { return "epoll"; }
    static constexpr bool kAsyncIo = false;
    static constexpr bool kAvailable = FTL_REACTOR_RAW_LINUX != 0;

    EpollBackend() noexcept = default;
    ~EpollBackend() noexcept { (void)Close(); }
    EpollBackend(const EpollBackend&) = delete;
    EpollBackend& operator=(const EpollBackend&) = delete;

    ReactorError Init() noexcept {
        if (Valid_ || UsingFallback_) {
            return ReactorError::None;
        }
        LastError_ = ReactorError::None;
        FallbackReason_ = ReactorError::None;
#if FTL_REACTOR_RAW_LINUX
        const long epfd = ftl::sys::RawSyscall(kSysEpollCreate1, kEpollCloexec);
        if (reactor_detail::RawIsError(epfd)) {
            return InitFallback(reactor_detail::RawError(epfd));
        }
        const long wakeFd =
            ftl::sys::RawSyscall(kSysEventfd2, 0, kEfdNonblock | kEfdCloexec);
        if (reactor_detail::RawIsError(wakeFd)) {
            const ReactorError reason = reactor_detail::RawError(wakeFd);
            (void)ftl::sys::CloseFd(static_cast<int>(epfd));
            return InitFallback(reason);
        }
        EpollFd_ = static_cast<int>(epfd);
        WakeFd_ = static_cast<int>(wakeFd);
        RawEvent wakeEvent{};
        wakeEvent.Events = kEpollIn;
        wakeEvent.Data = reactor_detail::kWakeToken;
        const long addResult =
            EpollCtl(kEpollCtlAdd, WakeFd_, &wakeEvent);
        if (reactor_detail::RawIsError(addResult)) {
            const ReactorError reason = reactor_detail::RawError(addResult);
            (void)ftl::sys::CloseFd(WakeFd_);
            (void)ftl::sys::CloseFd(EpollFd_);
            WakeFd_ = -1;
            EpollFd_ = -1;
            return InitFallback(reason);
        }
        Valid_ = true;
        return ReactorError::None;
#else
        return InitFallback(ReactorError::NotSupported);
#endif
    }

    ReactorError Close() noexcept {
        if (UsingFallback_) {
            const ReactorError error = Fallback_.Close();
            UsingFallback_ = false;
            Valid_ = false;
            FallbackReason_ = ReactorError::None;
            LastError_ = ReactorError::None;
            return error;
        }
        if (EpollFd_ >= 0) {
            (void)ftl::sys::CloseFd(EpollFd_);
            EpollFd_ = -1;
        }
        if (WakeFd_ >= 0) {
            (void)ftl::sys::CloseFd(WakeFd_);
            WakeFd_ = -1;
        }
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept {
        return UsingFallback_ ? Fallback_.IsValid() : Valid_;
    }
    ReactorError LastError() const noexcept {
        return UsingFallback_ ? Fallback_.LastError() : LastError_;
    }
    bool UsingFallback() const noexcept { return UsingFallback_; }
    ReactorError FallbackReason() const noexcept { return FallbackReason_; }
    ReactorFd NativeHandle() const noexcept {
        return UsingFallback_
                   ? reactor_detail::kInvalidReactorFd
                   : static_cast<ReactorFd>(EpollFd_);
    }
    const char* ActiveBackendName() const noexcept {
        return UsingFallback_ ? Fallback_.ActiveBackendName() : Name();
    }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (UsingFallback_) {
            return Fallback_.Add(fd, interest, token);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
#if FTL_REACTOR_RAW_LINUX
        RawEvent native{};
        native.Events = InterestToEpoll(interest);
        native.Data = token.UserData;
        return reactor_detail::RawError(
            EpollCtl(kEpollCtlAdd, fd, &native));
#else
        return ReactorError::NotSupported;
#endif
    }

    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (UsingFallback_) {
            return Fallback_.Modify(fd, interest, token);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
#if FTL_REACTOR_RAW_LINUX
        RawEvent native{};
        native.Events = InterestToEpoll(interest);
        native.Data = token.UserData;
        return reactor_detail::RawError(
            EpollCtl(kEpollCtlMod, fd, &native));
#else
        return ReactorError::NotSupported;
#endif
    }

    ReactorError Remove(ReactorFd fd) noexcept {
        if (UsingFallback_) {
            return Fallback_.Remove(fd);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
#if FTL_REACTOR_RAW_LINUX
        return reactor_detail::RawError(
            EpollCtl(kEpollCtlDel, fd, nullptr));
#else
        return ReactorError::NotSupported;
#endif
    }

    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        (void)timeoutMs;
        if (UsingFallback_) {
            return Fallback_.Wait(out, timeoutMs);
        }
        if (!Valid_) {
            return reactor_detail::MakeWaitError(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return reactor_detail::MakeWaitError(ReactorError::InvalidArgument);
        }
#if FTL_REACTOR_RAW_LINUX
        RawEvent scratch[kWaitBatch];
        const usize limit = out.size() < kWaitBatch ? out.size() : kWaitBatch;
        const long result = EpollWait(EpollFd_, scratch,
                                      static_cast<int>(limit), timeoutMs);
        if (reactor_detail::RawIsError(result)) {
            const ReactorError error = reactor_detail::RawError(result);
            return reactor_detail::MakeWaitError(error);
        }
        if (result == 0) {
            return reactor_detail::MakeReady(out, 0);
        }
        bool woke = false;
        ReadyEvents ready(out, 0);
        const long count = result;
        for (long i = 0; i < count && ready.Count < out.size(); ++i) {
            const RawEvent& native = scratch[i];
            if (native.Data == reactor_detail::kWakeToken) {
                woke = true;
                continue;
            }
            Event& event = out[ready.Count];
            event.Token = ReactorToken(native.Data);
            event.Ready = EpollToEventMask(native.Events);
            ++ready.Count;
        }
        if (woke) {
            (void)DrainWake();
        }
        return Result<ReadyEvents>(static_cast<ReadyEvents&&>(ready));
#else
        (void)out;
        return reactor_detail::MakeWaitError(ReactorError::NotSupported);
#endif
    }

    ReactorError Wake() noexcept {
        if (UsingFallback_) {
            return Fallback_.Wake();
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return EventfdWake(WakeFd_);
    }

    ReactorError DrainWake() noexcept {
        if (UsingFallback_) {
            return Fallback_.DrainWake();
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return EventfdDrain(WakeFd_);
    }

private:
    static constexpr usize kWaitBatch = 512;
#if FTL_REACTOR_RAW_LINUX
#  if defined(__x86_64__)
    static constexpr long kSysEpollCreate1 = 291;
    static constexpr long kSysEpollCtl = 233;
    static constexpr long kSysEpollWait = 232;
    static constexpr long kSysEventfd2 = 290;
#  else
    static constexpr long kSysEpollCreate1 = 20;
    static constexpr long kSysEpollCtl = 21;
    static constexpr long kSysEpollPwait = 22;
    static constexpr long kSysEventfd2 = 19;
#  endif
    static constexpr long kEpollCtlAdd = 1;
    static constexpr long kEpollCtlDel = 2;
    static constexpr long kEpollCtlMod = 3;
    static constexpr long kEpollCloexec = 0x80000;
    static constexpr long kEfdNonblock = 0x800;
    static constexpr long kEfdCloexec = 0x80000;
    static constexpr u32 kEpollIn = 0x001u;
    static constexpr u32 kEpollOut = 0x004u;
    static constexpr u32 kEpollErr = 0x008u;
    static constexpr u32 kEpollHup = 0x010u;
    static constexpr u32 kEpollPri = 0x002u;
    static constexpr u32 kEpollRdhup = 0x2000u;
    static constexpr u32 kEpollEt = 1u << 31;
    static constexpr u32 kEpollOneShot = 1u << 30;

    struct __attribute__((packed)) RawEvent {
        u32 Events;
        u64 Data;
    };
    static_assert(sizeof(RawEvent) == 12, "epoll_event ABI size");

    long EpollCtl(long operation, int fd, RawEvent* event) noexcept {
        return ftl::sys::RawSyscall(kSysEpollCtl,
                                   static_cast<long>(EpollFd_),
                                   operation,
                                   static_cast<long>(fd),
                                   static_cast<long>(reinterpret_cast<ftl::IntPtr>(event)));
    }

    long EpollWait(int epfd, RawEvent* events, int maxEvents,
                   i32 timeoutMs) noexcept {
#  if defined(__x86_64__)
        return ftl::sys::RawSyscall(
            kSysEpollWait, static_cast<long>(epfd),
            static_cast<long>(reinterpret_cast<ftl::IntPtr>(events)),
            static_cast<long>(maxEvents), static_cast<long>(timeoutMs));
#  else
        return ftl::sys::RawSyscall(
            kSysEpollPwait, static_cast<long>(epfd),
            static_cast<long>(reinterpret_cast<ftl::IntPtr>(events)),
            static_cast<long>(maxEvents), static_cast<long>(timeoutMs), 0, 8);
#  endif
    }
#endif

    static u32 InterestToEpoll(Interest interest) noexcept {
        u32 events = 0;
        if (HasInterest(interest, Interest::Readable)) {
            events |= 0x001u;
        }
        if (HasInterest(interest, Interest::Writable)) {
            events |= 0x004u;
        }
        if (HasInterest(interest, Interest::EdgeTriggered)) {
            events |= 1u << 31;
        }
        if (HasInterest(interest, Interest::OneShot)) {
            events |= 1u << 30u;
        }
        return events;
    }

    static EventMask EpollToEventMask(u32 events) noexcept {
        static constexpr u32 kLowMap[16] = {
            0u,  1u,  32u, 33u,
            2u,  3u,  34u, 35u,
            4u,  5u,  36u, 37u,
            6u,  7u,  38u, 39u
        };
        EventMask mask =
            static_cast<EventMask>(kLowMap[events & 0x000Fu]);
        if ((events & (0x010u | 0x2000u)) != 0) {
            mask |= EventMask::HangUp;
        }
        return mask;
    }

    ReactorError InitFallback(ReactorError reason) noexcept {
        const ReactorError fallbackError = Fallback_.Init();
        if (fallbackError != ReactorError::None) {
            LastError_ = fallbackError;
            FallbackReason_ = reason;
            UsingFallback_ = false;
            Valid_ = false;
            return fallbackError;
        }
        UsingFallback_ = true;
        Valid_ = true;
        FallbackReason_ = reason;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    static ReactorError EventfdWake(int fd) noexcept {
        if (fd < 0) {
            return ReactorError::Closed;
        }
        const u64 one = 1;
        for (;;) {
            const long r = ftl::sys::WriteFd(fd, &one, sizeof(one));
            if (r == static_cast<long>(sizeof(one))) {
                return ReactorError::None;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            if (r < 0) {
                return reactor_detail::MapErrno(static_cast<int>(-r));
            }
            return ReactorError::IoError;
        }
    }

    static ReactorError EventfdDrain(int fd) noexcept {
        if (fd < 0) {
            return ReactorError::Closed;
        }
        for (;;) {
            u64 value = 0;
            const long r = ftl::sys::ReadFd(fd, &value, sizeof(value));
            if (r == static_cast<long>(sizeof(value))) {
                continue;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            if (r < 0) {
                return reactor_detail::MapErrno(static_cast<int>(-r));
            }
            return ReactorError::None;
        }
    }

    PollBackend<1024> Fallback_{};
    int EpollFd_ = -1;
    int WakeFd_ = -1;
    bool Valid_ = false;
    bool UsingFallback_ = false;
    ReactorError LastError_ = ReactorError::None;
    ReactorError FallbackReason_ = ReactorError::None;
};

// ---------------------------------------------------------------------------
// kqueue backend (BSD/macOS) / Бэкенд kqueue (BSD/macOS)
// ---------------------------------------------------------------------------
class KqueueBackend {
public:
    static constexpr const char* Name() noexcept { return "kqueue"; }
    static constexpr bool kAsyncIo = false;
    static constexpr bool kAvailable = FTL_REACTOR_BSD != 0;

    KqueueBackend() noexcept = default;
    ~KqueueBackend() noexcept { (void)Close(); }
    KqueueBackend(const KqueueBackend&) = delete;
    KqueueBackend& operator=(const KqueueBackend&) = delete;

    ReactorError Init() noexcept {
#if FTL_REACTOR_BSD
        if (Valid_) {
            return ReactorError::None;
        }
        QueueFd_ = ::kqueue();
        if (QueueFd_ < 0) {
            LastError_ = reactor_detail::MapErrno(ftl::sys::Errno());
            return LastError_;
        }
        const int flags = ::fcntl(QueueFd_, F_GETFD, 0);
        if (flags >= 0) {
            (void)::fcntl(QueueFd_, F_SETFD, flags | FD_CLOEXEC);
        }
#if FTL_REACTOR_KQUEUE_USER_WAKE
        struct kevent change;
        EV_SET(&change, kWakeUserIdent, EVFILT_USER,
               static_cast<u16>(EV_ADD | EV_ENABLE | EV_CLEAR), 0, 0,
               WakeUdata());
        if (::kevent(QueueFd_, &change, 1, nullptr, 0, nullptr) < 0) {
            const ReactorError error = reactor_detail::MapErrno(ftl::sys::Errno());
            (void)::close(QueueFd_);
            QueueFd_ = -1;
            LastError_ = error;
            return error;
        }
        reactor_detail::StoreU32Release(&WakePending_, 0);
#else
        const ReactorError wakeError = Wake_.Open();
        if (wakeError != ReactorError::None) {
            (void)::close(QueueFd_);
            QueueFd_ = -1;
            LastError_ = wakeError;
            return LastError_;
        }
        struct kevent change;
        EV_SET(&change, static_cast<ftl::UintPtr>(Wake_.ReadFd()), EVFILT_READ,
               EV_ADD | EV_ENABLE, 0, 0, WakeUdata());
        if (::kevent(QueueFd_, &change, 1, nullptr, 0, nullptr) < 0) {
            const ReactorError error = reactor_detail::MapErrno(ftl::sys::Errno());
            (void)Wake_.Close();
            (void)::close(QueueFd_);
            QueueFd_ = -1;
            LastError_ = error;
            return error;
        }
#endif
        FilterClear();
        LastError_ = ReactorError::None;
        Valid_ = true;
        return ReactorError::None;
#else
        LastError_ = ReactorError::NotSupported;
        return LastError_;
#endif
    }

    ReactorError Close() noexcept {
#if FTL_REACTOR_BSD
#  if !FTL_REACTOR_KQUEUE_USER_WAKE
        (void)Wake_.Close();
#  endif
        if (QueueFd_ >= 0) {
            (void)::close(QueueFd_);
            QueueFd_ = -1;
        }
        FilterClear();
        reactor_detail::StoreU32Release(&WakePending_, 0);
#endif
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept { return Valid_; }
    ReactorError LastError() const noexcept { return LastError_; }
    const char* ActiveBackendName() const noexcept { return Name(); }
    bool UsingFallback() const noexcept { return false; }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
        const usize index = FilterFind(fd);
        if (index != kFilterCacheSize) {
            bool present = false;
            const ReactorError probeError =
                CheckFiltersPresent(fd, FilterSlots_[index].Mask, &present);
            if (probeError != ReactorError::None) {
                return probeError;
            }
            if (present) {
                return ReactorError::AlreadyExists;
            }
            FilterErase(fd);
        }
        struct kevent changes[4];
        const int count =
            BuildDesiredChanges(changes, fd, interest, token, 0u, true);
        if (count != 0) {
            const ReactorError error = ApplyChanges(changes, count);
            if (error != ReactorError::None) {
                return error;
            }
        }
        (void)FilterStore(fd, static_cast<u32>(interest), token);
        return ReactorError::None;
#else
        (void)fd;
        (void)interest;
        (void)token;
        return reactor_detail::Inactive(LastError_);
#endif
    }

    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
        const usize index = FilterFind(fd);
        if (index == kFilterCacheSize) {
            return ReactorError::NotFound;
        }
        bool present = false;
        const ReactorError probeError =
            CheckFiltersPresent(fd, FilterSlots_[index].Mask, &present);
        if (probeError != ReactorError::None) {
            return probeError;
        }
        if (!present) {
            FilterErase(fd);
            return ReactorError::NotFound;
        }
        struct kevent changes[4];
        const FilterSlot& old = FilterSlots_[index];
        if (old.Mask == static_cast<u32>(interest) &&
            old.Token == token) {
            return ReactorError::None;
        }
        const int count = BuildDesiredChanges(changes, fd, interest, token,
                                              old.Mask, true);
        if (count != 0) {
            const ReactorError error = ApplyChanges(changes, count);
            if (error != ReactorError::None) {
                return error;
            }
        }
        (void)FilterStore(fd, static_cast<u32>(interest), token);
        return ReactorError::None;
#else
        (void)fd;
        (void)interest;
        (void)token;
        return reactor_detail::Inactive(LastError_);
#endif
    }

    ReactorError Remove(ReactorFd fd) noexcept {
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
        struct kevent changes[2];
        int count = 0;
        const usize index = FilterFind(fd);
        if (index != kFilterCacheSize) {
            const FilterSlot& old = FilterSlots_[index];
            if (HasInterest(static_cast<Interest>(old.Mask),
                            Interest::Readable)) {
                AppendChange(changes, &count, fd, EVFILT_READ,
                             static_cast<u16>(EV_DELETE), ReactorToken{});
            }
            if (HasInterest(static_cast<Interest>(old.Mask),
                            Interest::Writable)) {
                AppendChange(changes, &count, fd, EVFILT_WRITE,
                             static_cast<u16>(EV_DELETE), ReactorToken{});
            }
            FilterErase(fd);
        } else {
            AppendChange(changes, &count, fd, EVFILT_READ,
                         static_cast<u16>(EV_DELETE), ReactorToken{});
            AppendChange(changes, &count, fd, EVFILT_WRITE,
                         static_cast<u16>(EV_DELETE), ReactorToken{});
        }
        if (count != 0) {
            (void)ApplyChanges(changes, count);
        }
        return ReactorError::None;
#else
        (void)fd;
        return reactor_detail::Inactive(LastError_);
#endif
    }

    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        (void)timeoutMs;
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::MakeWaitError(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return reactor_detail::MakeWaitError(ReactorError::InvalidArgument);
        }
        struct kevent scratch[kWaitBatch];
        const usize limit = out.size() < kWaitBatch ? out.size() : kWaitBatch;
        struct timespec timeout{};
        struct timespec* timeoutPtr = nullptr;
        if (timeoutMs >= 0) {
            timeout.tv_sec = timeoutMs / 1000;
            timeout.tv_nsec =
                static_cast<long>((timeoutMs % 1000) * 1000000);
            timeoutPtr = &timeout;
        }
        const int result = ::kevent(QueueFd_, nullptr, 0, scratch,
                                    static_cast<int>(limit), timeoutPtr);
        if (result < 0) {
            const ReactorError error =
                reactor_detail::MapErrno(ftl::sys::Errno());
            return reactor_detail::MakeWaitError(error);
        }
        if (result == 0) {
            return reactor_detail::MakeReady(out, 0);
        }
        bool woke = false;
        ReadyEvents ready(out, 0);
        for (int i = 0; i < result && ready.Count < out.size(); ++i) {
            const struct kevent& event = scratch[i];
#if FTL_REACTOR_KQUEUE_USER_WAKE
            if (event.filter == EVFILT_USER) {
                if (reactor_detail::ExchangeU32AcqRel(&WakePending_, 0) != 0) {
                    woke = true;
                }
                continue;
            }
#else
            if (event.udata == WakeUdata()) {
                woke = true;
                continue;
            }
#endif
            EventMask mask = EventMask::None;
            if (event.filter == EVFILT_READ) {
                mask |= EventMask::Readable;
            } else if (event.filter == EVFILT_WRITE) {
                mask |= EventMask::Writable;
            }
            if ((event.flags & EV_EOF) != 0) {
                mask |= EventMask::HangUp;
            }
            if ((event.flags & EV_ERROR) != 0) {
                mask |= EventMask::Error;
            }
            if (mask == EventMask::None) {
                continue;
            }
            Event& converted = out[ready.Count];
            converted.Token = ReactorToken(
                static_cast<u64>(reinterpret_cast<ftl::UintPtr>(event.udata)));
            converted.Ready = mask;
            ++ready.Count;
        }
#if !FTL_REACTOR_KQUEUE_USER_WAKE
        if (woke) {
            (void)Wake_.Drain();
        }
#else
        (void)woke;
#endif
        return Result<ReadyEvents>(static_cast<ReadyEvents&&>(ready));
#else
        (void)out;
        (void)timeoutMs;
        return reactor_detail::MakeWaitError(
            reactor_detail::Inactive(LastError_));
#endif
    }

    ReactorError Wake() noexcept {
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
#  if FTL_REACTOR_KQUEUE_USER_WAKE
        reactor_detail::StoreU32Release(&WakePending_, 1);
        struct kevent change;
        EV_SET(&change, kWakeUserIdent, EVFILT_USER, 0,
               static_cast<u32>(NOTE_TRIGGER), 0, nullptr);
        if (::kevent(QueueFd_, &change, 1, nullptr, 0, nullptr) < 0) {
            const ReactorError error =
                reactor_detail::MapErrno(ftl::sys::Errno());
            (void)reactor_detail::ExchangeU32AcqRel(&WakePending_, 0);
            return error;
        }
        return ReactorError::None;
#  else
        return Wake_.Wake();
#  endif
#else
        return reactor_detail::Inactive(LastError_);
#endif
    }

    ReactorError DrainWake() noexcept {
#if FTL_REACTOR_BSD
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
#  if FTL_REACTOR_KQUEUE_USER_WAKE
        (void)reactor_detail::ExchangeU32AcqRel(&WakePending_, 0);
        struct kevent changes[2];
        EV_SET(&changes[0], kWakeUserIdent, EVFILT_USER,
               static_cast<u16>(EV_DELETE), 0, 0, nullptr);
        EV_SET(&changes[1], kWakeUserIdent, EVFILT_USER,
               static_cast<u16>(EV_ADD | EV_ENABLE | EV_CLEAR), 0, 0,
               WakeUdata());
        if (::kevent(QueueFd_, changes, 2, nullptr, 0, nullptr) < 0) {
            return reactor_detail::MapErrno(ftl::sys::Errno());
        }
        return ReactorError::None;
#  else
        return Wake_.Drain();
#  endif
#else
        return reactor_detail::Inactive(LastError_);
#endif
    }

private:
    static constexpr usize kWaitBatch = 512;
#if FTL_REACTOR_BSD
    static constexpr usize kFilterCacheSize = 16384;
    static constexpr ReactorFd kFilterEmpty = -1;
    static constexpr ReactorFd kFilterTombstone = -2;
    static constexpr ftl::UintPtr kWakeUserIdent = 1;

    struct FilterSlot {
        ReactorFd Fd = kFilterEmpty;
        u32 Mask = 0;
        ReactorToken Token{};
    };

    static void* WakeUdata() noexcept {
        return reinterpret_cast<void*>(
            static_cast<ftl::UintPtr>(reactor_detail::kWakeToken));
    }

    static u32 FilterHash(ReactorFd fd) noexcept {
        u32 x = static_cast<u32>(fd);
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x & static_cast<u32>(kFilterCacheSize - 1);
    }

    usize FilterFind(ReactorFd fd) const noexcept {
        u32 index = FilterHash(fd);
        for (usize probe = 0; probe < kFilterCacheSize; ++probe) {
            const FilterSlot& slot = FilterSlots_[index];
            if (slot.Fd == kFilterEmpty) {
                return kFilterCacheSize;
            }
            if (slot.Fd == fd) {
                return static_cast<usize>(index);
            }
            index = (index + 1u) &
                    static_cast<u32>(kFilterCacheSize - 1);
        }
        return kFilterCacheSize;
    }

    bool FilterStore(ReactorFd fd, u32 mask, ReactorToken token) noexcept {
        u32 index = FilterHash(fd);
        usize firstTombstone = kFilterCacheSize;
        for (usize probe = 0; probe < kFilterCacheSize; ++probe) {
            FilterSlot& slot = FilterSlots_[index];
            if (slot.Fd == fd) {
                slot.Mask = mask;
                slot.Token = token;
                return true;
            }
            if (slot.Fd == kFilterTombstone &&
                firstTombstone == kFilterCacheSize) {
                firstTombstone = static_cast<usize>(index);
            }
            if (slot.Fd == kFilterEmpty) {
                const usize target =
                    firstTombstone != kFilterCacheSize
                        ? firstTombstone
                        : static_cast<usize>(index);
                FilterSlots_[target].Fd = fd;
                FilterSlots_[target].Mask = mask;
                FilterSlots_[target].Token = token;
                return true;
            }
            index = (index + 1u) &
                    static_cast<u32>(kFilterCacheSize - 1);
        }
        if (firstTombstone != kFilterCacheSize) {
            FilterSlots_[firstTombstone].Fd = fd;
            FilterSlots_[firstTombstone].Mask = mask;
            FilterSlots_[firstTombstone].Token = token;
            return true;
        }
        return false;
    }

    void FilterErase(ReactorFd fd) noexcept {
        const usize index = FilterFind(fd);
        if (index != kFilterCacheSize) {
            FilterSlots_[index].Fd = kFilterTombstone;
            FilterSlots_[index].Mask = 0;
            FilterSlots_[index].Token = ReactorToken{};
        }
    }

    ReactorError CheckFiltersPresent(ReactorFd fd, u32 mask,
                                     bool* present) noexcept {
        *present = false;
        struct kevent changes[2];
        int count = 0;
        if (HasInterest(static_cast<Interest>(mask), Interest::Readable)) {
            AppendChange(changes, &count, fd, EVFILT_READ,
                         static_cast<u16>(EV_ENABLE), ReactorToken{});
        }
        if (HasInterest(static_cast<Interest>(mask), Interest::Writable)) {
            AppendChange(changes, &count, fd, EVFILT_WRITE,
                         static_cast<u16>(EV_ENABLE), ReactorToken{});
        }
        if (count == 0) {
            *present = ::fcntl(fd, F_GETFD) >= 0;
            return ReactorError::None;
        }
        struct timespec zero{};
        const int result = ::kevent(QueueFd_, changes, count, nullptr, 0,
                                    &zero);
        if (result < 0) {
            const int code = ftl::sys::Errno();
            if (code == ftl::sys::ENOENT || code == ftl::sys::EBADF) {
                return ReactorError::None;
            }
            return reactor_detail::MapErrno(code);
        }
        *present = true;
        return ReactorError::None;
    }

    void FilterClear() noexcept {
        for (usize i = 0; i < kFilterCacheSize; ++i) {
            FilterSlots_[i] = FilterSlot{};
        }
    }

    static void AppendChange(struct kevent* changes, int* count,
                             ReactorFd fd, i16 filter, u16 flags,
                             ReactorToken token) noexcept {
        EV_SET(&changes[*count], static_cast<ftl::UintPtr>(fd), filter, flags,
               0, 0, reinterpret_cast<void*>(
                         static_cast<ftl::UintPtr>(token.UserData)));
        ++(*count);
    }

    static int BuildDesiredChanges(struct kevent* changes, ReactorFd fd,
                                   Interest interest, ReactorToken token,
                                   u32 oldMask, bool hasOld) noexcept {
        int count = 0;
        u16 flags = static_cast<u16>(EV_ADD | EV_ENABLE);
        if (HasInterest(interest, Interest::EdgeTriggered)) {
            flags = static_cast<u16>(flags | EV_CLEAR);
        }
        if (HasInterest(interest, Interest::OneShot)) {
            flags = static_cast<u16>(flags | EV_ONESHOT);
        }
        const u32 mask = static_cast<u32>(interest);
        if ((mask & static_cast<u32>(Interest::Readable)) != 0) {
            AppendChange(changes, &count, fd, EVFILT_READ, flags, token);
        } else if (hasOld &&
                   (oldMask & static_cast<u32>(Interest::Readable)) != 0) {
            AppendChange(changes, &count, fd, EVFILT_READ,
                         static_cast<u16>(EV_DELETE), ReactorToken{});
        }
        if ((mask & static_cast<u32>(Interest::Writable)) != 0) {
            AppendChange(changes, &count, fd, EVFILT_WRITE, flags, token);
        } else if (hasOld &&
                   (oldMask & static_cast<u32>(Interest::Writable)) != 0) {
            AppendChange(changes, &count, fd, EVFILT_WRITE,
                         static_cast<u16>(EV_DELETE), ReactorToken{});
        }
        return count;
    }

    ReactorError ApplyChanges(const struct kevent* changes,
                              int count) noexcept {
        if (count == 0) {
            return ReactorError::None;
        }
        struct kevent errors[4];
        const int result =
            ::kevent(QueueFd_, changes, count, errors, count, nullptr);
        if (result < 0) {
            return reactor_detail::MapErrno(ftl::sys::Errno());
        }
        for (int i = 0; i < result && i < count; ++i) {
            if ((errors[i].flags & EV_ERROR) == 0 || errors[i].data == 0) {
                continue;
            }
            const int code = static_cast<int>(errors[i].data);
            if (code == ftl::sys::ENOENT) {
                continue;
            }
            return reactor_detail::MapErrno(code);
        }
        return ReactorError::None;
    }
#endif

    [[maybe_unused]] int QueueFd_ = -1;
    [[maybe_unused]] reactor_detail::WakePipe Wake_;
    [[maybe_unused]] u32 WakePending_ = 0;
#if FTL_REACTOR_BSD
    [[maybe_unused]] FilterSlot FilterSlots_[kFilterCacheSize];
#endif
    bool Valid_ = false;
    ReactorError LastError_ = ReactorError::None;
};

// ---------------------------------------------------------------------------
// Linux io_uring backend with epoll runtime fallback / Бэкенд io_uring с откатом на epoll
// ---------------------------------------------------------------------------
namespace reactor_detail {

struct IoUringSqeAbi {
    u8 Opcode;
    u8 Flags;
    u16 IoPrio;
    i32 Fd;
    u64 Off;
    u64 Addr;
    u32 Len;
    u32 RwFlags;
    u64 UserData;
    u16 BufIndex;
    u16 Personality;
    i32 SpliceFdIn;
    u64 Addr3;
    u64 Pad2;
};
static_assert(sizeof(IoUringSqeAbi) == 64, "io_uring_sqe ABI size");

struct IoUringCqeAbi {
    u64 UserData;
    i32 Result;
    u32 Flags;
};
static_assert(sizeof(IoUringCqeAbi) == 16, "io_uring_cqe ABI size");

struct IoUringSqOffsetsAbi {
    u32 Head;
    u32 Tail;
    u32 RingMask;
    u32 RingEntries;
    u32 Flags;
    u32 Dropped;
    u32 Array;
    u32 Resv1;
    u64 UserAddr;
};
static_assert(sizeof(IoUringSqOffsetsAbi) == 40, "io_uring sq offsets size");

struct IoUringCqOffsetsAbi {
    u32 Head;
    u32 Tail;
    u32 RingMask;
    u32 RingEntries;
    u32 Overflow;
    u32 Cqes;
    u32 Flags;
    u32 Resv1;
    u64 UserAddr;
};
static_assert(sizeof(IoUringCqOffsetsAbi) == 40, "io_uring cq offsets size");

struct IoUringParamsAbi {
    u32 SqEntries;
    u32 CqEntries;
    u32 Flags;
    u32 SqThreadCpu;
    u32 SqThreadIdle;
    u32 Features;
    u32 WqFd;
    u32 Resv[3];
    IoUringSqOffsetsAbi SqOff;
    IoUringCqOffsetsAbi CqOff;
};
static_assert(sizeof(IoUringParamsAbi) == 120, "io_uring_params ABI size");

struct IoUringGeteventsArgAbi {
    u64 Sigmask;
    u32 SigmaskSz;
    u32 Pad;
    u64 Ts;
};

inline constexpr u8 kIoringOpPollAdd = 6;
inline constexpr u8 kIoringOpPollRemove = 7;
inline constexpr u8 kIoringOpAccept = 13;
inline constexpr u8 kIoringOpAsyncCancel = 14;
inline constexpr u8 kIoringOpRead = 22;
inline constexpr u8 kIoringOpWrite = 23;
inline constexpr u8 kIoringOpSend = 26;
inline constexpr u8 kIoringOpRecv = 27;
inline constexpr u32 kIoringMsgNoSignal = 0x4000u;
inline constexpr u64 kIoringOffSqRing = 0;
inline constexpr u64 kIoringOffCqRing = 0x8000000ull;
inline constexpr u64 kIoringOffSqes = 0x10000000ull;
inline constexpr u32 kIoringEnterGetevents = 1u << 0;
inline constexpr u32 kIoringEnterExtArg = 1u << 3;
inline constexpr u32 kIoringSetupCoopTaskrun = 1u << 8;
inline constexpr u32 kIoringSetupSingleIssuer = 1u << 12;
inline constexpr u32 kIoringSetupDeferTaskrun = 1u << 13;
inline constexpr u32 kIoringFeatureSingleMmap = 1u << 0;
inline constexpr u32 kIoringFeatureExtArg = 1u << 8;
inline constexpr long kSysIoUringSetup = 425;
inline constexpr long kSysIoUringEnter = 426;
inline constexpr long kSysIoUringRegister = 427;
#if defined(__x86_64__)
inline constexpr long kSysEventfd2Arch = 290;
#else
inline constexpr long kSysEventfd2Arch = 19;
#endif
inline constexpr long kEfdNonblock = 0x800;
inline constexpr long kEfdCloexec = 0x80000;
inline constexpr long kEpollCloexec = 0x80000;

#if FTL_REACTOR_TEST_HOOKS
struct IoUringTestHooks {
    void* Context = nullptr;
    long (*Enter)(void* context, long fd, u32 toSubmit, u32 minComplete,
                  u32 flags, long arg, long argSize) noexcept = nullptr;
    bool (*FailQueuePollAdd)(void* context) noexcept = nullptr;
};

inline IoUringTestHooks* gIoUringTestHooks = nullptr;

inline long IoUringEnterCall(long fd, u32 toSubmit, u32 minComplete,
                             u32 flags, long arg, long argSize) noexcept {
    if (gIoUringTestHooks != nullptr && gIoUringTestHooks->Enter != nullptr) {
        return gIoUringTestHooks->Enter(gIoUringTestHooks->Context, fd,
                                        toSubmit, minComplete, flags, arg,
                                        argSize);
    }
    return ftl::sys::RawSyscall(
        kSysIoUringEnter, fd, static_cast<long>(toSubmit),
        static_cast<long>(minComplete), static_cast<long>(flags), arg,
        argSize);
}
#endif

} // namespace reactor_detail

template <usize Capacity = 1024>
class IoUringBackend {
public:
    static_assert(Capacity > 0 && Capacity < 0xFFFDu,
                  "IoUringBackend capacity must fit the user_data slot field");
    static constexpr const char* Name() noexcept { return "io_uring"; }
    static constexpr bool kAvailable = FTL_REACTOR_RAW_LINUX != 0;
    static constexpr bool kAsyncIo = FTL_REACTOR_RAW_LINUX != 0;
    static constexpr u64 kInternalTag = 1ull << 63;
    static constexpr u64 kWakeUserData = kInternalTag | 0xFFFFull;
    static constexpr u64 kIgnoredUserData = kInternalTag | 0xFFFEull;

    IoUringBackend() noexcept = default;
    ~IoUringBackend() noexcept { (void)Close(); }
    IoUringBackend(const IoUringBackend&) = delete;
    IoUringBackend& operator=(const IoUringBackend&) = delete;

    ReactorError Init() noexcept {
        if (Valid_ || UsingFallback_) {
            return ReactorError::None;
        }
        LastError_ = ReactorError::None;
        FallbackReason_ = ReactorError::None;
#if FTL_REACTOR_RAW_LINUX
        reactor_detail::IoUringParamsAbi params{};
        params.Flags = reactor_detail::kIoringSetupSingleIssuer |
                       reactor_detail::kIoringSetupDeferTaskrun;
        long fd = ftl::sys::RawSyscall(
            reactor_detail::kSysIoUringSetup, kRingEntries,
            static_cast<long>(reinterpret_cast<ftl::IntPtr>(&params)));
        if (reactor_detail::RawIsError(fd) &&
            reactor_detail::RawError(fd) == ReactorError::InvalidArgument) {
            params = reactor_detail::IoUringParamsAbi{};
            params.Flags = reactor_detail::kIoringSetupSingleIssuer;
            fd = ftl::sys::RawSyscall(
                reactor_detail::kSysIoUringSetup, kRingEntries,
                static_cast<long>(reinterpret_cast<ftl::IntPtr>(&params)));
        }
        if (reactor_detail::RawIsError(fd) &&
            reactor_detail::RawError(fd) == ReactorError::InvalidArgument) {
            params = reactor_detail::IoUringParamsAbi{};
            params.Flags = reactor_detail::kIoringSetupCoopTaskrun;
            fd = ftl::sys::RawSyscall(
                reactor_detail::kSysIoUringSetup, kRingEntries,
                static_cast<long>(reinterpret_cast<ftl::IntPtr>(&params)));
        }
        if (reactor_detail::RawIsError(fd) &&
            reactor_detail::RawError(fd) == ReactorError::InvalidArgument) {
            params = reactor_detail::IoUringParamsAbi{};
            fd = ftl::sys::RawSyscall(
                reactor_detail::kSysIoUringSetup, kRingEntries,
                static_cast<long>(reinterpret_cast<ftl::IntPtr>(&params)));
        }
        if (reactor_detail::RawIsError(fd)) {
            return InitFallback(reactor_detail::RawError(fd));
        }
        RingFd_ = static_cast<int>(fd);
        if (params.SqEntries == 0 || params.CqEntries == 0) {
            ResetRing();
            return InitFallback(ReactorError::InvalidArgument);
        }
        const usize sqRingSize =
            static_cast<usize>(params.SqOff.Array) +
            static_cast<usize>(params.SqEntries) * sizeof(u32);
        const usize cqRingSize =
            static_cast<usize>(params.CqOff.Cqes) +
            static_cast<usize>(params.CqEntries) * sizeof(reactor_detail::IoUringCqeAbi);
        const usize sqesSize =
            static_cast<usize>(params.SqEntries) *
            sizeof(reactor_detail::IoUringSqeAbi);
        const bool singleMmap =
            (params.Features & reactor_detail::kIoringFeatureSingleMmap) != 0;
        const long mappedSq = ftl::sys::MmapRaw(
            nullptr, sqRingSize,
            ftl::sys::ProtRead | ftl::sys::ProtWrite,
            ftl::sys::MapShared | ftl::sys::MapPopulate, RingFd_,
            static_cast<Int64>(reactor_detail::kIoringOffSqRing));
        if (reactor_detail::RawIsError(mappedSq)) {
            const ReactorError reason = reactor_detail::RawError(mappedSq);
            ResetRing();
            return InitFallback(reason);
        }
        SqPtr_ = reinterpret_cast<void*>(static_cast<ftl::UintPtr>(mappedSq));
        SqMapSize_ = sqRingSize;
        if (singleMmap) {
            CqPtr_ = SqPtr_;
            CqMapSize_ = 0;
            if (cqRingSize > SqMapSize_) {
                SqMapSize_ = cqRingSize;
            }
        } else {
            const long mappedCq = ftl::sys::MmapRaw(
                nullptr, cqRingSize,
                ftl::sys::ProtRead | ftl::sys::ProtWrite,
                ftl::sys::MapShared | ftl::sys::MapPopulate, RingFd_,
                static_cast<Int64>(reactor_detail::kIoringOffCqRing));
            if (reactor_detail::RawIsError(mappedCq)) {
                const ReactorError reason = reactor_detail::RawError(mappedCq);
                ResetRing();
                return InitFallback(reason);
            }
            CqPtr_ = reinterpret_cast<void*>(static_cast<ftl::UintPtr>(mappedCq));
            CqMapSize_ = cqRingSize;
        }
        const long mappedSqes = ftl::sys::MmapRaw(
            nullptr, sqesSize,
            ftl::sys::ProtRead | ftl::sys::ProtWrite,
            ftl::sys::MapShared | ftl::sys::MapPopulate, RingFd_,
            static_cast<Int64>(reactor_detail::kIoringOffSqes));
        if (reactor_detail::RawIsError(mappedSqes)) {
            const ReactorError reason = reactor_detail::RawError(mappedSqes);
            ResetRing();
            return InitFallback(reason);
        }
        SqePtr_ = reinterpret_cast<void*>(static_cast<ftl::UintPtr>(mappedSqes));
        SqeMapSize_ = sqesSize;
        BindPointers(params);
        ExtArg_ = (params.Features & reactor_detail::kIoringFeatureExtArg) != 0;
        SqTailLocal_ = reactor_detail::LoadU32Acquire(SqTailPtr_);
        CqHeadLocal_ = reactor_detail::LoadU32Acquire(CqHeadPtr_);
        const long wakeFd = ftl::sys::RawSyscall(
            reactor_detail::kSysEventfd2Arch, 0,
            reactor_detail::kEfdNonblock | reactor_detail::kEfdCloexec);
        if (reactor_detail::RawIsError(wakeFd)) {
            const ReactorError reason = reactor_detail::RawError(wakeFd);
            ResetRing();
            return InitFallback(reason);
        }
        WakeFd_ = static_cast<int>(wakeFd);
        ReactorError error = QueuePollAdd(WakeFd_, 0x0001u, kWakeUserData);
        if (error == ReactorError::None) {
            error = FlushSq();
        }
        if (error != ReactorError::None) {
            ResetRing();
            return InitFallback(error);
        }
        if (kAsyncIo && !ProbeAsyncSupport()) {
            ResetRing();
            return InitFallback(ReactorError::NotSupported);
        }
        InitializeTables();
        NextGeneration_ = 1;
        DirectCount_ = 0;
        WakeRearmPending_ = false;
        AsyncSupported_ = kAsyncIo;
        Valid_ = true;
        return ReactorError::None;
#else
        return InitFallback(ReactorError::NotSupported);
#endif
    }

    ReactorError Close() noexcept {
        if (UsingFallback_) {
            const ReactorError error = Fallback_.Close();
            UsingFallback_ = false;
            Valid_ = false;
            FallbackReason_ = ReactorError::None;
            LastError_ = ReactorError::None;
            return error;
        }
        ResetRing();
        for (usize i = 0; i < Capacity; ++i) {
            Entries_[i] = PollEntry{};
        }
        FreeCount_ = 0;
        RearmHead_ = 0;
        RearmTail_ = 0;
        RearmCount_ = 0;
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept {
        return UsingFallback_ ? Fallback_.IsValid() : Valid_;
    }
    ReactorError LastError() const noexcept {
        return UsingFallback_ ? Fallback_.LastError() : LastError_;
    }
    bool UsingFallback() const noexcept { return UsingFallback_; }
    ReactorError FallbackReason() const noexcept { return FallbackReason_; }
    ReactorFd NativeHandle() const noexcept {
        return UsingFallback_
                   ? reactor_detail::kInvalidReactorFd
                   : static_cast<ReactorFd>(RingFd_);
    }
    const char* ActiveBackendName() const noexcept {
        return UsingFallback_ ? Fallback_.ActiveBackendName() : Name();
    }
    bool HasExtArg() const noexcept { return ExtArg_; }
    bool AsyncIoAvailable() const noexcept {
        return Valid_ && !UsingFallback_ && AsyncSupported_;
    }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (UsingFallback_) {
            return Fallback_.Add(fd, interest, token);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd)) {
            return ReactorError::InvalidArgument;
        }
        if (FindSlot(fd) != Capacity) {
            return ReactorError::AlreadyExists;
        }
        if (FreeCount_ == 0) {
            return ReactorError::Overflow;
        }
        --FreeCount_;
        const usize slot = static_cast<usize>(FreeSlots_[FreeCount_]);
        PollEntry& entry = Entries_[slot];
        entry.Fd = fd;
        entry.Mask = interest;
        entry.Token = token;
        entry.Generation = NextGeneration();
        entry.Armed = false;
        entry.NeedsRearm = false;
        InsertHash(slot);
        const ReactorError addError = QueuePollAdd(
            fd, reactor_detail::PollMaskFromInterest(interest),
            MakeUserData(slot, entry.Generation));
        if (addError != ReactorError::None) {
            EraseHash(fd);
            entry = PollEntry{};
            FreeSlots_[FreeCount_++] = static_cast<u32>(slot);
            return addError;
        }
        const ReactorError flushError = FlushSq();
        if (flushError != ReactorError::None) {
            EraseHash(fd);
            entry = PollEntry{};
            FreeSlots_[FreeCount_++] = static_cast<u32>(slot);
            return flushError;
        }
        entry.Armed = true;
        return ReactorError::None;
    }

    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        if (UsingFallback_) {
            return Fallback_.Modify(fd, interest, token);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize slot = FindSlot(fd);
        if (slot == Capacity) {
            return ReactorError::NotFound;
        }
        PollEntry& entry = Entries_[slot];
        if ((entry.Armed || entry.NeedsRearm) &&
            entry.Mask == interest && entry.Token == token) {
            return ReactorError::None;
        }
        if (entry.Armed) {
            const ReactorError removeError =
                QueuePollRemove(MakeUserData(slot, entry.Generation));
            if (removeError != ReactorError::None) {
                return removeError;
            }
            entry.Armed = false;
        }
        entry.NeedsRearm = false;
        entry.Mask = interest;
        entry.Token = token;
        entry.Generation = NextGeneration();
        const ReactorError addError = QueuePollAdd(
            fd, reactor_detail::PollMaskFromInterest(interest),
            MakeUserData(slot, entry.Generation));
        if (addError != ReactorError::None) {
            return addError;
        }
        const ReactorError flushError = FlushSq();
        if (flushError != ReactorError::None) {
            return flushError;
        }
        entry.Armed = true;
        return ReactorError::None;
    }

    ReactorError Remove(ReactorFd fd) noexcept {
        if (UsingFallback_) {
            return Fallback_.Remove(fd);
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        const usize slot = FindSlot(fd);
        if (slot == Capacity) {
            return ReactorError::NotFound;
        }
        PollEntry& entry = Entries_[slot];
        ReactorError result = ReactorError::None;
        if (entry.Armed) {
            result = QueuePollRemove(MakeUserData(slot, entry.Generation));
            entry.Armed = false;
        }
        EraseHash(fd);
        entry = PollEntry{};
        FreeSlots_[FreeCount_++] = static_cast<u32>(slot);
        const ReactorError flushError = FlushSq();
        if (result == ReactorError::None) {
            result = flushError;
        }
        return result;
    }

    Result<ReadyEvents> Wait(ftl::span<Event> out, i32 timeoutMs) noexcept {
        (void)timeoutMs;
        if (UsingFallback_) {
            return Fallback_.Wait(out, timeoutMs);
        }
        if (!Valid_) {
            return reactor_detail::MakeWaitError(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return reactor_detail::MakeWaitError(ReactorError::InvalidArgument);
        }
        const u64 deadlineNs =
            timeoutMs > 0
                ? static_cast<u64>(ftl::sys::MonotonicNs()) +
                      static_cast<u64>(timeoutMs) * static_cast<u64>(1000000)
                : 0;
        for (;;) {
            ReactorError error = RearmPendingPolls();
            if (error != ReactorError::None) {
                return reactor_detail::MakeWaitError(error);
            }
            ReadyEvents ready(out, 0);
            bool woke = false;
            error = ProcessCompletions(out, &ready, &woke);
            if (error != ReactorError::None) {
                return reactor_detail::MakeWaitError(error);
            }
            if (ready.Count > 0 || woke) {
                (void)RetryWakeRearm();
                (void)FlushPendingSq();
                return Result<ReadyEvents>(static_cast<ReadyEvents&&>(ready));
            }
            error = RetryWakeRearm();
            if (error != ReactorError::None) {
                if (error == ReactorError::Busy ||
                    error == ReactorError::WouldBlock ||
                    error == ReactorError::Interrupted) {
                    const ReactorError flushError = FlushPendingSq();
                    if (flushError != ReactorError::None) {
                        return reactor_detail::MakeWaitError(flushError);
                    }
                    error = RetryWakeRearm();
                }
                if (error != ReactorError::None) {
                    return reactor_detail::MakeWaitError(error);
                }
            }
            error = FlushPendingSq();
            if (error != ReactorError::None) {
                return reactor_detail::MakeWaitError(error);
            }
            if (timeoutMs == 0) {
                return reactor_detail::MakeReady(out, 0);
            }
            i32 remainingMs = timeoutMs;
            if (timeoutMs > 0) {
                const u64 now = static_cast<u64>(ftl::sys::MonotonicNs());
                if (now >= deadlineNs) {
                    return reactor_detail::MakeReady(out, 0);
                }
                const u64 remainingNs = deadlineNs - now;
                const u64 roundedMs =
                    (remainingNs + static_cast<u64>(999999)) /
                    static_cast<u64>(1000000);
                remainingMs =
                    roundedMs > 0x7FFFFFFFull
                        ? 0x7FFFFFFF
                        : static_cast<i32>(roundedMs);
            }
            error = WaitRingOnce(remainingMs);
            if (error == ReactorError::TimedOut) {
                return reactor_detail::MakeReady(out, 0);
            }
            if (error != ReactorError::None) {
                return reactor_detail::MakeWaitError(error);
            }
        }
    }

    ReactorError Wake() noexcept {
        if (UsingFallback_) {
            return Fallback_.Wake();
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (WakeFd_ < 0) {
            return ReactorError::Closed;
        }
        const u64 one = 1;
        for (;;) {
            const long r = ftl::sys::WriteFd(WakeFd_, &one, sizeof(one));
            if (r == static_cast<long>(sizeof(one))) {
                return ReactorError::None;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            if (r < 0) {
                return reactor_detail::MapErrno(static_cast<int>(-r));
            }
            return ReactorError::IoError;
        }
    }

    ReactorError DrainWake() noexcept {
        if (UsingFallback_) {
            return Fallback_.DrainWake();
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return DrainWakeFd();
    }

    // Direct ring operations for raw completion testing/custom use. Do not mix
    // them concurrently with Reactor Add/Wait on the same backend instance.
    // Прямые операции кольца для тестов и своего кода; не смешивать их
    // одновременно с Reactor Add/Wait на одном экземпляре бэкенда.
    ReactorError SubmitPoll(ReactorFd fd, u32 pollEventsMask, u64 userData) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpPollAdd;
        sqe->Fd = fd;
        sqe->RwFlags = pollEventsMask;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitRead(ReactorFd fd, void* buffer, u32 length,
                            u64 userData, u64 offset = 0) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (buffer == nullptr && length != 0) {
            return ReactorError::InvalidArgument;
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpRead;
        sqe->Fd = fd;
        sqe->Off = offset;
        sqe->Addr = static_cast<u64>(reinterpret_cast<ftl::UintPtr>(buffer));
        sqe->Len = length;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitWrite(ReactorFd fd, const void* buffer, u32 length,
                             u64 userData, u64 offset = 0) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (buffer == nullptr && length != 0) {
            return ReactorError::InvalidArgument;
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpWrite;
        sqe->Fd = fd;
        sqe->Off = offset;
        sqe->Addr = static_cast<u64>(
            reinterpret_cast<ftl::UintPtr>(const_cast<void*>(buffer)));
        sqe->Len = length;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitAccept(ReactorFd fd, void* address, void* addressLength,
                              int flags, u64 userData) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpAccept;
        sqe->Fd = fd;
        sqe->Addr = static_cast<u64>(reinterpret_cast<ftl::UintPtr>(address));
        sqe->Off = static_cast<u64>(
            reinterpret_cast<ftl::UintPtr>(addressLength));
        sqe->RwFlags = static_cast<u32>(flags);
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitRecv(ReactorFd fd, void* buffer, u32 length,
                            u64 userData, u32 flags = 0) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd) ||
            (buffer == nullptr && length != 0)) {
            return ReactorError::InvalidArgument;
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpRecv;
        sqe->Fd = static_cast<i32>(fd);
        sqe->Addr = static_cast<u64>(
            reinterpret_cast<ftl::UintPtr>(buffer));
        sqe->Len = length;
        sqe->RwFlags = flags;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitSend(ReactorFd fd, const void* buffer, u32 length,
                            u32 flags, u64 userData) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (reactor_detail::IsInvalidReactorFd(fd) ||
            (buffer == nullptr && length != 0)) {
            return ReactorError::InvalidArgument;
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpSend;
        sqe->Fd = static_cast<i32>(fd);
        sqe->Addr = static_cast<u64>(reinterpret_cast<ftl::UintPtr>(
            const_cast<void*>(buffer)));
        sqe->Len = length;
        sqe->RwFlags = flags | reactor_detail::kIoringMsgNoSignal;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError SubmitCancel(u64 userData) noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpAsyncCancel;
        sqe->Fd = -1;
        sqe->Addr = userData;
        sqe->RwFlags = 0;
        sqe->UserData = kIgnoredUserData;
        return ReactorError::None;
    }

    ReactorError Submit() noexcept {
        if (UsingFallback_) {
            return ReactorError::NotSupported;
        }
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        return FlushSq();
    }

    struct Completion {
        u64 UserData = 0;
        i32 Result = 0;
        u32 Flags = 0;
    };

    Result<usize> WaitCompletions(ftl::span<Completion> out,
                                  i32 timeoutMs) noexcept {
        if (UsingFallback_) {
            return Result<usize>(ReactorError::NotSupported);
        }
        if (!Valid_) {
            return Result<usize>(reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return Result<usize>(ReactorError::InvalidArgument);
        }
        const u64 deadlineNs =
            timeoutMs > 0
                ? static_cast<u64>(ftl::sys::MonotonicNs()) +
                      static_cast<u64>(timeoutMs) * static_cast<u64>(1000000)
                : 0;
        for (;;) {
            bool woke = false;
            usize count = DrainAsyncCompletions(out, &woke);
            if (count > 0) {
                // Deliver already-drained completions first. A failed wake
                // rearm or SQ flush is retried on the next call.
                (void)RetryWakeRearm();
                (void)FlushPendingSq();
                return Result<usize>(static_cast<usize&&>(count));
            }
            ReactorError error = RetryWakeRearm();
            if (error != ReactorError::None) {
                if (error == ReactorError::Busy ||
                    error == ReactorError::WouldBlock ||
                    error == ReactorError::Interrupted) {
                    const ReactorError flushError = FlushPendingSq();
                    if (flushError != ReactorError::None) {
                        return Result<usize>(flushError);
                    }
                    error = RetryWakeRearm();
                }
                if (error != ReactorError::None) {
                    return Result<usize>(error);
                }
            }
            error = FlushPendingSq();
            if (error != ReactorError::None) {
                return Result<usize>(error);
            }
            if (woke) {
                return Result<usize>(0u);
            }
            if (timeoutMs == 0) {
                bool wokeAfter = false;
                count = DrainAsyncCompletions(out, &wokeAfter);
                if (count > 0) {
                    (void)RetryWakeRearm();
                    (void)FlushPendingSq();
                    return Result<usize>(static_cast<usize&&>(count));
                }
                error = RetryWakeRearm();
                if (error != ReactorError::None) {
                    return Result<usize>(error);
                }
                error = FlushPendingSq();
                if (error != ReactorError::None) {
                    return Result<usize>(error);
                }
                return Result<usize>(0u);
            }
            i32 remainingMs = timeoutMs;
            if (timeoutMs > 0) {
                const u64 now = static_cast<u64>(ftl::sys::MonotonicNs());
                if (now >= deadlineNs) {
                    return Result<usize>(0u);
                }
                const u64 remainingNs = deadlineNs - now;
                const u64 roundedMs =
                    (remainingNs + static_cast<u64>(999999)) /
                    static_cast<u64>(1000000);
                remainingMs =
                    roundedMs > 0x7FFFFFFFull
                        ? 0x7FFFFFFF
                        : static_cast<i32>(roundedMs);
            }
            error = WaitRingOnce(remainingMs);
            if (error == ReactorError::TimedOut) {
                return Result<usize>(0u);
            }
            if (error != ReactorError::None) {
                return Result<usize>(error);
            }
        }
    }

    Result<Completion> WaitCompletion(i32 timeoutMs) noexcept {
        if (UsingFallback_) {
            return Result<Completion>(ReactorError::NotSupported);
        }
        if (!Valid_) {
            return Result<Completion>(
                reactor_detail::Inactive(LastError_));
        }
        const u64 deadlineNs =
            timeoutMs > 0
                ? static_cast<u64>(ftl::sys::MonotonicNs()) +
                      static_cast<u64>(timeoutMs) * static_cast<u64>(1000000)
                : 0;
        for (;;) {
            if (DirectCount_ > 0) {
                Completion completion = DirectQueue_[0];
                for (usize i = 1; i < DirectCount_; ++i) {
                    DirectQueue_[i - 1] = DirectQueue_[i];
                }
                --DirectCount_;
                (void)RetryWakeRearm();
                (void)FlushPendingSq();
                return Result<Completion>(
                    static_cast<Completion&&>(completion));
            }
            bool woke = false;
            for (;;) {
                const u32 tail =
                    reactor_detail::LoadU32Acquire(CqTailPtr_);
                if (CqHeadLocal_ == tail) {
                    break;
                }
                const reactor_detail::IoUringCqeAbi cqe =
                    Cqes_[CqHeadLocal_ & CqRingMask_];
                ++CqHeadLocal_;
                reactor_detail::StoreU32Release(CqHeadPtr_, CqHeadLocal_);
                if ((cqe.UserData & kInternalTag) != 0) {
                    if (cqe.UserData == kWakeUserData) {
                        (void)DrainWakeFd();
                        WakeRearmPending_ = true;
                        woke = true;
                    }
                    continue;
                }
                Completion completion;
                completion.UserData = cqe.UserData;
                completion.Result = cqe.Result;
                completion.Flags = cqe.Flags;
                (void)RetryWakeRearm();
                (void)FlushPendingSq();
                return Result<Completion>(
                    static_cast<Completion&&>(completion));
            }
            if (DirectCount_ > 0) {
                continue;
            }
            if (woke) {
                (void)RetryWakeRearm();
                (void)FlushPendingSq();
                return Result<Completion>(ReactorError::Interrupted);
            }
            ReactorError error = RetryWakeRearm();
            if (error != ReactorError::None) {
                if (error == ReactorError::Busy ||
                    error == ReactorError::WouldBlock ||
                    error == ReactorError::Interrupted) {
                    const ReactorError flushError = FlushPendingSq();
                    if (flushError != ReactorError::None) {
                        return Result<Completion>(flushError);
                    }
                    error = RetryWakeRearm();
                }
                if (error != ReactorError::None) {
                    return Result<Completion>(error);
                }
            }
            error = FlushPendingSq();
            if (error != ReactorError::None) {
                return Result<Completion>(error);
            }
            if (timeoutMs == 0) {
                return Result<Completion>(ReactorError::TimedOut);
            }
            i32 remainingMs = timeoutMs;
            if (timeoutMs > 0) {
                const u64 now = static_cast<u64>(ftl::sys::MonotonicNs());
                if (now >= deadlineNs) {
                    return Result<Completion>(ReactorError::TimedOut);
                }
                const u64 remainingNs = deadlineNs - now;
                const u64 roundedMs =
                    (remainingNs + static_cast<u64>(999999)) /
                    static_cast<u64>(1000000);
                remainingMs =
                    roundedMs > 0x7FFFFFFFull
                        ? 0x7FFFFFFF
                        : static_cast<i32>(roundedMs);
            }
            error = WaitRingOnce(remainingMs);
            if (error != ReactorError::None) {
                return Result<Completion>(error);
            }
        }
    }

private:
    static constexpr u32 kRingEntries =
        Capacity <= 1024 ? static_cast<u32>(1024) :
        (Capacity <= 4096 ? static_cast<u32>(4096) : static_cast<u32>(8192));
    static constexpr usize NextPow2(usize value) noexcept {
        usize power = 1;
        while (power < value) {
            power <<= 1;
        }
        return power;
    }
    static constexpr usize kHashSize =
        NextPow2(Capacity < 2 ? 4 : Capacity * 2);
    static_assert((kHashSize & (kHashSize - 1)) == 0,
                  "io_uring hash table size must be a power of two");
    struct PollEntry {
        ReactorFd Fd = reactor_detail::kInvalidReactorFd;
        Interest Mask = Interest::None;
        ReactorToken Token{};
        u32 Generation = 0;
        bool Armed = false;
        bool NeedsRearm = false;
    };

    static constexpr u64 MakeUserData(usize slot, u32 generation) noexcept {
        return kInternalTag |
               (static_cast<u64>(generation & 0x7FFFFFFFu) << 16) |
               static_cast<u64>(slot & 0xFFFFu);
    }

    u32 NextGeneration() noexcept {
        ++NextGeneration_;
        if (NextGeneration_ == 0 || NextGeneration_ == 0x7FFFFFFFu) {
            NextGeneration_ = 1;
        }
        return NextGeneration_;
    }

    u32 HashFd(ReactorFd fd) const noexcept {
        u32 x = static_cast<u32>(fd);
        x ^= x >> 16;
        x *= 0x7feb352du;
        x ^= x >> 15;
        x *= 0x846ca68bu;
        x ^= x >> 16;
        return x & static_cast<u32>(kHashSize - 1);
    }

    usize FindSlot(ReactorFd fd) const noexcept {
        const u32 mask = static_cast<u32>(kHashSize - 1);
        u32 index = HashFd(fd);
        for (;;) {
            const u32 value = HashSlots_[index];
            if (value == 0) {
                return Capacity;
            }
            const usize slot = static_cast<usize>(value - 1u);
            if (Entries_[slot].Fd == fd) {
                return slot;
            }
            index = (index + 1u) & mask;
        }
    }

    void InsertHash(usize slot) noexcept {
        const u32 mask = static_cast<u32>(kHashSize - 1);
        u32 index = HashFd(Entries_[slot].Fd);
        while (HashSlots_[index] != 0) {
            index = (index + 1u) & mask;
        }
        HashSlots_[index] = static_cast<u32>(slot + 1u);
    }

    void EraseHash(ReactorFd fd) noexcept {
        const u32 mask = static_cast<u32>(kHashSize - 1);
        u32 index = HashFd(fd);
        for (;;) {
            const u32 value = HashSlots_[index];
            if (value == 0) {
                return;
            }
            if (Entries_[value - 1u].Fd == fd) {
                break;
            }
            index = (index + 1u) & mask;
        }
        for (;;) {
            HashSlots_[index] = 0;
            u32 scan = index;
            for (;;) {
                scan = (scan + 1u) & mask;
                const u32 value = HashSlots_[scan];
                if (value == 0) {
                    return;
                }
                const u32 home =
                    HashFd(Entries_[value - 1u].Fd);
                const u32 distanceJ = (scan - home) & mask;
                const u32 distanceI = (index - home) & mask;
                if (distanceI <= distanceJ) {
                    HashSlots_[index] = value;
                    index = scan;
                    break;
                }
            }
        }
    }

    void InitializeTables() noexcept {
        for (usize i = 0; i < Capacity; ++i) {
            Entries_[i] = PollEntry{};
            FreeSlots_[i] = static_cast<u32>(i);
        }
        FreeCount_ = Capacity;
        for (usize i = 0; i < kHashSize; ++i) {
            HashSlots_[i] = 0;
        }
        RearmHead_ = 0;
        RearmTail_ = 0;
        RearmCount_ = 0;
    }

    void EnqueueRearm(usize slot) noexcept {
        if (RearmCount_ >= Capacity) {
            return;
        }
        RearmQueue_[RearmTail_] = static_cast<u32>(slot);
        RearmTail_ = (RearmTail_ + 1u) % static_cast<u32>(Capacity);
        ++RearmCount_;
    }

#if FTL_REACTOR_RAW_LINUX
    void BindPointers(const reactor_detail::IoUringParamsAbi& params) noexcept {
        SqHeadPtr_ = RingPtr<u32>(SqPtr_, params.SqOff.Head);
        SqTailPtr_ = RingPtr<u32>(SqPtr_, params.SqOff.Tail);
        SqRingMask_ = RingPtr<u32>(SqPtr_, params.SqOff.RingMask);
        SqEntriesPtr_ = RingPtr<u32>(SqPtr_, params.SqOff.RingEntries);
        SqArrayPtr_ = RingPtr<u32>(SqPtr_, params.SqOff.Array);
        CqHeadPtr_ = RingPtr<u32>(CqPtr_, params.CqOff.Head);
        CqTailPtr_ = RingPtr<u32>(CqPtr_, params.CqOff.Tail);
        CqRingMask_ = *RingPtr<u32>(CqPtr_, params.CqOff.RingMask);
        CqHeadLocal_ = reactor_detail::LoadU32Acquire(CqHeadPtr_);
        Cqes_ = RingPtr<reactor_detail::IoUringCqeAbi>(CqPtr_, params.CqOff.Cqes);
        Sqes_ = reinterpret_cast<reactor_detail::IoUringSqeAbi*>(SqePtr_);
    }

    template <typename T>
    static T* RingPtr(void* base, u32 offset) noexcept {
        return reinterpret_cast<T*>(
            static_cast<ftl::UintPtr>(reinterpret_cast<ftl::UintPtr>(base)) +
            static_cast<ftl::UintPtr>(offset));
    }

    void ResetRing() noexcept {
        if (SqePtr_ != nullptr && SqeMapSize_ != 0) {
            (void)ftl::sys::MunmapRaw(SqePtr_, SqeMapSize_);
        }
        if (SqPtr_ != nullptr && SqMapSize_ != 0) {
            (void)ftl::sys::MunmapRaw(SqPtr_, SqMapSize_);
        }
        if (CqMapSize_ != 0 && CqPtr_ != nullptr) {
            (void)ftl::sys::MunmapRaw(CqPtr_, CqMapSize_);
        }
        if (RingFd_ >= 0) {
            (void)ftl::sys::CloseFd(RingFd_);
        }
        if (WakeFd_ >= 0) {
            (void)ftl::sys::CloseFd(WakeFd_);
        }
        SqPtr_ = nullptr;
        CqPtr_ = nullptr;
        SqePtr_ = nullptr;
        SqMapSize_ = 0;
        CqMapSize_ = 0;
        SqeMapSize_ = 0;
        SqHeadPtr_ = nullptr;
        SqTailPtr_ = nullptr;
        SqRingMask_ = nullptr;
        SqEntriesPtr_ = nullptr;
        SqArrayPtr_ = nullptr;
        CqHeadPtr_ = nullptr;
        CqTailPtr_ = nullptr;
        Cqes_ = nullptr;
        Sqes_ = nullptr;
        CqRingMask_ = 0;
        SqTailLocal_ = 0;
        SqUnsubmitted_ = 0;
        CqHeadLocal_ = 0;
        WakeRearmPending_ = false;
        RingFd_ = -1;
        WakeFd_ = -1;
    }

    ReactorError PushSqe(reactor_detail::IoUringSqeAbi** outSqe) noexcept {
        if (SqTailLocal_ - reactor_detail::LoadU32Acquire(SqHeadPtr_) >=
            *SqEntriesPtr_) {
            const ReactorError flushError = FlushSq();
            if (flushError != ReactorError::None) {
                return flushError;
            }
            if (SqTailLocal_ - reactor_detail::LoadU32Acquire(SqHeadPtr_) >=
                *SqEntriesPtr_) {
                return ReactorError::Busy;
            }
        }
        const u32 index = SqTailLocal_ & *SqRingMask_;
        reactor_detail::IoUringSqeAbi* sqe = &Sqes_[index];
        u8* bytes = reinterpret_cast<u8*>(sqe);
        for (usize i = 0; i < sizeof(reactor_detail::IoUringSqeAbi); ++i) {
            bytes[i] = 0;
        }
        SqArrayPtr_[index] = index;
        ++SqTailLocal_;
        ++SqUnsubmitted_;
        reactor_detail::StoreU32Release(SqTailPtr_, SqTailLocal_);
        *outSqe = sqe;
        return ReactorError::None;
    }

    void SyncSqUnsubmitted() noexcept {
        if (SqHeadPtr_ == nullptr) {
            SqUnsubmitted_ = 0;
            return;
        }
        const u32 head = reactor_detail::LoadU32Acquire(SqHeadPtr_);
        SqUnsubmitted_ = SqTailLocal_ - head;
    }

    bool ProbeAsyncSupport() noexcept {
        u8 byte = 0;
        const u64 probeToken = 0x00FDFDFDFDFDFDFDull;
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        if (PushSqe(&sqe) != ReactorError::None) {
            return false;
        }
        sqe->Opcode = reactor_detail::kIoringOpRecv;
        sqe->Fd = WakeFd_;
        sqe->Addr = static_cast<u64>(
            reinterpret_cast<ftl::UintPtr>(&byte));
        sqe->Len = 1;
        sqe->RwFlags = 0;
        sqe->UserData = probeToken;
        if (FlushSq() != ReactorError::None) {
            return false;
        }
        for (int attempt = 0; attempt < 8; ++attempt) {
            for (;;) {
                const u32 tail =
                    reactor_detail::LoadU32Acquire(CqTailPtr_);
                if (CqHeadLocal_ == tail) {
                    break;
                }
                const reactor_detail::IoUringCqeAbi cqe =
                    Cqes_[CqHeadLocal_ & CqRingMask_];
                ++CqHeadLocal_;
                reactor_detail::StoreU32Release(CqHeadPtr_, CqHeadLocal_);
                if (cqe.UserData == probeToken) {
                    return cqe.Result != -22 && cqe.Result != -95 &&
                           cqe.Result != -38;
                }
                if (cqe.UserData == kWakeUserData) {
                    (void)DrainWakeFd();
                    if (QueuePollAdd(WakeFd_, 0x0001u, kWakeUserData) ==
                        ReactorError::None) {
                        (void)FlushSq();
                    }
                }
            }
            const ReactorError error = WaitRingOnce(10);
            if (error == ReactorError::TimedOut) {
                return false;
            }
            if (error != ReactorError::None) {
                return false;
            }
        }
        return false;
    }

    usize DrainAsyncCompletions(ftl::span<Completion> out,
                                bool* woke) noexcept {
        usize count = 0;
        while (count < out.size()) {
            const u32 tail = reactor_detail::LoadU32Acquire(CqTailPtr_);
            if (CqHeadLocal_ == tail) {
                break;
            }
            const reactor_detail::IoUringCqeAbi cqe =
                Cqes_[CqHeadLocal_ & CqRingMask_];
            ++CqHeadLocal_;
            reactor_detail::StoreU32Release(CqHeadPtr_, CqHeadLocal_);
            if ((cqe.UserData & kInternalTag) != 0) {
                if (cqe.UserData == kWakeUserData) {
                    (void)DrainWakeFd();
                    *woke = true;
                    WakeRearmPending_ = true;
                }
                continue;
            }
            Completion completion;
            completion.UserData = cqe.UserData;
            completion.Result = cqe.Result;
            completion.Flags = cqe.Flags;
            out[count] = completion;
            ++count;
        }
        return count;
    }

    ReactorError RetryWakeRearm() noexcept {
        if (!WakeRearmPending_) {
            return ReactorError::None;
        }
        const ReactorError error =
            QueuePollAdd(WakeFd_, 0x0001u, kWakeUserData);
        if (error == ReactorError::None) {
            WakeRearmPending_ = false;
        }
        return error;
    }

    ReactorError FlushPendingSq() noexcept {
        if (SqUnsubmitted_ == 0) {
            return ReactorError::None;
        }
        return FlushSq();
    }

    ReactorError FlushSq() noexcept {
        if (!Valid_ && RingFd_ < 0) {
            return reactor_detail::Inactive(LastError_);
        }
        while (SqUnsubmitted_ != 0) {
            const u32 toSubmit = SqUnsubmitted_;
#if FTL_REACTOR_TEST_HOOKS
            const long result = reactor_detail::IoUringEnterCall(
                static_cast<long>(RingFd_), toSubmit, 0, 0, 0, 0);
#else
            const long result = ftl::sys::RawSyscall(
                reactor_detail::kSysIoUringEnter, static_cast<long>(RingFd_),
                static_cast<long>(toSubmit), 0, 0, 0, 0);
#endif
            SyncSqUnsubmitted();
            if (reactor_detail::RawIsError(result)) {
                return reactor_detail::RawError(result);
            }
            if (result <= 0) {
                break;
            }
        }
        return ReactorError::None;
    }

    ReactorError QueuePollAdd(ReactorFd fd, u32 mask, u64 userData) noexcept {
#if FTL_REACTOR_TEST_HOOKS
        if (reactor_detail::gIoUringTestHooks != nullptr &&
            reactor_detail::gIoUringTestHooks->FailQueuePollAdd != nullptr &&
            reactor_detail::gIoUringTestHooks->FailQueuePollAdd(
                reactor_detail::gIoUringTestHooks->Context)) {
            return ReactorError::Busy;
        }
#endif
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpPollAdd;
        sqe->Fd = fd;
        sqe->RwFlags = mask;
        sqe->UserData = userData;
        return ReactorError::None;
    }

    ReactorError QueuePollRemove(u64 userData) noexcept {
        reactor_detail::IoUringSqeAbi* sqe = nullptr;
        const ReactorError error = PushSqe(&sqe);
        if (error != ReactorError::None) {
            return error;
        }
        sqe->Opcode = reactor_detail::kIoringOpPollRemove;
        sqe->Fd = -1;
        sqe->Addr = userData;
        sqe->UserData = kIgnoredUserData;
        return ReactorError::None;
    }

    ReactorError DrainWakeFd() noexcept {
        if (WakeFd_ < 0) {
            return ReactorError::Closed;
        }
        for (;;) {
            u64 value = 0;
            const long r = ftl::sys::ReadFd(WakeFd_, &value, sizeof(value));
            if (r == static_cast<long>(sizeof(value))) {
                continue;
            }
            if (r == -ftl::sys::EINTR) {
                continue;
            }
            if (r == -ftl::sys::EAGAIN || r == -ftl::sys::EWOULDBLOCK) {
                return ReactorError::None;
            }
            if (r < 0) {
                return reactor_detail::MapErrno(static_cast<int>(-r));
            }
            return ReactorError::None;
        }
    }

    ReactorError ProcessCompletions(ftl::span<Event> out, ReadyEvents* ready,
                                    bool* woke) noexcept {
        for (;;) {
            if (ready->Count >= out.size() || RearmCount_ >= Capacity) {
                break;
            }
            const u32 tail = reactor_detail::LoadU32Acquire(CqTailPtr_);
            if (CqHeadLocal_ == tail) {
                break;
            }
            const reactor_detail::IoUringCqeAbi cqe =
                Cqes_[CqHeadLocal_ & CqRingMask_];
            ++CqHeadLocal_;
            reactor_detail::StoreU32Release(CqHeadPtr_, CqHeadLocal_);
            if ((cqe.UserData & kInternalTag) != 0) {
                if (cqe.UserData == kWakeUserData) {
                    (void)DrainWakeFd();
                    *woke = true;
                    WakeRearmPending_ = true;
                    continue;
                }
                const usize slot =
                    static_cast<usize>(cqe.UserData & 0xFFFFu);
                const u32 generation =
                    static_cast<u32>((cqe.UserData >> 16) & 0x7FFFFFFFu);
                if (slot >= Capacity) {
                    continue;
                }
                PollEntry& entry = Entries_[slot];
                if (reactor_detail::IsInvalidReactorFd(entry.Fd) ||
                    !entry.Armed || entry.Generation != generation) {
                    continue;
                }
                entry.Armed = false;
                if (cqe.Result > 0) {
                    Event event;
                    event.Token = entry.Token;
                    event.Ready = reactor_detail::EventMaskFromPollMask(
                        static_cast<u32>(cqe.Result));
                    if (event.Ready != EventMask::None) {
                        out[ready->Count] = event;
                        ++ready->Count;
                    }
                    entry.NeedsRearm = true;
                    EnqueueRearm(slot);
                } else if (cqe.Result < 0) {
                    Event event;
                    event.Token = entry.Token;
                    event.Ready = EventMask::Error;
                    out[ready->Count] = event;
                    ++ready->Count;
                    entry.NeedsRearm = false;
                } else {
                    entry.NeedsRearm = true;
                    EnqueueRearm(slot);
                }
                continue;
            }
            if (DirectCount_ < kDirectCapacity) {
                DirectQueue_[DirectCount_].UserData = cqe.UserData;
                DirectQueue_[DirectCount_].Result = cqe.Result;
                DirectQueue_[DirectCount_].Flags = cqe.Flags;
                ++DirectCount_;
            }
        }
        return ReactorError::None;
    }

    ReactorError WaitRingOnce(i32 timeoutMs) noexcept {
        if (ExtArg_) {
            u32 flags = reactor_detail::kIoringEnterGetevents;
            ftl::sys::Timespec timeout{};
            reactor_detail::IoUringGeteventsArgAbi argument{};
            long argumentPtr = 0;
            long argumentSize = 0;
            if (timeoutMs >= 0) {
                flags |= reactor_detail::kIoringEnterExtArg;
                timeout.Seconds = static_cast<long>(timeoutMs / 1000);
                timeout.Nanoseconds =
                    static_cast<long>((timeoutMs % 1000) * 1000000);
                argument.Ts = static_cast<u64>(
                    reinterpret_cast<ftl::UintPtr>(&timeout));
                argumentPtr = static_cast<long>(
                    reinterpret_cast<ftl::IntPtr>(&argument));
                argumentSize = static_cast<long>(sizeof(argument));
            }
            const u32 toSubmit = SqUnsubmitted_;
#if FTL_REACTOR_TEST_HOOKS
            const long result = reactor_detail::IoUringEnterCall(
                static_cast<long>(RingFd_), toSubmit, 1, flags, argumentPtr,
                argumentSize);
#else
            const long result = ftl::sys::RawSyscall(
                reactor_detail::kSysIoUringEnter,
                static_cast<long>(RingFd_),
                static_cast<long>(toSubmit), 1, static_cast<long>(flags),
                argumentPtr, argumentSize);
#endif
            SyncSqUnsubmitted();
            if (reactor_detail::RawIsError(result)) {
                return reactor_detail::RawError(result);
            }
            if (SqUnsubmitted_ != 0) {
                const ReactorError flushError = FlushSq();
                if (flushError != ReactorError::None) {
                    return flushError;
                }
                if (SqUnsubmitted_ != 0) {
                    return ReactorError::Busy;
                }
            }
            return ReactorError::None;
        }
        ReactorError error = FlushSq();
        if (error != ReactorError::None) {
            return error;
        }
        if (SqUnsubmitted_ != 0) {
            return ReactorError::Busy;
        }
        pollfd native{};
        native.fd = RingFd_;
        native.events = POLLIN;
        native.revents = 0;
        const int waitMs = timeoutMs < 0 ? -1 : static_cast<int>(timeoutMs);
        for (;;) {
            const int result = ::poll(&native, 1, waitMs);
            if (result > 0) {
#if FTL_REACTOR_TEST_HOOKS
                const long enter = reactor_detail::IoUringEnterCall(
                    static_cast<long>(RingFd_), 0, 0,
                    reactor_detail::kIoringEnterGetevents, 0, 0);
#else
                const long enter = ftl::sys::RawSyscall(
                    reactor_detail::kSysIoUringEnter,
                    static_cast<long>(RingFd_), 0, 0,
                    static_cast<long>(reactor_detail::kIoringEnterGetevents),
                    0, 0);
#endif
                if (reactor_detail::RawIsError(enter)) {
                    return reactor_detail::RawError(enter);
                }
                return ReactorError::None;
            }
            if (result == 0) {
                return ReactorError::TimedOut;
            }
            const int sysError = ftl::sys::Errno();
            if (sysError == ftl::sys::EINTR) {
                return ReactorError::Interrupted;
            }
            return reactor_detail::MapErrno(sysError);
        }
    }
#else
    // Non-Linux stubs keep the public API above compilable: the io_uring path
    // is inactive on this platform (Init falls back or fails), so these are
    // never reached at runtime here.
    void ResetRing() noexcept {}
    ReactorError PushSqe(reactor_detail::IoUringSqeAbi** outSqe) noexcept {
        (void)outSqe;
        return ReactorError::NotSupported;
    }
    ReactorError FlushSq() noexcept { return ReactorError::NotSupported; }
    ReactorError QueuePollAdd(ReactorFd fd, u32 mask, u64 userData) noexcept {
        (void)fd;
        (void)mask;
        (void)userData;
        return ReactorError::NotSupported;
    }
    ReactorError QueuePollRemove(u64 userData) noexcept {
        (void)userData;
        return ReactorError::NotSupported;
    }
    ReactorError DrainWakeFd() noexcept { return ReactorError::NotSupported; }
    ReactorError ProcessCompletions(ftl::span<Event> out, ReadyEvents* ready,
                                    bool* woke) noexcept {
        (void)out;
        (void)ready;
        (void)woke;
        return ReactorError::NotSupported;
    }
    ReactorError WaitRingOnce(i32 timeoutMs) noexcept {
        (void)timeoutMs;
        return ReactorError::NotSupported;
    }
    usize DrainAsyncCompletions(ftl::span<Completion> out,
                                bool* woke) noexcept {
        (void)out;
        (void)woke;
        return 0;
    }
    ReactorError RetryWakeRearm() noexcept {
        return ReactorError::NotSupported;
    }
    ReactorError FlushPendingSq() noexcept {
        return ReactorError::NotSupported;
    }
#endif

    ReactorError RearmPendingPolls() noexcept {
        while (RearmCount_ != 0) {
            const u32 slot = RearmQueue_[RearmHead_];
            if (static_cast<usize>(slot) >= Capacity) {
                RearmHead_ = (RearmHead_ + 1u) % static_cast<u32>(Capacity);
                --RearmCount_;
                continue;
            }
            PollEntry& entry = Entries_[slot];
            if (reactor_detail::IsInvalidReactorFd(entry.Fd) ||
                entry.Armed || !entry.NeedsRearm) {
                RearmHead_ = (RearmHead_ + 1u) % static_cast<u32>(Capacity);
                --RearmCount_;
                continue;
            }
            const u32 oldGeneration = entry.Generation;
            entry.Generation = NextGeneration();
            const ReactorError error = QueuePollAdd(
                entry.Fd, reactor_detail::PollMaskFromInterest(entry.Mask),
                MakeUserData(slot, entry.Generation));
            if (error != ReactorError::None) {
                entry.Generation = oldGeneration;
                return error;
            }
            RearmHead_ = (RearmHead_ + 1u) % static_cast<u32>(Capacity);
            --RearmCount_;
            entry.NeedsRearm = false;
            entry.Armed = true;
        }
        return ReactorError::None;
    }

    ReactorError InitFallback(ReactorError reason) noexcept {
        const ReactorError fallbackError = Fallback_.Init();
        if (fallbackError != ReactorError::None) {
            LastError_ = fallbackError;
            FallbackReason_ = reason;
            UsingFallback_ = false;
            Valid_ = false;
            return fallbackError;
        }
        UsingFallback_ = true;
        Valid_ = true;
        FallbackReason_ = reason;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    static constexpr usize kDirectCapacity = 32;
    EpollBackend Fallback_{};
    PollEntry Entries_[Capacity];
    u32 FreeSlots_[Capacity];
    u32 HashSlots_[kHashSize];
    u32 RearmQueue_[Capacity];
    u32 FreeCount_ = 0;
    u32 RearmHead_ = 0;
    u32 RearmTail_ = 0;
    u32 RearmCount_ = 0;
    Completion DirectQueue_[kDirectCapacity];
    usize DirectCount_ = 0;
    u32 NextGeneration_ = 1;
    bool AsyncSupported_ = false;
    bool WakeRearmPending_ = false;
#if FTL_REACTOR_RAW_LINUX
    int RingFd_ = -1;
    int WakeFd_ = -1;
    void* SqPtr_ = nullptr;
    void* CqPtr_ = nullptr;
    void* SqePtr_ = nullptr;
    usize SqMapSize_ = 0;
    usize CqMapSize_ = 0;
    usize SqeMapSize_ = 0;
    u32* SqHeadPtr_ = nullptr;
    u32* SqTailPtr_ = nullptr;
    u32* SqRingMask_ = nullptr;
    u32* SqEntriesPtr_ = nullptr;
    u32* SqArrayPtr_ = nullptr;
    u32* CqHeadPtr_ = nullptr;
    u32* CqTailPtr_ = nullptr;
    u32 CqRingMask_ = 0;
    reactor_detail::IoUringCqeAbi* Cqes_ = nullptr;
    reactor_detail::IoUringSqeAbi* Sqes_ = nullptr;
    u32 SqTailLocal_ = 0;
    u32 SqUnsubmitted_ = 0;
    u32 CqHeadLocal_ = 0;
    bool ExtArg_ = false;
#else
    // Non-Linux member stubs mirroring the raw-Linux io_uring state.
    int RingFd_ = -1;
    int WakeFd_ = -1;
    void* SqPtr_ = nullptr;
    void* CqPtr_ = nullptr;
    void* SqePtr_ = nullptr;
    usize SqMapSize_ = 0;
    usize CqMapSize_ = 0;
    usize SqeMapSize_ = 0;
    u32* SqHeadPtr_ = nullptr;
    u32* SqTailPtr_ = nullptr;
    u32* SqRingMask_ = nullptr;
    u32* SqEntriesPtr_ = nullptr;
    u32* SqArrayPtr_ = nullptr;
    u32* CqHeadPtr_ = nullptr;
    u32* CqTailPtr_ = nullptr;
    u32 CqRingMask_ = 0;
    reactor_detail::IoUringCqeAbi* Cqes_ = nullptr;
    reactor_detail::IoUringSqeAbi* Sqes_ = nullptr;
    u32 SqTailLocal_ = 0;
    u32 SqUnsubmitted_ = 0;
    u32 CqHeadLocal_ = 0;
    bool ExtArg_ = false;
#endif
    bool Valid_ = false;
    bool UsingFallback_ = false;
    ReactorError LastError_ = ReactorError::None;
    ReactorError FallbackReason_ = ReactorError::None;
};

template <typename Backend>
concept ReactorBackend = requires(Backend& backend, ReactorFd fd,
                                  Interest interest, ReactorToken token,
                                  ftl::span<Event> events, i32 timeoutMs) {
    { Backend::Name() } -> ftl::ConvertibleTo<const char*>;
    { backend.Init() } -> ftl::ConvertibleTo<ReactorError>;
    { backend.Close() } -> ftl::ConvertibleTo<ReactorError>;
    { backend.IsValid() } -> ftl::ConvertibleTo<bool>;
    { backend.LastError() } -> ftl::ConvertibleTo<ReactorError>;
    { backend.Add(fd, interest, token) } -> ftl::ConvertibleTo<ReactorError>;
    { backend.Modify(fd, interest, token) } -> ftl::ConvertibleTo<ReactorError>;
    { backend.Remove(fd) } -> ftl::ConvertibleTo<ReactorError>;
    { backend.Wait(events, timeoutMs) } -> ftl::ConvertibleTo<Result<ReadyEvents>>;
    { backend.Wake() } -> ftl::ConvertibleTo<ReactorError>;
    { backend.DrainWake() } -> ftl::ConvertibleTo<ReactorError>;
};

template <typename Backend>
class Reactor {
public:
    using BackendType = Backend;
    static_assert(ReactorBackend<Backend>,
                  "Reactor backend must implement the static backend concept");

    Reactor() noexcept { (void)backend_.Init(); }
    ~Reactor() noexcept = default;
    Reactor(const Reactor&) = delete;
    Reactor& operator=(const Reactor&) = delete;

    ReactorError Init() noexcept { return backend_.Init(); }
    ReactorError Close() noexcept { return backend_.Close(); }
    bool IsValid() const noexcept { return backend_.IsValid(); }
    bool Valid() const noexcept { return backend_.IsValid(); }
    ReactorError LastError() const noexcept { return backend_.LastError(); }
    Backend& GetBackend() noexcept { return backend_; }
    const Backend& GetBackend() const noexcept { return backend_; }

    ReactorError Add(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        return backend_.Add(fd, interest, token);
    }
    ReactorError Modify(ReactorFd fd, Interest interest, ReactorToken token) noexcept {
        return backend_.Modify(fd, interest, token);
    }
    ReactorError Remove(ReactorFd fd) noexcept {
        return backend_.Remove(fd);
    }
    Result<ReadyEvents> Wait(ftl::span<Event> events, i32 timeoutMs) noexcept {
        return backend_.Wait(events, timeoutMs);
    }
    ReactorError Wake() noexcept { return backend_.Wake(); }
    ReactorError DrainWake() noexcept { return backend_.DrainWake(); }

    static constexpr const char* BackendName() noexcept {
        return Backend::Name();
    }

private:
    Backend backend_{};
};

const char* NativeReactorBackendName() noexcept;

#if FTL_REACTOR_RAW_LINUX
using NativeBackend = EpollBackend;
#elif FTL_REACTOR_BSD
using NativeBackend = KqueueBackend;
#elif defined(_WIN32)
using NativeBackend = SelectBackend<1024>;
#else
using NativeBackend = PollBackend<1024>;
#endif

using NativeReactor = Reactor<NativeBackend>;
using PollReactor = Reactor<PollBackend<1024>>;
using SelectReactor = Reactor<SelectBackend<1024>>;
using IoUringReactor = Reactor<IoUringBackend<1024>>;
using KqueueReactor = Reactor<KqueueBackend>;

inline const char* NativeReactorBackendName() noexcept {
    return NativeReactor::BackendName();
}

} // namespace ftl::net

#include "reactor_iocp.hpp"
