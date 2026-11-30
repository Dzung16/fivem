# CLIENT-BOOTSTRAP-001 — POSIX Component Loading Is Not an iOS Client Port

Branch: `dyza16-ios`  
Status: source-audited; no compilation or device execution.

## Scope

Inspected:
- `code/client/citicore/ComponentLoader.cpp`
- `code/client/citicore/ComponentLoader.Posix.cpp`
- `code/client/citicore/DllGameComponent.Posix.cpp`
- `code/components/citizen-resources-client/component.json` and `src/Component.cpp`
- `code/components/vfs-core/include/VFSManager.h`
- `code/components/vfs-impl-server/include/Manager.h`

## Findings

### POSIX component loading exists only as a narrow shared-library loader

`ComponentLoader.Posix.cpp` contains only includes; it defines no POSIX-specific loader behavior. The generic loader chooses `lib%s.so` for every non-Windows platform and constructs a dependency graph from `components.json`. `DllGameComponent.Posix.cpp` uses `dlopen`/ `dlsym` and reads JSON manifests.

This is evidence of a POSIX shared-library path, not evidence of an iOS app bootstrap. In particular, the code does not establish an iOS bundle/framework loading strategy, signed embedded component discovery, or an app-container data path.

### The generic client loader still contains Windows-only assumptions

In `ComponentLoader.cpp`, the Windows-only block is guarded around module-name discovery and some filtering, but a later non-server `adhesive` branch calls Windows APIs such as `GetModuleHandleW`, `MessageBoxW`, and uses Windows process state. That branch is not enclosed in an explicit `_WIN32` guard in the inspected source. The component-loader translation unit therefore needs a complete non-Windows compile audit; the presence of a POSIX companion file alone is not sufficient.

The loader also reads a runtime `components.json`, converts component names to shared-library names, and calls `dlopen`. For iOS, this must be reconciled with the actual app packaging/signing model rather than assuming arbitrary dynamic libraries can be loaded from writable paths.

### Resource client component export is Windows-decorated

`citizen-resources-client/src/Component.cpp` declares its factory as `extern "C" __declspec(dllexport)`. That is a Windows export annotation in a component expected to be loaded by the generic component loader. No Apple export macro or iOS-specific factory definition is visible in this file. It must be normalized to the repository's cross-platform export convention (or a target-specific macro) before claiming a non-Windows resource-client build.

### VFS Manager is an abstract runtime service, not a default instance

`VFSManager.h` declares `Manager` as an abstract interface and declares a global `Instance<vfs::Manager>`. `vfs-core/src/VFSManager.cpp` forwards to that instance; it does not create one. The inspected server implementation installs `ManagerServer` only under `IS_FXSERVER`. The GTA/RAGE adapter is not a generic sandbox-root provider.

Therefore, any client path that calls `vfs::GetDevice` or `vfs::OpenRead` requires a concrete client Manager to be constructed and installed before use. No such iOS client manager is established by the inspected files.

## Required work before client bootstrap implementation

1. Define a platform export macro for component factories and replace direct `__declspec(dllexport)` in non-Windows component entry points.
2. Audit all non-Windows compilation paths in `ComponentLoader.cpp`; move platform-specific code behind explicit platform abstractions.
3. Decide the iOS packaging model for components: statically linked components or signed embedded frameworks. Do not assume arbitrary runtime `dlopen` from writable locations.
4. Add a client bootstrap that constructs the Apple VFS Manager and mounts app-owned storage before resource-client initialization.
5. Add startup-order tests proving the manager exists before ResourceCache and is destroyed only after dependent components shut down.
6. Build an iOS target to validate symbols, export visibility, deployment target, signing, and linker behavior.

## Acceptance tests

| ID | Test | Acceptance |
|---|---|---|
| CLIENT-BOOT-001 | Component factory export | Every selected component factory is exported and discoverable on target ABI |
| CLIENT-BOOT-002 | Component discovery | Selected components are packaged and discovered using the signed app bundle model |
| CLIENT-BOOT-003 | Platform compile | Generic loader has no unguarded Windows symbol dependency on Apple |
| CLIENT-BOOT-004 | VFS startup order | Apple Manager and cache mounts exist before any resource-client init function |
| CLIENT-BOOT-005 | Shutdown order | Resource/cache users stop before Manager and device teardown |

## Decision

- POSIX component loader proves iOS support: **no**.
- Current resource-client factory is demonstrably Apple-exportable: **no**.
- Current GTA client has a proven concrete VFS Manager registration: **no**.
- iOS client bootstrap is implemented or built: **no**.

No production source was changed in this audit.
