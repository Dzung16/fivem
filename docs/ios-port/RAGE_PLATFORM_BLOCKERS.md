# RAGE platform blockers for an iOS client

Branch: `dyza16-ios`  
Scope: source inspection only. No iOS build, device launch, or runtime integration test has been performed.

## Executive finding

The FiveM GTA V integration is not a portable client layer that can be enabled by adding an iOS target. The inspected GTA V components bind directly to the desktop GTA V process using version-specific x64 byte-pattern hooks and desktop graphics/input APIs. The generic POSIX component loader is only a shared-library loader; it does not make these GTA V components iOS-compatible.

The highest-risk prerequisite is still the host game integration: this repository expects to load components into a compatible GTA V process/module and resolve internal game functions. No supported iOS host adapter or iOS GTA V ABI contract was found in the inspected files.

## Evidence by subsystem

| Area | Direct source evidence | iOS consequence |
|---|---|---|
| Component loading | `code/client/citicore/DllGameComponent.Posix.cpp` uses `dlopen(..., RTLD_NOW)` and `dlsym(..., "CreateComponent")`. `ComponentLoader.Posix.cpp` is only 10 lines and contains no platform implementation beyond includes. | POSIX dynamic loading alone is insufficient. It does not establish that the target game permits injection/loading, that component binaries match its ABI, or that game symbols are available. |
| Device / filesystem hooks | `code/components/rage-device-five/src/fiDevice.cpp` resolves GTA functions with hard-coded byte signatures such as `41 B8 ...` and `48 8B ...`. `fiCustomDevice.cpp` obtains a game vtable through another byte-pattern scan. | Requires a matching game binary and architecture. The inspected code is not an abstract filesystem backend that can simply be reused against an unrelated iOS game build. |
| Graphics | `code/components/rage-graphics-five/src/RenderHooks.cpp` includes D3D11 and DXGI headers, declares `IDXGISwapChain1`, `ID3D11DeviceContext`, and uses D3D11/DXGI swap-chain types. `StubD3D11Device.cpp` implements a large Direct3D 11 COM interface surface. | This renderer-hook path is Windows/Direct3D-specific. An iOS renderer integration would need a separate backend and a verified way to connect it to the host game's render lifecycle. No Metal backend was found in these inspected component files. |
| Input | `code/components/rage-input-five/src/GlobalInput.cpp` calls `RegisterRawInputDevices`, `GetRawInputData`, `GetModuleHandle`, and `CreateWindow`. `InputHook.cpp` includes XInput and DirectInput-related types and hooks Raw Input. | Desktop keyboard/mouse/controller acquisition cannot be carried over as-is to iOS touch/controller input. A new input adapter and mapping into GTA's input state would be needed. |
| Script engine | `code/components/rage-scripting-five/src/scrEngine.cpp` initializes MinHook and installs hooks at addresses found by x64 byte-pattern scans. | The scripting subsystem depends on internal game code layout and executable-code patching, not just a standalone script runtime. Compatibility with iOS code-signing and executable-memory rules is unproven and must be evaluated on the actual target environment. |
| GTA core startup | `code/components/gta-core-five/src/GameInit.cpp` uses MinHook, x64 patterns, `VirtualProtect`, Windows known-folder APIs (`SHGetKnownFolderPath`), and Windows timing/sleep APIs. | Startup and patching logic is directly coupled to Windows process APIs. It needs platform separation and replacement implementations, not just compiler flag changes. |
| Build graph | `code/components/gta-core-five/component.json` depends on `rage:input:five`, `rage:device:five`, `rage:graphics:five`, `rage:scripting:five`, and MinHook. | The core GTA component pulls in the desktop-specific subsystems together; an iOS port must replace or isolate these dependencies at the component boundary. |

## Target-host evidence update (2026-11-30)

The public Five Star Port project description identifies its iOS game as a native ARM64/Metal port, not the original desktop GTA V executable running unchanged. Its FAQ states that the published source covered versions through v1.5.2 and that the v1.6.0 native engine source was not published. The creator's public 2026-11-27 notice states that the project app/download/service was shut down following a rights-holder cease-and-desist request.

References:
- https://github.com/kevinerikjs/gta5-ios-port
- https://fivestarport.site/faq/
- https://zorcha.com/l/fa7be1f9

This is a major host-boundary warning: the current FiveM code expects desktop GTA V internals, while the described iOS target is a separate ARM64/Metal engine. No public FiveM plugin ABI, GTA native-call bridge, D3D-to-Metal bridge, or supported input extension API has been identified. Do not attempt to treat the port as a normal GTA V process or claim that POSIX loading is enough.

This does not establish that a private integration is impossible, but the current repository evidence is insufficient to design or implement a safe, supported GTA host adapter. The Phase 0 gate remains BLOCKED.

## What can be reused vs. what needs replacement

### Potentially reusable after verification
- Higher-level resource, networking, and scripting abstractions that do not directly assume Windows or desktop GTA internals.
- The generic POSIX `dlopen` / `dlsym` component-loading concept, provided the target app's loading model and ABI legally and technically permit it.
- Platform-neutral portions of the component framework.

These are candidates only; this audit has not established a successful iOS build for them.

### Requires a dedicated iOS implementation or redesign
1. Host-game bootstrap and component loading.
2. GTA V game-version/ABI detection and internal function binding.
3. Device/filesystem integration with the actual iOS game data layout.
4. Graphics lifecycle and overlay/render integration (Metal or the actual host renderer).
5. Touch/controller input integration.
6. Hook/patch mechanism and memory-protection strategy.
7. Build configuration, signing, packaging, and app lifecycle.

## Critical unknowns blocking implementation

The repository inspection cannot answer these without target-device and target-game evidence:

- Which exact GTA V iOS build/runtime is the intended host, and what CPU architecture/ABI does it expose?
- Is the target environment stock iOS, a simulator, or a specifically provisioned test environment?
- Is there a supported app-extension/plugin interface, or is the proposed client expected to be embedded into a separately controlled game build?
- What render API and input API does that exact host build expose?
- Are the required native dependencies (including MinHook, Mono/V8, Chromium/CEF, and networking libraries) available for the target ABI and permitted execution model?

Do not infer these answers from the existence of POSIX source files or Chromium's unrelated internal iOS support.

## Recommended engineering order

1. **Prove the host integration contract first.** Identify the exact game binary/build, architecture, loading entry point, render API, and input API. Until this exists, a standalone iOS launcher would not make the FiveM client functional.
2. Create a small platform-probe target for the intended environment that reports architecture, available dynamic-loading behavior, memory-protection behavior, graphics API, and input devices. This is a feasibility probe, not a FiveM client.
3. Introduce explicit platform interfaces for game loading, rendering, input, and filesystem access. Keep existing Windows implementations unchanged.
4. Implement and test one iOS adapter at a time against the real host.
5. Only after the adapters and required third-party libraries build for the target ABI should an iOS app shell, signing, and packaging be attempted.

## Audit limits

This is a source-level audit of the paths named above on branch `dyza16-ios`. It is not a complete audit of every component or vendor library. No source code was changed to claim iOS support, and no IPA or working client has been produced.
