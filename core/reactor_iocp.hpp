#pragma once

// Windows I/O Completion Port backend (completion-based, not readiness-based).
// Windows backend IOCP (completion-based, not readiness-based).
//
// ReactorBackend models readiness (Add/Modify/Remove/Wait(Event)). IOCP has
// no readiness notifications for sockets, so IocpBackend exposes an explicit
// completion API (Associate/PostAccept/PostRecv/PostSend/Cancel/Wait) and is
// intended to be driven by a completion-based HighloadWorker adapter.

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
#  include <winsock2.h>
#  include <ws2tcpip.h>
#  include <mswsock.h>
#endif

namespace ftl::net {

enum class IocpOperationKind : u8 {
    None = 0,
    Accept = 1,
    Recv = 2,
    Send = 3
};

inline constexpr const char* IocpOperationKindName(
    IocpOperationKind kind) noexcept {
    switch (kind) {
        case IocpOperationKind::None: return "none";
        case IocpOperationKind::Accept: return "accept";
        case IocpOperationKind::Recv: return "recv";
        case IocpOperationKind::Send: return "send";
    }
    return "unknown";
}

using IocpSocket = ftl::UintPtr;
inline constexpr IocpSocket kInvalidIocpSocket = ~IocpSocket{0};

struct IocpOperationId {
    u32 Slot = 0;
    u32 Generation = 0;
    constexpr explicit operator bool() const noexcept {
        return Generation != 0;
    }
    friend constexpr bool operator==(IocpOperationId left,
                                     IocpOperationId right) noexcept {
        return left.Slot == right.Slot &&
               left.Generation == right.Generation;
    }
    friend constexpr bool operator!=(IocpOperationId left,
                                     IocpOperationId right) noexcept {
        return !(left == right);
    }
};

struct IocpCompletion {
    ReactorToken Token{};
    IocpOperationId Operation{};
    IocpSocket Socket = kInvalidIocpSocket;
    IocpSocket AcceptedSocket = kInvalidIocpSocket;
    IocpOperationKind Kind = IocpOperationKind::None;
    u64 CompletionKey = 0;
    u32 BytesTransferred = 0;
    i32 SystemError = 0;
    ReactorError Error = ReactorError::None;
    bool Succeeded = false;
};

struct IocpReadyEvents {
    ftl::span<IocpCompletion> Buffer{};
    usize Count = 0;
    constexpr IocpReadyEvents() noexcept = default;
    constexpr IocpReadyEvents(ftl::span<IocpCompletion> buffer,
                              usize count = 0) noexcept
        : Buffer(buffer), Count(count) {}
    constexpr bool Empty() const noexcept { return Count == 0; }
    constexpr usize Size() const noexcept { return Count; }
    constexpr IocpCompletion* begin() const noexcept {
        return Buffer.data() != nullptr ? Buffer.data() : nullptr;
    }
    constexpr IocpCompletion* end() const noexcept {
        return Buffer.data() != nullptr ? Buffer.data() + Count : nullptr;
    }
    IocpCompletion& operator[](usize index) const noexcept {
        return Buffer[index];
    }
};

#if defined(_WIN32)

namespace iocp_detail {

inline constexpr u8 kSlotFree = 0;
inline constexpr u8 kSlotPending = 1;
inline constexpr usize kWaitBatch = 64;

inline ReactorError MapSystemError(u32 code) noexcept {
    if (code == 0u) {
        return ReactorError::None;
    }
    if (code == static_cast<u32>(ERROR_OPERATION_ABORTED)) {
        return ReactorError::Closed;
    }
    if (code == static_cast<u32>(ERROR_ACCESS_DENIED)) {
        return ReactorError::PermissionDenied;
    }
    if (code == static_cast<u32>(ERROR_NOT_FOUND) ||
        code == static_cast<u32>(ERROR_FILE_NOT_FOUND)) {
        return ReactorError::NotFound;
    }
    if (code == static_cast<u32>(ERROR_NOT_ENOUGH_MEMORY) ||
        code == static_cast<u32>(ERROR_OUTOFMEMORY)) {
        return ReactorError::OutOfMemory;
    }
    if (code == static_cast<u32>(ERROR_NOT_SUPPORTED)) {
        return ReactorError::NotSupported;
    }
    if (code == static_cast<u32>(ERROR_INVALID_PARAMETER) ||
        code == static_cast<u32>(ERROR_INVALID_HANDLE)) {
        return ReactorError::InvalidArgument;
    }
    if (code == static_cast<u32>(ERROR_BROKEN_PIPE) ||
        code == static_cast<u32>(ERROR_PIPE_NOT_CONNECTED)) {
        return ReactorError::BrokenPipe;
    }
    if (code == static_cast<u32>(WAIT_TIMEOUT) ||
        code == static_cast<u32>(ERROR_TIMEOUT)) {
        return ReactorError::TimedOut;
    }
    if (code == static_cast<u32>(ERROR_IO_PENDING)) {
        return ReactorError::WouldBlock;
    }
    if (code == static_cast<u32>(ERROR_ALREADY_EXISTS)) {
        return ReactorError::AlreadyExists;
    }
    if (code == static_cast<u32>(ERROR_BUSY)) {
        return ReactorError::Busy;
    }
    return ReactorError::IoError;
}

inline ReactorError MapSocketError(i32 code) noexcept {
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
    if (code == WSAECONNRESET || code == WSAECONNABORTED ||
        code == WSAESHUTDOWN || code == WSAENOTCONN ||
        code == WSAENOTSOCK || code == WSA_OPERATION_ABORTED) {
        return ReactorError::Closed;
    }
    if (code == WSAEACCES) {
        return ReactorError::PermissionDenied;
    }
    if (code == WSAEADDRINUSE) {
        return ReactorError::AlreadyExists;
    }
    if (code == WSAEADDRNOTAVAIL) {
        return ReactorError::NotFound;
    }
    if (code == WSAEAFNOSUPPORT || code == WSAEPROTONOSUPPORT ||
        code == WSAEOPNOTSUPP) {
        return ReactorError::NotSupported;
    }
    if (code == WSAEMSGSIZE) {
        return ReactorError::Overflow;
    }
    if (code == WSAENOBUFS) {
        return ReactorError::Busy;
    }
    if (code == WSAEINVAL || code == WSAEFAULT) {
        return ReactorError::InvalidArgument;
    }
    if (code == WSAENETRESET || code == WSAECONNREFUSED) {
        return ReactorError::IoError;
    }
    if (code == WSAEINPROGRESS || code == WSAEALREADY) {
        return ReactorError::WouldBlock;
    }
    return ReactorError::IoError;
}

} // namespace iocp_detail

template <usize Capacity = 4096>
class IocpBackend {
public:
    static_assert(Capacity > 0 && Capacity <= 0xFFFFFu,
                  "IocpBackend capacity must fit the slot table");
    static constexpr const char* Name() noexcept { return "iocp"; }
    static constexpr bool kAvailable = true;
    static constexpr bool kReadinessCompatible = false;
    static constexpr usize CapacityValue() noexcept { return Capacity; }

