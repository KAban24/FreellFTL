// FTL kernel server driver demo: KV backend over misc char device with kthreads.
// Драйвер-сервер на FTL: KV-бэкенд через misc-устройство и kthread-воркеры.

#define FTL_KERNEL_MODE 1
#define FTL_NO_TLS 1
#define FTL_CORE_CUSTOM_ALLOC 1
#define FTL_ENTRY_KERNEL_MODULE 1

#include "core/containers.hpp"
#include "algorithms.hpp"
#include "atomic.hpp"
#include "osdev/allocator.hpp"
#include "entry.hpp"
#include "ftl_kernel_bridge.h"

extern "C" int _printk(const char* format, ...);

namespace ftl::kernel {

static constexpr ftl::Size kArenaBytes = 8u * 1024u * 1024u;
static constexpr ftl::Size kMaxRequestBytes = 512u;
static constexpr ftl::Size kMaxResponseBytes = 512u;
static constexpr ftl::Size kMaxKeyBytes = 64u;
static constexpr ftl::Size kMaxValueBytes = 384u;
static constexpr unsigned kWorkerCount = 4u;

static constexpr long kErrNoDevice = -19;
static constexpr long kErrInvalid = -22;
static constexpr long kErrNoMemory = -12;
static constexpr long kErrFault = -14;
static constexpr long kErrAgain = -11;
static constexpr long kErrTooLarge = -90;
static constexpr long kErrRestart = -512;

static void* gAllocMutex = nullptr;
static ftl::osdev::freeListAllocator gArenaAllocator;
static ftl::Byte* gArenaBase = nullptr;
static ftl::Size gArenaCapacity = 0;

static bool initializeAllocator() noexcept {
    if (gArenaBase != nullptr) {
        return true;
    }
    gAllocMutex = ftlKernelMutexCreate();
    if (gAllocMutex == nullptr) {
        return false;
    }
    void* base = ftlKernelVmalloc(static_cast<unsigned long>(kArenaBytes));
    if (base == nullptr) {
        ftlKernelMutexDestroy(gAllocMutex);
        gAllocMutex = nullptr;
        return false;
    }
    gArenaBase = static_cast<ftl::Byte*>(base);
    gArenaCapacity = kArenaBytes;
    gArenaAllocator.init(gArenaBase, gArenaCapacity);
    if (gArenaAllocator.capacity() < 1024u) {
        ftlKernelVfree(gArenaBase);
        gArenaBase = nullptr;
        gArenaCapacity = 0;
        gArenaAllocator.init(nullptr, 0);
        ftlKernelMutexDestroy(gAllocMutex);
        gAllocMutex = nullptr;
        return false;
    }
    return true;
}

static void releaseAllocator() noexcept {
    if (gArenaBase != nullptr) {
        ftlKernelVfree(gArenaBase);
        gArenaBase = nullptr;
    }
    gArenaCapacity = 0;
    gArenaAllocator.init(nullptr, 0);
    if (gAllocMutex != nullptr) {
        ftlKernelMutexDestroy(gAllocMutex);
        gAllocMutex = nullptr;
    }
}

static ftl::Size arenaUsedBytes() noexcept {
    if (gAllocMutex == nullptr) {
        return 0;
    }
    ftlKernelMutexLock(gAllocMutex);
    const ftl::Size used = gArenaAllocator.usedBytes();
    ftlKernelMutexUnlock(gAllocMutex);
    return used;
}

} // namespace ftl::kernel

namespace ftl::core_detail {

void* AllocRaw(Size bytes, Size alignment) noexcept {
    if (bytes == 0u || alignment == 0u ||
        (alignment & (alignment - 1u)) != 0u) {
        return nullptr;
    }
    if (ftl::kernel::gAllocMutex == nullptr) {
        return nullptr;
    }
    const Size padding =
        alignment > sizeof(void*) ? alignment : sizeof(void*);
    if (bytes > ftl::SizeMax - padding - sizeof(void*)) {
        return nullptr;
    }
    const Size total = bytes + padding + sizeof(void*);
    ftlKernelMutexLock(ftl::kernel::gAllocMutex);
    void* raw = ftl::kernel::gArenaAllocator.alloc(total);
    ftlKernelMutexUnlock(ftl::kernel::gAllocMutex);
    if (raw == nullptr) {
        return nullptr;
    }
    const UintPtr start =
        reinterpret_cast<UintPtr>(raw) + sizeof(void*);
    const UintPtr aligned =
        (start + static_cast<UintPtr>(alignment - 1u)) &
        ~static_cast<UintPtr>(alignment - 1u);
    reinterpret_cast<void**>(aligned)[-1] = raw;
    return reinterpret_cast<void*>(aligned);
}

void FreeRaw(void* pointer) noexcept {
    if (pointer == nullptr || ftl::kernel::gAllocMutex == nullptr) {
        return;
    }
    void* raw = reinterpret_cast<void**>(pointer)[-1];
    ftlKernelMutexLock(ftl::kernel::gAllocMutex);
    (void)ftl::kernel::gArenaAllocator.free(raw);
    ftlKernelMutexUnlock(ftl::kernel::gAllocMutex);
}

} // namespace ftl::core_detail

