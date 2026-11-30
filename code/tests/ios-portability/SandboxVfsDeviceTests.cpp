#include <StdInc.h>
#include <SandboxVfsDevice.h>

#include <cstdlib>
#include <filesystem>
#include <iostream>
#include <string>

#include <fcntl.h>
#include <unistd.h>

static bool Check(bool condition, const char* message)
{
    if (!condition)
    {
        std::cerr << "FAILED: " << message << "\n";
        return false;
    }
    return true;
}

int main()
{
    char tempTemplate[] = "/tmp/fivem-vfs-device-test-XXXXXX";
    char* tempDirectory = mkdtemp(tempTemplate);
    if (!Check(tempDirectory != nullptr, "create temporary root"))
    {
        return 1;
    }

    const std::filesystem::path base(tempDirectory);
    const std::filesystem::path root = base / "root";
    const std::filesystem::path outside = base / "outside";
    std::filesystem::create_directory(root);
    std::filesystem::create_directory(outside);
    const int rootFd = open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (!Check(rootFd >= 0, "open root fd"))
    {
        std::filesystem::remove_all(base);
        return 1;
    }

    bool success = true;
    auto device = new vfs::SandboxVfsDevice(rootFd, root.string());
    close(rootFd);
    device->SetPathPrefix("sandbox:/");
    success &= Check(device->CreateDirectory("sandbox:/mods"), "create mounted directory");

    auto handle = device->Create("sandbox:/mods/test.txt", true, false);
    success &= Check(handle != vfs::Device::InvalidHandle, "create mounted file");
    if (handle != vfs::Device::InvalidHandle)
    {
        const char payload[] = "device-ok";
        success &= Check(device->Write(handle, payload, sizeof(payload)) == sizeof(payload), "write mounted file");
        success &= Check(device->Flush(handle), "flush mounted file");
        success &= Check(device->Close(handle), "close mounted file");
    }

    handle = device->Open("sandbox:/mods/test.txt", true);
    success &= Check(handle != vfs::Device::InvalidHandle, "open mounted file");
    if (handle != vfs::Device::InvalidHandle)
    {
        char payload[16] = {};
        success &= Check(device->Read(handle, payload, sizeof(payload)) > 0 && std::string(payload) == "device-ok", "read mounted file");
        success &= Check(device->GetLength(handle) == 10, "get mounted file length");
        vfs::GetFileIdExtension fileId{handle, {}};
        success &= Check(device->ExtensionCtl(VFS_GET_FILE_ID, &fileId, sizeof(fileId)), "get mounted file id");
        success &= Check(device->Close(handle), "close read handle");
    }

    success &= Check(device->GetLength("sandbox:/mods/test.txt") == 10, "get path length");
    success &= Check(device->RenameFile("sandbox:/mods/test.txt", "sandbox:/mods/renamed.txt"), "rename mounted file");
    success &= Check(device->GetAttributes("sandbox:/mods/renamed.txt") == 0, "get file attributes");

    vfs::FindData findData{};
    auto findHandle = device->FindFirst("sandbox:/mods/", &findData);
    success &= Check(findHandle != vfs::Device::InvalidHandle && findData.name == "renamed.txt", "find first mounted file");
    if (findHandle != vfs::Device::InvalidHandle)
    {
        device->FindClose(findHandle);
    }

    success &= Check(device->Open("sandbox:/../outside/secret", true) == vfs::Device::InvalidHandle, "reject mounted traversal");
    std::filesystem::create_directory_symlink(outside, root / "escape");
    success &= Check(device->Open("sandbox:/escape/secret", true) == vfs::Device::InvalidHandle, "reject mounted symlink escape");
    success &= Check(device->RemoveFile("sandbox:/mods/renamed.txt"), "remove mounted file");
    success &= Check(device->GetModifiedTime("sandbox:/mods/renamed.txt") == 0, "removed file has no modified time");

    delete device;
    std::filesystem::remove_all(base);
    if (!success)
    {
        return 1;
    }

    std::cout << "SandboxVfsDevice tests passed\n";
    return 0;
}
