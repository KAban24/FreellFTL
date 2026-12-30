#include "fs.h"

#include "../filesystem.hpp"

namespace {

ftlStatus fromFsError(ftl::fs::Error error) noexcept {
    switch (error) {
        case ftl::fs::Error::None: return ftlStatusOk;
        case ftl::fs::Error::InvalidArgument: return ftlStatusInvalidArgument;
        case ftl::fs::Error::InvalidHandle: return ftlStatusInvalidArgument;
        case ftl::fs::Error::NotFound: return ftlStatusNotFound;
        case ftl::fs::Error::AlreadyExists: return ftlStatusAlreadyRunning;
        case ftl::fs::Error::PermissionDenied: return ftlStatusPermissionDenied;
        case ftl::fs::Error::IsDirectory: return ftlStatusInvalidArgument;
        case ftl::fs::Error::NotDirectory: return ftlStatusInvalidArgument;
        case ftl::fs::Error::DirectoryNotEmpty: return ftlStatusBusy;
        case ftl::fs::Error::NoSpace: return ftlStatusOutOfMemory;
        case ftl::fs::Error::ReadOnly: return ftlStatusPermissionDenied;
        case ftl::fs::Error::TooManyOpenFiles: return ftlStatusBusy;
        case ftl::fs::Error::NameTooLong: return ftlStatusInvalidArgument;
        case ftl::fs::Error::IoError: return ftlStatusIoError;
        case ftl::fs::Error::NoMemory: return ftlStatusOutOfMemory;
        case ftl::fs::Error::Busy: return ftlStatusBusy;
        case ftl::fs::Error::CrossDevice: return ftlStatusInvalidArgument;
        case ftl::fs::Error::Unsupported: return ftlStatusNotSupported;
        case ftl::fs::Error::EndOfFile: return ftlStatusEndOfFile;
        case ftl::fs::Error::BufferTooSmall: return ftlStatusBufferTooSmall;
        case ftl::fs::Error::OutOfRange: return ftlStatusInvalidArgument;
        case ftl::fs::Error::EmptyFile: return ftlStatusEndOfFile;
        case ftl::fs::Error::Overflow: return ftlStatusInvalidArgument;
        case ftl::fs::Error::Interrupted: return ftlStatusIoError;
        case ftl::fs::Error::WouldBlock: return ftlStatusWouldBlock;
        case ftl::fs::Error::TooManyLinks: return ftlStatusInvalidArgument;
    }
    return ftlStatusIoError;
}

} // namespace

extern "C" {

ftlStatus ftlFsReadFile(const char* path, void* outBuffer, size_t capacity,
                        size_t* outRead) {
    if (path == nullptr || (outBuffer == nullptr && capacity != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::Size read = 0u;
    const ftl::fs::Error error = ftl::fs::ReadFile(
        path, outBuffer, static_cast<ftl::Size>(capacity), &read);
    if (outRead != nullptr) {
        *outRead = static_cast<size_t>(read);
    }
    return fromFsError(error);
}

ftlStatus ftlFsWriteFile(const char* path, const void* data, size_t size) {
    if (path == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    return fromFsError(ftl::fs::WriteFile(
        path, data, static_cast<ftl::Size>(size)));
}

ftlStatus ftlFsAppendFile(const char* path, const void* data, size_t size) {
    if (path == nullptr || (data == nullptr && size != 0u)) {
        return ftlStatusInvalidArgument;
    }
    ftl::fs::File file = ftl::fs::OpenFile(path, ftl::fs::OpenMode::AppendOnly);
    if (!file.IsOpen()) {
        return fromFsError(file.LastError());
    }
    const ftl::fs::Error error =
        file.Write(data, static_cast<ftl::Size>(size));
    (void)file.Close();
    return fromFsError(error);
}

ftlStatus ftlFsExists(const char* path, int* outExists) {
    if (path == nullptr || outExists == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::fs::FileStat stat{};
    const ftl::fs::Error error = ftl::fs::Stat(path, &stat);
    if (error == ftl::fs::Error::None) {
        *outExists = 1;
        return ftlStatusOk;
    }
    if (error == ftl::fs::Error::NotFound) {
        *outExists = 0;
        return ftlStatusOk;
    }
    *outExists = 0;
    return fromFsError(error);
}

ftlStatus ftlFsStat(const char* path, ftlFileInfo* outInfo) {
    if (path == nullptr || outInfo == nullptr) {
        return ftlStatusInvalidArgument;
    }
    ftl::fs::FileStat stat{};
    const ftl::fs::Error error = ftl::fs::Stat(path, &stat);
    if (error != ftl::fs::Error::None) {
        return fromFsError(error);
    }
    outInfo->size = static_cast<uint64_t>(stat.Size);
    outInfo->mode = 0u;
    outInfo->isDirectory = stat.IsDirectory ? 1 : 0;
    outInfo->isRegular = stat.IsRegular ? 1 : 0;
    return ftlStatusOk;
}

ftlStatus ftlFsRemove(const char* path) {
    if (path == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return fromFsError(ftl::fs::Remove(path));
}

ftlStatus ftlFsRename(const char* fromPath, const char* toPath) {
    if (fromPath == nullptr || toPath == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return fromFsError(ftl::fs::Rename(fromPath, toPath));
}

ftlStatus ftlFsMkdir(const char* path) {
    if (path == nullptr) {
        return ftlStatusInvalidArgument;
    }
    return fromFsError(ftl::fs::Mkdir(path));
}

} // extern "C"
