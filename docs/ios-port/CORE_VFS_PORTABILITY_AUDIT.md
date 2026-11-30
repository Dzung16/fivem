# CORE-003 — VFS Core Contract and iOS Portability Audit

Branch: dyza16-ios  
Status: source-audited from selected VFS interfaces/implementations and vendor rules; no iOS build or filesystem test has been performed.

## 1. Scope inspected

- code/components/vfs-core/include/VFSDevice.h
- code/components/vfs-core/include/VFSManager.h
- code/components/vfs-core/include/VFSStream.h
- code/components/vfs-core/include/RelativeDevice.h
- code/components/vfs-core/include/VFSZipFile.h
- code/components/vfs-core/src/VFSManager.cpp
- code/components/vfs-core/src/VFSDevice.cpp
- code/components/vfs-core/src/RelativeDevice.cpp
- code/components/vfs-core/src/VFSStream.cpp
- code/components/vfs-core/src/VFSZipFile.cpp
- code/components/vfs-core/include/VFSWin32.h
- code/components/vfs-core/src/VFSBits.Win32.cpp

## 2. Existing VFS abstraction

The inspected API is device-oriented:

- Manager selects a mounted Device for a path.
- Device exposes open/create/read/write/seek/close, bulk I/O, directory operations, rename/remove, metadata, enumeration and extension-control methods.
- Stream owns a Device reference and handle, forwarding read/write/seek/length/flush and closing the handle on destruction.
- RelativeDevice translates a prefixed path and forwards operations to another Device.
- ZipFile adapts minizip archive access to a VFS Device.

This is a useful platform seam: the resource system can keep using VFS paths and streams while a separately implemented Device supplies storage. However, the inspected files do not establish that a complete iOS local-filesystem Device already exists.

## 3. Source findings

| Source | Finding | iOS implication |
|---|---|---|
| VFSManager.cpp | OpenRead/OpenWrite/Create/Remove/Rename resolve a Device through Manager::GetDevice and forward the operation. GetNativeDevice currently returns nullptr in this implementation. | Manager is mostly device-dispatch logic; native-handle interop is not implemented here. |
| VFSDevice.cpp | Base Device methods default to INVALID_DEVICE_HANDLE, false, or zero; concrete devices must implement the required operations. | An iOS filesystem adapter must explicitly implement the required methods; inheriting the base class is not enough. |
| RelativeDevice.cpp | Forwards most operations to an underlying Device after TranslatePath; also forwards hard-link extension control after rewriting its target path. | Reusable wrapper concept, but path translation and sandbox containment need tests. |
| VFSStream.cpp | Stream wraps a Device and handle; destructor calls Close; read/write/seek/flush delegate to Device. | Platform-neutral stream wrapper candidate. Handle ownership and error semantics need tests. |
| VFSZipFile.cpp | Implements a minizip-backed archive Device using VFS bulk/non-bulk handles. The archive open path is read-only; write returns MZ_STREAM_ERROR; bulk operations on ZipFile are unsupported. | Existing archive reader may be reusable after target builds, but this code is not a general writable archive filesystem. |
| VFSWin32.h / VFSBits.Win32.cpp | COM IStream bridge is guarded by _WIN32 and uses WRL/COM. | Windows-only bridge is cleanly isolated at the header/source boundary; do not include it in an iOS target. |

## 4. Important design constraints

### Device boundary

Implement a dedicated Apple sandbox Device behind the existing VFS Device contract, only after tracing the current concrete filesystem Device implementations and mount registration. The adapter should:
- map virtual paths to an app-owned container root;
- reject traversal outside the allowed root after canonicalization;
- implement atomic replacement/write semantics where required by callers;
- define directory enumeration, modification-time and rename behavior;
- document unsupported operations such as hard links or bulk reads;
- avoid exposing raw native file descriptors outside the adapter unless a caller explicitly needs a documented handle contract.

### Path safety

