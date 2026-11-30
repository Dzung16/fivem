# Runtime, NUI, and networking audit for the iOS port

Branch: `dyza16-ios`  
Scope: source/build-definition inspection. No iOS compilation or runtime test has been performed.

## Executive summary

The scripting and networking layers contain reusable abstractions, but the repository's current dependency configuration does not provide a ready-to-link iOS stack.

- **Mono:** Windows builds use bundled Mono libraries; non-Windows builds point to host-installed Linux-style headers and a static library path. No iOS-specific Mono build or binary selection was found in the inspected build script.
- **V8:** the V8 12.4 vendor rule downloads Windows `.lib` binaries only. The non-Windows branch does not select an iOS or arm64 library in the inspected rule.
- **NUI/CEF:** NUI is deeply tied to desktop CEF and Windows UI/render/input APIs. The checked-in CEF build marker identifies a Windows x64 build.
- **HTTP/networking:** `HttpClient` is structured around libcurl + libuv and is comparatively portable in design, but the vendor rules link host `/usr/lib` paths on non-Windows and do not define an iOS build. This is a promising subsystem to isolate, not proof of iOS compatibility.
- **Resource cache:** LevelDB vendor build definition explicitly uses Windows port files and `shlwapi`; this is another dependency requiring a platform implementation or replacement.

## Evidence

| Subsystem | Source evidence | Finding |
|---|---|---|
| Mono runtime | `code/components/citizen-scripting-mono/component.lua` selects bundled `mono-2.0-sgen` / `mono-2.0-sgen-x86` only for Windows. The non-Windows branch includes `/usr/include/mono-2.0/` and links `/usr/lib/libmonosgen-2.0.a`. | Build configuration is Windows plus host-installed non-Windows, not an iOS target configuration. The repo includes Mono headers, but that does not prove an iOS-compatible runtime binary or AOT setup exists. |
| V8 runtime | `code/vendor/v8-monolith.lua` selects `v8_monolith.lib` / `v8_monolithd.lib` and downloads them only when `os.istarget('windows')`. `code/components/citizen-scripting-v8-v12.4/component.lua` adds V8 12.4 but has no iOS/arm64 selection. | The V8 component is not ready to link for iOS based on the checked-in build rules. A target-ABI V8 build and runtime data packaging would be required. |
| CEF binary | `vendor/cef/cef_build_name.txt` contains `cef_binary_144.19.61-cfx-m144-osr.3461+gcbe8fd0+chromium-144.0.7559.264_windows64_minimal`. `vendor/cef/PLACE_CEF_HERE.txt` indicates the actual CEF distribution is external to this tree. | The recorded CEF distribution is Windows x64. The actual vendor binary is not present in the inspected tree, and no iOS CEF distribution/configuration was found. |
| NUI build | `code/components/nui-core/component.lua` adds CEF include/lib directories, links `libcef_dll`, `libcef`, `libGLESv2`, `delayimp`, and Windows Runtime delay-load DLLs. | Current NUI dependency graph is desktop-oriented and cannot be used as an iOS UI backend unchanged. |
| NUI host APIs | `code/components/nui-core/src/NUIApp.cpp` includes WinRT headers and calls `winrt::init_apartment()` / `GlobalizationPreferences::Languages()`; it also configures ANGLE with `use-angle=d3d11`. `NUIRenderHandler.cpp` includes Windows Shell scaling and Win32 drag/drop/window APIs. `CefInput.cpp` includes `windowsx.h`. | Both browser lifecycle and rendering/input integration need platform-specific replacements. A WebView/CEF-like UI is not automatically interchangeable with the existing NUI host bridge. |
| HTTP client | `code/components/http-client/src/HttpClient.cpp` uses libcurl multi-socket integration with libuv polling/timers and a CitizenFX UV loop manager. `code/vendor/curl-crt.lua` links host `curl` and `/usr/lib/libcurl.so` on non-Windows. | Architecture is potentially portable, but build rules are not iOS-aware and the host system library path is not an iOS SDK link configuration. |
| libuv | `code/vendor/libuv.lua` has Windows `.dll/.lib` and Linux `.so` download paths. It links `uv` for non-Windows. | No iOS-specific prebuilt selection is expressed. An iOS build would need libuv compiled for the selected Apple target and linked through the correct SDK/toolchain. |
| Resource cache | `code/components/citizen-resources-client/component.json` depends on LevelDB. `code/vendor/leveldb.lua` defines `LEVELDB_PLATFORM_WINDOWS`, links `shlwapi`, and compiles `port/win/port_win.cc`, `port/win/port_win_sse.cc`, and `util/env_win.cc`. | The current LevelDB vendor target is explicitly Windows-specific. Replace its port/environment layer or select a verified Apple-compatible LevelDB build. |
| OpenSSL | `code/vendor/openssl_crypto.lua` uses a dummy static target on non-Windows and links system libraries in that branch; other vendor rules provide Windows-specific bundled builds. | The checked-in rule does not establish a packaged iOS OpenSSL build. TLS dependencies need a target-ABI build and explicit SDK configuration. |

## Reuse assessment

### Best candidates to preserve behind platform interfaces
- HTTP request API and much of its curl-multi orchestration.
- Resource metadata/hash/cache semantics, once the storage engine's platform backend is replaced.
- Higher-level scripting interfaces and resource lifecycle code, after runtime-specific dependencies are separated.

### Not reusable unchanged
- Current CEF/Windows NUI host integration.
- Existing Mono and V8 binary-selection/build configuration.
- Windows-specific LevelDB port target.
- Any subsystem relying on the desktop GTA V hooks already documented in `RAGE_PLATFORM_BLOCKERS.md`.

## Important caveats

1. Presence of Mono/V8 headers does not establish that the runtime can be built for iOS.
2. The CEF marker describes the expected external CEF package; it is not proof that a CEF package is checked in.
3. A Linux/macOS-style `else` branch in Premake is not an iOS port. iOS needs explicit target architecture, SDK, deployment target, signing, and library selection.
4. JavaScript/C# runtime feasibility depends on the actual iOS execution model and the target game's integration contract. Do not assume JIT, executable-memory patching, or dynamic loading is available.
5. Networking code being relatively platform-neutral does not solve game bootstrap, renderer, input, or script-native binding.

## Recommended implementation sequence

1. Keep the current NUI/CEF path disabled on iOS until a supported browser/render integration is selected. Define a small UI-host interface for browser creation, frame delivery, input, clipboard, and lifecycle.
2. Build a dependency matrix for the exact iOS target ABI: Mono (AOT/JIT mode), V8, libuv, curl, OpenSSL, LevelDB, and required transitive libraries. Require actual successful target builds, not header presence.
3. Isolate HTTP behind the existing `HttpClient` API and replace only the platform-specific curl/libuv build and event-loop integration if necessary.
4. Replace or port the LevelDB environment/port layer independently from resource-cache semantics.
5. Do not attempt full FiveM runtime integration until the GTA V host bootstrap and game ABI are proven, as documented in `RAGE_PLATFORM_BLOCKERS.md`.

## Audit limits

This report covers the listed build rules and source files only. It does not establish successful iOS compilation, runtime execution, JIT/AOT behavior, CEF availability, or app-store policy compliance. No IPA or working iOS client has been produced.
