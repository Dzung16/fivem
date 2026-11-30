# VFS-002 — Client VFS Provider and Resource Cache Mount Boundary

Branch: `dyza16-ios`  
Status: source-audited from the listed manifests and implementation files; no build or runtime test.

## Findings

### 1. The POSIX local filesystem backend is not a client implementation

- `vfs-impl-server/component.json` declares only `fx[2]` and `vfs:core`.
- Its `component.lua` is empty. The POSIX `LocalDevice` implementation exists as `PlatformDevice.Posix.cpp` in this server component.
- `vfs-impl-rage/component.lua` explicitly includes `PlatformDevice.Win32.cpp` and `MemoryDevice.cpp` from the server component directory. It does not include `PlatformDevice.Posix.cpp`.
- `vfs-impl-rage` depends on `rage:device`; it is a RAGE/game bridge, not an Apple app-container filesystem provider.

Therefore, finding a POSIX implementation in the repository does not establish that a GTA client build registers or links a usable POSIX VFS device.

### 2. VFS core does not supply a concrete filesystem provider

`vfs-core/src/VFSManager.cpp` implements forwarding operations through `Instance<vfs::Manager>`. Its default `Manager::GetNativeDevice` returns null. The core component initializes component hooks but does not construct a concrete Manager in the inspected `Component.cpp`.

The server manager is installed only under `#ifdef IS_FXSERVER` in `vfs-impl-server/src/Manager.cpp`. Its fallback device is a `LocalDevice`, and it resolves mounts using host absolute paths. This is server behavior, not proof of client registration.

### 3. RAGE VFS is a bridge, not the sandbox root

`vfs-impl-rage/src/RageVFS.cpp` adapts between `vfs::Device` and GTA/RAGE `fiDevice`. It delegates operations to a Cfx VFS device or forwards to a RAGE device. It does not provide a standalone app-container root or a safe path-resolution policy.

The RAGE bridge has game-specific contracts (RAGE file handles, bulk reads, resource-version extensions, file attributes and directory enumeration). It should be treated as a separate adapter boundary after the generic Apple VFS provider exists.

### 4. Resource cache requires a registered writable VFS device

`ResourceCache::OpenDatabase` opens LevelDB at `<cachePath>/db/` using `GetVFSEnvironment()`. The cache constructor also creates `<cachePath>/unconfirmed/`. Cache insertion removes/renames files and writes LevelDB index entries. Consequently, a read-only in-memory device or a generic read adapter cannot satisfy the resource cache contract.

Legacy `ResourceCacheDevice` obtains its HTTP client from the component registry and resolves cached paths through `vfs::GetDevice`. V2 also resolves fetched local paths through VFS. Both therefore depend on a correctly installed writable cache filesystem and the resource/game runtime; neither provides that filesystem itself.

### 5. Resource cache source has additional correctness questions to test

In `ResourceCache::AddEntry`, the code obtains a device using `vfs::GetDevice(localFileName)`, then calls `RemoveFile(targetFileName)` and `RenameFile(localFileName, targetFileName)` on that same device. This assumes both paths belong to the same device and that the device accepts the target path in that namespace. The inspected code does not locally verify either assumption. The Apple adapter and cache tests must cover same-device moves and reject or explicitly handle cross-device paths.

The code also writes the file/index in separate operations. Tests should simulate interruption between file rename and LevelDB index writes and verify recovery/reconciliation behavior.

## Required next implementation boundary

Do not start by wiring the existing server `LocalDevice` into an iOS client. Define and test a client-owned VFS provider first:

1. A concrete Apple sandbox-root Device, with descriptor-relative path resolution and symlink/traversal policy as specified in `VFS_CONCRETE_DEVICE_INVENTORY.md`.
2. A client VFS Manager registration path that is initialized before resource cache construction and has explicit teardown.
3. Mount definitions for resource cache, app-owned persistent data, and any read-only bundled content; keep namespaces distinct.
4. A documented same-device rename contract, atomic replacement strategy, and LevelDB lock semantics.
5. A separate RAGE bridge integration only if the actual host exposes the required `fiDevice` extension boundary.

## Acceptance tests

| ID | Test | Acceptance |
|---|---|---|
| VFS-CLIENT-001 | Client manager registration | Client startup installs exactly one intended manager before any resource-cache call |
| VFS-CLIENT-002 | Manager lifecycle | Reinitialization/shutdown does not leave stale global manager or device references |
| VFS-CLIENT-003 | Cache mount write | Create/read/write/rename/delete work inside the cache root |
| VFS-CLIENT-004 | Cross-device rename | Cross-device move is rejected or handled by an explicit copy/commit path; never silently treated as atomic rename |
| VFS-CLIENT-005 | Cache crash recovery | Interrupted file/index updates recover without returning corrupt entries |
| VFS-CLIENT-006 | Sandbox isolation | Resource paths cannot read/write outside the app-owned root |
| VFS-CLIENT-007 | RAGE bridge boundary | If enabled, required bulk I/O, metadata and enumeration contracts pass against the target host |

## Decision

- Existing POSIX `LocalDevice` is a safe drop-in iOS client provider: **no**.
- Existing server Manager is proven registered in the GTA client: **no**.
- Existing RAGE VFS bridge is an Apple sandbox filesystem: **no**.
- Resource cache can operate without a registered writable VFS provider: **no**.
- Apple client VFS provider implemented or tested: **no**.

No production source was changed in this audit.
