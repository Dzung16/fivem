# FiveM iOS Platform Architecture Proposal

Branch: `dyza16-ios`  
Status: proposed architecture only; interfaces below are design proposals, not implemented code.  
Evidence base: the five source-audit reports in this directory. No iOS build, device test, or GTA V host integration test has been performed.

## 1. Goal and non-goals

### Goal

Define a platform boundary that allows portable FiveM resource/network/runtime orchestration to be evaluated independently from the Windows GTA V client integration, while preserving the existing Windows implementation.

### Non-goals for this phase

- Do not claim compatibility with any GTA V iOS build.
- Do not bypass iOS code signing, sandboxing, or platform security.
- Do not implement process injection or unsupported game-memory patching.
- Do not change the current Windows build graph.
- Do not add an iOS launcher shell before the game-host integration contract is known.
- Do not treat a generic POSIX loader as proof of iOS plugin support.

The intended iOS target must expose a documented, permitted integration point. If the game has no supported plugin/extension interface and cannot be built or controlled as a compatible host, the FiveM client cannot be completed merely by porting its UI and networking layers.

## 2. Architecture overview

Proposed dependency direction:

```text
                    Mobile App / Host Shell
                             |
                     IPlatformApplication
                             |
                       IGameHost
                             |
       +---------------------+---------------------+
       |                     |                     |
 IGameRenderer          IGameInput           INativeInvoker
       |                     |                     |
       +---------------------+---------------------+
                             |
                      GTA V Game Adapter
                             |
                Existing GTA-specific components
                             |
       +---------------------+---------------------+
       |                     |                     |
 Resource Core         Script Runtime         Network Session
       |                     |                     |
       +---------------------+---------------------+
                             |
                 Platform Services / Adapters
       +-----------+-----------+-----------+-----------+
       |           |           |           |           |
      VFS        Storage     HTTP/Net     Logging    Threading
```

The diagram expresses intended ownership and dependency direction only. It does not assert that the existing code already has these interfaces.

## 3. Proposed interface contracts

Keep interfaces small, synchronous where the host lifecycle requires it, and explicit about ownership and failure. Use opaque handles instead of leaking Win32 or GTA implementation types across the boundary.

### 3.1 IPlatformApplication

Responsibilities:
- App lifecycle notifications (launch, foreground, background, termination).
- Main-thread dispatch and background task scheduling.
- Application data/cache directory locations.
- Platform capability reporting.

Contract sketch:

```cpp
struct PlatformPaths {
    std::string appData;
    std::string cache;
    std::string logs;
};

enum class AppLifecycle {
    Launching, Active, Inactive, Background, Terminating
};

class IPlatformApplication {
public:
    virtual ~IPlatformApplication() = default;
    virtual PlatformPaths GetPaths() const = 0;
    virtual AppLifecycle GetLifecycle() const = 0;
    virtual bool DispatchToMain(std::function<void()> task) = 0;
};
```

### 3.2 IGameHost

Responsibilities:
- Report host identity, version/build, architecture and supported integration capabilities.
- Notify when the game is ready, unloading, or lost.
- Expose only a documented host integration handle.
- Never guess offsets, signatures, or ABI from a version string.

Contract sketch:

```cpp
struct GameHostIdentity {
    std::string product;
    std::string version;
    std::string build;
    std::string architecture;
    std::string abi;
};

enum class HostState { Unavailable, Starting, Ready, Stopping, Failed };

class IGameHost {
public:
    virtual ~IGameHost() = default;
    virtual GameHostIdentity GetIdentity() const = 0;
    virtual HostState GetState() const = 0;
    virtual bool HasCapability(std::string_view capability) const = 0;
};
```

**Gate:** an iOS implementation cannot be written responsibly until the exact target game and its permitted host interface are identified.

### 3.3 INativeInvoker

Responsibilities:
- Map a FiveM native identifier to a host-native identifier only using a verified mapping for the exact game build.
- Validate argument metadata and marshal values according to the host ABI.
- Return explicit errors for unsupported/missing natives.
- Never silently call an unknown address or use stale native tables.

Contract sketch:

