#pragma once

// Freestanding synchronization, SMP multithreading primitives, MMIO, and port I/O.
// Zero syscalls, zero CRT, zero futex/POSIX dependencies.

#include "../types.hpp"
#include "../traits.hpp"
#include "config.hpp"

#if defined(_MSC_VER)
#  include <intrin.h>
#  if defined(_M_X64) || defined(_M_IX86)
#    include <immintrin.h>
#  elif defined(_M_ARM64)
#    include <arm64intr.h>
#  endif
#endif

namespace ftl::osdev {

inline void cpuRelax() noexcept {
#if defined(__x86_64__) || defined(_M_X64) || defined(__i386__) || defined(_M_IX86)
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("pause" ::: "memory");
#elif defined(_MSC_VER)
    _mm_pause();
#endif
#elif defined(__aarch64__)
#if defined(__GNUC__) || defined(__clang__)
    __asm__ __volatile__("yield" ::: "memory");
#endif
#endif
}

// Memory ordering enum matching C++20 without <atomic>.
enum class memOrder : int {
#if defined(__GNUC__) || defined(__clang__)
    relaxed = __ATOMIC_RELAXED,
    acquire = __ATOMIC_ACQUIRE,
    release = __ATOMIC_RELEASE,
    acqRel = __ATOMIC_ACQ_REL,
    seqCst = __ATOMIC_SEQ_CST
#else
    relaxed = 0,
    acquire = 2,
    release = 3,
    acqRel = 4,
    seqCst = 5
#endif
};

namespace syncDetail {

#if defined(_MSC_VER)

template <Size Width>
struct atomicBits;
template <>
struct atomicBits<1> {
    using Type = unsigned char;
};
template <>
struct atomicBits<2> {
    using Type = unsigned short;
};
template <>
struct atomicBits<4> {
    using Type = unsigned int;
};
template <>
struct atomicBits<8> {
    using Type = unsigned long long;
};

template <typename T>
using atomicBitsT = typename atomicBits<sizeof(T)>::Type;

template <typename T>
inline atomicBitsT<T> toAtomicBits(const T& value) noexcept {
    static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 ||
                      sizeof(T) == 8,
                  "atomic<T> supports 1, 2, 4 and 8 byte types");
    atomicBitsT<T> bits{};
    const unsigned char* source =
        reinterpret_cast<const unsigned char*>(&value);
    unsigned char* destination = reinterpret_cast<unsigned char*>(&bits);
    for (Size index = 0; index < sizeof(T); ++index) {
        destination[index] = source[index];
    }
    return bits;
}

template <typename T>
inline T fromAtomicBits(atomicBitsT<T> bits) noexcept {
    T value{};
    const unsigned char* source =
        reinterpret_cast<const unsigned char*>(&bits);
    unsigned char* destination = reinterpret_cast<unsigned char*>(&value);
    for (Size index = 0; index < sizeof(T); ++index) {
        destination[index] = source[index];
    }
    return value;
}

template <typename T>
inline atomicBitsT<T> msvcLoadBits(const T* address,
                                   memOrder order) noexcept {
    using Bits = atomicBitsT<T>;
    const Bits bits = *reinterpret_cast<const volatile Bits*>(address);
#if defined(_M_X64) || defined(_M_IX86)
    if (order != memOrder::relaxed) {
        _ReadWriteBarrier();
    }
#elif defined(_M_ARM64)
    if (order == memOrder::seqCst) {
        __dmb(_ARM64_BARRIER_SY);
    } else if (order != memOrder::relaxed) {
        __dmb(_ARM64_BARRIER_ISHLD);
    }
#else
#  error "FTL osdev: unsupported MSVC architecture for atomic load"
#endif
    return bits;
}

template <typename T>
inline T msvcExchangeBits(T* address, const T& desired) noexcept {
    using Bits = atomicBitsT<T>;
    const Bits desiredBits = toAtomicBits(desired);
    Bits previous{};
    if constexpr (sizeof(T) == 1) {
        previous = static_cast<Bits>(::_InterlockedExchange8(
            reinterpret_cast<volatile char*>(address),
            static_cast<char>(desiredBits)));
    } else if constexpr (sizeof(T) == 2) {
        previous = static_cast<Bits>(::_InterlockedExchange16(
            reinterpret_cast<volatile short*>(address),
            static_cast<short>(desiredBits)));
    } else if constexpr (sizeof(T) == 4) {
        previous = static_cast<Bits>(::_InterlockedExchange(
            reinterpret_cast<volatile long*>(address),
            static_cast<long>(desiredBits)));
    } else {
        previous = static_cast<Bits>(::_InterlockedExchange64(
            reinterpret_cast<volatile __int64*>(address),
            static_cast<__int64>(desiredBits)));
    }
    return fromAtomicBits<T>(previous);
}

template <typename T>
inline void msvcStoreBits(T* address, const T& value,
                          memOrder order) noexcept {
    using Bits = atomicBitsT<T>;
    const Bits bits = toAtomicBits(value);
#if defined(_M_X64) || defined(_M_IX86)
    if (order == memOrder::seqCst) {
        (void)msvcExchangeBits(address, value);
        return;
    }
    if (order != memOrder::relaxed) {
        _ReadWriteBarrier();
    }
    *reinterpret_cast<volatile Bits*>(address) = bits;
#elif defined(_M_ARM64)
    if (order == memOrder::relaxed) {
        *reinterpret_cast<volatile Bits*>(address) = bits;
        return;
    }
    if (order == memOrder::seqCst) {
        (void)msvcExchangeBits(address, value);
        return;
    }
    __dmb(_ARM64_BARRIER_ISH);
    *reinterpret_cast<volatile Bits*>(address) = bits;
#else
#  error "FTL osdev: unsupported MSVC architecture for atomic store"
#endif
}

template <typename T>
inline bool msvcCompareExchangeBits(T* address, T& expected,
                                    const T& desired) noexcept {
    using Bits = atomicBitsT<T>;
    const Bits expectedBits = toAtomicBits(expected);
    const Bits desiredBits = toAtomicBits(desired);
    Bits previous{};
    if constexpr (sizeof(T) == 1) {
        previous = static_cast<Bits>(::_InterlockedCompareExchange8(
            reinterpret_cast<volatile char*>(address),
            static_cast<char>(desiredBits),
            static_cast<char>(expectedBits)));
    } else if constexpr (sizeof(T) == 2) {
        previous = static_cast<Bits>(::_InterlockedCompareExchange16(
            reinterpret_cast<volatile short*>(address),
            static_cast<short>(desiredBits),
            static_cast<short>(expectedBits)));
    } else if constexpr (sizeof(T) == 4) {
        previous = static_cast<Bits>(::_InterlockedCompareExchange(
            reinterpret_cast<volatile long*>(address),
            static_cast<long>(desiredBits),
            static_cast<long>(expectedBits)));
    } else {
        previous = static_cast<Bits>(::_InterlockedCompareExchange64(
            reinterpret_cast<volatile __int64*>(address),
            static_cast<__int64>(desiredBits),
            static_cast<__int64>(expectedBits)));
    }
    if (previous == expectedBits) {
        return true;
    }
    expected = fromAtomicBits<T>(previous);
    return false;
}

#endif // _MSC_VER

} // namespace syncDetail