namespace ftl::kernel {

static int workerEntry(void* context) noexcept;

static void appendText(ftl::string& out, const char* text,
                       ftl::Size length) noexcept {
    if (length != 0u) {
        (void)out.append(text, length);
    }
}

static void appendLiteral(ftl::string& out, const char* text) noexcept {
    (void)out.append(text);
}

static void appendChar(ftl::string& out, char value) noexcept {
    out += value;
}

static void appendNumber(ftl::string& out, ftl::Uint64 value) noexcept {
    char digits[24];
    ftl::Size count = 0u;
    do {
        digits[count++] =
            static_cast<char>('0' + static_cast<int>(value % 10u));
        value /= 10u;
    } while (value != 0u);
    while (count > 0u) {
        --count;
        appendChar(out, digits[count]);
    }
}

class serverBackend {
public:
    static constexpr ftl::Size kRequestCapacity = 64u;
    static constexpr ftl::Size kResponseCapacity = 256u;

    serverBackend() noexcept
        : requestQueue_(kRequestCapacity),
          responseQueue_(kResponseCapacity) {}

    ~serverBackend() noexcept = default;

    bool initialize() noexcept {
        storeMutex_ = ftlKernelMutexCreate();
        if (storeMutex_ == nullptr) {
            return false;
        }
        requestMutex_ = ftlKernelMutexCreate();
        if (requestMutex_ == nullptr) {
            destroyMutexes();
            return false;
        }
        responseMutex_ = ftlKernelMutexCreate();
        if (responseMutex_ == nullptr) {
            destroyMutexes();
            return false;
        }
        return true;
    }

    bool startWorkers() noexcept {
        for (unsigned i = 0; i < kWorkerCount; ++i) {
            void* thread =
                ftlKernelThreadStart(&workerEntry, this, "ftl_srv");
            if (thread == nullptr) {
                stopWorkers();
                return false;
            }
            workers_[workerCount_] = thread;
            ++workerCount_;
        }
        return true;
    }

    void stopWorkers() noexcept {
        stopping_.store(1u, ftl::MemoryOrder::Release);
        for (unsigned i = 0; i < workerCount_; ++i) {
            if (workers_[i] != nullptr) {
                (void)ftlKernelThreadStop(workers_[i]);
                workers_[i] = nullptr;
            }
        }
        workerCount_ = 0u;
    }

    void release() noexcept {
        stopWorkers();
        destroyMutexes();
    }

    int submitRequest(ftl::string&& request, bool nonBlock = false) noexcept {
        return pushRequest(ftl::Move(request), nonBlock);
    }

    int takeResponse(ftl::string& response,
                     ftl::Size maxBytes = kMaxResponseBytes,
                     bool nonBlock = false) noexcept {
        return waitResponse(response, maxBytes, nonBlock);
    }

    [[nodiscard]] bool stopping() const noexcept {
        return stopping_.load(ftl::MemoryOrder::Acquire) != 0u;
    }

    void addBytesIn(ftl::Size bytes) noexcept {
        bytesIn_.fetch_add(static_cast<ftl::Uint64>(bytes),
                           ftl::MemoryOrder::Relaxed);
    }

    void addBytesOut(ftl::Size bytes) noexcept {
        bytesOut_.fetch_add(static_cast<ftl::Uint64>(bytes),
                            ftl::MemoryOrder::Relaxed);
    }

    bool runContainerSelfTest() noexcept;
    bool runConcurrentSelfTest() noexcept;

private:
    friend int workerEntry(void* context) noexcept;

    struct replyWriter {
        ftl::string& out;
        bool ok;

        explicit replyWriter(ftl::string& target) noexcept
            : out(target), ok(true) {}

        bool appendText(const char* text, ftl::Size length) noexcept {
            if (!ok || length == 0u) {
                return ok;
            }
            if (out.size() > kMaxResponseBytes ||
                length > kMaxResponseBytes - out.size()) {
                ok = false;
                return false;
            }
            if (!out.append(text, length)) {
                ok = false;
                return false;
            }
            return true;
        }

