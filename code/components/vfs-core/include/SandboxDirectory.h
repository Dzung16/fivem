#pragma once

#include <SandboxPathPolicy.h>

#include <cerrno>
#include <cstdint>
#include <dirent.h>
#include <fcntl.h>
#include <cstring>
#include <memory>
#include <string>
#include <string_view>
#include <sys/stat.h>
#include <sys/types.h>
#include <unistd.h>

namespace vfs::sandbox
{
// Opens a file relative to an already-open root directory. Every path component
// is resolved relative to a directory descriptor and symlinks are rejected.
// The caller owns the returned descriptor.
inline int OpenFileBeneath(int rootFd, std::string_view relativePath, int flags, mode_t mode = 0)
{
    std::string normalized;
    if (!NormalizeSandboxRelativePath(relativePath, normalized) || normalized.empty())
    {
        errno = EINVAL;
        return -1;
    }

    int currentFd = fcntl(rootFd, F_DUPFD_CLOEXEC, 0);
    if (currentFd < 0)
    {
        return -1;
    }

    size_t componentStart = 0;
    size_t separator = normalized.find('/');
    while (separator != std::string::npos)
    {
        const std::string component = normalized.substr(componentStart, separator - componentStart);
        const int nextFd = openat(currentFd, component.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        const int openError = errno;
        close(currentFd);
        if (nextFd < 0)
        {
            errno = openError;
            return -1;
        }

        currentFd = nextFd;
        componentStart = separator + 1;
        separator = normalized.find('/', componentStart);
    }

    const std::string leaf = normalized.substr(componentStart);
    // O_NONBLOCK prevents a hostile FIFO from blocking before its type is checked.
    const int result = openat(currentFd, leaf.c_str(), flags | O_NOFOLLOW | O_CLOEXEC | O_NONBLOCK, mode);
    const int openError = errno;
    close(currentFd);
    if (result < 0)
    {
        errno = openError;
        return -1;
    }

    struct stat statBuffer{};
    if (fstat(result, &statBuffer) != 0)
    {
        const int statError = errno;
        close(result);
        errno = statError;
        return -1;
    }

    const bool isDirectoryRequest = (flags & O_DIRECTORY) != 0;
    const bool validType = isDirectoryRequest ? S_ISDIR(statBuffer.st_mode) : S_ISREG(statBuffer.st_mode);
    if (!validType)
    {
        close(result);
        errno = EACCES;
        return -1;
    }

    return result;
}

// Creates a directory tree beneath an already-open root. Existing path
// components are accepted only when they are real directories, not symlinks.
inline bool CreateDirectoriesBeneath(int rootFd, std::string_view relativePath, mode_t mode = 0700)
{
    std::string normalized;
    if (!NormalizeSandboxRelativePath(relativePath, normalized))
    {
        errno = EINVAL;
        return false;
    }

    if (normalized.empty())
    {
        return true;
    }

    int currentFd = fcntl(rootFd, F_DUPFD_CLOEXEC, 0);
    if (currentFd < 0)
    {
        return false;
    }

    size_t componentStart = 0;
    while (componentStart < normalized.size())
    {
        const size_t separator = normalized.find('/', componentStart);
        const size_t componentEnd = (separator == std::string::npos) ? normalized.size() : separator;
        const std::string component = normalized.substr(componentStart, componentEnd - componentStart);

        if (mkdirat(currentFd, component.c_str(), mode) != 0 && errno != EEXIST)
        {
            const int createError = errno;
            close(currentFd);
            errno = createError;
            return false;
        }

        const int nextFd = openat(currentFd, component.c_str(), O_RDONLY | O_DIRECTORY | O_NOFOLLOW | O_CLOEXEC);
        const int openError = errno;
        close(currentFd);
        if (nextFd < 0)
        {
            errno = openError;
            return false;
        }

        currentFd = nextFd;
        if (separator == std::string::npos)
        {
            break;
        }
        componentStart = separator + 1;
    }

    close(currentFd);
    return true;
}
inline int OpenDirectoryBeneath(int rootFd, std::string_view relativePath)
{
    std::string normalized;
    if (!NormalizeSandboxRelativePath(relativePath, normalized))
    {
        errno = EINVAL;
        return -1;
    }

    if (normalized.empty())
    {
        return fcntl(rootFd, F_DUPFD_CLOEXEC, 0);
    }

    return OpenFileBeneath(rootFd, normalized, O_RDONLY | O_DIRECTORY);
}

inline bool OpenParentBeneath(int rootFd, std::string_view relativePath, int& parentFd, std::string& leaf)
{
    std::string normalized;
    if (!NormalizeSandboxRelativePath(relativePath, normalized) || normalized.empty())
    {
        errno = EINVAL;
        return false;
    }

    const size_t separator = normalized.find_last_of('/');
    const std::string parent = (separator == std::string::npos) ? std::string() : normalized.substr(0, separator);
    leaf = (separator == std::string::npos) ? normalized : normalized.substr(separator + 1);
    parentFd = OpenDirectoryBeneath(rootFd, parent);
    return parentFd >= 0;
}

inline bool CreateDirectoryBeneath(int rootFd, std::string_view relativePath, mode_t mode = 0700)
{
    int parentFd = -1;
    std::string leaf;
    if (!OpenParentBeneath(rootFd, relativePath, parentFd, leaf))
    {
        return false;
    }

    const bool success = mkdirat(parentFd, leaf.c_str(), mode) == 0;
    const int operationError = errno;
    close(parentFd);
    if (!success)
    {
        errno = operationError;
    }
    return success;
}

inline bool RemoveFileBeneath(int rootFd, std::string_view relativePath)
{
    int parentFd = -1;
    std::string leaf;
    if (!OpenParentBeneath(rootFd, relativePath, parentFd, leaf))
    {
        return false;
    }

    const bool success = unlinkat(parentFd, leaf.c_str(), 0) == 0;
    const int operationError = errno;
    close(parentFd);
    if (!success)
    {
        errno = operationError;
    }
    return success;
}

inline bool RemoveDirectoryBeneath(int rootFd, std::string_view relativePath)
{
    int parentFd = -1;
    std::string leaf;
    if (!OpenParentBeneath(rootFd, relativePath, parentFd, leaf))
    {
        return false;
    }

    const bool success = unlinkat(parentFd, leaf.c_str(), AT_REMOVEDIR) == 0;
    const int operationError = errno;
    close(parentFd);
    if (!success)
    {
        errno = operationError;
    }
    return success;
}

inline bool RenameFileBeneath(int rootFd, std::string_view fromPath, std::string_view toPath)
{
    int fromParentFd = -1;
    int toParentFd = -1;
    std::string fromLeaf;
    std::string toLeaf;

    if (!OpenParentBeneath(rootFd, fromPath, fromParentFd, fromLeaf))
    {
        return false;
    }

    if (!OpenParentBeneath(rootFd, toPath, toParentFd, toLeaf))
    {
        const int operationError = errno;
        close(fromParentFd);
        errno = operationError;
        return false;
    }

    const bool success = renameat(fromParentFd, fromLeaf.c_str(), toParentFd, toLeaf.c_str()) == 0;
    const int operationError = errno;
    close(fromParentFd);
    close(toParentFd);
    if (!success)
    {
        errno = operationError;
    }
    return success;
}

inline bool GetStatBeneath(int rootFd, std::string_view relativePath, struct stat& statBuffer)
{
    std::string normalized;
    if (!NormalizeSandboxRelativePath(relativePath, normalized))
    {
        errno = EINVAL;
        return false;
    }

    if (normalized.empty())
    {
        return fstat(rootFd, &statBuffer) == 0;
    }

    int parentFd = -1;
    std::string leaf;
    if (!OpenParentBeneath(rootFd, normalized, parentFd, leaf))
    {
        return false;
    }

    if (fstatat(parentFd, leaf.c_str(), &statBuffer, AT_SYMLINK_NOFOLLOW) != 0)
    {
        const int operationError = errno;
        close(parentFd);
        errno = operationError;
        return false;
    }

    const bool validType = S_ISREG(statBuffer.st_mode) || S_ISDIR(statBuffer.st_mode);
    close(parentFd);
    if (!validType)
    {
        errno = EACCES;
        return false;
    }
    return true;
}

struct DirectoryEntry
{
    std::string name;
    bool isDirectory = false;
    uint64_t length = 0;
};

class DirectoryIterator
{
public:
    explicit DirectoryIterator(DIR* directory)
        : m_directory(directory)
    {
    }

    ~DirectoryIterator()
    {
        if (m_directory)
        {
            closedir(m_directory);
        }
    }

    DirectoryIterator(const DirectoryIterator&) = delete;
    DirectoryIterator& operator=(const DirectoryIterator&) = delete;

    bool Next(DirectoryEntry& entry)
    {
        if (!m_directory)
        {
            return false;
        }

        dirent* item = nullptr;
        while ((item = readdir(m_directory)) != nullptr)
        {
            if (strcmp(item->d_name, ".") == 0 || strcmp(item->d_name, "..") == 0)
            {
                continue;
            }

            struct stat statBuffer{};
            if (fstatat(dirfd(m_directory), item->d_name, &statBuffer, AT_SYMLINK_NOFOLLOW) != 0 ||
                (!S_ISREG(statBuffer.st_mode) && !S_ISDIR(statBuffer.st_mode)))
            {
                continue;
            }

            entry.name = item->d_name;
            entry.isDirectory = S_ISDIR(statBuffer.st_mode);
            entry.length = static_cast<uint64_t>(statBuffer.st_size);
            return true;
        }

        return false;
    }

private:
    DIR* m_directory = nullptr;
};

inline std::unique_ptr<DirectoryIterator> OpenDirectoryIteratorBeneath(int rootFd, std::string_view relativePath)
{
    const int directoryFd = OpenDirectoryBeneath(rootFd, relativePath);
    if (directoryFd < 0)
    {
        return nullptr;
    }

    DIR* directory = fdopendir(directoryFd);
    if (!directory)
    {
        close(directoryFd);
        return nullptr;
    }

    return std::make_unique<DirectoryIterator>(directory);
}

}