// Minimal freestanding atomic<T> wrapper built directly on compiler builtins.
template <typename T>
class atomic {
    static_assert(IsTriviallyCopyableV<T>,
                  "atomic<T> requires a trivially copyable type");
    static_assert(sizeof(T) == 1 || sizeof(T) == 2 || sizeof(T) == 4 ||
                      sizeof(T) == 8,
                  "atomic<T> supports 1, 2, 4 and 8 byte types");
    static_assert(alignof(T) >= sizeof(T),
                  "atomic<T> requires natural alignment");
public:
    constexpr atomic() noexcept = default;
    constexpr explicit atomic(T initial) noexcept : value_(initial) {}
    atomic(const atomic&) = delete;
    atomic& operator=(const atomic&) = delete;

    T load(memOrder order = memOrder::seqCst) const noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_load_n(&value_, static_cast<int>(order));
#elif defined(_MSC_VER)
        return syncDetail::fromAtomicBits<T>(
            syncDetail::msvcLoadBits(&value_, order));
#else
        (void)order;
        return *static_cast<const volatile T*>(&value_);
#endif
    }

    void store(T val, memOrder order = memOrder::seqCst) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        __atomic_store_n(&value_, val, static_cast<int>(order));
#elif defined(_MSC_VER)
        syncDetail::msvcStoreBits(&value_, val, order);
#else
        (void)order;
        *static_cast<volatile T*>(&value_) = val;