```cpp
struct NativeCall {
    uint64_t nativeHash;
    std::span<const std::byte> arguments;
};

enum class NativeCallStatus {
    Success, UnknownNative, UnsupportedBuild,
    InvalidArguments, HostUnavailable, HostError
};

struct NativeCallResult {
    NativeCallStatus status;
    std::vector<std::byte> results;
};

class INativeInvoker {
public:
    virtual ~INativeInvoker() = default;
    virtual NativeCallResult Invoke(const NativeCall& call) = 0;
};
```

This is a design seam around the current `ScriptHost.cpp` / `ScriptInvoker.cpp` behavior. It does not supply the GTA native table or prove that the host exposes a callable native API.

### 3.4 IGameInput

Responsibilities:
- Normalize touch/controller events into game-level input state.
- Track focus, cancellation, and lifecycle changes.
- Keep platform-specific UIKit/controller types out of game components.

Contract sketch:

```cpp
enum class InputKind { Button, Axis, Pointer, Touch };
struct GameInputEvent {
    InputKind kind;
    uint32_t control;
    float x;
    float y;
    bool pressed;
};

class IGameInput {
public:
    virtual ~IGameInput() = default;
    virtual void SetEnabled(bool enabled) = 0;
    virtual void Poll(std::vector<GameInputEvent>& events) = 0;
};
```

The mapping from these normalized events into GTA controls requires a host-provided input interface; the desktop Raw Input implementation is not that interface.

### 3.5 IGameRenderer

Responsibilities:
- Define frame begin/end and render-surface lifecycle.
- Provide a supported composition path for FiveM UI.
- Handle resize, orientation, and background/foreground transitions.
- Keep D3D11/DXGI/Win32 types out of shared code.

Contract sketch:

```cpp
struct RenderSurfaceInfo {
    uint32_t width;
    uint32_t height;
    float scale;
    uint32_t orientation;
};

class IGameRenderer {
public:
    virtual ~IGameRenderer() = default;
    virtual bool Attach() = 0;
    virtual void Detach() = 0;
    virtual RenderSurfaceInfo GetSurfaceInfo() const = 0;
    virtual void BeginFrame() = 0;
    virtual void EndFrame() = 0;
};
```

A Metal renderer alone is insufficient: it must be integrated with the actual game's render lifecycle through a supported host interface.

### 3.6 IPlatformFileSystem

Responsibilities:
- Map virtual paths to app-sandbox storage.
- Provide atomic writes, directory creation, file enumeration, and cache operations.
- Enforce path traversal protections and resource-specific access policy.
- Preserve existing VFS contracts where possible.

Contract sketch:

```cpp
class IPlatformFileSystem {
public:
    virtual ~IPlatformFileSystem() = default;
    virtual bool Exists(std::string_view path) const = 0;
    virtual bool CreateDirectories(std::string_view path) = 0;
    virtual bool Read(std::string_view path, std::vector<std::byte>& out) = 0;
    virtual bool WriteAtomically(std::string_view path,
                                std::span<const std::byte> data) = 0;
    virtual bool Remove(std::string_view path) = 0;
};
```

The existing VFS-backed LevelDB environment is a useful seam, but LevelDB itself and all dependent libraries still need target-ABI builds.

## 4. Existing code mapping

| Existing source area | Proposed boundary | Treatment |
|---|---|---|
| `citizen-resources-core` | Resource Core | Preserve lifecycle, metadata, dependency and event logic; compile and test separately. |
| `citizen-scripting-core/ResourceScriptingComponent.cpp` | Script Runtime orchestration | Preserve selection/load/tick orchestration; inject runtime provider and game-ready signals. |
| `citizen-scripting-core/ScriptHost.cpp` | INativeInvoker + IPlatformFileSystem | Split native calls from file/resource host services. |
| `citizen-scripting-core/ScriptInvoker.cpp` | INativeInvoker implementation | Keep GTA-specific native mapping behind a build-verified adapter. |
| `citizen-resources-client` | IPlatformFileSystem + storage | Preserve cache semantics; port storage, locking and LevelDB backend. |
| `http-client` | Platform network service | Preserve high-level API; provide iOS-built curl/libuv/TLS dependencies. |
| `rage-input-five` | IGameInput | Retain Windows implementation; implement separate mobile adapter only with host input API. |
| `rage-graphics-five` / `nui-core` | IGameRenderer + UI host | Keep D3D/CEF path for Windows; design a separate supported mobile composition path. |
| `gta-core-five`, `gta-net-five`, `rage-scripting-five` | GTA V Game Adapter | Do not port by search/replace. Requires target ABI, game build, native interface and lifecycle evidence. |
| `citizen-game-main` | IPlatformApplication / app shell | Replace Windows process/window/IPC launcher only after host contract is established. |

