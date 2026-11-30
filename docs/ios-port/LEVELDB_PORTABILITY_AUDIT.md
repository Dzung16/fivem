# DEP-003 — LevelDB iOS Portability Audit

Branch: `dyza16-ios`  
Status: source-audited build integration only; no LevelDB compile or database test.

## Scope

- `code/vendor/leveldb.lua`
- `code/components/citizen-resources-client/component.json`
- `code/components/citizen-resources-client/src/ResourceCache.cpp`
- `code/components/citizen-resources-client/src/LevelDBVFSEnvironment.cpp`
- Git tree entry for `vendor/leveldb`

## Vendor/build facts

The repository tracks `vendor/leveldb` as a Git submodule at commit `9c3d47cec6dd57bfc7b1510b1444e1f80159cdd8`.

The checked-in `code/vendor/leveldb.lua` vendor build script:

- Adds `../vendor/leveldb/include/` and links `shlwapi`.
- Defines `LEVELDB_PLATFORM_WINDOWS`.
- Adds the Windows port include directory `port/win/`.
- Compiles `port/port_win.cc`, `port/port_win_sse.cc`, and `util/env_win.cc`.
- Does not provide a POSIX, Apple, or iOS source-selection branch in the inspected file.

This is a direct build-configuration blocker for iOS. The fact that LevelDB has portable upstream versions or that a VFS-backed Env exists in this repository does not change the vendor target's explicit Windows platform configuration.

## Resource Client usage

`ResourceCache` uses LevelDB for the persistent cache index:

- Opens `<cachePath>/db/` with `leveldb::DB::Open`.
- Configures a custom `VFSEnvironment` through `options.env`.
- Uses `Put` to store hash and URL index entries and `Get` to retrieve them.
- Attempts `RepairDB` after corruption/I/O errors and may `DestroyDB` before reopening.

The custom VFS environment adapts LevelDB file operations to the VFS Device contract. It does not replace LevelDB's own platform port, threading, synchronization, atomic, and environment implementation.

## Required port decision

Choose one path only after pinning the exact submodule revision and inspecting its source/license:

1. **Port the pinned LevelDB revision:** add an explicit Apple/arm64 platform implementation and select the correct POSIX/Apple source set, synchronization primitives, compiler flags, and platform defines. Do not define `LEVELDB_PLATFORM_WINDOWS` for iOS.
2. **Use a maintained Apple-compatible LevelDB build:** pin its exact version/revision, document any API/ABI differences, and make the build reproducible from this repository.
3. **Replace the cache index backend:** only if the replacement preserves required semantics for key/value durability, atomic writes, concurrent access, corruption recovery, and VFS storage. This is a larger compatibility decision, not a drop-in assumption.

Do not mix platform sources from a different LevelDB revision without checking the pinned submodule API and ABI.

## Required tests

| ID | Test | Acceptance |
|---|---|---|
| LEVELDB-TEST-001 | Build/link | Static library compiles for exact iOS device arm64 target and links into a minimal test executable |
| LEVELDB-TEST-002 | Open/create/reopen | Database persists values across close/reopen |
| LEVELDB-TEST-003 | Concurrent reads/writes | Concurrent access is race-free and data remains consistent |
| LEVELDB-TEST-004 | VFS Env contract | Sequential/random/writable file, logger, list, delete, mkdir, size and rename operations work |
| LEVELDB-TEST-005 | Lock semantics | Production lock path prevents conflicting database opens as intended |
| LEVELDB-TEST-006 | Crash/interrupted write | Reopen/recovery behavior is deterministic after interrupted writes |
| LEVELDB-TEST-007 | Corruption recovery | Repair/reopen and fallback behavior do not destroy valid cache data unexpectedly |

## Current acceptance

- Vendor build script source-audited: yes.
- Apple source selection exists in the checked-in vendor script: no.
- Exact submodule source audited: no, submodule content not available through this repository-tree inspection.
- Compiled for iOS: no.
- Database tests on iOS: no.
- Used successfully by FiveM iOS: no.
