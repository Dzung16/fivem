# iOS Port — Implementation Backlog

Branch: `dyza16-ios`  
Status: source-derived backlog; no implementation task is marked complete without a target build or test.

## Priority 0 — Close the host contract gate

| ID | Task | Evidence / acceptance |
|---|---|---|
| IOS-001 | Identify the exact GTA V iOS product and build | Product/version/build captured from the app's own About/version screen or vendor documentation |
| IOS-002 | Establish the runtime model | Verified whether the game is native/local, streamed, or hosted by a compatibility layer |
| IOS-003 | Verify the permitted extension boundary | Public/documented API or a separately controlled host build; no unsupported process injection |
| IOS-004 | Record target ABI and deployment baseline | Architecture, ABI, minimum iOS version and SDK confirmed from authoritative build metadata |
| IOS-005 | Verify render, input and lifecycle contracts | Documented host surface/render callback, input delivery and ready/pause/resume/shutdown callbacks |
| IOS-006 | Complete a host feasibility decision | GO / CONDITIONAL / NO-GO with evidence links; no bridge implementation before GO |

**Gate:** IOS-001 through IOS-006 are prerequisites for a real GTA V client bridge. A launcher screen or standalone build is not acceptance evidence.

## Priority 1 — Build an isolated, host-independent core

These tasks may proceed only as standalone engineering work while the host gate is blocked. They must not be described as a working GTA V client.

| ID | Task | Initial scope | Acceptance |
|---|---|---|---|
| CORE-001 | Map resource-core dependency closure | Trace `citizen:resources:core`, `vfs:core`, `net:base`, `net:packet`, EASTL, MessagePack, cpp-url, pplx, TBB and Boost dependencies | Initial dependency table and resolver semantics committed in `CORE_RESOURCE_DEPENDENCY_AUDIT.md` and `BUILD_DEPENDENCY_RESOLUTION_AUDIT.md`; full generated graph remains open |
| CORE-002 | Identify pure resource lifecycle code | Separate metadata, dependency ordering, start/stop state and event dispatch from game-native calls | Source map and proposed test seams committed in `CORE_RESOURCE_SOURCE_ISOLATION.md`; no production refactor or tests yet |
| CORE-003 | Audit VFS contract | Trace virtual paths, mounts, cache, atomic writes and sandbox assumptions | VFS contract audited; lexical path policy and descriptor-relative POSIX sandbox helpers implemented with host tests; integration as a production VFS Device and iOS validation remain open |
| CORE-004 | Audit resource-client boundary | Trace HTTP, WebSocket, LevelDB and scripting dependencies from `citizen-resources-client/component.json` | Initial source audit committed in `CORE_RESOURCE_CLIENT_AUDIT.md`; active device path and full HTTP call graph remain open |
| CORE-005 | Define host-independent tests | Resource start/stop, dependency failure/cycles, event delivery, path traversal rejection and storage errors | Test gaps documented; first lexical sandbox-path helper and 14-case CMake host test implemented and passed locally; full Resource Core/Device suite remains open |

## Priority 2 — Target-ABI dependency proof

Do not mark a dependency ported because headers exist or a non-Windows Premake branch is present.

| ID | Dependency | Required proof |
|---|---|---|
| DEP-001 | libuv | Built for the exact Apple target and linked by an iOS test target |
| DEP-002 | curl + TLS backend | Built for the exact target; HTTPS request test passes |
| DEP-003 | LevelDB | Apple-compatible port/environment layer; read/write/reopen test passes |
| DEP-004 | MessagePack / Boost / EASTL / TBB / pplx / cpp-url | Compile and link audit for the chosen ABI and deployment baseline |
| DEP-005 | Mono | Documented AOT/JIT execution mode and a minimal script-runtime test on target |
| DEP-006 | V8 | Target-ABI build, runtime data packaging and minimal script execution test |
| DEP-007 | NUI replacement | Selected supported UI host and lifecycle/input/clipboard/frame-delivery proof; do not assume desktop CEF works on iOS |

## Priority 3 — GTA adapter (blocked until host gate is GO)

| ID | Task | Required proof |
|---|---|---|
| GAME-001 | Host identity and lifecycle adapter | Exact game build identity plus ready/pause/resume/shutdown callbacks |
| GAME-002 | Native invocation adapter | Verified native mapping and one harmless, documented host call |
| GAME-003 | Filesystem adapter | Supported access to game/resource files without escaping app sandbox or bypassing protections |
| GAME-004 | Input adapter | Touch/controller event reaches the game through its documented API |
| GAME-005 | Renderer adapter | FiveM UI composes with the game's supported render surface/lifecycle |
| GAME-006 | Session/network integration | Test-server handshake and session lifecycle verified against the host game's supported model |

## Network dependency audit notes

- curl's non-Windows vendor rule links `/usr/lib/libcurl.so`; libuv downloads Linux `libuv.so`; OpenSSL's non-Windows vendor target is a dummy linked to system crypto. None is an iOS dependency build.
- HttpClient currently disables TLS peer and hostname verification in its shared curl setup. This must be corrected and tested before a network-enabled port.
- Details: `NETWORK_STACK_PORTABILITY_AUDIT.md` and `CORE_RESOURCE_CLIENT_AUDIT.md`.

## Runtime dependency audit notes

- Mono's generic non-Windows build rule points to Linux `/usr/include` and `/usr/lib` paths; no iOS runtime build is established.
- V8 12.4 vendor rules do not define an Apple arm64 library build; non-Windows link names alone are insufficient.
- Details and acceptance tests: `SCRIPT_RUNTIME_PORTABILITY_AUDIT.md`.

## UI runtime audit notes

- NUI Core currently links desktop CEF artifacts and uses MSVC delay-load directives; an iOS webview host and message bridge are not implemented. See `NUI_CEF_PORTABILITY_AUDIT.md`.

## Host integration decision

- `ADR-001_HOST_INTEGRATION.md` records the current decision: no GTA iOS host bridge/native invoker/renderer hook until a documented and permitted host API or controlled host build is verified.
- Public Five Star Port material describes a separate ARM64/Metal host and a discontinuation notice; Phase 0 remains BLOCKED. See `PHASE0_HOST_FEASIBILITY.md`.

## Current blockers

1. The source audit identifies desktop GTA V hooks, Win32/D3D11/Raw Input dependencies and x64 pattern scanning in the existing game integration.
2. Current Mono/V8/CEF/curl/libuv/LevelDB build rules do not establish a complete iOS target stack.
3. Public target-project material describes Five Star Port as a separate ARM64/Metal engine; no supported FiveM host extension API, render/input contract or ABI has been verified. Phase 0 remains BLOCKED.
4. No iOS build, device launch, game connection or native invocation has been verified.



### Dependency audit notes

- `DEP-003` is a confirmed source-level build blocker in the current vendor integration: `code/vendor/leveldb.lua` defines `LEVELDB_PLATFORM_WINDOWS`, links `shlwapi`, and compiles Windows port/environment sources. See `LEVELDB_PORTABILITY_AUDIT.md`.
- `NET-001` POSIX address handling is a candidate, but the current POSIX SRV lookup is a stub; see `NET_BASE_PORTABILITY_AUDIT.md`.

## Working rule

Keep the Windows build graph unchanged. Prefer small, independently testable seams. Every claim must be labelled as one of: **source-audited**, **compiled**, **tested on iOS**, or **verified in GTA V**. These labels are not interchangeable.