The selected VFS files do not show a complete sandbox-containment check. RelativeDevice translates paths but does not, by itself, prove that a resolved path remains inside a sandbox root. Add canonicalization and containment tests at the filesystem boundary. Do not rely only on string-prefix checks.

### Archive support

The minizip adapter reads archives through the VFS Device API. Confirm that the selected Apple Device implements the bulk and non-bulk read operations required by ZipFile. Test archives stored inside the app container, nested archive paths, malformed archives, short reads, and failed handle cleanup.

### Windows-specific bridge

The COM IStream wrapper is Windows-only. Keep it out of the shared VFS interface and do not substitute an Objective-C/Metal concept for it. If another iOS subsystem needs a stream bridge, define a separate adapter around the actual consumer's supported API.

## 5. Dependency implications

The VFS component manifest declares:
- fx[2]
- vendor:minizip
- vendor:zlib

Its component build rule also adds Botan include paths and links Botan, although Botan is not listed in the inspected VFS component.json. Resolve this manifest/build-graph mismatch before producing a standalone VFS target.

The inspected minizip rule compiles common sources and adds Win32-specific OS/stream files only for Windows. Its actual Apple behavior remains unverified. The inspected Botan vendor rule has Windows and Linux source-selection branches but no explicit Apple source branch, and includes non-Windows SSE compiler flags. This is a significant iOS/ARM64 build blocker until corrected or replaced.

## 5A. Concrete Device inventory follow-up

The follow-up inventory is committed in `VFS_CONCRETE_DEVICE_INVENTORY.md`. It identifies the existing POSIX `LocalDevice` under `vfs-impl-server`, not a proven GTA client implementation. It is not sandbox-safe as written: it forwards caller paths directly to POSIX APIs, has no app-container root policy, and does not enforce symlink containment.

The inventory also found a likely inverted return expression in POSIX `LocalDevice::RenameFile` (`rename(...) != 0`), incomplete directory entry lengths, and unsupported bulk writes. These are static source findings, not runtime-confirmed defects. A dedicated Apple adapter should be designed and tested rather than copying this implementation wholesale.

## 5A. Client/server VFS ownership clarification

The concrete inventory now confirms that the POSIX `LocalDevice` belongs to `vfs-impl-server` and is installed as the fallback of `ManagerServer` only under `IS_FXSERVER`. It is not the GTA V client VFS backend.

The inspected GTA V client mount path is in `rage-device-five/src/CitizenMount.Shared.cpp`: it hooks RAGE initial mounts, constructs game-relative paths, uses RAGE `fiDeviceRelative` and packfiles, and mounts selected devices into VFS. It also relies on Windows shell/profile APIs and game-specific RAGE integration. See `VFS_CONCRETE_DEVICE_INVENTORY.md`.

Therefore an Apple sandbox Device by itself would only solve isolated storage. The actual client VFS mount/lifecycle bridge remains blocked on a supported GTA host interface.

## 6. Proposed VFS port plan

| ID | Work | Acceptance |
|---|---|---|
| VFS-001 | Inventory concrete Device implementations and mount registration | Every production Device and its owner/component identified |
| VFS-002 | Trace VFS callers for required operations | Required Device method set documented, including bulk I/O and extension controls |
| VFS-003 | Define app-container root and virtual path policy | Canonical path containment tests pass; traversal and symlink cases covered |
| VFS-004 | Implement Apple sandbox Device behind Device API | Read/write/create/rename/remove/enumeration/metadata tests pass on target |
| VFS-005 | Verify minizip/zlib target build | Archive open/list/read tests pass on iOS target |
| VFS-006 | Resolve Botan linkage and target build | Explicit dependency edge and successful Apple target link, or approved replacement |
| VFS-007 | Build standalone VFS test target | No Win32 COM bridge, GTA game Device, or game-native hook required |

## 7. Verification

- Source-audited: yes, for the selected files listed above.
- Concrete iOS Device exists: not established.
- Sandbox containment verified: no.
- Archive tests run: no.
- Compiled for iOS: no.
- Tested on iOS device: no.
- Verified inside GTA V: no.
