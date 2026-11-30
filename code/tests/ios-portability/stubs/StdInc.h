#pragma once

// Minimal framework shim for isolated VFS portability tests.
// Production builds use the repository's real StdInc.h and fwRefCountable.
#include <algorithm>
#include <cstddef>
#include <cstdint>
#include <ctime>
#include <cstring>
#include <memory>
#include <string>
#include <utility>
#include <vector>

#define DLL_EXPORT
#define DLL_IMPORT

class fwRefCountable
{
public:
    virtual ~fwRefCountable() = default;
};
