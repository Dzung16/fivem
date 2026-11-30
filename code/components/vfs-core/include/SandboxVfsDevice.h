#pragma once

#include <VFSDevice.h>

#include <string>

namespace vfs
{
// POSIX-only Device backed by an already-open app-owned directory descriptor.
// The constructor duplicates rootFd; the caller retains ownership of its fd.
class VFS_CORE_EXPORT SandboxVfsDevice final : public Device
{
public:
    SandboxVfsDevice(int rootFd, std::string rootPath);
    ~SandboxVfsDevice() override;

    THandle Open(const std::string& fileName, bool readOnly, bool append = false) override;
    THandle OpenBulk(const std::string& fileName, uint64_t* ptr) override;
    THandle Create(const std::string& filename, bool createIfExists = true, bool append = false) override;

    size_t Read(THandle handle, void* outBuffer, size_t size) override;
    size_t ReadBulk(THandle handle, uint64_t ptr, void* outBuffer, size_t size) override;
    size_t Write(THandle handle, const void* buffer, size_t size) override;
    size_t WriteBulk(THandle handle, uint64_t ptr, const void* buffer, size_t size) override;
    size_t Seek(THandle handle, intptr_t offset, int seekType) override;

    bool Close(THandle handle) override;
    bool CloseBulk(THandle handle) override;

    bool RemoveFile(const std::string& filename) override;
    bool RenameFile(const std::string& from, const std::string& to) override;
    bool CreateDirectory(const std::string& name) override;
    bool RemoveDirectory(const std::string& name) override;

    uint32_t GetAttributes(const std::string& filename) override;
    size_t GetLength(THandle handle) override;
    size_t GetLength(const std::string& fileName) override;
    std::time_t GetModifiedTime(const std::string& fileName) override;

    THandle FindFirst(const std::string& folder, FindData* findData) override;
    bool FindNext(THandle handle, FindData* findData) override;
    void FindClose(THandle handle) override;

    void SetPathPrefix(const std::string& pathPrefix) override;
    bool ExtensionCtl(int controlIdx, void* controlData, size_t controlSize) override;
    std::string GetAbsolutePath() const override;

    bool Flush(THandle handle) override;
    bool Truncate(THandle handle, uint64_t length) override;

private:
    bool TranslatePath(const std::string& input, std::string& relativePath) const;

    int m_rootFd = -1;
    std::string m_rootPath;
    std::string m_pathPrefix;
};
}
