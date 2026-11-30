#include <SandboxPathPolicy.h>

#include <iostream>
#include <string>
#include <vector>

struct TestCase
{
    std::string input;
    bool expectedValid;
    std::string expectedPath;
};

int main()
{
    const std::vector<TestCase> cases = {
        {"", true, ""},
        {"mods/car.ytd", true, "mods/car.ytd"},
        {"mods\\car.ytd", true, "mods/car.ytd"},
        {"mods//car.ytd///", true, "mods/car.ytd"},
        {"folder/./file", false, ""},
        {"../outside", false, ""},
        {"folder/../../outside", false, ""},
        {"/absolute/path", false, ""},
        {"\\absolute\\path", false, ""},
        {"C:\\Windows\\system.ini", false, ""},
        {"C:relative.txt", false, ""},
        {"folder:stream", false, ""},
        {std::string("bad\\0path", 8), false, ""},
        {std::string("bad\\x1Fpath", 8), false, ""},
    };

    for (size_t index = 0; index < cases.size(); ++index)
    {
        std::string actual = "must-be-cleared";
        const bool valid = vfs::sandbox::NormalizeSandboxRelativePath(cases[index].input, actual);
        if (valid != cases[index].expectedValid || actual != cases[index].expectedPath)
        {
            std::cerr << "case " << index << " failed\n";
            return 1;
        }
    }

    std::cout << cases.size() << " sandbox path policy tests passed\n";
    return 0;
}
