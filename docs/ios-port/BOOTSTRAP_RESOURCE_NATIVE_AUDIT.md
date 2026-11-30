# Bootstrap, resource lifecycle, and native binding audit

Branch: `dyza16-ios`  
Scope: source-level inspection of the component loader, game launcher bridge, resource manager, script host, native invoker, and GTA networking hooks. No iOS build or runtime test has been performed.

## Executive finding

This audit separates the client into two materially different parts:

1. **Resource/runtime orchestration** — resource registration, dependency ordering, metadata, script runtime selection, file streams, events, and ticks. Much of this is expressed through C++ interfaces and VFS abstractions and is a realistic reuse candidate after platform dependencies are isolated.
2. **GTA V execution bridge** — native invocation, game script engine, network/session state, and game lifecycle. This is tightly coupled to GTA V internals through native mappings, script-engine handlers, version-specific x64 pattern hooks, and game module assumptions. It cannot be replaced with a generic iOS launcher.

The existing desktop launcher is also a separate process/window workflow, not an iOS app shell that can simply be recompiled.

## Evidence and implications

| Layer | Observed source | iOS implication |
|---|---|---|
| Resource state machine | `code/components/citizen-resources-core/src/Resource.cpp` implements Uninitialized/Stopped/Starting/Started transitions and OnBeforeStart/OnStart/OnStop events. | Strong reuse candidate. Preserve lifecycle semantics and test threading/cancellation on the target platform. |
| Resource manager | `ResourceManager.cpp` manages resources, URI mounters, provides, mutexes, and asynchronous task completion. | Mostly platform-neutral orchestration; depends on the task/concurrency/VFS stack being built for iOS. |
| Dependency ordering | `ResourceDependencyLoader.cpp` reads dependency metadata, starts dependencies before dependants, and stops dependants when a dependency stops. | Reuse candidate; test cycles and failure rollback. |
| Script runtime selection | `citizen-scripting-core/src/ResourceScriptingComponent.cpp` enumerates registered script file-handling runtimes, selects them by `shared_script` and `client_script` metadata, creates environments, loads files, routes events, and ticks runtimes. | The orchestration can be retained, but only after an iOS-compatible runtime provider is available and the game lifecycle trigger is supplied. |
| Script host file access | `citizen-scripting-core/src/ScriptHost.cpp` implements script host interfaces and reads system/host files through VFS streams. | Good abstraction boundary: retain stream interfaces, implement and test an iOS VFS device/path policy. |
| Native invocation | `ScriptHost.cpp` routes `InvokeNative` to `ScriptEngine::CallNativeHandler` / `GetNativeHandlerPtr`. `ScriptInvoker.cpp` maps native hashes via imported `MapNative`, uses GTA native type tables, and resolves handlers through `rage::scrEngine::GetNativeHandler`. | This is not generic scripting. It requires the exact target game's native table, ABI, handler registration, and a safe host bridge. A separate native adapter is mandatory. |
| GTA network/session | `gta-net-five/src/NetHook.cpp` resolves session functions and state using GTA build-dependent x64 patterns and game-specific session structures. | Networking transport may be reusable, but GTA multiplayer session integration is not portable. It depends on the target game's internal functions and memory layout. |
| Desktop launcher IPC | `citizen-game-main/src/Game.cpp` uses Windows process termination, shared memory, mutexes/semaphores, a desktop GameWindow, and IPC endpoint calls to launch/connect to the target game. | This is a desktop launcher/host workflow, not a mobile lifecycle. iOS needs a different app lifecycle and an explicitly supported bridge to the game. |
| Window implementation | `citizen-game-main/src/GameWindow.Win32.cpp` is the only GameWindow implementation found in the inspected directory and uses Win32 windowing, Raw Input, and D3D shared resources. | No iOS GameWindow implementation is present in this component. |
| Resource cache | `citizen-resources-client/src/ResourceCache.cpp` stores hash-indexed metadata in LevelDB; `LevelDBVFSEnvironment.cpp` routes LevelDB file operations through VFS. | Cache semantics and VFS-backed environment are reusable candidates once the LevelDB port/build is made valid for the target ABI. |
| GTA net component deps | `gta-net-five/component.json` depends on `gta:core:five`, `gta:game:five`, `gta:streaming:five`, Citizen resources, scripting, and Mumble. | The network component is not a standalone socket client; it is layered over GTA game, streaming, and native/session systems. |

## Reuse map

### Likely retain with platform validation
- Resource lifecycle state machine and event model.
- Resource manager, metadata, dependency ordering, and provides.
- Script runtime discovery/selection and resource tick/event orchestration.
- VFS stream contracts and resource file access abstraction.
- Resource cache hash/metadata semantics.
- Generic HTTP/networking APIs where their dependencies are separately ported.

### Requires a new iOS-specific adapter
- App/game startup and lifecycle integration.
- VFS root mapping and sandbox path policy.
- Persistent cache storage and locking.
- Runtime provider (Mono/V8) for the selected target ABI and execution policy.
- Game render/input/window bridge.
- GTA native invocation and native hash mapping.
- GTA game lifecycle, network session, entity/clone, and streaming integration.

### Must not be mistaken for a reusable client feature
- `gta-net-five` does not only implement a transport. It contains game-session hooks and game-specific state.
- `ScriptInvoker` does not invoke arbitrary game functions from a portable API. It resolves native handlers registered by the GTA script engine and applies GTA-specific hash/type mapping.
- `Game.cpp` is not a cross-platform launcher abstraction; its inspected implementation directly uses Windows process and IPC primitives.

## Critical dependency order

The implementation order should now be:

1. **Host contract:** establish the exact target GTA V iOS build, architecture, load/extension mechanism, render/input lifecycle, and native ABI. Without this, game bridge implementation cannot be grounded.
2. **Platform foundation:** define iOS app lifecycle, VFS roots, persistent storage, logging, threading, and networking interfaces.
3. **Reusable resource core:** compile/test resource manager, dependency loader, metadata, lifecycle, and event flow independently of GTA.
4. **Runtime provider:** validate a target-ABI runtime and its AOT/JIT constraints before enabling resource scripts.
5. **GTA bridge:** implement native mapping, script engine integration, streaming, and session hooks only against a documented host ABI.
6. **UI and packaging:** implement mobile NUI replacement, touch UI, signing, and packaging after the host contract and core build are proven.

## Next engineering artifact

Before changing the game integration, add a platform boundary proposal with explicit interfaces for:
- `IGameHost`: host lifecycle, build/ABI identity, game-ready notifications.
- `INativeInvoker`: native hash mapping, type metadata, invocation and error reporting.
- `IGameInput`: touch/controller state into game input.
- `IGameRenderer`: frame lifecycle and UI composition.
- `IPlatformFileSystem`: sandbox paths, VFS mounts, cache and atomic file operations.

These are proposed boundaries, not existing interfaces in the current repository. Existing Windows implementations should remain unchanged while an iOS implementation is developed separately.

## Audit limits

This report is limited to the named source files and component manifests on branch `dyza16-ios`. It does not establish that a GTA V iOS build exposes the required native interface, that a FiveM client can be loaded into it, or that any of these components compile or run on iOS. No IPA or working client has been produced.