    IocpBackend() noexcept = default;
    ~IocpBackend() noexcept { (void)Close(); }
    IocpBackend(const IocpBackend&) = delete;
    IocpBackend& operator=(const IocpBackend&) = delete;

    ReactorError Init() noexcept {
        if (Valid_) {
            return ReactorError::None;
        }
        Port_ = ::CreateIoCompletionPort(INVALID_HANDLE_VALUE, nullptr, 0, 0);
        if (Port_ == nullptr) {
            const u32 error = static_cast<u32>(::GetLastError());
            LastError_ = iocp_detail::MapSystemError(error);
            return LastError_;
        }
        AcceptExFunction_ = nullptr;
        AcceptAddressesFunction_ = nullptr;
        WakePending_ = 0;
        ResetSlots();
        LastError_ = ReactorError::None;
        Valid_ = true;
        return ReactorError::None;
    }

    ReactorError Close() noexcept {
        if (Port_ == nullptr) {
            Valid_ = false;
            LastError_ = ReactorError::None;
            return ReactorError::None;
        }
        for (usize i = 0; i < Capacity; ++i) {
            IocpSlot& slot = Slots_[i];
            if (slot.State == iocp_detail::kSlotPending) {
                (void)::CancelIoEx(
                    reinterpret_cast<HANDLE>(slot.Socket),
                    &slot.Overlapped);
            }
        }
        OVERLAPPED_ENTRY entries[iocp_detail::kWaitBatch];
        while (PendingCount_ != 0) {
            DWORD removed = 0;
            const BOOL ok = ::GetQueuedCompletionStatusEx(
                Port_, entries,
                static_cast<DWORD>(iocp_detail::kWaitBatch), &removed,
                INFINITE, FALSE);
            if (ok == FALSE) {
                const u32 error = static_cast<u32>(::GetLastError());
                if (error == static_cast<u32>(WAIT_TIMEOUT)) {
                    continue;
                }
                break;
            }
            if (removed == 0) {
                continue;
            }
            for (DWORD i = 0; i < removed; ++i) {
                if (entries[i].lpCompletionKey == kWakeCompletionKey &&
                    entries[i].lpOverlapped == nullptr) {
                    continue;
                }
                const usize index =
                    SlotIndexFor(entries[i].lpOverlapped);
                if (index == Capacity ||
                    Slots_[index].State != iocp_detail::kSlotPending) {
                    continue;
                }
                ReleaseSlot(index);
            }
        }
        (void)::CloseHandle(Port_);
        Port_ = nullptr;
        ResetSlots();
        WakePending_ = 0;
        Valid_ = false;
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }

