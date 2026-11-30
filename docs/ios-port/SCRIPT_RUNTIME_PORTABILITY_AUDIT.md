# DEP-005 / DEP-006 — Mono and V8 Runtime Portability Audit

Branch: `dyza16-ios`  
Status: source/build-rule audit; no runtime binary was built or executed on an Apple target.

## Scope

- `code/components/citizen-scripting-mono/component.json`
- `code/components/citizen-scripting-mono/component.lua`
- `code/components/citizen-scripting-v8-v12.4/component.json`
- `code/components/citizen-scripting-v8-v12.4/component.lua`
- `code/vendor/v8-12.4.lua`
- `code/vendor/v8-base.lua`
- `code/vendor/v8-monolith.lua`

## Mono

The Mono component manifest depends on `citizen:scripting:core` and the unresolved bracketed token `fx[2]`. Its Lua build rule adds EASTL.

The platform behavior in `citizen-scripting-mono/component.lua` is:

- Windows x64/x86 selects prebuilt `mono-2.0-sgen` / `mono-2.0-sgen-x86` libraries and vendored include/lib directories.
- Every non-Windows target uses the absolute host paths `/usr/include/mono-2.0/` and `/usr/lib/libmonosgen-2.0.a`, plus a GNU linker `--defsym` option.

That generic non-Windows branch is a Linux-host configuration, not an iOS configuration. It is not relocatable into an iOS Xcode toolchain and does not prove an arm64 iOS Mono runtime exists.

The repository includes extensive Mono headers in component dependency directories, but headers alone do not prove a compatible runtime library, Apple platform support, or a viable execution policy. The project must determine whether the intended iOS runtime is AOT-only, whether any JIT behavior is required by the selected scripts, and whether the pinned Mono version can be built and signed for the target. Do not assume desktop JIT behavior can be carried over to iOS.

## V8 12.4

The V8 component manifest depends on `net:tcp-server` and `citizen:scripting:core`, then adds `vendor:v8-12.4`. On Windows, it also adds MinHook.

The vendor rules show:

- `v8-12.4.lua` delegates to `v8-monolith.lua` with version `12.4.254.0`.
- The older `v8-base.lua` uses Windows-specific include/lib directories and links a versioned DLL import library on Windows; on non-Windows it links generic `v8` and `v8_libplatform`.
- `v8-monolith.lua` only configures/downloads the monolithic static libraries on Windows. Its non-Windows include function does not select an Apple library or build V8 source.
- The vendor preparation rule copies ICU data files for non-Windows but does not establish that the required V8 libraries are present for iOS.
- V8 build defines include pointer compression and 31-bit SMI settings; their suitability must be checked against the exact arm64 target and V8 build configuration.

Thus the checked-in V8 rules do not define a complete iOS V8 target. A non-Windows link name is not proof of an iOS-compatible binary.

## Runtime integration requirements

Before either runtime is enabled in a mobile build:

1. Pin the exact runtime source revision and all prebuilt binary provenance.
2. Establish arm64 iOS build support and minimum deployment target.
3. Define the script execution model (AOT/JIT/interpreter) permitted by the platform and compatible with the scripts expected by FiveM.
4. Verify runtime startup/shutdown, GC, threads, exceptions, file loading, native binding, and callback behavior on a real device.
5. Prove the native bridge contract separately; a functioning managed/JS runtime does not provide GTA native access.
6. Verify all runtime data files (ICU, snapshots, assemblies, config) are packaged under app sandbox rules and loaded without desktop dynamic-library assumptions.

## Required proof matrix

| ID | Runtime | Required proof |
|---|---|---|
| RUNTIME-TEST-001 | Mono | Build/link a minimal arm64 iOS host against the pinned runtime |
| RUNTIME-TEST-002 | Mono | Execute a minimal managed assembly under the selected AOT/JIT policy |
| RUNTIME-TEST-003 | Mono | Validate GC, thread attach/detach, exception and shutdown lifecycle |
| RUNTIME-TEST-004 | V8 | Build/link V8 12.4.254.0 for arm64 iOS with matching ICU/snapshot data |
| RUNTIME-TEST-005 | V8 | Execute a minimal JS script and verify deterministic shutdown |
| RUNTIME-TEST-006 | Both | Verify native callbacks and resource script lifecycle without any GTA native calls |
| RUNTIME-TEST-007 | Both | Test memory pressure, app background/resume and sandboxed file loading |

## Current acceptance

- Mono build rules source-audited: yes.
- Mono iOS runtime binary/build: not established.
- Mono AOT/JIT policy: unresolved.
- V8 12.4 vendor rules source-audited: yes.
- V8 arm64 iOS library and data package: not established.
- Minimal script execution on iOS: not tested.
- GTA native invocation from either runtime: not verified.