        bool appendLiteral(const char* text) noexcept {
            ftl::Size length = 0u;
            while (text[length] != '\0') {
                ++length;
            }
            return appendText(text, length);
        }

        bool appendChar(char value) noexcept {
            const char buffer[1] = {value};
            return appendText(buffer, 1u);
        }

        bool appendNumber(ftl::Uint64 value) noexcept {
            char digits[24];
            ftl::Size count = 0u;
            do {
                digits[count++] =
                    static_cast<char>('0' + static_cast<int>(value % 10u));
                value /= 10u;
            } while (value != 0u);
            while (count > 0u) {
                --count;
                if (!appendChar(digits[count])) {
                    return false;
                }
            }
            return ok;
        }
    };

    static void setErrorReply(ftl::string& reply, ftl::Uint64 id,
                              const char* code) noexcept {
        reply.clear();
        replyWriter writer(reply);
        if (!(writer.appendNumber(id) && writer.appendChar(' ') &&
              writer.appendLiteral(code))) {
            reply.clear();
            (void)reply.append("0 ");
            (void)reply.append(code);
        }
    }

    void destroyMutexes() noexcept {
        if (storeMutex_ != nullptr) {
            ftlKernelMutexDestroy(storeMutex_);
            storeMutex_ = nullptr;
        }
        if (requestMutex_ != nullptr) {
            ftlKernelMutexDestroy(requestMutex_);
            requestMutex_ = nullptr;
        }
        if (responseMutex_ != nullptr) {
            ftlKernelMutexDestroy(responseMutex_);
            responseMutex_ = nullptr;
        }
    }

    int pushRequest(ftl::string&& request, bool nonBlock) noexcept {
        for (;;) {
            if (stopping()) {
                return kErrNoDevice;
            }
            ftlKernelMutexLock(requestMutex_);
            const bool pushed = requestQueue_.try_push(ftl::Move(request));
            ftlKernelMutexUnlock(requestMutex_);
            if (pushed) {
                return 0;
            }
            if (nonBlock) {
                return kErrAgain;
            }
            if (ftlKernelSignalPending() != 0) {
                return kErrRestart;
            }
            (void)ftlKernelSleepMsInterruptible(1u);
            if (ftlKernelSignalPending() != 0) {
                return kErrRestart;
            }
        }
    }

    int waitResponse(ftl::string& response, ftl::Size maxBytes,
                     bool nonBlock) noexcept {
        for (;;) {
            if (stopping()) {
                return kErrNoDevice;
            }
            ftlKernelMutexLock(responseMutex_);
            const ftl::string* front = responseQueue_.front();
            if (front != nullptr) {
                if (front->size() > maxBytes) {
                    ftlKernelMutexUnlock(responseMutex_);
                    return kErrTooLarge;
                }
                const bool popped = responseQueue_.try_pop(response);
                ftlKernelMutexUnlock(responseMutex_);
                return popped ? 0 : kErrAgain;
            }
            ftlKernelMutexUnlock(responseMutex_);
            if (nonBlock) {
                return kErrAgain;
            }
            if (ftlKernelSignalPending() != 0) {
                return kErrRestart;
            }
            (void)ftlKernelSleepMsInterruptible(1u);
            if (ftlKernelSignalPending() != 0) {
                return kErrRestart;
            }
        }
    }

    bool pushResponse(ftl::string&& response) noexcept {
        for (;;) {
            ftlKernelMutexLock(responseMutex_);
            const bool pushed = responseQueue_.try_push(ftl::Move(response));
            ftlKernelMutexUnlock(responseMutex_);
            if (pushed) {
                return true;
            }
            if (stopping() || ftlKernelThreadShouldStop() != 0) {
                return false;
            }
            ftlKernelSleepMs(1u);
        }
    }

    int runWorker() noexcept {
        for (;;) {
            if (stopping() || ftlKernelThreadShouldStop() != 0) {
                break;
            }
            ftl::string request;
            ftlKernelMutexLock(requestMutex_);
            const bool hasRequest = requestQueue_.try_pop(request);
            ftlKernelMutexUnlock(requestMutex_);
            if (!hasRequest) {
                ftlKernelSleepMs(1u);
                continue;
            }
            ftl::string reply;
            processRequest(request, reply);
            if (!pushResponse(ftl::Move(reply))) {
                break;
            }
        }
        return 0;
    }

    void processRequest(const ftl::string& request,
                        ftl::string& reply) noexcept;

