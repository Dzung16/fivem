#include <SandboxDirectory.h>

#include <filesystem>
#include <cstdlib>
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
    char tempTemplate[] = "/tmp/fivem-sandbox-test-XXXXXX";
    char* tempDirectory = mkdtemp(tempTemplate);
    if (!Check(tempDirectory != nullptr, "create temporary test directory"))
    {
        return 1;
    }

    const std::filesystem::path base(tempDirectory);
    const std::filesystem::path root = base / "root";
    const std::filesystem::path outside = base / "outside";
    std::filesystem::create_directory(root);
    std::filesystem::create_directory(outside);
    const auto fifoPath = root / "named-pipe";
    if (mkfifo(fifoPath.c_str(), 0600) != 0)
    {
        std::filesystem::remove_all(base);
        return 1;
    }

    const int rootFd = open(root.c_str(), O_RDONLY | O_DIRECTORY | O_CLOEXEC);
    if (!Check(rootFd >= 0, "open sandbox root"))
    {
        std::filesystem::remove_all(base);
        return 1;
    }

    bool success = true;
    success &= Check(vfs::sandbox::CreateDirectoriesBeneath(rootFd, "mods/vehicles"), "create nested directories");

    const int outputFd = vfs::sandbox::OpenFileBeneath(rootFd, "mods/vehicles/test.txt", O_WRONLY | O_CREAT | O_TRUNC, 0600);
    success &= Check(outputFd >= 0, "create file beneath root");
    if (outputFd >= 0)
    {
        const char content[] = "sandbox-ok";
        success &= Check(write(outputFd, content, sizeof(content)) == sizeof(content), "write file beneath root");
        close(outputFd);
    }

    const int inputFd = vfs::sandbox::OpenFileBeneath(rootFd, "mods/vehicles/test.txt", O_RDONLY);
    success &= Check(inputFd >= 0, "read file beneath root");
    if (inputFd >= 0)
    {
        char content[16] = {};
        const ssize_t count = read(inputFd, content, sizeof(content));
        success &= Check(count > 0 && std::string(content) == "sandbox-ok", "read expected content");
        close(inputFd);
    }

    success &= Check(vfs::sandbox::OpenFileBeneath(rootFd, "../outside/secret", O_RDONLY) < 0, "reject parent traversal");
    success &= Check(vfs::sandbox::OpenFileBeneath(rootFd, "named-pipe", O_RDONLY) < 0, "reject FIFO without blocking");
    struct stat fifoStat{};
    success &= Check(!vfs::sandbox::GetStatBeneath(rootFd, "named-pipe", fifoStat), "reject special file metadata");
    success &= Check(!vfs::sandbox::CreateDirectoriesBeneath(rootFd, "../../outside/new"), "reject traversal while creating directories");

    struct stat fileStat{};
    success &= Check(vfs::sandbox::GetStatBeneath(rootFd, "mods/vehicles/test.txt", fileStat), "stat file beneath root");
    success &= Check(S_ISREG(fileStat.st_mode) && fileStat.st_size == 11, "verify file metadata");
    success &= Check(vfs::sandbox::RenameFileBeneath(rootFd, "mods/vehicles/test.txt", "mods/vehicles/renamed.txt"), "rename within root");
    success &= Check(vfs::sandbox::GetStatBeneath(rootFd, "mods/vehicles/renamed.txt", fileStat), "stat renamed file");
    success &= Check(!vfs::sandbox::RenameFileBeneath(rootFd, "mods/vehicles/renamed.txt", "../outside/escaped.txt"), "reject rename destination traversal");
    auto directoryIterator = vfs::sandbox::OpenDirectoryIteratorBeneath(rootFd, "mods/vehicles");
    success &= Check(directoryIterator != nullptr, "open directory iterator beneath root");
    bool foundRenamedFile = false;
    if (directoryIterator)
    {
        vfs::sandbox::DirectoryEntry entry;
        while (directoryIterator->Next(entry))
        {
            if (entry.name == "renamed.txt" && !entry.isDirectory && entry.length == 11)
            {
                foundRenamedFile = true;
            }
        }
    }
    success &= Check(foundRenamedFile, "enumerate file metadata");
    success &= Check(vfs::sandbox::RemoveFileBeneath(rootFd, "mods/vehicles/renamed.txt"), "remove file beneath root");
    success &= Check(!vfs::sandbox::GetStatBeneath(rootFd, "mods/vehicles/renamed.txt", fileStat), "removed file no longer exists");
    success &= Check(vfs::sandbox::CreateDirectoriesBeneath(rootFd, "empty/sub"), "create directory for removal test");
    success &= Check(vfs::sandbox::RemoveDirectoryBeneath(rootFd, "empty/sub"), "remove empty directory beneath root");

    const std::filesystem::path outsideSecret = outside / "secret.txt";
    {
        const int fd = open(outsideSecret.c_str(), O_WRONLY | O_CREAT | O_TRUNC, 0600);
        success &= Check(fd >= 0, "create outside sentinel");
        if (fd >= 0)
        {
            const char secret[] = "outside";
            write(fd, secret, sizeof(secret));
            close(fd);
        }
    }

    success &= Check(symlink(outside.c_str(), (root / "linked-dir").c_str()) == 0, "create directory symlink");
    success &= Check(vfs::sandbox::OpenFileBeneath(rootFd, "linked-dir/secret.txt", O_RDONLY) < 0, "reject intermediate symlink escape");
    auto rootIterator = vfs::sandbox::OpenDirectoryIteratorBeneath(rootFd, "");
    success &= Check(rootIterator != nullptr, "open root directory iterator");
    bool listedSymlink = false;
    if (rootIterator)
    {
        vfs::sandbox::DirectoryEntry entry;
        while (rootIterator->Next(entry))
        {
            if (entry.name == "linked-dir")
            {
                listedSymlink = true;
            }
        }
    }
    success &= Check(!listedSymlink, "do not enumerate symlink entries");
    success &= Check(!vfs::sandbox::CreateDirectoriesBeneath(rootFd, "linked-dir/new"), "reject symlink during directory creation");
    success &= Check(symlink(outsideSecret.c_str(), (root / "linked-file").c_str()) == 0, "create file symlink");
    success &= Check(vfs::sandbox::OpenFileBeneath(rootFd, "linked-file", O_RDONLY) < 0, "reject final symlink");
    success &= Check(!vfs::sandbox::GetStatBeneath(rootFd, "linked-file", fileStat), "reject symlink metadata lookup");
    success &= Check(!vfs::sandbox::RenameFileBeneath(rootFd, "mods/vehicles", "linked-dir/renamed"), "reject rename through symlinked parent");

    close(rootFd);
    std::filesystem::remove_all(base);

    if (!success)
    {
        return 1;
    }

    std::cout << "SandboxDirectory tests passed\n";
    return 0;
}
