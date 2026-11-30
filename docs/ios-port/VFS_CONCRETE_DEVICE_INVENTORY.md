# VFS-001 — Concrete Device Inventory and POSIX Backend Assessment

Branch: `dyza16-ios`  
Status: source-audited from the listed implementations and manifests; no device tests or iOS build.

## Inventory

The recursive source tree contains these relevant concrete Device implementations:

| Implementation | Component | Purpose / observed coupling | iOS assessment |
|---|---|---|---|
| `LocalDevice` POSIX | `vfs-impl-server/src/PlatformDevice.Posix.cpp` | File-descriptor backed local filesystem using `open/read/write/pread/lseek/close/stat/fstat/opendir/readdir/rename/unlink/mkdir/rmdir/fsync/ftruncate`. | POSIX API overlap makes it a candidate reference, but it belongs to the server VFS implementation, is not proven linked into the GTA client, and has no app-container sandbox root. |
| `LocalDevice` Win32 | `vfs-impl-server/src/PlatformDevice.Win32.cpp` | Win32 HANDLE, CreateFile, ReadFile/WriteFile, FindFirstFile, FILETIME, reparse-point and file-ID handling. | Windows-only; do not include in iOS target. |
| `MemoryDevice` | `vfs-impl-server/src/MemoryDevice.cpp` | Read-only memory-backed handles parsed from a pointer/length URI; no directory enumeration or write support. | Useful for isolated read tests only; not persistent resource storage. |
| `StreamDevice` / `BulkStreamDevice` | `vfs-core/include/VFSStreamDevice.h` | Generic adapter exposing stream objects as Device handles; bulk variant forwards bulk stream methods. | Potentially reusable generic adapter; concrete stream implementations and concurrency semantics still need target validation. |
| `ResourceCacheDevice` | `citizen-resources-client` | Legacy resource downloader/cache VFS device; Win32 events and game init dependencies. | Direct iOS blockers identified in CORE_RESOURCE_CLIENT_AUDIT. |
| `ResourceCacheDeviceV2` | `citizen-resources-client` | Blocking/nonblocking cache mounts backed by async fetch and VFS streams; Microsoft Concurrency Runtime and game token access. | Direct iOS blockers identified in CORE_RESOURCE_CLIENT_AUDIT. |
| `ModVFSDevice` | `citizen-mod-loader-five` | Wraps a parent VFS Device and integrates RAGE packfiles, streaming, mod package state, game UI/console and GTA metadata. | GTA-specific; not a general-purpose sandbox filesystem. |
| `ResourceSurrogateDevice` | `gta-streaming-five` | Wraps RAGE `fiCustomDevice` and GTA streaming surrogate archive behavior. | GTA/RAGE-specific and uses Windows file APIs in the inspected implementation. |

The three RAGE device component families (`rage-device-five`, `rage-device-ny`, `rage-device-rdr3`) provide game-specific `fiDevice` wrappers. They are not substitutes for the platform-neutral VFS local filesystem Device.

## Client versus server VFS ownership

A follow-up read of `vfs-impl-server/src/Manager.cpp` and `rage-device-five/src/CitizenMount.Shared.cpp` clarifies an important boundary:

- `ManagerServer` constructs `LocalDevice` as its fallback device. Its `vfs::Manager` instance is registered under `#ifdef IS_FXSERVER`, so this is the server-side VFS manager, not proof of a client-side iOS filesystem backend.
- The GTA V client instead relies on `rage-device-five` integration. `CitizenMount.Shared.cpp` subscribes to RAGE `fiDevice::OnInitialMount`, builds game-relative mount points, uses `rage::fiDeviceRelative` and RAGE packfiles, and calls VFS `Mount` to attach selected devices.
- That client mount path includes Windows-specific shell/profile APIs (`ShlObj.h`, `SHGetKnownFolderPath`, `CreateDirectoryW`) and game-specific RAGE mount hooks. It does not provide a standalone Apple sandbox Device.
- `rage-device-five/src/fiDevice.cpp` resolves GTA device functions with version-specific byte-pattern hooks. This is part of the desktop game integration boundary, not a portable VFS manager.