    static bool tokenEquals(const char* data, ftl::Size length,
                            const char* expected) noexcept {
        ftl::Size index = 0u;
        while (index < length && expected[index] != '\0') {
            if (data[index] != expected[index]) {
                return false;
            }
            ++index;
        }
        return index == length && expected[index] == '\0';
    }

    static ftl::Size trimRight(const char* data, ftl::Size length) noexcept {
        while (length > 0u) {
            const char last = data[length - 1u];
            if (last != '\n' && last != '\r' && last != ' ') {
                break;
            }
            --length;
        }
        return length;
    }

    static bool parseResponseId(const ftl::string& reply,
                                ftl::Uint64& id,
                                ftl::Size& restStart) noexcept {
        const char* data = reply.data();
        const ftl::Size length = reply.size();
        ftl::Size pos = 0u;
        bool hasDigit = false;
        ftl::Uint64 value = 0u;
        while (pos < length && data[pos] >= '0' && data[pos] <= '9') {
            value = value * 10u +
                    static_cast<ftl::Uint64>(data[pos] - '0');
            hasDigit = true;
            ++pos;
        }
        if (!hasDigit || pos >= length || data[pos] != ' ') {
            return false;
        }
        id = value;
        restStart = pos + 1u;
        return true;
    }

    static bool responseHasText(const ftl::string& reply,
                                ftl::Uint64 expectedId,
                                const char* expectedText) noexcept {
        ftl::Uint64 id = 0u;
        ftl::Size pos = 0u;
        if (!parseResponseId(reply, id, pos) || id != expectedId) {
            return false;
        }
        ftl::Size expectedLength = 0u;
        while (expectedText[expectedLength] != '\0') {
            ++expectedLength;
        }
        if (reply.size() - pos < expectedLength) {
            return false;
        }
        for (ftl::Size i = 0u; i < expectedLength; ++i) {
            if (reply.data()[pos + i] != expectedText[i]) {
                return false;
            }
        }
        return true;
    }

    ftl::hashMap<ftl::string, ftl::string> store_;
    ftl::ringBuffer<ftl::string> requestQueue_;
    ftl::ringBuffer<ftl::string> responseQueue_;
    void* storeMutex_ = nullptr;
    void* requestMutex_ = nullptr;
    void* responseMutex_ = nullptr;
    void* workers_[kWorkerCount] = {};
    unsigned workerCount_ = 0u;
    ftl::Atomic<ftl::Uint32> stopping_{0u};
    ftl::Atomic<ftl::Uint64> requestCount_{0u};
    ftl::Atomic<ftl::Uint64> putCount_{0u};
    ftl::Atomic<ftl::Uint64> getCount_{0u};
    ftl::Atomic<ftl::Uint64> delCount_{0u};
    ftl::Atomic<ftl::Uint64> errorCount_{0u};
    ftl::Atomic<ftl::Uint64> bytesIn_{0u};
    ftl::Atomic<ftl::Uint64> bytesOut_{0u};
};

static int workerEntry(void* context) noexcept {
    return static_cast<serverBackend*>(context)->runWorker();
}

void serverBackend::processRequest(const ftl::string& request,
                                   ftl::string& reply) noexcept {
    const char* data = request.data();
    const ftl::Size length = trimRight(data, request.size());
    requestCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);

    ftl::Size pos = 0u;
    while (pos < length && data[pos] == ' ') {
        ++pos;
    }
    ftl::Uint64 id = 0u;
    bool hasId = false;
    while (pos < length && data[pos] >= '0' && data[pos] <= '9') {
        id = id * 10u + static_cast<ftl::Uint64>(data[pos] - '0');
        hasId = true;
        ++pos;
    }
    if (!hasId) {
        reply.clear();
        (void)reply.append("ERR bad_request");
        errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        return;
    }
    if (!reply.reserve(kMaxResponseBytes)) {
        errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        setErrorReply(reply, id, "ERR oom");
        return;
    }
    replyWriter writer(reply);
    if (!writer.appendNumber(id) || !writer.appendChar(' ')) {
        errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        setErrorReply(reply, id, "ERR oom");
        return;
    }

    while (pos < length && data[pos] == ' ') {
        ++pos;
    }
    const ftl::Size commandStart = pos;
    while (pos < length && data[pos] != ' ') {
        ++pos;
    }
    const ftl::Size commandLength = pos - commandStart;
    while (pos < length && data[pos] == ' ') {
        ++pos;
    }
    const ftl::Size keyStart = pos;
    while (pos < length && data[pos] != ' ') {
        ++pos;
    }
    const ftl::Size keyLength = pos - keyStart;
    while (pos < length && data[pos] == ' ') {
        ++pos;
    }
    const ftl::Size valueStart = pos;
    const ftl::Size valueLength =
        length > valueStart ? length - valueStart : 0u;

