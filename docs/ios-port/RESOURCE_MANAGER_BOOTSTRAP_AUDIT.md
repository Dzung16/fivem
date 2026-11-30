# RESOURCE-MANAGER-BOOT-003 — Cached Mounter Factory and Registration Contract

Branch: `dyza16-ios`  
Status: source-audited; external production call site not located; no build or runtime test.

## Confirmed from source

### ResourceManager lifecycle and mounter registration

- `ResourceManagerImpl` constructor invokes `OnInitializeInstance(this)`.
- `ResourceManagerImpl::AddMounter` appends a supplied `ResourceMounter` to its internal mounter list under `m_mountersMutex`.
- `GetMounterForUri` parses the URI, iterates that list, and selects the first mounter whose `HandlesScheme` matches the URI protocol without its trailing colon.
- `AddResourceWithError` uses the selected mounter to load a resource. If no registered mounter handles the URI, it returns the error `No mounter for resource URI.`
- The resource core does not instantiate or register `CachedResourceMounter` itself in the inspected `ResourceManager.cpp`.

### CachedResourceMounter factory

`fx::GetCachedResourceMounter(manager, cachePath)` stores mounters in a function-static `std::map` keyed only by `cachePath`. On a cache-path miss it constructs `CachedResourceMounter(manager, cachePath)`; that constructor creates `ResourceCache` and immediately mounts the cache devices.

Important consequences:

1. Calling the factory is not the same as registering the returned mounter. A caller must pass the returned object to `ResourceManager::AddMounter`.
2. The cache path is the sole factory key. If a later caller supplies a different manager with the same cache path, the existing mounter is returned and retains the manager pointer from its original construction.
3. The static map retains mounter references for process lifetime; no removal/manager-replacement path is visible in the inspected factory.
4. Factory construction has immediate side effects: LevelDB open, directory creation, VFS mount registration and KVP device mounting. Thus the VFS Manager and writable cache mount prerequisites must be ready before the factory is called.
5. The cached mounter handles the `global` URI scheme. It is selected only after it has been added to the relevant ResourceManager.

### Resource loading behavior

When `LoadResourceWithError` sees a resource entry named `resource.rpf`, it schedules packfile handling on the limited PPLX scheduler, makes the associated manager current, opens the packfile, mounts it under `resources:/<resource>/`, then calls `Resource::LoadFrom`. A successful load attaches an `OnRemove` callback that unmounts that resource root.

This means the port must preserve more than download/cache reads: it must preserve scheduler availability, manager-current context, packfile mounting, resource-load ordering and unmount-on-removal behavior—or explicitly replace each contract.

## Startup integration requirements for iOS

The safe ordering implied by these sources is:

1. Construct and install the concrete Apple VFS Manager.
2. Mount app-container-backed persistent/cache storage.
3. Initialize LevelDB and validate cache directory/locking/rename behavior.
4. Initialize HTTP transport and resource-manager dependencies.
5. Construct/get the cached mounter using the intended cache path.
6. Explicitly register that mounter with the correct ResourceManager using `AddMounter`.
7. Only then accept `global:` resource URIs.

Shutdown must stop resource loading and remove resources before releasing the mounter, cache database and VFS provider. The existing static factory cache complicates manager teardown/recreation and needs a deliberate lifecycle redesign for an embeddable iOS host.

## Unresolved evidence

The branch-aware file listing and direct file reads establish the factory and registration APIs, but the available GitHub code-search endpoint indexes the default branch and returned no usable call-site matches for `GetCachedResourceMounter` or `AddMounter` in this fork. Therefore this audit does **not** claim to know the production caller or its initialization order.

The next repository step is a branch-complete call-site search (local checkout/source index or Git tree blob scan), then documenting the exact caller and whether it registers the mounter before any resource URI is loaded.

## Acceptance tests

| ID | Test | Acceptance |
|---|---|---|
| RESOURCE-BOOT-001 | Mounter registration | `global:` URI resolves only after the cached mounter is registered |
| RESOURCE-BOOT-002 | Missing registration | Missing mounter returns the defined no-mounter error without null dereference |
| RESOURCE-BOOT-003 | Factory manager identity | Same cache path with a different manager is rejected or safely returns a manager-specific instance |
| RESOURCE-BOOT-004 | VFS-before-factory | Factory cannot run before a writable cache VFS mount and Manager are installed |
| RESOURCE-BOOT-005 | Load/remove lifecycle | Packfile mount is removed exactly once when resource is removed |
| RESOURCE-BOOT-006 | Scheduler context | Background resource load preserves manager-current context and propagates failures |
| RESOURCE-BOOT-007 | Shutdown | Active downloads/tasks complete or cancel before cache and VFS teardown |

## Decision

- Cached mounter factory identified: **yes**.
- Explicit registration API identified: **yes, `ResourceManager::AddMounter`**.
- Factory itself performs registration: **no**.
- Production caller and exact startup order proven: **no**.
- iOS lifecycle-safe factory/registration implemented: **no**.

No production source was changed.
