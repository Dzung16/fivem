# Resource Client Portability Audit

Branch: `dyza16-ios`  
Status: static source audit only; no iOS compile, device test, or GTA V integration test.

## Scope inspected

- `code/components/citizen-resources-client/component.json`
- `code/components/citizen-resources-client/component.lua`
- `include/ResourceCache.h`
- `include/ResourceCacheDevice.h`
- `include/ResourceCacheDeviceV2.h`
- `src/CachedResourceMounter.cpp`
- `src/ResourceCache.cpp`
- `src/ResourceCacheDevice.cpp`
- `src/ResourceCacheDeviceV2.cpp`
- `src/LevelDBVFSEnvironment.cpp`
- `src/ExtDownloader.cpp`
- `code/components/http-client/component.json`

This is a targeted source pass, not a complete transitive dependency or call-site audit.

## Dependency closure visible in manifests

`citizen:resources:client` directly declares:

- `fx[2]`
- `citizen:resources:core`
- `http-client`
- `vendor:leveldb`
- `vendor:msgpack-c`
- `citizen:scripting:core`
- `vendor:websocketpp`
- `vendor:boost_system`
- `vendor:boost_program_options`
- `vendor:boost_random`
- `scripting`

Its `component.lua` adds `vendor:openssl_crypto`.

`http-client` declares `fx[2]`, `vfs:core`, `vendor:curl`, and `vendor:tbb`.

The manifest names are not proof that these libraries have an iOS-compatible build. The client closure also inherits the unresolved platform constraints already recorded for VFS, TBB, Boost, and `fx[2]`.

## Runtime responsibilities and portability findings

### 1. Resource download and cache path

`CachedResourceMounter.cpp` uses `skyr::make_url` to parse resource URIs, constructs resource objects from cached entries, opens downloaded `resource.rpf` files through `vfs::RagePackfile`, mounts them into VFS, and then calls `Resource::LoadFrom`. Download/status callbacks and a limited scheduler are also wired here.

The implementation depends on PPL/concurrency scheduling and game-facing streaming events (`StreamingEvents.h`, `ICoreGameInit.h`). It is not a standalone downloader that can be lifted into an iOS app without separating host/game callbacks and defining the resource-loading contract.

### 2. Persistent resource index

`ResourceCache` opens a LevelDB database below `<cachePath>/db/` and supplies a custom VFS-backed LevelDB environment. It repairs a corrupt or I/O-failing database, and on repair failure attempts to destroy and reopen it. Cache entries are stored under hash and URL keys; the cache uses MessagePack serialization and SHA-1 hashes.

The custom environment maps LevelDB file operations onto VFS Device methods. Its required operations include sequential and random reads, writable files, logger creation, existence checks, directory enumeration, file/directory deletion and creation, file size, rename, and lock/unlock. This means an iOS storage implementation must satisfy LevelDB's full operational contract, not merely expose a read/write file API.

### 3. Legacy cache device

`ResourceCacheDevice.h/.cpp` uses Win32 `HANDLE` event objects (`CreateEvent`, `CloseHandle`, `WaitForSingleObject`, `ResetEvent`, `SetEvent`) to coordinate asynchronous fetch state. The implementation also uses Windows multimedia timing (`timeGetTime`), `Sleep`, the game initialization singleton, HTTP client callbacks, and resource-cache VFS operations.

These are direct source-level portability blockers for an iOS target. Replaceable synchronization and timing abstractions should be introduced behind a narrow interface; game initialization and connection-token access must remain in a separate host adapter.

### 4. Cache Device V2

`ResourceCacheDeviceV2.cpp` is also coupled to Microsoft Concurrency Runtime facilities: `concurrency::task`, task completion events, agents/timers/calls, resumable support, and concurrent queues. It includes `mmsystem.h` and uses `timeGetTime` in its download path. The stream adapter itself is read-only (`CreateStream` returns empty); it fetches entries and then reads from the underlying VFS device.

Do not assume that changing the compiler target makes this runtime available on iOS. The scheduler/task model needs an explicit replacement or a proven supported Apple implementation before this component can be built.

### 5. LevelDB VFS environment has a Windows-specific seam

`LevelDBVFSEnvironment.cpp` implements most filesystem calls through VFS, which is a useful abstraction boundary. However, it includes `ErrorFormat.Win32.h`; its non-debug lock path creates a VFS file and reports failure using `GetLastError()` plus Win32 error formatting. The file lock implementation is therefore not yet platform-neutral. The debug path bypasses the actual lock, so a debug-only build would not validate production locking semantics.

The VFS mapping also inherits the unresolved need for a concrete sandbox-safe VFS Device with correct enumeration, rename, metadata, directory and locking behavior.

### 6. External downloader is not evidence of a working WebSocket client

`ExtDownloader.cpp` contains a WebSocket++/Asio JSON-RPC downloader implementation under `#if 0`. That code is excluded from compilation in this source file. Its presence and the manifest's WebSocket++ dependency do not establish an active WebSocket resource-download path. Confirm actual call sites and intended feature status before carrying this implementation into the iOS dependency plan.

## HTTP transport follow-up

Additional files inspected: `http-client/include/HttpClient.h`, `src/HttpClient.cpp`, `component.json`, and the component's test file.

### Event-loop and request model

The HTTP component uses libcurl's multi-socket API integrated with a libuv loop obtained from `net::UvLoopManager`. Socket readiness and curl timeout callbacks drive transfers; a TBB concurrent queue is used to move curl handles onto the loop. The public request options expose headers, response headers/code, progress and streaming callbacks, no-response timeout, weight, max file size, IPv4 selection, error-body/raw-body options, and redirect-following. Requests support GET, POST, custom methods, VFS file output, abort, completion callbacks, and a manual start/wait interface.

