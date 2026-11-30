#pragma once

#include <string>
#include <string_view>

namespace vfs::sandbox
{
// Normalizes a path that is already relative to a mounted VFS root.
// This is lexical validation only: the filesystem adapter must still prevent
// symlink escapes with descriptor-relative, no-follow filesystem operations.
inline bool NormalizeSandboxRelativePath(std::string_view input, std::string& normalized)
{
    normalized.clear();

    if (!input.empty() && (input.front() == '/' || input.front() == '\\'))
    {
        return false;
    }

    if (input.size() >= 2)
    {
        const unsigned char first = static_cast<unsigned char>(input[0]);
        const bool isDriveLetter = (first >= 'A' && first <= 'Z') || (first >= 'a' && first <= 'z');
        if (isDriveLetter && input[1] == ':')
        {
            return false;
        }
    }

    std::string candidate;
    std::string component;

    const auto flushComponent = [&]() -> bool
    {
        if (component.empty())
        {
            return true;
        }

        if (component == "." || component == ".." || component.find(':') != std::string::npos)
        {
            return false;
        }

        if (!candidate.empty())
        {
            candidate.push_back('/');
        }

        candidate.append(component);
        component.clear();
        return true;
    };

    for (const char rawCharacter : input)
    {
        const unsigned char character = static_cast<unsigned char>(rawCharacter);
        if (character == 0 || character < 0x20 || character == 0x7F)
        {
            return false;
        }

        if (character == '/' || character == '\\')
        {
            if (!flushComponent())
            {
                return false;
            }
        }
        else
        {
            component.push_back(rawCharacter);
        }
    }

    if (!flushComponent())
    {
        return false;
    }

    normalized.swap(candidate);
    return true;
}
}