#endif
    }

    T exchange(T val, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_exchange_n(&value_, val, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        return syncDetail::msvcExchangeBits(&value_, val);
#else
        (void)order;
        const volatile T* pointer = &value_;
        const T previous = *pointer;
        value_ = val;
        return previous;
#endif
    }

    bool compareExchangeWeak(T& expected, T desired,
                             memOrder success = memOrder::acqRel,
                             memOrder failure = memOrder::acquire) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_compare_exchange_n(
            &value_, &expected, desired, true, static_cast<int>(success),
            static_cast<int>(failure));
#elif defined(_MSC_VER)
        (void)success;
        (void)failure;
        return syncDetail::msvcCompareExchangeBits(&value_, expected,
                                                   desired);
#else
        (void)success;
        (void)failure;
        if (value_ != expected) {
            expected = value_;
            return false;
        }
        value_ = desired;
        return true;
#endif
    }

    bool compareExchangeStrong(T& expected, T desired,
                               memOrder success = memOrder::acqRel,
                               memOrder failure = memOrder::acquire) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_compare_exchange_n(
            &value_, &expected, desired, false, static_cast<int>(success),
            static_cast<int>(failure));
#elif defined(_MSC_VER)
        (void)success;
        (void)failure;
        return syncDetail::msvcCompareExchangeBits(&value_, expected,
                                                   desired);
#else
        return compareExchangeWeak(expected, desired, success, failure);