**Consequence:** implementing only a POSIX local Device would not complete the client VFS port. A standalone Apple VFS manager/device can support isolated storage tests, but connecting it to FiveM resource loading still requires a supported host-game mount/lifecycle API. That host API has not been identified.

## POSIX LocalDevice findings

The POSIX backend is the closest existing implementation to an Apple filesystem adapter, but it is not ready to reuse as-is.

1. **Wrong component boundary:** the source is under `vfs-impl-server`. Its manifest depends on `fx[2]` and `vfs:core`; the inspected GTA client component manifests do not establish that this server component is part of the client runtime.
2. **No sandbox root:** methods accept raw path strings and pass them directly to POSIX filesystem calls. There is no canonical app-container root, traversal rejection, or symlink containment policy in this implementation.
3. **No-follow policy absent:** ordinary `open` calls do not set `O_NOFOLLOW`; path resolution is not anchored to a pre-opened root directory. A simple port into an iOS app would not prove that symlinks or path traversal remain inside the app container.
4. **Rename return value appears inverted:** `LocalDevice::RenameFile` returns `rename(from, to) != 0`. POSIX `rename` returns zero on success, so this expression reports failure as true and success as false. This is a source-level observation; no runtime test was run. Do not copy this implementation into a new adapter without correcting and testing the contract.
5. **Directory metadata is incomplete:** `FindFirst`/`FindNext` set `findData->length = 0` with a TODO to implement; `is_directory` uses `stat` for unknown/link dirent types.
6. **Hard-link extension:** `VFS_MAKE_HARDLINK` calls `realpath` on the source and `link` to the destination. It does not enforce that both paths stay within a designated app-owned root.
7. **Bulk write unsupported:** `WriteBulk` asserts as not implemented and returns -1. Bulk read is supported through `pread`.

## Recommended Apple adapter design

Do not simply compile `PlatformDevice.Posix.cpp` into the iOS app. Build a separate Apple Device with an explicit root-directory capability and path policy.

Required design properties:

- Hold an opened directory descriptor for the allowed app-container root.
- Resolve relative virtual paths under that root; reject absolute paths, `..` escapes, and invalid path components.
- Use descriptor-relative operations (for example, `openat`-style APIs) and a deliberate symlink policy; string-prefix checks and one-time `realpath` checks are insufficient against path races.
- Implement correct return semantics for rename, create, delete and metadata.
- Implement file and directory handle lifetimes, enumeration and file sizes; do not return placeholder lengths.
- Provide atomic cache writes using a temporary file plus a verified rename sequence where the storage contract requires it.
- Implement flush/sync semantics and lock files using a concurrency-safe mechanism suitable for the app's process model.
- Explicitly reject or document unsupported hard-link and bulk-write operations instead of inheriting silent stubs.

## First implementation slice: lexical sandbox path policy

A small, host-independent helper is now implemented at `code/components/vfs-core/include/SandboxPathPolicy.h`. It accepts a path already made relative to a VFS mount and:

- normalizes slash and backslash separators to `/`;
- collapses repeated/trailing separators;
- rejects absolute paths, Windows drive prefixes, dot/dot-dot components, colon-containing components, NUL and control characters;
- clears the output on rejection.

A standalone CMake test target lives in `code/tests/ios-portability/`, with a GitHub Actions workflow for Linux and macOS host compilers. The exact helper/test source was compiled locally with Clang 17 and CMake; all 14 cases passed.

The first implementation slice has now been extended with `SandboxDirectory.h`:

