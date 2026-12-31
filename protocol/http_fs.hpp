#pragma once

// Symlink-safe file opening beneath a root directory, single descriptor
// stat/read and a bounded thread-safe ETag cache.

#include "http_parse.hpp"

#if !defined(_WIN32)
#  include <fcntl.h>
#  include <sys/stat.h>
#  include <unistd.h>
#endif

namespace ftl::http::detail {

enum class fileOpenStatus : u8 {
    ok = 0,
    notFound = 1,
    forbidden = 2,
    badRequest = 3,
    error = 4
};

struct fileHandle {
#if defined(_WIN32)
    void* handle = nullptr;
#else
    int fd = -1;
#endif
    u64 size = 0;
    u64 mtimeSeconds = 0;
    u64 mtimeNanoseconds = 0;
    u64 inode = 0;
    u64 device = 0;
    bool valid = false;

    fileHandle() noexcept = default;
    ~fileHandle() noexcept { close(); }
    fileHandle(const fileHandle&) = delete;
    fileHandle& operator=(const fileHandle&) = delete;

    void close() noexcept {
#if defined(_WIN32)
        if (handle != nullptr) {
            (void)::CloseHandle(static_cast<HANDLE>(handle));
            handle = nullptr;
        }
#else
        if (fd >= 0) {
            (void)ftl::sys::CloseFd(fd);
            fd = -1;
        }
#endif
        valid = false;
    }