    auto oom = [this, &reply, id]() noexcept {
        errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        setErrorReply(reply, id, "ERR oom");
    };

    if (tokenEquals(data + commandStart, commandLength, "PUT")) {
        if (keyLength == 0u || keyLength >= kMaxKeyBytes ||
            valueLength >= kMaxValueBytes) {
            errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
            setErrorReply(reply, id, "ERR bad_arg");
            return;
        }
        ftl::string key(data + keyStart, keyLength);
        ftl::string value(data + valueStart, valueLength);
        if (key.size() != keyLength || value.size() != valueLength) {
            oom();
            return;
        }
        ftlKernelMutexLock(storeMutex_);
        const bool inserted = store_.insert(key, value);
        ftlKernelMutexUnlock(storeMutex_);
        if (!inserted) {
            oom();
            return;
        }
        putCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        if (!writer.appendLiteral("OK")) {
            oom();
            return;
        }
        return;
    }

    if (tokenEquals(data + commandStart, commandLength, "GET")) {
        if (keyLength == 0u || keyLength >= kMaxKeyBytes) {
            errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
            setErrorReply(reply, id, "ERR bad_arg");
            return;
        }
        ftl::string key(data + keyStart, keyLength);
        if (key.size() != keyLength) {
            oom();
            return;
        }
        ftl::string copied;
        bool found = false;
        bool copyOom = false;
        ftlKernelMutexLock(storeMutex_);
        const ftl::string* stored = store_.find(key);
        if (stored != nullptr) {
            found = true;
            copied = *stored;
            if (copied.size() != stored->size()) {
                copyOom = true;
            }
        }
        ftlKernelMutexUnlock(storeMutex_);
        if (copyOom) {
            oom();
            return;
        }
        if (!found) {
            errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
            setErrorReply(reply, id, "ERR not_found");
            return;
        }
        getCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
        if (!writer.appendLiteral("OK ") ||
            !writer.appendText(copied.data(), copied.size())) {
            oom();
            return;
        }
        return;
    }

    if (tokenEquals(data + commandStart, commandLength, "DEL")) {
        if (keyLength == 0u || keyLength >= kMaxKeyBytes) {
            errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
            setErrorReply(reply, id, "ERR bad_arg");
            return;
        }
        ftl::string key(data + keyStart, keyLength);
        if (key.size() != keyLength) {
            oom();
            return;
        }
        ftlKernelMutexLock(storeMutex_);
        const bool erased = store_.erase(key);
        ftlKernelMutexUnlock(storeMutex_);
        if (erased) {
            delCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
            if (!writer.appendLiteral("OK 1")) {
                oom();
                return;
            }
        } else {
            if (!writer.appendLiteral("OK 0")) {
                oom();
                return;
            }
        }
        return;
    }

    if (tokenEquals(data + commandStart, commandLength, "KEYS")) {
        ftl::vector<ftl::string> keys;
        bool oomFlag = false;
        ftlKernelMutexLock(storeMutex_);
        const ftl::Size count = store_.size();
        if (!keys.reserve(count)) {
            oomFlag = true;
        } else {
            for (auto it = store_.begin(); it != store_.end(); ++it) {
                if (!keys.push_back(it->key) ||
                    keys[keys.size() - 1u].size() != it->key.size()) {
                    oomFlag = true;
                    break;
                }
            }
        }
        ftlKernelMutexUnlock(storeMutex_);
        if (oomFlag) {
            oom();
            return;
        }
        ftl::Sort(keys.data(), keys.size());
        if (!writer.appendLiteral("OK ") ||
            !writer.appendNumber(static_cast<ftl::Uint64>(keys.size()))) {
            oom();
            return;
        }
        if (keys.size() != 0u) {
            if (!writer.appendChar(' ')) {
                oom();
                return;
            }
            bool truncated = false;
            for (ftl::Size i = 0u; i < keys.size(); ++i) {
                const bool hasMore = (i + 1u) < keys.size();
                const ftl::Size separator = i == 0u ? 0u : 1u;
                const ftl::Size reserveExtra = hasMore ? 3u : 0u;
                if (reply.size() > kMaxResponseBytes) {
                    truncated = true;
                    break;
                }
                const ftl::Size remaining =
                    kMaxResponseBytes - reply.size();
                if (separator + keys[i].size() + reserveExtra > remaining) {
                    truncated = true;
                    break;
                }
                if (separator != 0u && !writer.appendChar(',')) {
                    oom();
                    return;
                }
                if (!writer.appendText(keys[i].data(), keys[i].size())) {
                    oom();
                    return;
                }
            }
            if (truncated) {
                if (reply.size() + 3u <= kMaxResponseBytes) {
                    (void)writer.appendLiteral("...");
                }
                if (!writer.ok) {
                    oom();
                    return;
                }
            }
        }
        if (!writer.ok) {
            oom();
            return;
        }
        return;
    }