    bool IsValid() const noexcept { return Valid_; }
    ReactorError LastError() const noexcept { return LastError_; }
    const char* ActiveBackendName() const noexcept { return Name(); }
    bool UsingFallback() const noexcept { return false; }
    usize PendingCount() const noexcept {
        return static_cast<usize>(PendingCount_);
    }

    ReactorError Associate(IocpSocket socket, u64 completionKey = 0) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (socket == kInvalidIocpSocket) {
            return ReactorError::InvalidArgument;
        }
        const HANDLE result = ::CreateIoCompletionPort(
            reinterpret_cast<HANDLE>(static_cast<SOCKET>(socket)), Port_,
            static_cast<ULONG_PTR>(completionKey), 0);
        if (result == nullptr) {
            const u32 error = static_cast<u32>(::GetLastError());
            return iocp_detail::MapSystemError(error);
        }
        return ReactorError::None;
    }

    Result<IocpOperationId> PostAccept(
        IocpSocket listenerSocket, IocpSocket acceptSocket, void* buffer,
        u32 bufferLength, u32 receiveDataLength,
        u32 addressReserveLength, ReactorToken token,
        u64 completionKey = 0) noexcept {
        (void)completionKey;
        if (!Valid_) {
            return Result<IocpOperationId>(
                reactor_detail::Inactive(LastError_));
        }
        if (listenerSocket == kInvalidIocpSocket ||
            acceptSocket == kInvalidIocpSocket || buffer == nullptr ||
            addressReserveLength == 0) {
            return Result<IocpOperationId>(ReactorError::InvalidArgument);
        }
        const u64 required =
            static_cast<u64>(addressReserveLength) * 2ull;
        if (static_cast<u64>(bufferLength) < required ||
            static_cast<u64>(receiveDataLength) + required >
                static_cast<u64>(bufferLength)) {
            return Result<IocpOperationId>(ReactorError::InvalidArgument);
        }
        const ReactorError resolveError =
            ResolveAcceptEx(static_cast<SOCKET>(listenerSocket));
        if (resolveError != ReactorError::None) {
            return Result<IocpOperationId>(resolveError);
        }
        const usize index = AcquireSlot();
        if (index == Capacity) {
            return Result<IocpOperationId>(ReactorError::Overflow);
        }
        IocpSlot& slot = Slots_[index];
        slot.Socket = static_cast<SOCKET>(listenerSocket);
        slot.AcceptSocket = static_cast<SOCKET>(acceptSocket);
        slot.Token = token;
        slot.Kind = static_cast<u8>(IocpOperationKind::Accept);
        IocpOperationId id{
            static_cast<u32>(index), slot.Generation};
        DWORD received = 0;
        const BOOL ok = AcceptExFunction_(
            slot.Socket, slot.AcceptSocket, buffer,
            static_cast<DWORD>(receiveDataLength),
            static_cast<DWORD>(addressReserveLength),
            static_cast<DWORD>(addressReserveLength), &received,
            &slot.Overlapped);
        if (ok == FALSE) {
            const u32 error = static_cast<u32>(::GetLastError());
            if (error != static_cast<u32>(ERROR_IO_PENDING)) {
                ReleaseSlot(index);
                return Result<IocpOperationId>(
                    iocp_detail::MapSystemError(error));
            }
        }
        return Result<IocpOperationId>(
            static_cast<IocpOperationId&&>(id));
    }