This is more than a simple curl wrapper: the iOS port must prove libuv loop lifecycle, callback thread affinity, cancellation, and safe shutdown. `HttpClient::~HttpClient()` is empty in the inspected implementation while construction enqueues loop setup work capturing `this`; the ownership and shutdown contract therefore needs explicit investigation before adapting it to an app lifecycle. The public `Wait()` helper polls `HasCompleted()` with `std::this_thread::yield()`, so it should not be used on a UI thread.

### Critical transport security finding

`SetupCURLHandle` explicitly sets both `CURLOPT_SSL_VERIFYPEER` and `CURLOPT_SSL_VERIFYHOST` to `0`. In this inspected implementation, HTTPS peer and hostname verification are disabled for requests using this shared setup path. This is a security issue independent of iOS portability: a port must not silently preserve this behavior. Before any network-enabled release, define and test certificate-chain and hostname verification using a trusted CA configuration / supported Apple trust integration, including failure tests for invalid certificates and hostnames. Do not treat a successful HTTPS request with verification disabled as a valid TLS test.

### Test status

`httpclient_tests.cpp` is entirely wrapped in `#if 0`; it does not provide active test coverage in this source configuration. No active test evidence was found in this file for certificate validation, redirect policy, abort races, callback threading, file writes, or shutdown.

### Cache device registration and host coupling

A follow-up read of the complete V2 source shows:

- `MountResourceCacheDeviceV2(cache)` mounts two devices: blocking `cache:/` and nonblocking `cache_nb:/`.
- The legacy `CachedResourceMounter` constructor calls `MountResourceCacheDevice(m_resourceCache)`; the complete implementation/call graph for that legacy mount helper still needs to be traced.
- V2 resolves each resource file through the global `fx::ResourceManager` instance, reads the `ResourceCacheEntryList` attached to the resource, and adds `X-CitizenFX-Token` from `ICoreGameInit` when present.
- V2 uses `HttpClient::DoFileGetRequest` to stream the response directly into a VFS Device, tracks active request handles by reference hash, supports priority updates, and awaits a Microsoft Concurrency Runtime task completion event.
- V2 also exposes VFS extension controls for Rage page flags, async read requests, last error, request weight, and cache debug information. These controls are part of the GTA resource-loading contract and cannot be replaced by a generic file downloader.

This confirms a useful split for future work: HTTP transfer and hash-verified cache storage can potentially be separated from game-specific resource metadata, connection-token retrieval, Rage page flags, and loader callbacks. The actual selection and activation of legacy versus V2 mounts remains an open call-site audit item.

## Portability classification

| Area | Source evidence | Current classification |
|---|---|---|
| Resource URI / entry-list logic | URI parsing, maps, entry metadata | Candidate for host-independent isolation; not yet tested |
| Packfile mounting and resource load | VFS RagePackfile + Resource::LoadFrom | Host/resource-runtime coupled |
| HTTP transport | http-client -> curl + TBB | Dependency port unproven; host callbacks also present |
| Cache index | LevelDB + MessagePack + SHA-1 | Potentially portable libraries, but VFS Env and target build unproven |
| Legacy async fetch | Win32 HANDLE events, Sleep, timeGetTime | Direct iOS blocker |
| V2 async fetch | Microsoft Concurrency Runtime, mmsystem.h | Direct iOS blocker |
| LevelDB locking | VFS file lock + Win32 error formatting | Requires platform abstraction and production lock test |
| WebSocket downloader | implementation wrapped in `#if 0` | Disabled code; not evidence of active feature |

## Active-path trace status

The public interfaces and selected implementations are now mapped, but the exact production construction/registration chain for `ResourceCacheDevice` versus `ResourceCacheDeviceV2` is **not yet established**. The repository code-search index returned no usable matches for these symbols in the linked fork, so no conclusion is made about which implementation is active in a specific game/client configuration. This is a required follow-up, not a reason to assume V2 replaced the legacy path.

The checked-in `code/tests/premake5.lua` and `code/tests/client/TestsMain.cpp` show a broad Catch2 client test executable, not a standalone Resource Client target. The non-server test project links Windows libraries and initializes GTA/RAGE scripting components. The resource-client test file inspected earlier is disabled under `#if 0`; therefore there is no demonstrated active test coverage for the iOS download/cache path.

## Recommended next steps

1. Trace all construction and registration call sites for `ResourceCacheDevice`, `ResourceCacheDeviceV2`, `CachedResourceMounter`, and `GetVFSEnvironment`; identify which device path is actually active in the target client configuration.
2. Trace the complete `HttpClient` API and curl/TLS implementation, including cancellation, progress callbacks, certificate validation, redirects, headers, and shutdown behavior.
3. Define platform-neutral interfaces for async event/wait, monotonic time, scheduler/task execution, and cache storage. Keep GTA connection-token/game-init calls outside those interfaces.
4. Build an isolated LevelDB+VFS test harness on a supported Apple target before selecting a replacement. Test open/reopen, recovery, concurrent access, lock contention, rename, directory listing, and interrupted writes.
5. Only after the target ABI and library versions are proven, decide whether to port the existing client device implementations or replace their async layer.
6. Keep game resource mounting blocked on the host feasibility gate. A portable cache downloader alone is not a working FiveM game client.

## Acceptance status

- Source-audited: selected Resource Client files and manifests listed above.
- Compiled: not demonstrated.
- Tested on iOS: not demonstrated.
- Verified in GTA V: not demonstrated.

No production code was changed in this audit. The Windows build graph must remain unchanged during future isolation work.
