# RESOURCE-CACHE-BOOT-002 — Resource Cache Mount Activation Trace

Branch: `dyza16-ios`  
Status: source-audited; call-site closure remains incomplete; no build or runtime test.

## Confirmed activation behavior

1. `CachedResourceMounter(manager, cachePath)` constructs a `ResourceCache` and immediately calls `MountResourceCacheDevice(m_resourceCache)`.
2. `MountResourceCacheDevice` is implemented in `ResourceCacheDevice.cpp`. Its `g_useNewRcd` flag is initialized to `true`, so the default path calls `MountResourceCacheDeviceV2`.
3. The V2 mount function registers two devices:
   - blocking device at `cache:/`
   - nonblocking device at `cache_nb:/`
4. The legacy branch, if the flag is changed to false, registers the legacy `ResourceCacheDevice` at the same two mount prefixes.
5. Both branches then call `MountKvpDevice()`.
6. `ResourceCacheDeviceV2.cpp` has a separate static `InitFunction` that initializes the `cl_rcdFailureBackoff` ConVar. This is not the mount call; the mount call is reached through construction of `CachedResourceMounter`.
7. Another `InitFunction` in `CachedResourceMounter.cpp` connects cache download/verification status events and attaches `ResourceCacheEntryList` to each initialized resource.

## What this proves—and what it does not

- **Proven from source:** V2 is the default implementation selected when `MountResourceCacheDevice` is called.
- **Proven from source:** the cache mount is a side effect of the two-argument `CachedResourceMounter` constructor.
- **Not proven:** which production component constructs that mounter, at what startup stage, or whether the call is reachable in every supported client launch mode.
- **Not proven:** that `vfs::Instance<Manager>` has been installed before this constructor executes. The VFS Manager is an abstract service and the audited client sources do not establish an Apple concrete instance.
- **Not proven:** that the current V2 implementation can compile on iOS. It includes Microsoft PPL/Agents/resumable APIs, Windows multimedia timing, GTA game-init and streaming interfaces.
- **Not proven:** that the default cache path resolves inside an app-owned sandbox. The constructor receives a path and uses `MakeRelativeCitPath` for the physical server-cache path; the host path policy must be specified by the iOS application.

## Important ordering constraint

The iOS port must not call the mounter constructor until all of the following are true:

1. The client VFS Manager has been constructed and installed in `Instance<vfs::Manager>`.
2. An app-container-backed writable Device is mounted for the cache path.
3. The cache directory and LevelDB environment can create, lock, rename, sync, enumerate and delete files under that mount.
4. The HTTP client, resource manager and required game-init services have valid target implementations or explicit substitutes.

Shutdown must reverse this dependency order: stop resource downloads and mounter users first, then destroy cache/index state, then unmount and destroy the VFS Manager.

## Follow-up needed to close the call graph

The repository search available for this audit did not return usable references for `CachedResourceMounter` constructor call sites on the selected branch. This is an indexing limitation, not evidence that there are no call sites. Before implementing startup integration, inspect the complete source tree/call graph with a branch-aware checkout or a source index that includes `dyza16-ios`, then record the exact owner and initialization order.

## Decision

The active cache-device selection is now identified (V2 by default), but the production constructor call site and the client VFS Manager registration remain unproven. No source code or runtime behavior was changed.