    Result<IocpOperationId> PostRecv(IocpSocket socket, void* buffer,
                                     u32 length, ReactorToken token,
                                     u64 completionKey = 0) noexcept {
        (void)completionKey;
        if (!Valid_) {
            return Result<IocpOperationId>(
                reactor_detail::Inactive(LastError_));
        }
        if (socket == kInvalidIocpSocket || buffer == nullptr ||
            length == 0) {
            return Result<IocpOperationId>(ReactorError::InvalidArgument);
        }
        const usize index = AcquireSlot();
        if (index == Capacity) {
            return Result<IocpOperationId>(ReactorError::Overflow);
        }
        IocpSlot& slot = Slots_[index];
        slot.Socket = static_cast<SOCKET>(socket);
        slot.Token = token;
        slot.Kind = static_cast<u8>(IocpOperationKind::Recv);
        IocpOperationId id{
            static_cast<u32>(index), slot.Generation};
        WSABUF data{};
        data.buf = static_cast<char*>(buffer);
        data.len = static_cast<ULONG>(length);
        DWORD flags = 0;
        DWORD received = 0;
        const int result = ::WSARecv(
            slot.Socket, &data, 1, &received, &flags, &slot.Overlapped,
            nullptr);
        if (result == SOCKET_ERROR) {
            const i32 error = ::WSAGetLastError();
            if (error != WSA_IO_PENDING) {
                ReleaseSlot(index);
                return Result<IocpOperationId>(
                    iocp_detail::MapSocketError(error));
            }
        }
        return Result<IocpOperationId>(
            static_cast<IocpOperationId&&>(id));
    }

    Result<IocpOperationId> PostSend(IocpSocket socket, const void* buffer,
                                     u32 length, ReactorToken token,
                                     u64 completionKey = 0) noexcept {
        (void)completionKey;
        if (!Valid_) {
            return Result<IocpOperationId>(
                reactor_detail::Inactive(LastError_));
        }
        if (socket == kInvalidIocpSocket || buffer == nullptr ||
            length == 0) {
            return Result<IocpOperationId>(ReactorError::InvalidArgument);
        }
        const usize index = AcquireSlot();
        if (index == Capacity) {
            return Result<IocpOperationId>(ReactorError::Overflow);
        }
        IocpSlot& slot = Slots_[index];
        slot.Socket = static_cast<SOCKET>(socket);
        slot.Token = token;
        slot.Kind = static_cast<u8>(IocpOperationKind::Send);
        IocpOperationId id{
            static_cast<u32>(index), slot.Generation};
        WSABUF data{};
        data.buf = const_cast<char*>(static_cast<const char*>(buffer));
        data.len = static_cast<ULONG>(length);
        DWORD sent = 0;
        const int result = ::WSASend(
            slot.Socket, &data, 1, &sent, 0, &slot.Overlapped, nullptr);
        if (result == SOCKET_ERROR) {
            const i32 error = ::WSAGetLastError();
            if (error != WSA_IO_PENDING) {
                ReleaseSlot(index);
                return Result<IocpOperationId>(
                    iocp_detail::MapSocketError(error));
            }
        }
        return Result<IocpOperationId>(
            static_cast<IocpOperationId&&>(id));
    }

