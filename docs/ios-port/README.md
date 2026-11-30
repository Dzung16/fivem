# FiveM iOS Port — Audit Index

Branch: `dyza16-ios`
Repository: `Dzung16/fivem`

## Current engineering state

- This branch is an audit and feasibility workstream, not a functioning iOS client.
- No iOS app target, IPA, successful Apple-target build, device launch, or GTA host integration has been verified.
- The main blocker is the host contract: the current FiveM GTA V code expects desktop GTA internals, while public Five Star Port material describes a separate ARM64/Metal engine and does not expose a supported FiveM extension ABI.
- Phase 0 decision: BLOCKED until a documented and permitted host API or controlled host build is available.

## Decision and planning

| Document | Purpose |
|---|---|
| [ADR-001_HOST_INTEGRATION.md](ADR-001_HOST_INTEGRATION.md) | Current decision not to implement a GTA host bridge without a verified host contract |
| [PHASE0_HOST_FEASIBILITY.md](PHASE0_HOST_FEASIBILITY.md) | Required host identity, ABI, lifecycle, render/input and permission evidence |
| [IMPLEMENTATION_BACKLOG.md](IMPLEMENTATION_BACKLOG.md) | Prioritized implementation tasks and acceptance evidence |
| [IOS_PLATFORM_ARCHITECTURE.md](IOS_PLATFORM_ARCHITECTURE.md) | Proposed platform interfaces; not implemented |

## Initial source audits

| Document | Scope |
|---|---|
| [PORT_AUDIT.md](PORT_AUDIT.md) | Initial repository and desktop platform assumptions |
| [COMPONENT_DEPENDENCY_AUDIT.md](COMPONENT_DEPENDENCY_AUDIT.md) | Component inventory and top-level dependency map |
| [BOOTSTRAP_RESOURCE_NATIVE_AUDIT.md](BOOTSTRAP_RESOURCE_NATIVE_AUDIT.md) | Bootstrap, resource lifecycle, native invocation and GTA session coupling |
| [RAGE_PLATFORM_BLOCKERS.md](RAGE_PLATFORM_BLOCKERS.md) | D3D11, Win32, Raw Input, x64 hooks and game integration blockers |
| [RUNTIME_NUI_NETWORK_AUDIT.md](RUNTIME_NUI_NETWORK_AUDIT.md) | Initial Mono, V8, CEF, curl, libuv, LevelDB and OpenSSL review |

## Resource Core and storage

| Document | Scope |
|---|---|
| [CORE_RESOURCE_DEPENDENCY_AUDIT.md](CORE_RESOURCE_DEPENDENCY_AUDIT.md) | Resource Core dependency closure and platform-specific vendor rules |
| [BUILD_DEPENDENCY_RESOLUTION_AUDIT.md](BUILD_DEPENDENCY_RESOLUTION_AUDIT.md) | Premake dependency resolver behavior and implicit build edges |
| [CORE_RESOURCE_SOURCE_ISOLATION.md](CORE_RESOURCE_SOURCE_ISOLATION.md) | Resource lifecycle and manager isolation seams |
| [CORE_RESOURCE_TEST_HARNESS_AUDIT.md](CORE_RESOURCE_TEST_HARNESS_AUDIT.md) | Existing test target gaps and proposed core test matrix |
| [CORE_VFS_PORTABILITY_AUDIT.md](CORE_VFS_PORTABILITY_AUDIT.md) | VFS Device/Stream contract and platform boundaries |
| [VFS_CONCRETE_DEVICE_INVENTORY.md](VFS_CONCRETE_DEVICE_INVENTORY.md) | Existing Device implementations and POSIX sandbox limitations |

## Resource Client and networking

| Document | Scope |
|---|---|
| [CORE_RESOURCE_CLIENT_AUDIT.md](CORE_RESOURCE_CLIENT_AUDIT.md) | Cache, resource downloads, LevelDB VFS environment and game coupling |
| [LEVELDB_PORTABILITY_AUDIT.md](LEVELDB_PORTABILITY_AUDIT.md) | Windows-only LevelDB vendor build integration |
| [NET_BASE_PORTABILITY_AUDIT.md](NET_BASE_PORTABILITY_AUDIT.md) | POSIX address resolution and missing SRV lookup |
| [NETWORK_STACK_PORTABILITY_AUDIT.md](NETWORK_STACK_PORTABILITY_AUDIT.md) | curl, libuv, TLS build gaps and disabled certificate verification |

## Script runtime and UI

| Document | Scope |
|---|---|
| [SCRIPT_RUNTIME_PORTABILITY_AUDIT.md](SCRIPT_RUNTIME_PORTABILITY_AUDIT.md) | Mono and V8 vendor build rules |
| [NUI_CEF_PORTABILITY_AUDIT.md](NUI_CEF_PORTABILITY_AUDIT.md) | Desktop CEF dependency and mobile UI host proposal |

## Evidence labels

- **Source-audited:** selected source/build files were inspected.
- **Compiled:** an actual build completed for the named target.
- **Tested on iOS:** tests ran on an iOS simulator/device and results were recorded.
- **Verified in GTA V:** the feature was exercised in the exact target game build.

Never promote a claim from one evidence class to another without a recorded result.