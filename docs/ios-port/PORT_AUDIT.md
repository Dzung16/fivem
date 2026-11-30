# FiveM iOS Port — Initial Source Audit

**Branch:** `dyza16-ios`  
**Upstream:** `citizenfx/fivem`  
**Audit status:** Static source inspection only; no iOS build or runtime test has been performed.

## Executive summary

The current FiveM client is not an iOS-ready project. The repository contains POSIX code paths and some macOS build handling, but the inspected build configuration does not define an iOS target, iOS app bundle, UIKit entry point, iOS signing workflow, or an arm64 iOS client configuration.

A port is therefore a substantial platform adaptation, not a matter of changing the compiler target or packaging the existing launcher. The existing Windows-oriented launcher and the game integration/runtime are major work areas.

## Evidence inspected

| Area | Files | Finding |
|---|---|---|
| Client architecture | `code/client/README.md` | Client is split into shared framework components including `citicore`, `citigame`, `clrcore`, `common`, `console`, `diag`, and `launcher`. |
| Main build configuration | `code/premake5.lua` | FiveM target defines `GTA_FIVE` and sets C/C++/C# architecture to x64. Non-Windows C/C++ configuration also sets x64. |
| Desktop launcher | `code/client/launcher/premake5.lua` | Launcher is a `WindowedApp`; it links Windows libraries including `dbghelp`, `psapi`, `comctl32`, `wininet`, `winhttp`, and `crypt32`. |
| Windows-specific UI/checks | `code/client/launcher/OSChecks.h` | Uses Windows headers and APIs such as `commctrl.h`, `shellapi.h`, `IsWindows10OrGreater`, and `TaskDialogIndirect`. |
| POSIX component loading | `code/client/citicore/DllGameComponent.Posix.cpp` | Uses `dlopen` and `dlsym` to load component libraries. This is POSIX support, not proof of iOS compatibility. |
| POSIX build setup | `code/tools/build/init/posix_setup.lua` | Handles GCC-style linking and macOS `.dylib` output; no iOS-specific target was identified in the inspected file. |
| Platform source selection | `code/tools/build/init/platform_files.lua` | Separates Windows and non-Windows source files; no iOS-specific source selection was identified. |
| Existing client CI | `code/tools/ci/build_client.ps1` | Uses PowerShell, Visual Studio setup, Premake, and MSBuild; this is not an iOS build pipeline. |

## Initial blockers

1. **No iOS application target found.** No iOS Xcode project/workspace or app entry point was identified in the inspected repository tree.
2. **Architecture mismatch.** The inspected FiveM build configuration explicitly targets x64. iOS devices require an arm64-compatible build.
3. **Desktop launcher dependency.** The current launcher is a Windows `WindowedApp` with Windows system-library dependencies and Windows API usage.
4. **POSIX is not equivalent to iOS.** Existing POSIX/macOS support does not automatically satisfy iOS SDK, sandbox, signing, dynamic-library, or App Store platform constraints.
5. **Game integration is unproven.** This audit has not established a supported way to attach the FiveM client to an iOS GTA V runtime. This is a separate, potentially fundamental compatibility question.
6. **Third-party runtime dependencies need their own audit.** Vendored and prebuilt components must be checked individually for iOS source availability, arm64 support, build-system support, and licensing.

## Licensing gate

The root `LICENSE` states that use of the software is subject to the Rockstar Games Creator Platform License Agreement and referenced terms. It separately identifies specified files/directories as LGPL v2 files, and says third-party components remain under their own licenses. `THIRD_PARTY_NOTICES.md` lists component-specific notices and licenses.

**Do not assume that a public GitHub fork grants permission to redistribute a modified client, game assets, or a packaged iOS application.** Before distributing binaries or a public release, review the current referenced terms and every applicable third-party license.

## Recommended port strategy

### Phase 0 — establish the actual target
- Define the intended host environment and how the iOS game/runtime is launched.
- Identify the supported game build and the exact integration boundary available to a third-party client.
- Confirm legal and technical feasibility before implementing a launcher.

### Phase 1 — dependency and platform inventory
- Enumerate all client components and transitive dependencies.
- Classify each dependency as: iOS-ready, portable with changes, replaceable, Windows-only, or blocked.
- Identify all x64 assumptions, Windows APIs, executable injection/loading assumptions, filesystem assumptions, sockets/networking, graphics APIs, audio, input, and threading dependencies.
- Audit CEF/Chromium, V8, Mono/.NET, and other prebuilt binaries separately; do not assume desktop binaries can be reused on iOS.

### Phase 2 — isolate platform-neutral core
- Keep upstream files intact where possible.
- Introduce a dedicated iOS platform layer and explicit Premake/Xcode configuration only after dependency feasibility is known.
- Replace desktop launcher responsibilities with a native iOS app shell where technically and legally possible.
- Keep platform-specific code behind clear interfaces rather than scattering iOS conditionals through shared code.

### Phase 3 — minimal proof of concept
- First build a small arm64 iOS test target for a selected, genuinely portable library.
- Verify linking, startup, logging, filesystem access, networking, and lifecycle behavior on a real device.
- Do not attempt a full client package until the minimal target passes.

### Phase 4 — client integration
- Port components in dependency order.
- Add integration tests and device-level diagnostics.
- Only then evaluate packaging, signing, and distribution.

## Immediate next audit tasks

- [ ] Produce a complete component/dependency inventory from Premake component definitions.
- [ ] Find and classify Windows API usage across client code, not only the launcher.
- [ ] Identify all prebuilt binaries and whether arm64 iOS-compatible builds exist.
- [ ] Trace the GTA V game bootstrap/integration path and determine whether an iOS host interface exists.
- [ ] Review current legal terms and third-party license obligations before distribution.

## Confidence and limitations

This document records findings from static inspection of the files listed above. It is not a successful build report, an iOS compatibility certification, or proof that FiveM can run inside any existing iOS GTA V port. Findings must be expanded by repository-wide searches and dependency-level testing.