    ReactorError Cancel(IocpOperationId operation) noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        if (operation.Slot >= Capacity || operation.Generation == 0) {
            return ReactorError::NotFound;
        }
        IocpSlot& slot = Slots_[operation.Slot];
        if (slot.State != iocp_detail::kSlotPending ||
            slot.Generation != operation.Generation) {
            return ReactorError::NotFound;
        }
        if (::CancelIoEx(reinterpret_cast<HANDLE>(slot.Socket),
                         &slot.Overlapped) == FALSE) {
            const u32 error = static_cast<u32>(::GetLastError());
            if (error == static_cast<u32>(ERROR_NOT_FOUND)) {
                return ReactorError::None;
            }
            return iocp_detail::MapSystemError(error);
        }
        return ReactorError::None;
    }

    Result<IocpReadyEvents> Wait(ftl::span<IocpCompletion> out,
                                 i32 timeoutMs) noexcept {
        if (!Valid_) {
            return Result<IocpReadyEvents>(
                reactor_detail::Inactive(LastError_));
        }
        if (out.empty()) {
            return Result<IocpReadyEvents>(ReactorError::InvalidArgument);
        }
        const usize limit = out.size() < iocp_detail::kWaitBatch
                                ? out.size()
                                : iocp_detail::kWaitBatch;
        OVERLAPPED_ENTRY entries[iocp_detail::kWaitBatch];
        DWORD removed = 0;
        const DWORD waitMs =
            timeoutMs < 0 ? INFINITE : static_cast<DWORD>(timeoutMs);
        const BOOL ok = ::GetQueuedCompletionStatusEx(
            Port_, entries, static_cast<DWORD>(limit), &removed, waitMs,
            FALSE);
        if (ok == FALSE) {
            const u32 error = static_cast<u32>(::GetLastError());
            if (error == static_cast<u32>(WAIT_TIMEOUT)) {
                return Result<IocpReadyEvents>(
                    IocpReadyEvents(out, 0));
            }
            return Result<IocpReadyEvents>(
                iocp_detail::MapSystemError(error));
        }
        IocpReadyEvents ready(out, 0);
        for (DWORD i = 0; i < removed; ++i) {
            if (entries[i].lpCompletionKey == kWakeCompletionKey &&
                entries[i].lpOverlapped == nullptr) {
                (void)::InterlockedExchange(&WakePending_, 0);
                continue;
            }
            const usize index = SlotIndexFor(entries[i].lpOverlapped);
            if (index == Capacity) {
                continue;
            }
            IocpSlot& slot = Slots_[index];
            if (slot.State != iocp_detail::kSlotPending) {
                continue;
            }
            IocpCompletion completion;
            completion.Token = slot.Token;
            completion.Operation = IocpOperationId{
                static_cast<u32>(index), slot.Generation};
            completion.CompletionKey =
                static_cast<u64>(entries[i].lpCompletionKey);
            completion.Kind =
                static_cast<IocpOperationKind>(slot.Kind);
            completion.Socket = static_cast<IocpSocket>(slot.Socket);
            completion.AcceptedSocket =
                static_cast<IocpSocket>(slot.AcceptSocket);
            DWORD bytes = 0;
            DWORD flags = 0;
            const BOOL resultOk = ::WSAGetOverlappedResult(
                slot.Socket, &slot.Overlapped, &bytes, FALSE, &flags);
            if (resultOk != FALSE) {
                completion.Succeeded = true;
                completion.Error = ReactorError::None;
                completion.BytesTransferred = static_cast<u32>(bytes);
            } else {
                const i32 wsaError = ::WSAGetLastError();
                completion.Succeeded = false;
                completion.Error =
                    iocp_detail::MapSocketError(wsaError);
                completion.SystemError = wsaError;
            }
            if (slot.Kind ==
                    static_cast<u8>(IocpOperationKind::Accept) &&
                completion.Succeeded) {
                const int opt = ::setsockopt(
                    slot.AcceptSocket, SOL_SOCKET,
                    SO_UPDATE_ACCEPT_CONTEXT,
                    reinterpret_cast<const char*>(&slot.Socket),
                    static_cast<int>(sizeof(slot.Socket)));
                if (opt != 0) {
                    const i32 optError = ::WSAGetLastError();
                    completion.Succeeded = false;
                    completion.Error =
                        iocp_detail::MapSocketError(optError);
                    completion.SystemError = optError;
                }
            }
            if (ready.Count < out.size()) {
                out[ready.Count] = completion;
                ++ready.Count;
            }
            ReleaseSlot(index);
        }
        return Result<IocpReadyEvents>(
            static_cast<IocpReadyEvents&&>(ready));
    }

    Result<IocpReadyEvents> WaitCompletions(
        ftl::span<IocpCompletion> out, i32 timeoutMs) noexcept {
        return Wait(out, timeoutMs);
    }

    ReactorError Wake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        (void)::InterlockedExchange(&WakePending_, 1);
        if (::PostQueuedCompletionStatus(Port_, 0, kWakeCompletionKey,
                                         nullptr) == FALSE) {
            const u32 error = static_cast<u32>(::GetLastError());
            (void)::InterlockedExchange(&WakePending_, 0);
            return iocp_detail::MapSystemError(error);
        }
        return ReactorError::None;
    }

    ReactorError DrainWake() noexcept {
        if (!Valid_) {
            return reactor_detail::Inactive(LastError_);
        }
        (void)::InterlockedExchange(&WakePending_, 0);
        return ReactorError::None;
    }

    bool GetAcceptAddresses(void* buffer, u32 receiveDataLength,
                            u32 addressReserveLength,
                            void** localAddress, i32* localLength,
                            void** remoteAddress,
                            i32* remoteLength) const noexcept {
        if (AcceptAddressesFunction_ == nullptr || buffer == nullptr ||
            addressReserveLength == 0) {
            return false;
        }
        struct sockaddr* local = nullptr;
        struct sockaddr* remote = nullptr;
        int localBytes = 0;
        int remoteBytes = 0;
        AcceptAddressesFunction_(
            buffer, static_cast<DWORD>(receiveDataLength),
            static_cast<DWORD>(addressReserveLength),
            static_cast<DWORD>(addressReserveLength), &local, &localBytes,
            &remote, &remoteBytes);
        if (localAddress != nullptr) {
            *localAddress = local;
        }
        if (localLength != nullptr) {
            *localLength = static_cast<i32>(localBytes);
        }
        if (remoteAddress != nullptr) {
            *remoteAddress = remote;
        }
        if (remoteLength != nullptr) {
            *remoteLength = static_cast<i32>(remoteBytes);
        }
        return local != nullptr || remote != nullptr;
    }