- `OpenFileBeneath` walks parent directories using directory file descriptors, `openat`, `O_DIRECTORY`, and `O_NOFOLLOW`, then opens the leaf with `O_NOFOLLOW`.
- `CreateDirectoriesBeneath` creates each path component relative to the opened root and reopens each component as a no-follow directory.
- `GetStatBeneath` reads metadata without following a final symlink; `RenameFileBeneath`, `RemoveFileBeneath`, and `RemoveDirectoryBeneath` operate through opened parent-directory descriptors.
- `OpenDirectoryIteratorBeneath` enumerates a directory through an opened descriptor, reports file metadata, and skips symlink entries.
- Tests cover create/read/write, metadata, rename, remove, enumeration, traversal rejection, intermediate directory symlinks, final file symlinks, and symlinked directory creation.
- The CMake host suite has two targets. Both passed locally on Linux with Clang 17: 2/2 CTest targets passed after the latest helper changes. Both test binaries also passed local AddressSanitizer and UndefinedBehaviorSanitizer runs. CI now includes matching Linux sanitizer steps plus Linux/macOS host builds.

**Limit:** this is lexical path validation only. It is not yet called by a production VFS Device and does not prevent symlink escapes or time-of-check/time-of-use races. The Apple Device still needs descriptor-relative operations and a no-follow policy. The GitHub Actions workflow has been added but its hosted run is not yet confirmed.

## Production VFS adapter implementation slice

A POSIX VFS Device implementation has now been added to the VFS Core component:

- Header: `code/components/vfs-core/include/SandboxVfsDevice.h`
- Implementation: `code/components/vfs-core/src/SandboxVfsDevice.Posix.cpp`
- Backing operations: `SandboxDirectory.h` and `SandboxPathPolicy.h`

The adapter accepts an already-open app-owned root directory descriptor, duplicates it with close-on-exec, validates it is a directory, and strips the mount prefix supplied by `Device::SetPathPrefix`. It implements VFS open/create/read/write/bulk I/O/seek/close, stat/length/time/attributes, directory enumeration, rename/remove/create-directory, flush/truncate, and file-ID extension handling using the descriptor-relative helpers. File opens use `O_NONBLOCK` while checking the opened inode type, then reject anything except regular files (or directories for directory opens); enumeration and metadata also reject special files.

It is intentionally not auto-mounted and does not discover the app container path. A future host bootstrap must obtain a trusted app-container directory descriptor and mount the Device under a chosen VFS prefix. It also does not implement hard-link extension support; that operation returns unsupported.

The standalone CMake suite now compiles the POSIX adapter against the VFS Device interface with a minimal test-only framework shim. The adapter test exercises mount-prefix translation, create/read/write/flush, metadata, file IDs, rename, enumeration, traversal rejection, symlink rejection, FIFO/special-file rejection, removal and directory cleanup. Local Linux/Clang 17 CMake run: 3/3 CTest targets passed in both Release and AddressSanitizer/UndefinedBehaviorSanitizer Debug builds. This remains a host test, not an iOS SDK build or GTA client mount test.

## Tests required before using the adapter

| ID | Test | Acceptance |
|---|---|---|
| VFS-TEST-001 | Root-relative read/write | Operations succeed only under the configured app-owned root |
| VFS-TEST-002 | Traversal rejection | `..`, absolute paths and encoded/normalized traversal cannot escape root |
| VFS-TEST-003 | Symlink escape | Symlinks targeting outside root are rejected for reads and writes |
| VFS-TEST-004 | Rename contract | Success returns true; failure returns false; source/destination semantics verified |
| VFS-TEST-005 | Enumeration | Correct names, directory flags and file lengths; clean end-of-enumeration |
| VFS-TEST-006 | Atomic replacement | Interrupted writes do not expose partially committed cache entries |
| VFS-TEST-007 | Concurrent cache access | Lock contention and simultaneous reads/writes preserve index consistency |
| VFS-TEST-008 | Bulk I/O | Read offsets and unsupported writes return documented results |
| VFS-TEST-009 | Handle lifecycle | Failed opens, close, enumeration cancellation and app background/termination do not leak handles |

## Current decision

- Existing POSIX implementation is a useful reference: yes.
- Existing POSIX implementation is already iOS sandbox-safe: no.
- Existing POSIX implementation is confirmed in GTA client target: no.
- A new Apple sandbox Device has been implemented: no.
- Rename and traversal tests have been run: no.
- iOS build/device verification: no.

No production source was changed by this inventory.