    if (tokenEquals(data + commandStart, commandLength, "STATS")) {
        ftl::Size keyCount = 0u;
        if (storeMutex_ != nullptr) {
            ftlKernelMutexLock(storeMutex_);
            keyCount = store_.size();
            ftlKernelMutexUnlock(storeMutex_);
        }
        const bool built =
            writer.appendLiteral("OK keys=") &&
            writer.appendNumber(static_cast<ftl::Uint64>(keyCount)) &&
            writer.appendLiteral(" puts=") &&
            writer.appendNumber(putCount_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" gets=") &&
            writer.appendNumber(getCount_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" dels=") &&
            writer.appendNumber(delCount_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" errs=") &&
            writer.appendNumber(errorCount_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" requests=") &&
            writer.appendNumber(requestCount_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" bytes_in=") &&
            writer.appendNumber(bytesIn_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" bytes_out=") &&
            writer.appendNumber(bytesOut_.load(ftl::MemoryOrder::Relaxed)) &&
            writer.appendLiteral(" workers=") &&
            writer.appendNumber(static_cast<ftl::Uint64>(kWorkerCount)) &&
            writer.appendLiteral(" arena_used=") &&
            writer.appendNumber(
                static_cast<ftl::Uint64>(arenaUsedBytes()));
        if (!built || !writer.ok) {
            oom();
            return;
        }
        return;
    }

    if (tokenEquals(data + commandStart, commandLength, "PING")) {
        if (!writer.appendLiteral("OK pong")) {
            oom();
            return;
        }
        return;
    }

    errorCount_.fetch_add(1u, ftl::MemoryOrder::Relaxed);
    setErrorReply(reply, id, "ERR unknown");
}

bool serverBackend::runContainerSelfTest() noexcept {
    alignas(16) ftl::Byte bumpBuffer[256];
    ftl::osdev::bumpAllocator bump(bumpBuffer, sizeof(bumpBuffer));
    void* bumpPointer = bump.alloc(17u, 16u);
    if (bumpPointer == nullptr ||
        (reinterpret_cast<ftl::UintPtr>(bumpPointer) & 15u) != 0u) {
        return false;
    }

    ftl::osdev::poolAllocator<64u, 8u> pool;
    void* poolBlocks[8] = {};
    for (ftl::Size i = 0u; i < 8u; ++i) {
        poolBlocks[i] = pool.alloc();
        if (poolBlocks[i] == nullptr) {
            return false;
        }
    }
    if (pool.alloc() != nullptr) {
        return false;
    }
    for (ftl::Size i = 0u; i < 8u; ++i) {
        if (!pool.free(poolBlocks[i])) {
            return false;
        }
    }
    if (pool.free(poolBlocks[0])) {
        return false;
    }

    alignas(16) ftl::Byte arenaBuffer[1024];
    ftl::osdev::freeListAllocator local(arenaBuffer, sizeof(arenaBuffer));
    void* first = local.alloc(100u);
    void* second = local.alloc(200u);
    if (first == nullptr || second == nullptr) {
        return false;
    }
    if (!local.free(first) || !local.free(second)) {
        return false;
    }
    if (local.free(first) || local.usedBytes() != 0u) {
        return false;
    }

    ftl::vector<int> numbers;
    if (!numbers.reserve(16u)) {
        return false;
    }
    for (int i = 0; i < 16; ++i) {
        if (!numbers.push_back((i * 7 + 3) % 16)) {
            return false;
        }
    }
    ftl::Sort(numbers.data(), numbers.size());
    for (ftl::Size i = 1u; i < numbers.size(); ++i) {
        if (numbers[i - 1u] > numbers[i]) {
            return false;
        }
    }

    ftl::hashMap<ftl::string, ftl::string> temp;
    ftl::string key("kernel-selftest-key-longer-than-sso");
    ftl::string value("kernel-selftest-value-longer-than-sso-0123456789");
    if (!temp.insert(key, value)) {
        return false;
    }
    const ftl::string* found = temp.find(key);
    if (found == nullptr || !(*found == value)) {
        return false;
    }
    if (!temp.erase(key) || temp.find(key) != nullptr) {
        return false;
    }

    ftl::ringBuffer<ftl::string> ring(4u);
    if (!ring.try_push(key)) {
        return false;
    }
    ftl::string popped;
    if (!ring.try_pop(popped) || !(popped == key)) {
        return false;
    }

    ftl::deque<int> queue;
    if (!queue.push_back(42)) {
        return false;
    }
    if (queue.front() != 42 || !queue.pop_front()) {
        return false;
    }
    return true;
}