    bool read(void* buffer, usize capacity, usize* outRead) noexcept {
        if (outRead != nullptr) {
            *outRead = 0;
        }
        if (!valid || buffer == nullptr || capacity == 0 || outRead == nullptr) {
            return false;
        }
#if defined(_WIN32)
        const DWORD want =
            capacity > static_cast<usize>(0x7FFFFFFFu)
                ? static_cast<DWORD>(0x7FFFFFFFu)
                : static_cast<DWORD>(capacity);
        DWORD got = 0;
        if (::ReadFile(static_cast<HANDLE>(handle), buffer, want, &got,
                       nullptr) == 0) {
            return false;
        }
        *outRead = static_cast<usize>(got);
        return true;
#else
        for (;;) {
            const long result = ftl::sys::ReadFd(fd, buffer, capacity);
            if (result == -static_cast<long>(ftl::sys::kEINTR)) {
                continue;
            }
            if (result < 0) {
                return false;
            }
            *outRead = static_cast<usize>(result);
            return true;
        }
#endif
    }
};

inline void formatMetadataEtag(char* out, usize capacity, u64 size,
                               u64 mtimeSeconds, u64 mtimeNanoseconds,
                               u64 inode, u64 device) noexcept {
    if (out == nullptr || capacity == 0) {
        return;
    }
    ftl::fmt::TextBuilder builder(out, capacity);
    builder.AppendChar('"');
    builder.Append("m-");
    builder.AppendUint(size);
    builder.AppendChar('-');
    appendHex16(builder, mtimeSeconds);
    builder.AppendChar('-');
    appendHex16(builder, mtimeNanoseconds);
    builder.AppendChar('-');
    appendHex16(builder, inode);
    builder.AppendChar('-');
    appendHex16(builder, device);
    builder.AppendChar('"');
}

inline bool buildResolvedPath(const char* relative, const char* index,
                              bool useIndex, char* out,
                              usize capacity) noexcept {
    if (out == nullptr || capacity == 0 ||
        (relative == nullptr && !useIndex)) {
        return false;
    }
    const usize relativeLength =
        relative != nullptr ? ftl::cstr::Len(relative) : 0;
    if (!useIndex) {
        if (relativeLength + 1u > capacity) {
            return false;
        }
        if (relativeLength != 0) {
            ftl::mem::Copy(out, relative, relativeLength);
        }
        out[relativeLength] = '\0';
        return true;
    }
    const char* indexText = index != nullptr ? index : "";
    const usize indexLength = ftl::cstr::Len(indexText);
    if (relativeLength == 0) {
        if (indexLength + 1u > capacity) {
            return false;
        }
        ftl::mem::Copy(out, indexText, indexLength);
        out[indexLength] = '\0';
        return true;
    }
    if (relativeLength + 1u + indexLength + 1u > capacity) {
        return false;
    }
    ftl::mem::Copy(out, relative, relativeLength);
    out[relativeLength] = '/';
    ftl::mem::Copy(out + relativeLength + 1u, indexText, indexLength);
    out[relativeLength + 1u + indexLength] = '\0';
    return true;
}

#if !defined(_WIN32)

#if defined(AT_FDCWD)
inline constexpr int kPosixAtFdcwd = AT_FDCWD;
#else
inline constexpr int kPosixAtFdcwd = -100;
#endif

inline constexpr int posixBaseFlags() noexcept {
    int flags = O_RDONLY;
#if defined(O_CLOEXEC)
    flags |= O_CLOEXEC;
#endif
    return flags;
}

inline constexpr int posixNoFollowFlag() noexcept {
#if defined(O_NOFOLLOW)
    return O_NOFOLLOW;
#else
    return 0;
#endif
}

inline long openAtRetry(int dirFd, const char* name, int flags) noexcept {
    for (;;) {
        const long result = ftl::sys::OpenAt(dirFd, name, flags, 0);
        if (result == -static_cast<long>(ftl::sys::kEINTR)) {
            continue;
        }
        return result;
    }
}

inline fileOpenStatus mapFileErrno(int error) noexcept {
    if (error == ftl::sys::kENOENT || error == ftl::sys::kENOTDIR) {
        return fileOpenStatus::notFound;
    }
    if (error == ftl::sys::kELOOP || error == ftl::sys::kEACCES ||
        error == ftl::sys::kEPERM) {
        return fileOpenStatus::forbidden;
    }
    if (error == ftl::sys::kENAMETOOLONG) {
        return fileOpenStatus::badRequest;
    }
    return fileOpenStatus::error;
}

inline void fillStatMetadata(const struct stat& info,
                             fileHandle* out) noexcept {
    out->size = info.st_size > 0 ? static_cast<u64>(info.st_size) : 0;
    out->inode = static_cast<u64>(info.st_ino);
    out->device = static_cast<u64>(info.st_dev);
#if defined(__APPLE__)
    out->mtimeSeconds = info.st_mtimespec.tv_sec >= 0
                            ? static_cast<u64>(info.st_mtimespec.tv_sec)
                            : 0;
    out->mtimeNanoseconds = info.st_mtimespec.tv_nsec >= 0
                                ? static_cast<u64>(info.st_mtimespec.tv_nsec)
                                : 0;
#elif defined(__linux__) || defined(__unix__)
    out->mtimeSeconds = info.st_mtim.tv_sec >= 0
                            ? static_cast<u64>(info.st_mtim.tv_sec)
                            : 0;
    out->mtimeNanoseconds = info.st_mtim.tv_nsec >= 0
                                ? static_cast<u64>(info.st_mtim.tv_nsec)
                                : 0;
#else
    out->mtimeSeconds = info.st_mtime >= 0
                            ? static_cast<u64>(info.st_mtime)
                            : 0;
    out->mtimeNanoseconds = 0;
#endif
}

inline fileOpenStatus openRootDirectory(const char* root,
                                        int* outFd) noexcept {
    int flags = posixBaseFlags();
#if defined(O_DIRECTORY)
    flags |= O_DIRECTORY;
#endif
    const long opened = openAtRetry(kPosixAtFdcwd, root, flags);
    if (opened < 0) {
        return mapFileErrno(static_cast<int>(-opened));
    }
    if (opened > 0x7FFFFFFFl) {
        (void)ftl::sys::CloseFd(static_cast<int>(opened));
        return fileOpenStatus::error;
    }
    *outFd = static_cast<int>(opened);
    return fileOpenStatus::ok;
}

#if !defined(O_NOFOLLOW)
inline bool posixIsSymlinkAt(int dirFd, const char* name) noexcept {
    struct stat linkInfo {};
    if (::fstatat(dirFd, name, &linkInfo, AT_SYMLINK_NOFOLLOW) != 0) {
        return false;
    }
    return S_ISLNK(linkInfo.st_mode);
}
#endif

// Walks path components beneath startDirFd (which is consumed/closed) and
// returns an fd for the final component. Symlinks are never followed.
inline int openWalkBeneath(int startDirFd, const char* path,
                           usize pathLength, bool* outIsDirectory,
                           struct stat* outStat, int* outErrno) noexcept {
    int currentFd = startDirFd;
    usize pos = 0;
    for (;;) {
        while (pos < pathLength && path[pos] == '/') {
            ++pos;
        }
        if (pos >= pathLength) {
            if (::fstat(currentFd, outStat) != 0) {
                *outErrno = ftl::sys::Errno();
                (void)ftl::sys::CloseFd(currentFd);
                return -1;
            }
            *outIsDirectory = S_ISDIR(outStat->st_mode);
            return currentFd;
        }
        const usize start = pos;
        while (pos < pathLength && path[pos] != '/') {
            ++pos;
        }
        const usize componentLength = pos - start;
        if (componentLength == 0 || componentLength > 255) {
            *outErrno = ftl::sys::kENAMETOOLONG;
            (void)ftl::sys::CloseFd(currentFd);
            return -1;
        }
        if (componentLength == 1 && path[start] == '.') {
            continue;
        }
        if (componentLength == 2 && path[start] == '.' &&
            path[start + 1u] == '.') {
            *outErrno = ftl::sys::kEACCES;
            (void)ftl::sys::CloseFd(currentFd);
            return -1;
        }
        char name[256];
        ftl::mem::Copy(name, path + start, componentLength);
        name[componentLength] = '\0';
        usize nextPos = pos;
        while (nextPos < pathLength && path[nextPos] == '/') {
            ++nextPos;
        }
        const bool hasMore = nextPos < pathLength;
#if !defined(O_NOFOLLOW)
        if (posixIsSymlinkAt(currentFd, name)) {
            *outErrno = ftl::sys::kELOOP;
            (void)ftl::sys::CloseFd(currentFd);
            return -1;
        }
#endif
        int flags = posixBaseFlags() | posixNoFollowFlag();
        if (hasMore) {
#if defined(O_DIRECTORY)
            flags |= O_DIRECTORY;
#endif
        } else {
#if defined(O_NONBLOCK)
            flags |= O_NONBLOCK;
#endif
        }
        const long opened = openAtRetry(currentFd, name, flags);
        if (opened < 0) {
            *outErrno = static_cast<int>(-opened);
            (void)ftl::sys::CloseFd(currentFd);
            return -1;
        }
        if (opened > 0x7FFFFFFFl) {
            (void)ftl::sys::CloseFd(static_cast<int>(opened));
            (void)ftl::sys::CloseFd(currentFd);
            *outErrno = ftl::sys::kEIO;
            return -1;
        }
        (void)ftl::sys::CloseFd(currentFd);
        currentFd = static_cast<int>(opened);
        if (hasMore) {
            struct stat dirInfo {};
            if (::fstat(currentFd, &dirInfo) != 0) {
                *outErrno = ftl::sys::Errno();
                (void)ftl::sys::CloseFd(currentFd);
                return -1;
            }
            if (!S_ISDIR(dirInfo.st_mode)) {
                *outErrno = ftl::sys::kENOTDIR;
                (void)ftl::sys::CloseFd(currentFd);
                return -1;
            }
            pos = nextPos;
            continue;
        }
        if (::fstat(currentFd, outStat) != 0) {
            *outErrno = ftl::sys::Errno();
            (void)ftl::sys::CloseFd(currentFd);
            return -1;
        }
        *outIsDirectory = S_ISDIR(outStat->st_mode);
        return currentFd;
    }
}

inline fileOpenStatus openBeneath(const char* root, const char* relative,
                                  const char* index, fileHandle* out,
                                  char* resolvedOut,
                                  usize resolvedCapacity) noexcept {
    if (out == nullptr || root == nullptr || relative == nullptr ||
        resolvedOut == nullptr || resolvedCapacity == 0) {
        return fileOpenStatus::badRequest;
    }
    out->close();
    int rootFd = -1;
    const fileOpenStatus rootStatus = openRootDirectory(root, &rootFd);
    if (rootStatus != fileOpenStatus::ok) {
        return rootStatus;
    }
    const usize relativeLength = ftl::cstr::Len(relative);
    bool isDirectory = false;
    struct stat info {};
    int error = 0;
    int fd = openWalkBeneath(rootFd, relative, relativeLength, &isDirectory,
                             &info, &error);
    if (fd < 0) {
        return mapFileErrno(error);
    }
    bool usedIndex = false;
    if (isDirectory) {
        if (index == nullptr || index[0] == '\0') {
            (void)ftl::sys::CloseFd(fd);
            return fileOpenStatus::forbidden;
        }
        const usize indexLength = ftl::cstr::Len(index);
        int indexError = 0;
        const int indexFd = openWalkBeneath(fd, index, indexLength,
                                            &isDirectory, &info, &indexError);
        if (indexFd < 0) {
            return mapFileErrno(indexError);
        }
        fd = indexFd;
        usedIndex = true;
        if (isDirectory) {
            (void)ftl::sys::CloseFd(fd);
            return fileOpenStatus::forbidden;
        }
    }
    if (!S_ISREG(info.st_mode)) {
        (void)ftl::sys::CloseFd(fd);
        return fileOpenStatus::forbidden;
    }
    if (!buildResolvedPath(relative, index, usedIndex, resolvedOut,
                           resolvedCapacity)) {
        (void)ftl::sys::CloseFd(fd);
        return fileOpenStatus::badRequest;
    }
    out->fd = fd;
    fillStatMetadata(info, out);
    out->valid = true;
    return fileOpenStatus::ok;
}

#else

inline fileOpenStatus mapWin32Error(unsigned long code) noexcept {
    if (code == ERROR_FILE_NOT_FOUND || code == ERROR_PATH_NOT_FOUND ||
        code == ERROR_INVALID_NAME || code == ERROR_DIRECTORY) {
        return fileOpenStatus::notFound;
    }
    if (code == ERROR_ACCESS_DENIED) {
        return fileOpenStatus::forbidden;
    }
    return fileOpenStatus::error;
}

// Windows fallback: walks every component with FILE_FLAG_OPEN_REPARSE_POINT
// and rejects reparse points (symlinks/junctions), then opens one read handle.
inline fileOpenStatus winOpenFile(const char* root, const char* relative,
                                  bool* outIsDirectory, fileHandle* out) noexcept {
    char prefix[2048];
    const usize rootLength = ftl::cstr::Len(root);
    if (rootLength + 1u >= sizeof(prefix)) {
        return fileOpenStatus::badRequest;
    }
    ftl::mem::Copy(prefix, root, rootLength);
    usize prefixLength = rootLength;
    if (prefixLength == 0 || prefix[prefixLength - 1u] != '/') {
        if (prefixLength + 1u >= sizeof(prefix)) {
            return fileOpenStatus::badRequest;
        }
        prefix[prefixLength++] = '/';
    }
    const usize relativeLength = ftl::cstr::Len(relative);
    if (relativeLength == 0) {
        *outIsDirectory = true;
        return fileOpenStatus::ok;
    }
    usize pos = 0;
    bool openedFinal = false;
    while (pos < relativeLength) {
        while (pos < relativeLength && relative[pos] == '/') {
            ++pos;
        }
        if (pos >= relativeLength) {
            break;
        }
        const usize start = pos;
        while (pos < relativeLength && relative[pos] != '/') {
            ++pos;
        }
        const usize componentLength = pos - start;
        if (componentLength == 0 || componentLength > 255) {
            return fileOpenStatus::badRequest;
        }
        if (componentLength == 1 && relative[start] == '.') {
            continue;
        }
        if (componentLength == 2 && relative[start] == '.' &&
            relative[start + 1u] == '.') {
            return fileOpenStatus::forbidden;
        }
        if (prefixLength + componentLength + 1u >= sizeof(prefix)) {
            return fileOpenStatus::badRequest;
        }
        ftl::mem::Copy(prefix + prefixLength, relative + start,
                       componentLength);
        prefixLength += componentLength;
        prefix[prefixLength] = '\0';
        usize nextPos = pos;
        while (nextPos < relativeLength && relative[nextPos] == '/') {
            ++nextPos;
        }
        const bool last = nextPos >= relativeLength;
        HANDLE handle = ::CreateFileA(
            prefix, 0, FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE,
            nullptr, OPEN_EXISTING,
            FILE_FLAG_BACKUP_SEMANTICS | FILE_FLAG_OPEN_REPARSE_POINT,
            nullptr);
        if (handle == INVALID_HANDLE_VALUE) {
            return mapWin32Error(static_cast<unsigned long>(::GetLastError()));
        }
        BY_HANDLE_FILE_INFORMATION info {};
        if (::GetFileInformationByHandle(handle, &info) == 0) {
            const unsigned long lastError =
                static_cast<unsigned long>(::GetLastError());
            (void)::CloseHandle(handle);
            return mapWin32Error(lastError);
        }
        if ((info.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0) {
            (void)::CloseHandle(handle);
            return fileOpenStatus::forbidden;
        }
        const bool directory =
            (info.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0;
        if (!last || directory) {
            (void)::CloseHandle(handle);
            if (!last) {
                if (!directory) {
                    return fileOpenStatus::notFound;
                }
                prefix[prefixLength++] = '/';
                pos = nextPos;
                continue;
            }
            *outIsDirectory = true;
            return fileOpenStatus::ok;
        }
        (void)::CloseHandle(handle);
        HANDLE readHandle = ::CreateFileA(
            prefix, GENERIC_READ,
            FILE_SHARE_READ | FILE_SHARE_WRITE | FILE_SHARE_DELETE, nullptr,
            OPEN_EXISTING, FILE_FLAG_OPEN_REPARSE_POINT, nullptr);
        if (readHandle == INVALID_HANDLE_VALUE) {
            return mapWin32Error(static_cast<unsigned long>(::GetLastError()));
        }
        BY_HANDLE_FILE_INFORMATION readInfo {};
        if (::GetFileInformationByHandle(readHandle, &readInfo) == 0) {
            const unsigned long lastError =
                static_cast<unsigned long>(::GetLastError());
            (void)::CloseHandle(readHandle);
            return mapWin32Error(lastError);
        }
        if ((readInfo.dwFileAttributes & FILE_ATTRIBUTE_REPARSE_POINT) != 0 ||
            (readInfo.dwFileAttributes & FILE_ATTRIBUTE_DIRECTORY) != 0) {
            (void)::CloseHandle(readHandle);
            return fileOpenStatus::forbidden;
        }
        out->handle = readHandle;
        out->size = (static_cast<u64>(readInfo.nFileSizeHigh) << 32) |
                    static_cast<u64>(readInfo.nFileSizeLow);
        out->inode = (static_cast<u64>(readInfo.nFileIndexHigh) << 32) |
                     static_cast<u64>(readInfo.nFileIndexLow);
        out->device = static_cast<u64>(readInfo.dwVolumeSerialNumber);
        out->mtimeSeconds =
            (static_cast<u64>(readInfo.ftLastWriteTime.dwHighDateTime) << 32) |
            static_cast<u64>(readInfo.ftLastWriteTime.dwLowDateTime);
        out->mtimeNanoseconds = 0;
        out->valid = true;
        openedFinal = true;
        break;
    }
    return openedFinal || *outIsDirectory ? fileOpenStatus::ok
                                          : fileOpenStatus::badRequest;
}

inline fileOpenStatus openBeneath(const char* root, const char* relative,
                                  const char* index, fileHandle* out,
                                  char* resolvedOut,
                                  usize resolvedCapacity) noexcept {
    if (out == nullptr || root == nullptr || relative == nullptr ||
        resolvedOut == nullptr || resolvedCapacity == 0) {
        return fileOpenStatus::badRequest;
    }
    out->close();
    bool isDirectory = false;
    fileOpenStatus status = winOpenFile(root, relative, &isDirectory, out);
    if (status != fileOpenStatus::ok) {
        return status;
    }
    if (isDirectory) {
        if (index == nullptr || index[0] == '\0') {
            return fileOpenStatus::forbidden;
        }
        if (!buildResolvedPath(relative, index, true, resolvedOut,
                               resolvedCapacity)) {
            return fileOpenStatus::badRequest;
        }
        status = winOpenFile(root, resolvedOut, &isDirectory, out);
        if (status != fileOpenStatus::ok) {
            return status;
        }
        if (isDirectory) {
            return fileOpenStatus::forbidden;
        }
        return fileOpenStatus::ok;
    }
    if (!buildResolvedPath(relative, index, false, resolvedOut,
                           resolvedCapacity)) {
        out->close();
        return fileOpenStatus::badRequest;
    }
    return fileOpenStatus::ok;
}

#endif

class httpEtagCache {
public:
    static constexpr usize kCapacity = 64;
    static constexpr usize kPathCapacity = 512;
    static constexpr usize kEtagCapacity = 128;

    httpEtagCache() noexcept = default;
    httpEtagCache(const httpEtagCache&) = delete;
    httpEtagCache& operator=(const httpEtagCache&) = delete;

    void clear() noexcept {
        ftl::mt::lockGuard<ftl::mt::mutex> guard(mutex_);
        for (usize i = 0; i < kCapacity; ++i) {
            entries_[i].used = false;
        }
        clock_ = 0;
    }

    void lookupOrBuild(const char* path, u64 size, u64 mtimeSeconds,
                       u64 mtimeNanoseconds, u64 inode, u64 device,
                       char* out, usize outCapacity) noexcept {
        if (out == nullptr || outCapacity == 0) {
            return;
        }
        const usize pathLength =
            path != nullptr ? ftl::cstr::Len(path) : 0;
        if (path == nullptr || pathLength >= kPathCapacity) {
            formatMetadataEtag(out, outCapacity, size, mtimeSeconds,
                               mtimeNanoseconds, inode, device);
            return;
        }
        ftl::mt::lockGuard<ftl::mt::mutex> guard(mutex_);
        ++clock_;
        for (usize i = 0; i < kCapacity; ++i) {
            cacheEntry& item = entries_[i];
            if (!item.used || item.pathLength != pathLength) {
                continue;
            }
            if (!equals(item.path, pathLength, path, pathLength)) {
                continue;
            }
            if (item.size != size || item.mtimeSeconds != mtimeSeconds ||
                item.mtimeNanoseconds != mtimeNanoseconds ||
                item.inode != inode || item.device != device) {
                continue;
            }
            item.stamp = clock_;
            const usize copyLength =
                item.etagLength < outCapacity - 1u
                    ? static_cast<usize>(item.etagLength)
                    : outCapacity - 1u;
            ftl::mem::Copy(out, item.etag, copyLength);
            out[copyLength] = '\0';
            return;
        }
        char etag[kEtagCapacity] = {};
        formatMetadataEtag(etag, sizeof(etag), size, mtimeSeconds,
                           mtimeNanoseconds, inode, device);
        const usize etagLength = ftl::cstr::Len(etag);
        usize slot = 0;
        u64 oldest = 0xFFFFFFFFFFFFFFFFull;
        bool foundFree = false;
        for (usize i = 0; i < kCapacity; ++i) {
            if (!entries_[i].used) {
                slot = i;
                foundFree = true;
                break;
            }
            if (entries_[i].stamp < oldest) {
                oldest = entries_[i].stamp;
                slot = i;
            }
        }
        (void)foundFree;
        cacheEntry& target = entries_[slot];
        target.used = true;
        target.stamp = clock_;
        target.size = size;
        target.mtimeSeconds = mtimeSeconds;
        target.mtimeNanoseconds = mtimeNanoseconds;
        target.inode = inode;
        target.device = device;
        target.pathLength = pathLength;
        ftl::mem::Copy(target.path, path, pathLength);
        target.path[pathLength] = '\0';
        const usize copyLength =
            etagLength < kEtagCapacity - 1u ? etagLength : kEtagCapacity - 1u;
        ftl::mem::Copy(target.etag, etag, copyLength);
        target.etag[copyLength] = '\0';
        target.etagLength = static_cast<u16>(copyLength);
        const usize outLength =
            etagLength < outCapacity - 1u ? etagLength : outCapacity - 1u;
        ftl::mem::Copy(out, etag, outLength);
        out[outLength] = '\0';
    }

private:
    struct cacheEntry {
        bool used = false;
        u64 stamp = 0;
        u64 size = 0;
        u64 mtimeSeconds = 0;
        u64 mtimeNanoseconds = 0;
        u64 inode = 0;
        u64 device = 0;
        u64 pathLength = 0;
        char path[kPathCapacity] = {};
        char etag[kEtagCapacity] = {};
        u16 etagLength = 0;
    };

    ftl::mt::mutex mutex_;
    cacheEntry entries_[kCapacity] = {};
    u64 clock_ = 0;
};

} // namespace ftl::http::detail