#endif
    }

    T fetchAdd(T delta, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_fetch_add(&value_, delta, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        using Bits = syncDetail::atomicBitsT<T>;
        T expected = load(memOrder::relaxed);
        for (;;) {
            const T previous = expected;
            const Bits nextBits = static_cast<Bits>(
                syncDetail::toAtomicBits(previous) +
                syncDetail::toAtomicBits(delta));
            const T next = syncDetail::fromAtomicBits<T>(nextBits);
            if (syncDetail::msvcCompareExchangeBits(&value_, expected, next)) {
                return previous;
            }
        }
#else
        (void)order;
        const T previous = value_;
        value_ = static_cast<T>(previous + delta);
        return previous;
#endif
    }

    T fetchSub(T delta, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_fetch_sub(&value_, delta, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        using Bits = syncDetail::atomicBitsT<T>;
        T expected = load(memOrder::relaxed);
        for (;;) {
            const T previous = expected;
            const Bits nextBits = static_cast<Bits>(
                syncDetail::toAtomicBits(previous) -
                syncDetail::toAtomicBits(delta));
            const T next = syncDetail::fromAtomicBits<T>(nextBits);
            if (syncDetail::msvcCompareExchangeBits(&value_, expected, next)) {
                return previous;
            }
        }
#else
        (void)order;
        const T previous = value_;
        value_ = static_cast<T>(previous - delta);
        return previous;
#endif
    }

    T fetchOr(T mask, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_fetch_or(&value_, mask, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        using Bits = syncDetail::atomicBitsT<T>;
        T expected = load(memOrder::relaxed);
        for (;;) {
            const T previous = expected;
            const Bits nextBits = static_cast<Bits>(
                syncDetail::toAtomicBits(previous) |
                syncDetail::toAtomicBits(mask));
            const T next = syncDetail::fromAtomicBits<T>(nextBits);
            if (syncDetail::msvcCompareExchangeBits(&value_, expected, next)) {
                return previous;
            }
        }
#else
        (void)order;
        const T previous = value_;
        value_ = static_cast<T>(previous | mask);
        return previous;
#endif
    }

    T fetchAnd(T mask, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_fetch_and(&value_, mask, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        using Bits = syncDetail::atomicBitsT<T>;
        T expected = load(memOrder::relaxed);
        for (;;) {
            const T previous = expected;
            const Bits nextBits = static_cast<Bits>(
                syncDetail::toAtomicBits(previous) &
                syncDetail::toAtomicBits(mask));
            const T next = syncDetail::fromAtomicBits<T>(nextBits);
            if (syncDetail::msvcCompareExchangeBits(&value_, expected, next)) {
                return previous;
            }
        }
#else
        (void)order;
        const T previous = value_;
        value_ = static_cast<T>(previous & mask);
        return previous;
#endif
    }

    T fetchXor(T mask, memOrder order = memOrder::acqRel) noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_fetch_xor(&value_, mask, static_cast<int>(order));
#elif defined(_MSC_VER)
        (void)order;
        using Bits = syncDetail::atomicBitsT<T>;
        T expected = load(memOrder::relaxed);
        for (;;) {
            const T previous = expected;
            const Bits nextBits = static_cast<Bits>(
                syncDetail::toAtomicBits(previous) ^
                syncDetail::toAtomicBits(mask));
            const T next = syncDetail::fromAtomicBits<T>(nextBits);
            if (syncDetail::msvcCompareExchangeBits(&value_, expected, next)) {
                return previous;
            }
        }
#else
        (void)order;
        const T previous = value_;
        value_ = static_cast<T>(previous ^ mask);
        return previous;
#endif
    }

private:
    T value_{};
};

// Test-and-test-and-set spinlock (low cache-line bouncing).
class spinlock {
public:
    constexpr spinlock() noexcept = default;
    spinlock(const spinlock&) = delete;
    spinlock& operator=(const spinlock&) = delete;

    bool tryLock() noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return !__atomic_test_and_set(&locked_, __ATOMIC_ACQUIRE);
#elif defined(_MSC_VER)
        bool expected = false;
        return syncDetail::msvcCompareExchangeBits(&locked_, expected, true);
#else
        if (locked_) {
            return false;
        }
        locked_ = true;
        return true;
#endif
    }

    void lock() noexcept {
        while (!tryLock()) {
            while (isLocked()) {
                cpuRelax();
            }
        }
    }

    void unlock() noexcept {
#if defined(__GNUC__) || defined(__clang__)
        __atomic_clear(&locked_, __ATOMIC_RELEASE);
#elif defined(_MSC_VER)
        (void)syncDetail::msvcExchangeBits(&locked_, false);
#else
        locked_ = false;
#endif
    }

    bool isLocked() const noexcept {
#if defined(__GNUC__) || defined(__clang__)
        return __atomic_load_n(&locked_, __ATOMIC_RELAXED);
#elif defined(_MSC_VER)
        return *reinterpret_cast<const volatile bool*>(&locked_);
#else
        return locked_;
#endif
    }

private:
    bool locked_ = false;
};

class lockGuard {
public:
    explicit lockGuard(spinlock& target) noexcept : lock_(target) {
        lock_.lock();
    }
    ~lockGuard() noexcept { lock_.unlock(); }
    lockGuard(const lockGuard&) = delete;
    lockGuard& operator=(const lockGuard&) = delete;

private:
    spinlock& lock_;
};

// IRQ-safe spinlock: saves & disables local interrupts before acquiring.
class irqSpinlock {
public:
    constexpr irqSpinlock() noexcept = default;
    irqSpinlock(const irqSpinlock&) = delete;
    irqSpinlock& operator=(const irqSpinlock&) = delete;

    Uint64 lock() noexcept {
        const Uint64 flags = interruptsSaveAndDisable();
        lock_.lock();
        return flags;
    }

    void unlock(Uint64 savedFlags) noexcept {
        lock_.unlock();
        interruptsRestore(savedFlags);
    }

    bool isLocked() const noexcept { return lock_.isLocked(); }

private:
    spinlock lock_;
};

class irqLockGuard {
public:
    explicit irqLockGuard(irqSpinlock& target) noexcept
        : lock_(target), flags_(lock_.lock()) {}
    ~irqLockGuard() noexcept { lock_.unlock(flags_); }
    irqLockGuard(const irqLockGuard&) = delete;
    irqLockGuard& operator=(const irqLockGuard&) = delete;

private:
    irqSpinlock& lock_;
    Uint64 flags_;
};

// Fair FIFO ticket spinlock for SMP scalability.
class ticketLock {
public:
    constexpr ticketLock() noexcept = default;
    ticketLock(const ticketLock&) = delete;
    ticketLock& operator=(const ticketLock&) = delete;

    void lock() noexcept {
        const Uint32 myTicket = next_.fetchAdd(1u, memOrder::relaxed);
        while (serving_.load(memOrder::acquire) != myTicket) {
            cpuRelax();
        }
    }

    bool tryLock() noexcept {
        Uint32 expected = serving_.load(memOrder::relaxed);
        if (next_.load(memOrder::relaxed) != expected) {
            return false;
        }
        return next_.compareExchangeStrong(expected, expected + 1u,
                                           memOrder::acquire, memOrder::relaxed);
    }

    void unlock() noexcept {
        const Uint32 cur = serving_.load(memOrder::relaxed);
        serving_.store(cur + 1u, memOrder::release);
    }

private:
    atomic<Uint32> next_{0u};
    atomic<Uint32> serving_{0u};
};

// Compact readers-writer spinlock (bit 31 = writer active, bits 0..30 = readers).
class rwSpinlock {
public:
    constexpr rwSpinlock() noexcept = default;
    rwSpinlock(const rwSpinlock&) = delete;
    rwSpinlock& operator=(const rwSpinlock&) = delete;

    bool tryLockRead() noexcept {
        Uint32 cur = state_.load(memOrder::relaxed);
        if ((cur & kWriterBit) != 0) {
            return false;
        }
        return state_.compareExchangeWeak(cur, cur + 1u, memOrder::acquire,
                                          memOrder::relaxed);
    }

    void lockRead() noexcept {
        for (;;) {
            Uint32 cur = state_.load(memOrder::relaxed);
            if ((cur & kWriterBit) == 0 &&
                state_.compareExchangeWeak(cur, cur + 1u, memOrder::acquire,
                                           memOrder::relaxed)) {
                return;
            }
            cpuRelax();
        }
    }

    void unlockRead() noexcept { state_.fetchSub(1u, memOrder::release); }

    bool tryLockWrite() noexcept {
        Uint32 expected = 0u;
        return state_.compareExchangeStrong(expected, kWriterBit,
                                            memOrder::acquire, memOrder::relaxed);
    }

    void lockWrite() noexcept {
        for (;;) {
            Uint32 expected = 0u;
            if (state_.compareExchangeWeak(expected, kWriterBit,
                                           memOrder::acquire, memOrder::relaxed)) {
                return;
            }
            cpuRelax();
        }
    }

    void unlockWrite() noexcept { state_.store(0u, memOrder::release); }

private:
    static constexpr Uint32 kWriterBit = 0x80000000u;
    atomic<Uint32> state_{0u};
};

// Lock-free single-writer, multi-reader seqlock (perfect for kernel clocks/stats).
class seqlock {
public:
    constexpr seqlock() noexcept = default;
    seqlock(const seqlock&) = delete;
    seqlock& operator=(const seqlock&) = delete;

    void writeBegin() noexcept {
        const Uint64 s = seq_.load(memOrder::relaxed);
        seq_.store(s + 1u, memOrder::relaxed);
        releaseBarrier();
    }

    void writeEnd() noexcept {
        const Uint64 s = seq_.load(memOrder::relaxed);
        seq_.store(s + 1u, memOrder::release);
    }

    Uint64 readBegin() const noexcept {
        for (;;) {
            const Uint64 s = seq_.load(memOrder::acquire);
            if ((s & 1u) == 0) {
                return s;
            }
            cpuRelax();
        }
    }

    bool readRetry(Uint64 startSeq) const noexcept {
        acquireBarrier();
        return seq_.load(memOrder::relaxed) != startSeq;
    }

private:
    atomic<Uint64> seq_{0u};
};

// Freestanding callOnce without CRT / __cxa_guard.
class onceFlag {
public:
    constexpr onceFlag() noexcept = default;
    onceFlag(const onceFlag&) = delete;
    onceFlag& operator=(const onceFlag&) = delete;

    template <typename Fn>
    void call(Fn&& fn) noexcept {
        if (state_.load(memOrder::acquire) == 2u) {
            return;
        }
        Uint32 expected = 0u;
        if (state_.compareExchangeStrong(expected, 1u, memOrder::acquire,
                                         memOrder::relaxed)) {
            fn();
            state_.store(2u, memOrder::release);
            return;
        }
        while (state_.load(memOrder::acquire) != 2u) {
            cpuRelax();
        }
    }

private:
    atomic<Uint32> state_{0u};
};

// SMP spinning barrier for bringing up AP cores / synchronized phases.
class barrier {
public:
    constexpr barrier() noexcept = default;
    explicit barrier(Uint32 count) noexcept : threshold_(count) {}

    void init(Uint32 count) noexcept {
        threshold_ = count;
        arrived_.store(0u, memOrder::relaxed);
        generation_.store(0u, memOrder::relaxed);
    }

    void wait() noexcept {
        if (threshold_ <= 1u) {
            return;
        }
        const Uint32 gen = generation_.load(memOrder::acquire);
        const Uint32 pos = arrived_.fetchAdd(1u, memOrder::acqRel) + 1u;
        if (pos == threshold_) {
            arrived_.store(0u, memOrder::relaxed);
            generation_.store(gen + 1u, memOrder::release);
        } else {
            while (generation_.load(memOrder::acquire) == gen) {
                cpuRelax();
            }
        }
    }

private:
    Uint32 threshold_ = 1u;
    atomic<Uint32> arrived_{0u};
    atomic<Uint32> generation_{0u};
};

// Lock-free Single-Producer Single-Consumer ring buffer (IRQ-safe IPC queue).
template <typename T, Size CapacityPow2>
class spscRing {
public:
    static_assert(CapacityPow2 >= 2 && isPowerOf2(CapacityPow2),
                  "spscRing capacity must be a power of 2 >= 2");

    constexpr spscRing() noexcept = default;

    bool push(const T& item) noexcept {
        const Size h = head_.load(memOrder::relaxed);
        const Size next = (h + 1u) & kMask;
        if (next == tail_.load(memOrder::acquire)) {
            return false; // Full.
        }
        buf_[h] = item;
        head_.store(next, memOrder::release);
        return true;
    }

    bool pop(T& out) noexcept {
        const Size t = tail_.load(memOrder::relaxed);
        if (t == head_.load(memOrder::acquire)) {
            return false; // Empty.
        }
        out = buf_[t];
        tail_.store((t + 1u) & kMask, memOrder::release);
        return true;
    }

    bool empty() const noexcept {
        return tail_.load(memOrder::acquire) == head_.load(memOrder::acquire);
    }

    Size size() const noexcept {
        const Size h = head_.load(memOrder::acquire);
        const Size t = tail_.load(memOrder::acquire);
        return (h - t) & kMask;
    }

    static constexpr Size capacity() noexcept { return CapacityPow2 - 1u; }

private:
    static constexpr Size kMask = CapacityPow2 - 1u;
    T buf_[CapacityPow2]{};
    alignas(FTL_OSDEV_CACHELINE_SIZE) atomic<Size> head_{0u};
    alignas(FTL_OSDEV_CACHELINE_SIZE) atomic<Size> tail_{0u};
};

namespace mmio {

inline Uint8 read8(UintPtr addr) noexcept {
    return *reinterpret_cast<volatile const Uint8*>(addr);
}
inline Uint16 read16(UintPtr addr) noexcept {
    return *reinterpret_cast<volatile const Uint16*>(addr);
}
inline Uint32 read32(UintPtr addr) noexcept {
    return *reinterpret_cast<volatile const Uint32*>(addr);
}
inline Uint64 read64(UintPtr addr) noexcept {
    return *reinterpret_cast<volatile const Uint64*>(addr);
}

inline void write8(UintPtr addr, Uint8 value) noexcept {
    *reinterpret_cast<volatile Uint8*>(addr) = value;
}
inline void write16(UintPtr addr, Uint16 value) noexcept {
    *reinterpret_cast<volatile Uint16*>(addr) = value;
}
inline void write32(UintPtr addr, Uint32 value) noexcept {
    *reinterpret_cast<volatile Uint32*>(addr) = value;
}
inline void write64(UintPtr addr, Uint64 value) noexcept {
    *reinterpret_cast<volatile Uint64*>(addr) = value;
}

} // namespace mmio

namespace portIo {

inline void out8(Uint16 port, Uint8 value) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("outb %0, %1" : : "a"(value), "Nd"(port));
#else
    (void)port;
    (void)value;
#endif
}

inline Uint8 in8(Uint16 port) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    Uint8 value = 0;
    __asm__ __volatile__("inb %1, %0" : "=a"(value) : "Nd"(port));
    return value;
#else
    (void)port;
    return 0;
#endif
}

inline void out16(Uint16 port, Uint16 value) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("outw %0, %1" : : "a"(value), "Nd"(port));
#else
    (void)port;
    (void)value;
#endif
}

inline Uint16 in16(Uint16 port) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    Uint16 value = 0;
    __asm__ __volatile__("inw %1, %0" : "=a"(value) : "Nd"(port));
    return value;
#else
    (void)port;
    return 0;
#endif
}

inline void out32(Uint16 port, Uint32 value) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    __asm__ __volatile__("outl %0, %1" : : "a"(value), "Nd"(port));
#else
    (void)port;
    (void)value;
#endif
}

inline Uint32 in32(Uint16 port) noexcept {
#if defined(__x86_64__) && (defined(__GNUC__) || defined(__clang__))
    Uint32 value = 0;
    __asm__ __volatile__("inl %1, %0" : "=a"(value) : "Nd"(port));
    return value;
#else
    (void)port;
    return 0;
#endif
}

inline void ioWait() noexcept { out8(0x80u, 0u); }

} // namespace portIo

} // namespace ftl::osdev