private:
    static constexpr ULONG_PTR kWakeCompletionKey =
        ~static_cast<ULONG_PTR>(0);

    struct IocpSlot {
        OVERLAPPED Overlapped{};
        SOCKET Socket = INVALID_SOCKET;
        SOCKET AcceptSocket = INVALID_SOCKET;
        ReactorToken Token{};
        u32 Generation = 0;
        u8 Kind = 0;
        u8 State = 0;
    };

    u32 NextGeneration() noexcept {
        ++NextGeneration_;
        if (NextGeneration_ == 0) {
            NextGeneration_ = 1;
        }
        return NextGeneration_;
    }

    void ResetSlots() noexcept {
        for (usize i = 0; i < Capacity; ++i) {
            Slots_[i] = IocpSlot{};
            FreeSlots_[i] = static_cast<u32>(i);
        }
        FreeCount_ = static_cast<u32>(Capacity);
        PendingCount_ = 0;
        NextGeneration_ = 0;
    }

    usize AcquireSlot() noexcept {
        if (FreeCount_ == 0) {
            return Capacity;
        }
        --FreeCount_;
        const usize index = static_cast<usize>(FreeSlots_[FreeCount_]);
        IocpSlot& slot = Slots_[index];
        slot.Overlapped = OVERLAPPED{};
        slot.Socket = INVALID_SOCKET;
        slot.AcceptSocket = INVALID_SOCKET;
        slot.Token = ReactorToken{};
        slot.Generation = NextGeneration();
        slot.Kind = 0;
        slot.State = iocp_detail::kSlotPending;
        ++PendingCount_;
        return index;
    }

    void ReleaseSlot(usize index) noexcept {
        IocpSlot& slot = Slots_[index];
        slot.State = iocp_detail::kSlotFree;
        slot.Socket = INVALID_SOCKET;
        slot.AcceptSocket = INVALID_SOCKET;
        if (FreeCount_ < Capacity) {
            FreeSlots_[FreeCount_] = static_cast<u32>(index);
            ++FreeCount_;
        }
        if (PendingCount_ > 0) {
            --PendingCount_;
        }
    }

    usize SlotIndexFor(const OVERLAPPED* overlapped) const noexcept {
        if (overlapped == nullptr) {
            return Capacity;
        }
        const uptr base = reinterpret_cast<uptr>(&Slots_[0]);
        const uptr pointer = reinterpret_cast<uptr>(overlapped);
        if (pointer < base) {
            return Capacity;
        }
        const uptr stride = static_cast<uptr>(sizeof(IocpSlot));
        const uptr diff = pointer - base;
        if (stride == 0 ||
            diff >= stride * static_cast<uptr>(Capacity) ||
            (diff % stride) != 0) {
            return Capacity;
        }
        const usize index = static_cast<usize>(diff / stride);
        if (reinterpret_cast<uptr>(&Slots_[index].Overlapped) != pointer) {
            return Capacity;
        }
        return index;
    }

    ReactorError ResolveAcceptEx(SOCKET socket) noexcept {
        if (AcceptExFunction_ != nullptr) {
            return ReactorError::None;
        }
        GUID acceptGuid = WSAID_ACCEPTEX;
        DWORD bytes = 0;
        LPFN_ACCEPTEX acceptFunction = nullptr;
        if (::WSAIoctl(
                socket, SIO_GET_EXTENSION_FUNCTION_POINTER, &acceptGuid,
                static_cast<DWORD>(sizeof(acceptGuid)), &acceptFunction,
                static_cast<DWORD>(sizeof(acceptFunction)), &bytes,
                nullptr, nullptr) == SOCKET_ERROR) {
            const i32 error = ::WSAGetLastError();
            return iocp_detail::MapSocketError(error);
        }
        if (acceptFunction == nullptr) {
            return ReactorError::NotSupported;
        }
        AcceptExFunction_ = acceptFunction;
        GUID addressesGuid = WSAID_GETACCEPTEXSOCKADDRS;
        LPFN_GETACCEPTEXSOCKADDRS addressesFunction = nullptr;
        if (::WSAIoctl(
                socket, SIO_GET_EXTENSION_FUNCTION_POINTER, &addressesGuid,
                static_cast<DWORD>(sizeof(addressesGuid)), &addressesFunction,
                static_cast<DWORD>(sizeof(addressesFunction)), &bytes,
                nullptr, nullptr) != SOCKET_ERROR &&
            addressesFunction != nullptr) {
            AcceptAddressesFunction_ = addressesFunction;
        }
        return ReactorError::None;
    }

    HANDLE Port_ = nullptr;
    LPFN_ACCEPTEX AcceptExFunction_ = nullptr;
    LPFN_GETACCEPTEXSOCKADDRS AcceptAddressesFunction_ = nullptr;
    IocpSlot Slots_[Capacity];
    u32 FreeSlots_[Capacity];
    u32 FreeCount_ = 0;
    u32 PendingCount_ = 0;
    u32 NextGeneration_ = 0;
    volatile LONG WakePending_ = 0;
    bool Valid_ = false;
    ReactorError LastError_ = ReactorError::None;
};