bool serverBackend::runConcurrentSelfTest() noexcept {
    constexpr unsigned kBurst = 32u;
    constexpr ftl::Uint64 kPutBase = 5000u;
    constexpr ftl::Uint64 kGetBase = 6000u;
    constexpr ftl::Uint64 kDelBase = 7000u;
    bool seen[kBurst] = {};

    for (unsigned i = 0u; i < kBurst; ++i) {
        ftl::string key("st-key-");
        appendNumber(key, i);
        ftl::string value("st-value-");
        appendNumber(value, i);
        appendLiteral(value, "-longer-than-sso");
        ftl::string request;
        appendNumber(request, kPutBase + i);
        appendLiteral(request, " PUT ");
        appendText(request, key.data(), key.size());
        appendChar(request, ' ');
        appendText(request, value.data(), value.size());
        if (submitRequest(ftl::Move(request)) != 0) {
            return false;
        }
    }
    for (unsigned n = 0u; n < kBurst; ++n) {
        ftl::string reply;
        if (takeResponse(reply, kMaxResponseBytes, false) != 0) {
            return false;
        }
        ftl::Uint64 id = 0u;
        ftl::Size rest = 0u;
        if (!parseResponseId(reply, id, rest) || id < kPutBase ||
            id >= kPutBase + kBurst) {
            return false;
        }
        const unsigned index = static_cast<unsigned>(id - kPutBase);
        if (seen[index]) {
            return false;
        }
        seen[index] = true;
        if (!responseHasText(reply, id, "OK")) {
            return false;
        }
    }

    for (unsigned i = 0u; i < kBurst; ++i) {
        seen[i] = false;
        ftl::string key("st-key-");
        appendNumber(key, i);
        ftl::string request;
        appendNumber(request, kGetBase + i);
        appendLiteral(request, " GET ");
        appendText(request, key.data(), key.size());
        if (submitRequest(ftl::Move(request)) != 0) {
            return false;
        }
    }
    for (unsigned n = 0u; n < kBurst; ++n) {
        ftl::string reply;
        if (takeResponse(reply, kMaxResponseBytes, false) != 0) {
            return false;
        }
        ftl::Uint64 id = 0u;
        ftl::Size rest = 0u;
        if (!parseResponseId(reply, id, rest) || id < kGetBase ||
            id >= kGetBase + kBurst) {
            return false;
        }
        const unsigned index = static_cast<unsigned>(id - kGetBase);
        if (seen[index]) {
            return false;
        }
        seen[index] = true;
        ftl::string expected("OK st-value-");
        appendNumber(expected, index);
        appendLiteral(expected, "-longer-than-sso");
        if (!responseHasText(reply, id, expected.c_str())) {
            return false;
        }
    }

    for (unsigned i = 0u; i < kBurst; ++i) {
        seen[i] = false;
        ftl::string key("st-key-");
        appendNumber(key, i);
        ftl::string request;
        appendNumber(request, kDelBase + i);
        appendLiteral(request, " DEL ");
        appendText(request, key.data(), key.size());
        if (submitRequest(ftl::Move(request)) != 0) {
            return false;
        }
    }
    for (unsigned n = 0u; n < kBurst; ++n) {
        ftl::string reply;
        if (takeResponse(reply, kMaxResponseBytes, false) != 0) {
            return false;
        }
        ftl::Uint64 id = 0u;
        ftl::Size rest = 0u;
        if (!parseResponseId(reply, id, rest) || id < kDelBase ||
            id >= kDelBase + kBurst) {
            return false;
        }
        const unsigned index = static_cast<unsigned>(id - kDelBase);
        if (seen[index]) {
            return false;
        }
        seen[index] = true;
        if (!responseHasText(reply, id, "OK 1")) {
            return false;
        }
    }
    return true;
}

static serverBackend* gBackend = nullptr;
static bool gDeviceRegistered = false;
alignas(serverBackend) static ftl::Byte gBackendStorage[sizeof(serverBackend)];