## 5. Suggested repository layout

This is a proposed layout, not created directories or code yet:

```text
code/
  platform/
    interfaces/
      IPlatformApplication.h
      IGameHost.h
      INativeInvoker.h
      IGameInput.h
      IGameRenderer.h
      IPlatformFileSystem.h
    windows/
      ...
    ios/
      app/
      filesystem/
      input/
      renderer/
      host/
  components/
    ... existing components unchanged ...
docs/
  ios-port/
    ...
```

Do not move existing Windows source files in the first implementation pass. Add adapters incrementally and keep the current build target stable.

## 6. Phased implementation and acceptance gates

| Phase | Work | Acceptance gate |
|---|---|---|
| 0 — Host feasibility | Identify exact GTA V iOS build, ABI, permitted extension/plugin entry point, render/input APIs, and lifecycle contract. | Written evidence and a minimal host probe on the intended device/runtime. If no supported integration point exists, stop and reassess feasibility. |
| 1 — Interface extraction | Add platform-neutral interfaces without changing Windows behavior. | Existing Windows client still builds; no regression in existing launch path. |
| 2 — Resource core isolation | Build resource manager, metadata, dependency loader, event model and VFS contracts as a host-independent test target. | Unit tests cover lifecycle, dependency failure/cycles, stop ordering, and file access. |
| 3 — iOS platform services | Implement app lifecycle, sandbox VFS/storage, logging, threading, and network dependencies. | Build for the actual iOS ABI and run platform service tests on device. |
| 4 — Runtime | Validate V8/Mono strategy for the actual iOS execution model; AOT/JIT and code-signing constraints documented. | One minimal resource script loads, ticks, handles an event, and stops on device. |
| 5 — GTA bridge | Implement game identity, native invocation, input/render hooks, streaming and network/session adapters through documented host APIs. | A minimal supported GTA native and game-ready lifecycle test passes on the exact game build. |
| 6 — UI and packaging | Mobile UI, touch controls, app lifecycle integration, signing and packaging. | Signed test build launches and connects to a test server on the target device. |

## 7. Immediate next task

Do not begin by adding `ios` to the global Premake architecture list. First complete Phase 0:

1. Record the exact GTA V iOS product/build and runtime source.
2. Establish whether the game exposes a supported plugin/extension interface or whether a separately controlled game build is available.
3. Determine architecture/ABI, graphics API, input API, and app lifecycle integration.
4. Build a tiny host-feasibility probe only through that supported interface.
5. Decide go/no-go for the GTA bridge before investing in runtime and UI porting.

If the host integration gate fails, the project may still produce a standalone FiveM-inspired mobile client or resource/network tooling, but that is a different product and must not be described as the FiveM GTA V client.

## 8. Risks and unresolved questions

- Exact GTA V iOS build/runtime and its ownership/source are not identified by the repository audits.
- No iOS plugin/extension API or GTA host ABI has been verified.
- iOS target architecture and deployment baseline have not been established.
- Mono/V8 AOT/JIT feasibility is unverified.
- CEF is not an iOS-ready NUI dependency in the inspected build configuration.
- D3D11/Win32 input/render code has no drop-in Metal/UIKit implementation.
- GTA native hashes, game memory layouts, network/session internals and streaming hooks are build-specific.
- Vendor dependencies (curl, libuv, TLS, LevelDB, Mono, V8) need verified iOS builds and licenses/configuration review.

## 9. Verification status

- Architecture proposal written from the source findings in the five audit reports.
- No production interface headers or implementation code have been added by this document.
- No global build configuration has been changed.
- No iOS compile, IPA, device launch, game connection, or native invocation test has succeeded or been attempted.