#else

template <usize Capacity = 4096>
class IocpBackend {
public:
    static_assert(Capacity > 0 && Capacity <= 0xFFFFFu,
                  "IocpBackend capacity must fit the slot table");
    static constexpr const char* Name() noexcept { return "iocp"; }
    static constexpr bool kAvailable = false;
    static constexpr bool kReadinessCompatible = false;
    static constexpr usize CapacityValue() noexcept { return Capacity; }

    IocpBackend() noexcept = default;
    ~IocpBackend() noexcept = default;
    IocpBackend(const IocpBackend&) = delete;
    IocpBackend& operator=(const IocpBackend&) = delete;

    ReactorError Init() noexcept {
        LastError_ = ReactorError::NotSupported;
        return LastError_;
    }
    ReactorError Close() noexcept {
        LastError_ = ReactorError::None;
        return ReactorError::None;
    }
    bool IsValid() const noexcept { return false; }
    ReactorError LastError() const noexcept { return LastError_; }
    const char* ActiveBackendName() const noexcept { return Name(); }
    bool UsingFallback() const noexcept { return false; }
    usize PendingCount() const noexcept { return 0; }

    ReactorError Associate(IocpSocket, u64 = 0) noexcept {
        return reactor_detail::Inactive(LastError_);
    }
    Result<IocpOperationId> PostAccept(
        IocpSocket, IocpSocket, void*, u32, u32, u32, ReactorToken,
        u64 = 0) noexcept {
        return Result<IocpOperationId>(
            reactor_detail::Inactive(LastError_));
    }
    Result<IocpOperationId> PostRecv(IocpSocket, void*, u32, ReactorToken,
                                     u64 = 0) noexcept {
        return Result<IocpOperationId>(
            reactor_detail::Inactive(LastError_));
    }
    Result<IocpOperationId> PostSend(IocpSocket, const void*, u32,
                                     ReactorToken, u64 = 0) noexcept {
        return Result<IocpOperationId>(
            reactor_detail::Inactive(LastError_));
    }
    ReactorError Cancel(IocpOperationId) noexcept {
        return reactor_detail::Inactive(LastError_);
    }
    Result<IocpReadyEvents> Wait(ftl::span<IocpCompletion>,
                                 i32) noexcept {
        return Result<IocpReadyEvents>(
            reactor_detail::Inactive(LastError_));
    }
    Result<IocpReadyEvents> WaitCompletions(
        ftl::span<IocpCompletion> out, i32 timeoutMs) noexcept {
        return Wait(out, timeoutMs);
    }
    ReactorError Wake() noexcept {
        return reactor_detail::Inactive(LastError_);
    }
    ReactorError DrainWake() noexcept {
        return reactor_detail::Inactive(LastError_);
    }
    bool GetAcceptAddresses(void*, u32, u32, void**, i32*, void**,
                            i32*) const noexcept {
        return false;
    }

private:
    ReactorError LastError_ = ReactorError::NotSupported;
};

#endif

} // namespace ftl::net
