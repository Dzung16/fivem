cmake_minimum_required(VERSION 3.20)
project(FiveMPortabilityHostTests LANGUAGES CXX)

include(CTest)

add_executable(SandboxPathPolicyTests
    SandboxPathPolicyTests.cpp
)

target_include_directories(SandboxPathPolicyTests PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../components/vfs-core/include"
)

target_compile_features(SandboxPathPolicyTests PRIVATE cxx_std_17)

if(BUILD_TESTING)
    add_test(NAME SandboxPathPolicyTests COMMAND SandboxPathPolicyTests)
endif()

add_executable(SandboxDirectoryTests
    SandboxDirectoryTests.cpp
)

target_include_directories(SandboxDirectoryTests PRIVATE
    "${CMAKE_CURRENT_LIST_DIR}/../../components/vfs-core/include"
)

target_compile_features(SandboxDirectoryTests PRIVATE cxx_std_17)

if(BUILD_TESTING)
    add_test(NAME SandboxDirectoryTests COMMAND SandboxDirectoryTests)
endif()