static int initializeServer() noexcept {
    if (!initializeAllocator()) {
        return -1;
    }
    gBackend = ftl::ConstructAt<serverBackend>(gBackendStorage);
    if (!gBackend->initialize()) {
        return -2;
    }
    if (!gBackend->runContainerSelfTest()) {
        return -3;
    }
    if (!gBackend->startWorkers()) {
        return -4;
    }
    if (!gBackend->runConcurrentSelfTest()) {
        return -5;
    }
    if (ftlKernelDeviceRegister() != 0) {
        return -6;
    }
    gDeviceRegistered = true;
    return 0;
}

static ftl::Size cleanupServer() noexcept {
    if (gDeviceRegistered) {
        ftlKernelDeviceUnregister();
        gDeviceRegistered = false;
    }
    ftl::Size leaked = 0u;
    if (gBackend != nullptr) {
        gBackend->release();
        gBackend->~serverBackend();
        gBackend = nullptr;
        leaked = arenaUsedBytes();
    }
    releaseAllocator();
    return leaked;
}

} // namespace ftl::kernel

extern "C" int ftlServerDeviceOpen(void) {
    return ftl::kernel::gBackend != nullptr ? 0 : -19;
}

extern "C" int ftlServerDeviceRelease(void) {
    return 0;
}

extern "C" long ftlServerDeviceRead(void* userBuffer,
                                    unsigned long bytes, int nonBlock) {
    ftl::kernel::serverBackend* backend = ftl::kernel::gBackend;
    if (backend == nullptr || backend->stopping()) {
        return ftl::kernel::kErrNoDevice;
    }
    if (bytes == 0ul) {
        return 0;
    }
    ftl::string response;
    const int result = backend->takeResponse(
        response, static_cast<ftl::Size>(bytes), nonBlock != 0);
    if (result != 0) {
        return static_cast<long>(result);
    }
    if (response.size() != 0u &&
        ftlKernelCopyToUser(userBuffer, response.data(),
                            static_cast<unsigned long>(response.size())) != 0) {
        return ftl::kernel::kErrFault;
    }
    backend->addBytesOut(response.size());
    return static_cast<long>(response.size());
}

extern "C" long ftlServerDeviceWrite(const void* userBuffer,
                                     unsigned long bytes, int nonBlock) {
    ftl::kernel::serverBackend* backend = ftl::kernel::gBackend;
    if (backend == nullptr || backend->stopping()) {
        return ftl::kernel::kErrNoDevice;
    }
    if (bytes == 0ul) {
        return 0;
    }
    if (bytes > ftl::kernel::kMaxRequestBytes) {
        return ftl::kernel::kErrInvalid;
    }
    char buffer[ftl::kernel::kMaxRequestBytes + 1u];
    if (ftlKernelCopyFromUser(buffer, userBuffer, bytes) != 0) {
        return ftl::kernel::kErrFault;
    }
    ftl::Size length = static_cast<ftl::Size>(bytes);
    while (length > 0u) {
        const char last = buffer[length - 1u];
        if (last != '\n' && last != '\r') {
            break;
        }
        --length;
    }
    if (length == 0u) {
        return ftl::kernel::kErrInvalid;
    }
    buffer[length] = '\0';
    ftl::string request(buffer, length);
    if (request.size() != length) {
        return ftl::kernel::kErrNoMemory;
    }
    const int result =
        backend->submitRequest(ftl::Move(request), nonBlock != 0);
    if (result != 0) {
        return static_cast<long>(result);
    }
    backend->addBytesIn(static_cast<ftl::Size>(bytes));
    return static_cast<long>(bytes);
}

namespace {

int ftlKernelServerInit(int argc, char** argv) {
    if (argc != 0 || argv != nullptr) {
        return -22;
    }
    const int result = ftl::kernel::initializeServer();
    if (result != 0) {
        _printk("\001" "3" "ftl_kernel_server: init failed: %d\n", result);
        (void)ftl::kernel::cleanupServer();
        return -12;
    }
    _printk("\001" "6"
            "ftl_kernel_server: init self-test passed (workers=%u, arena=%lu)\n",
            ftl::kernel::kWorkerCount,
            static_cast<unsigned long>(ftl::kernel::arenaUsedBytes()));
    return 0;
}

void ftlKernelServerExit(int argc, char** argv) {
    (void)argc;
    (void)argv;
    const ftl::Size leaked = ftl::kernel::cleanupServer();
    if (leaked != 0u) {
        _printk("\001" "3" "ftl_kernel_server: arena leak: %lu bytes\n",
                static_cast<unsigned long>(leaked));
    }
    _printk("\001" "6"
            "ftl_kernel_server: exit (arena_used=%lu)\n",
            static_cast<unsigned long>(leaked));
}

} // namespace

FTL_DEFINE_KERNEL_MODULE_MAIN(ftlKernelServerInit, ftlKernelServerExit)
