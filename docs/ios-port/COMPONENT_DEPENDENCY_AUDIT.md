# FiveM iOS Port — Component and Dependency Audit

**Branch:** `dyza16-ios`  
**Scope:** Repository tree and selected component manifests/build scripts  
**Status:** Static inventory; no compile, link, device, or runtime tests.

## 1. Repository inventory

The recursive Git tree for the fork's `dyza16-ios` branch returned 15,481 paths (not truncated). Within that tree:

- 363 source/build files were identified under `code/client/` using source/build file extensions.
- 117 top-level component directories exist under `code/components/`.
- 225 component manifest/build-definition files (`component.lua`, `component.json`, or `premake5.lua`) were found.
- 75 paths matched broad iOS-related name patterns. Most are Chromium's internal iOS implementation files under `vendor/chromium/base/`, not a FiveM iOS app target.
- No `.xcodeproj`, `.xcworkspace`, iOS `.plist`, or iOS entitlements file was identified by the tree-name scan.

These are inventory counts from path matching, not proof that every source file was semantically reviewed.

## 2. Client architecture and required systems

The component README describes the framework as a collection of runtime and feature components. The game-specific FiveM side is not just a standalone network client.

Relevant component groups include:

| Group | Repository components | Porting implication |
|---|---|---|
| Bootstrap/runtime | `citicore`, `citigame`, `citizen-game-main`, `citizen-game-ipc` | Must establish a valid iOS process lifecycle and a supported way to attach to the game runtime. |
| GTA/RAGE integration | `gta-core-five`, `gta-game-five`, `rage-device-five`, `rage-graphics-five`, `rage-input-five`, `rage-scripting-five`, `gta-net-five`, `gta-streaming-five` | Deep game-engine integration; cannot be replaced by a simple launcher shell. |
| Resources/network | `citizen-resources-client`, `citizen-resources-core`, `net`, `net-base`, `http-client`, `vfs-core` | Requires iOS-compatible filesystem, networking, storage, and resource lifecycle behavior. |
| UI | `nui-core`, `nui-resources`, `nui-gsclient` | Current NUI dependency setup includes desktop CEF linkage and Windows delay-load directives. |
| Script runtimes | `citizen-scripting-mono`, `citizen-scripting-mono-v2`, `citizen-scripting-v8-v12.4`, related V8/Node components | Runtime binaries, JIT behavior, executable memory, ABI, and platform support need separate verification. |
| Audio/voice | `voip-mumble`, `extra-natives-five` | Requires platform audio input/output and game-audio integration. |

## 3. Manifest-level dependency findings

### GTA/RAGE core

The `gta-core-five/component.json` manifest depends on:

- `rage:allocator:five`
- `rage:nutsnbolts:five`
- `rage:scripting:five`
- `rage:input:five`
- `rage:device:five`
- `rage:graphics:five`
- `vendor:minhook`
- `scripting`

This confirms that GTA core relies on multiple low-level RAGE systems and MinHook. The manifest does not prove those systems can work on iOS. In particular, the hook/patching strategy and game binary interface must be reviewed separately.

### NUI / browser

The `nui-core/component.lua` build definition contains:
- A delay-load directive for `libcef.dll`.
- Include/library paths for vendored `cef` and `cef32`.
- Link dependencies including `libcef_dll`, `delayimp`, and `libGLESv2`.

This is a desktop CEF integration. The repository tree includes Chromium internal iOS source files, but that does **not** establish that the specific CEF distribution used by FiveM is built for iOS or can be linked as an iOS framework. A dedicated CEF/Chromium build and NUI host adaptation would need proof.

### Mono and V8

The Mono component manifest depends on `citizen:scripting:core`; its Premake file selects different Mono linking paths depending on the host OS and build target. The V8 12.4 component depends on the vendored V8 12.4 package and conditionally adds MinHook on Windows.

The presence of Mono headers, V8 source/vendor paths, or Chromium iOS helper files is not evidence that the shipped runtime binaries are arm64 iOS-compatible. Each runtime needs a binary/source, JIT, executable-memory, code-signing, and ABI audit.

## 4. Platform evidence

- `code/premake5.lua` explicitly sets the FiveM C/C++/C# target architecture to x64.
- The same build script sets non-Windows C/C++ builds to x64.
- `code/client/launcher/premake5.lua` builds the launcher as a Windows `WindowedApp` and links Windows system libraries.
- `code/client/launcher/OSChecks.h` calls Windows APIs and includes Windows headers.
- POSIX component loading uses `dlopen` and `dlsym`; that is not sufficient to establish iOS dynamic-loading compatibility.
- `code/tools/build/init/posix_setup.lua` has GCC-style POSIX and macOS `.dylib` handling; no iOS-specific target configuration was identified there.
- The inspected client CI script is PowerShell + Visual Studio + Premake + MSBuild, not an iOS toolchain.

## 5. Risk classification

| Area | Initial status | Why |
|---|---|---|
| Native iOS app shell | Missing / not found | No iOS project or app entry point found in tree scan. |
| Build architecture | Blocked | Current FiveM target is x64; iOS arm64 target not configured. |
| Desktop launcher | Not portable as-is | Windows GUI and system-library dependencies. |
| Game bootstrap/integration | Critical unknown | No verified iOS host API or supported injection/integration boundary established. |
| RAGE graphics/device/input | Critical unknown | Requires API, hook, memory, and rendering path audit. |
| NUI/CEF | High risk | Current build links desktop CEF artifacts and Windows delay-load directives. |
| Mono/V8 | High risk | iOS-compatible runtime builds and execution model not verified. |
| Network/resource logic | Potentially portable, unproven | Must audit platform APIs, filesystem sandbox, sockets, storage, and lifecycle. |
| Voice/audio | High risk | Needs native iOS audio integration and game-audio bridge. |

## 6. What should be ported first

Do not begin by changing the global architecture flag or attempting to compile the entire client. That would produce a large set of failures without isolating the actual blockers.

Recommended order:

1. **Host feasibility gate:** document exactly how the target iOS GTA V environment exposes game lifecycle, memory, rendering, input, filesystem, and networking to a third-party module. If no supported integration boundary exists, the current client architecture may not be portable to that host.
2. **Standalone arm64 proof:** add a minimal iOS test target for a small platform-neutral library, separate from the game client. Verify an arm64 build and launch on a real device.
3. **Platform abstraction:** define interfaces for logging, filesystem, networking, threading, time, input, audio, and dynamic component registration.
4. **Runtime inventory:** identify exact CEF, V8, Mono, and other binary versions, architectures, build provenance, and license terms. Do not substitute desktop binaries.
5. **RAGE/game integration:** only after host feasibility is established, design platform-specific implementations for the game-facing systems.

## 7. Next source-level investigations

- [ ] Inspect `rage-device-five`, `rage-graphics-five`, `rage-input-five`, and `rage-scripting-five` source for Windows API, MinHook, memory patching, graphics API, and input assumptions.
- [ ] Trace `citicore` component discovery/loading and the actual FiveM bootstrap path.
- [ ] Inspect CEF and V8 vendor configuration for exact prebuilt artifacts and supported targets.
- [ ] Inspect resource VFS and network components for POSIX/iOS portability constraints.
- [ ] Establish the intended iOS game host integration boundary before writing platform-specific code.

## 8. Limitations

This is a manifest/tree-based dependency audit, not a full semantic scan of all 363 client source files or all 117 component directories. No source has been changed to claim iOS support. No IPA, Xcode build, device test, or successful client launch has been produced.
