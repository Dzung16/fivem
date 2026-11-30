#pragma once

#include <SandboxPathPolicy.h>

#include <cerrno>
#include <fcntl.h>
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

    int currentFd = dup(rootFd);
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
    const int result = openat(currentFd, leaf.c_str(), flags | O_NOFOLLOW | O_CLOEXEC, mode);
    const int openError = errno;
    close(currentFd);
    if (result < 0)
    {
        errno = openError;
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

    int currentFd = dup(rootFd);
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
}
