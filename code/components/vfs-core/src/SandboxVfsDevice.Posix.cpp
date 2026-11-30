#include <StdInc.h>

#include <SandboxDirectory.h>
#include <SandboxVfsDevice.h>

#include <algorithm>
#include <cerrno>
#include <cstring>
#include <limits>
#include <memory>
#include <utility>
#include <sys/stat.h>
#include <unistd.h>

namespace vfs
{
namespace
{
struct FindHandle
{
    std::unique_ptr<sandbox::DirectoryIterator> iterator;
};

void SetFindData(const sandbox::DirectoryEntry& entry, FindData* findData)
{
    findData->name = entry.name;
    findData->attributes = entry.isDirectory ? FILE_ATTRIBUTE_DIRECTORY : 0;
    findData->length = static_cast<size_t>(entry.length);
}
}

SandboxVfsDevice::SandboxVfsDevice(int rootFd, std::string rootPath)
    : m_rootPath(std::move(rootPath))
{
    if (rootFd >= 0)
    {
        m_rootFd = fcntl(rootFd, F_DUPFD_CLOEXEC, 0);
        if (m_rootFd >= 0)
        {
            struct stat rootStat{};
            if (fstat(m_rootFd, &rootStat) != 0 || !S_ISDIR(rootStat.st_mode))
            {
                close(m_rootFd);
                m_rootFd = -1;
            }
        }
    }
}

SandboxVfsDevice::~SandboxVfsDevice()
{
    if (m_rootFd >= 0)
    {
        close(m_rootFd);
    }
}

bool SandboxVfsDevice::TranslatePath(const std::string& input, std::string& relativePath) const
{
    if (m_rootFd < 0)
    {
        return false;
    }

    if (!m_pathPrefix.empty())
    {
        if (input.compare(0, m_pathPrefix.size(), m_pathPrefix) != 0)
        {
            return false;
        }
        relativePath = input.substr(m_pathPrefix.size());
    }
    else
    {
        relativePath = input;
    }

    std::string normalized;
    if (!sandbox::NormalizeSandboxRelativePath(relativePath, normalized))
    {
        return false;
    }

    relativePath.swap(normalized);
    return true;
}

Device::THandle SandboxVfsDevice::Open(const std::string& fileName, bool readOnly, bool append)
{
    std::string relativePath;
    if (!TranslatePath(fileName, relativePath))
    {
        return InvalidHandle;
    }

    int flags = readOnly ? O_RDONLY : O_RDWR;
    if (append && !readOnly)
    {
        flags |= O_APPEND;
    }

    const int fd = sandbox::OpenFileBeneath(m_rootFd, relativePath, flags);
    return (fd < 0) ? InvalidHandle : static_cast<THandle>(fd);
}

Device::THandle SandboxVfsDevice::OpenBulk(const std::string& fileName, uint64_t* ptr)
{
    if (ptr)
    {
        *ptr = 0;
    }
    return Open(fileName, true);
}

Device::THandle SandboxVfsDevice::Create(const std::string& filename, bool createIfExists, bool append)
{
    std::string relativePath;
    if (!TranslatePath(filename, relativePath))
    {
        return InvalidHandle;
    }

    int flags = O_CREAT | O_WRONLY;
    if (createIfExists)
    {
        flags |= O_TRUNC;
    }
    if (append)
    {
        flags |= O_APPEND;
    }

    const int fd = sandbox::OpenFileBeneath(m_rootFd, relativePath, flags, 0600);
    return (fd < 0) ? InvalidHandle : static_cast<THandle>(fd);
}

size_t SandboxVfsDevice::Read(THandle handle, void* outBuffer, size_t size)
{
    const ssize_t result = read(static_cast<int>(handle), outBuffer, size);
    return (result < 0) ? static_cast<size_t>(-1) : static_cast<size_t>(result);
}

size_t SandboxVfsDevice::ReadBulk(THandle handle, uint64_t ptr, void* outBuffer, size_t size)
{
    if (ptr > static_cast<uint64_t>(std::numeric_limits<off_t>::max()))
    {
        return static_cast<size_t>(-1);
    }
    const ssize_t result = pread(static_cast<int>(handle), outBuffer, size, static_cast<off_t>(ptr));
    return (result < 0) ? static_cast<size_t>(-1) : static_cast<size_t>(result);
}

size_t SandboxVfsDevice::Write(THandle handle, const void* buffer, size_t size)
{
    const ssize_t result = write(static_cast<int>(handle), buffer, size);
    return (result < 0) ? static_cast<size_t>(-1) : static_cast<size_t>(result);
}

size_t SandboxVfsDevice::WriteBulk(THandle handle, uint64_t ptr, const void* buffer, size_t size)
{
    if (ptr > static_cast<uint64_t>(std::numeric_limits<off_t>::max()))
    {
        return static_cast<size_t>(-1);
    }
    const ssize_t result = pwrite(static_cast<int>(handle), buffer, size, static_cast<off_t>(ptr));
    return (result < 0) ? static_cast<size_t>(-1) : static_cast<size_t>(result);
}

size_t SandboxVfsDevice::Seek(THandle handle, intptr_t offset, int seekType)
{
    const off_t result = lseek(static_cast<int>(handle), static_cast<off_t>(offset), seekType);
    return (result < 0) ? static_cast<size_t>(-1) : static_cast<size_t>(result);
}

bool SandboxVfsDevice::Close(THandle handle)
{
    return (handle != InvalidHandle) && close(static_cast<int>(handle)) == 0;
}

bool SandboxVfsDevice::CloseBulk(THandle handle)
{
    return Close(handle);
}

bool SandboxVfsDevice::RemoveFile(const std::string& filename)
{
    std::string relativePath;
    return TranslatePath(filename, relativePath) && sandbox::RemoveFileBeneath(m_rootFd, relativePath);
}

bool SandboxVfsDevice::RenameFile(const std::string& from, const std::string& to)
{
    std::string relativeFrom;
    std::string relativeTo;
    return TranslatePath(from, relativeFrom) && TranslatePath(to, relativeTo) && sandbox::RenameFileBeneath(m_rootFd, relativeFrom, relativeTo);
}

bool SandboxVfsDevice::CreateDirectory(const std::string& name)
{
    std::string relativePath;
    return TranslatePath(name, relativePath) && sandbox::CreateDirectoryBeneath(m_rootFd, relativePath);
}

bool SandboxVfsDevice::RemoveDirectory(const std::string& name)
{
    std::string relativePath;
    return TranslatePath(name, relativePath) && sandbox::RemoveDirectoryBeneath(m_rootFd, relativePath);
}

uint32_t SandboxVfsDevice::GetAttributes(const std::string& filename)
{
    std::string relativePath;
    struct stat statBuffer{};
    if (!TranslatePath(filename, relativePath) || !sandbox::GetStatBeneath(m_rootFd, relativePath, statBuffer))
    {
        return static_cast<uint32_t>(-1);
    }
    return S_ISDIR(statBuffer.st_mode) ? FILE_ATTRIBUTE_DIRECTORY : 0;
}

size_t SandboxVfsDevice::GetLength(THandle handle)
{
    struct stat statBuffer{};
    if (fstat(static_cast<int>(handle), &statBuffer) != 0 || statBuffer.st_size < 0)
    {
        return static_cast<size_t>(-1);
    }
    return static_cast<size_t>(statBuffer.st_size);
}

size_t SandboxVfsDevice::GetLength(const std::string& fileName)
{
    std::string relativePath;
    struct stat statBuffer{};
    if (!TranslatePath(fileName, relativePath) || !sandbox::GetStatBeneath(m_rootFd, relativePath, statBuffer) || statBuffer.st_size < 0)
    {
        return static_cast<size_t>(-1);
    }
    return static_cast<size_t>(statBuffer.st_size);
}

std::time_t SandboxVfsDevice::GetModifiedTime(const std::string& fileName)
{
    std::string relativePath;
    struct stat statBuffer{};
    if (!TranslatePath(fileName, relativePath) || !sandbox::GetStatBeneath(m_rootFd, relativePath, statBuffer))
    {
        return 0;
    }
    return statBuffer.st_mtime;
}

Device::THandle SandboxVfsDevice::FindFirst(const std::string& folder, FindData* findData)
{
    if (!findData)
    {
        return InvalidHandle;
    }

    std::string relativePath;
    if (!TranslatePath(folder, relativePath))
    {
        return InvalidHandle;
    }

    auto iterator = sandbox::OpenDirectoryIteratorBeneath(m_rootFd, relativePath);
    if (!iterator)
    {
        return InvalidHandle;
    }

    sandbox::DirectoryEntry entry;
    if (!iterator->Next(entry))
    {
        return InvalidHandle;
    }

    SetFindData(entry, findData);
    auto handle = new FindHandle{ std::move(iterator) };
    return reinterpret_cast<THandle>(handle);
}

bool SandboxVfsDevice::FindNext(THandle handle, FindData* findData)
{
    if (handle == InvalidHandle || !findData)
    {
        return false;
    }

    auto findHandle = reinterpret_cast<FindHandle*>(handle);
    sandbox::DirectoryEntry entry;
    if (!findHandle->iterator->Next(entry))
    {
        return false;
    }

    SetFindData(entry, findData);
    return true;
}

void SandboxVfsDevice::FindClose(THandle handle)
{
    if (handle != InvalidHandle)
    {
        delete reinterpret_cast<FindHandle*>(handle);
    }
}

void SandboxVfsDevice::SetPathPrefix(const std::string& pathPrefix)
{
    m_pathPrefix = pathPrefix;
}

bool SandboxVfsDevice::ExtensionCtl(int controlIdx, void* controlData, size_t controlSize)
{
    if (controlIdx == VFS_GET_FILE_ID && controlSize == sizeof(GetFileIdExtension) && controlData)
    {
        auto data = static_cast<GetFileIdExtension*>(controlData);
        struct stat statBuffer{};
        if (fstat(static_cast<int>(data->handle), &statBuffer) != 0)
        {
            return false;
        }

        data->fileId = FileId{};
        std::memcpy(data->fileId.data(), &statBuffer.st_ino, std::min(sizeof(statBuffer.st_ino), data->fileId.size()));
        return true;
    }

    return false;
}

std::string SandboxVfsDevice::GetAbsolutePath() const
{
    return m_rootPath;
}

bool SandboxVfsDevice::Flush(THandle handle)
{
    return fsync(static_cast<int>(handle)) == 0;
}

bool SandboxVfsDevice::Truncate(THandle handle, uint64_t length)
{
    if (length > static_cast<uint64_t>(std::numeric_limits<off_t>::max()))
    {
        return false;
    }
    return ftruncate(static_cast<int>(handle), static_cast<off_t>(length)) == 0;
}
}
