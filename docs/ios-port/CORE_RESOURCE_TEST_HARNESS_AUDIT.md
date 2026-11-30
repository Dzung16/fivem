# CORE-005 — Host-Independent Test Harness Audit

Branch: `dyza16-ios`  
Status: source-audited test infrastructure and test seams; no tests added or executed.

## Scope inspected

- `code/tests/premake5.lua`
- `code/tests/client/TestsMain.cpp`
- `code/tests/shared/ResourceManagerInstance.h`
- `code/tests/shared/ResourceManagerInstance.cpp`
- `code/tests/shared/TestComponents.cpp`
- `code/tests/shared/TestNetBuffer.cpp`
- `code/components/citizen-resources-gta/src/ResourcesTest.cpp`
- `code/components/citizen-resources-core/component.json` and `component.lua`

## Existing test infrastructure

The repository has a Catch2-based `CitiTest` ConsoleApp in `code/tests/premake5.lua`. It links the shared library and includes `vendor:catch2`, Lua, scripting components and networking dependencies.

The test project is not currently a clean, host-independent Resource Core target:

- The non-server branch links Windows libraries such as `dbghelp`, `psapi`, `comctl32`, `wininet`, `winhttp`, and `crypt32`, and includes Windows-specific client source files.
- The server branch avoids those client libraries but adds server implementation dependencies; it is not a minimal Resource Core-only target.
- `TestsMain.cpp` initializes a component loader with VFS, resource core, scripting, GTA scripting, game-specific RAGE components, and network components. This is broader than the pure resource lifecycle layer.

The shared Catch2 tests prove that the project already uses unit-test style tests for serialization and networking primitives, but they do not establish Resource Core lifecycle coverage.

## Resource manager test double limitation

`TestResourceManager` in `ResourceManagerInstance.h` is a minimal stub. Methods including AddResource, AddResourceWithError, GetMounterForUri, GetResource, ForAllResources, ResetResources, AddMounter, RemoveResource, and CreateResource return empty values or do nothing. `MakeCurrent` is empty; `Tick` only calls `OnTick`; monitor state is hardcoded false.

This fixture can support narrow event/tick tests, but it cannot validate real resource registration, mounter dispatch, dependency ordering, removal, provides, or async load failure. Do not count its existence as Resource Core test coverage.

## GTA resource test limitation

`citizen-resources-gta/src/ResourcesTest.cpp` is tied to game integration. It includes RAGE `fiDevice`, CachedResourceMounter, GameInit, streaming interfaces, GlobalEvents, VFS, and GTA streaming collection functions. Its event wiring uses game-specific streaming tags and game shutdown lifecycle events.

It is not suitable as the first standalone iOS Resource Core test target. Keep game-native tests in a separate integration suite.

## Proposed test architecture

Add a separate test project (or a narrowly configured test target) that links only the platform-neutral resource-core sources and their proven dependencies. It must not link `citizen-resources-gta`, GTA/RAGE native hooks, Win32 launcher libraries, CEF, or game streaming systems.

Use injected test doubles for the platform services actually required by the selected core sources:

- A deterministic task executor/scheduler with controllable completion.
- An in-memory or temporary-root VFS Device with explicit failure injection.
- A test ResourceMounter that records URI dispatch and load results.
- An event recorder for lifecycle and dependency notifications.
- A test ResourceManager implementation that owns resources and implements the methods under test rather than returning empty values.

Do not refactor production code solely to satisfy tests until the existing constructor and event-registration paths are traced. First identify the smallest interfaces that can be injected without changing runtime behavior.

## Minimum acceptance matrix

| ID | Test | Required assertion |
|---|---|---|
| CORE-TEST-001 | Resource lifecycle happy path | Initialize -> start -> stop -> destroy transitions and event order match current semantics |
| CORE-TEST-002 | Invalid lifecycle transition | Repeated/invalid start-stop calls do not corrupt state or emit duplicate events |
| CORE-TEST-003 | Dependency start order | Dependencies start before dependants; ordering is deterministic |
| CORE-TEST-004 | Dependency failure | A failed dependency prevents dependant start and reports a stable error |
| CORE-TEST-005 | Dependency cycle | Cyclic dependency metadata is detected and does not deadlock or recurse indefinitely |
| CORE-TEST-006 | Resource manager registry | Add/get/remove/reset behavior and provides lookup are verified |
| CORE-TEST-007 | Mounter URI dispatch | Correct scheme selects the expected mounter; malformed/unsupported URI fails cleanly |
| CORE-TEST-008 | Event dispatch and tick | Queued callbacks run on the expected tick boundary and are not lost on reset |
| CORE-TEST-009 | VFS path containment | Traversal and symlink escape attempts are rejected by the sandbox Device |
| CORE-TEST-010 | Storage failure injection | Open/write/rename/enumeration/lock failures propagate without leaving partial cache state |
| CORE-TEST-011 | Async cancellation | Stop/remove while a load is pending does not access destroyed manager/resource state |
| CORE-TEST-012 | Cache integrity | Downloaded cache object is hash-verified; corrupted cache entry is rejected and recovery behavior is deterministic |

## Build and verification gates

1. First create a host-independent target on an existing supported development host; record the exact compiler/SDK and command.
2. Run the suite with deterministic scheduling and no game process.
3. Keep the existing Windows client and server test targets unchanged.
4. Add an Apple/arm64 test target only after the relevant dependency closure is resolved; run it on simulator only if the dependency/ABI policy supports simulator, and separately on a real device.
5. Report host tests, iOS simulator tests, iOS device tests, and GTA V integration tests as separate evidence classes.

## First standalone portability test target

A separate CMake target now exists at `code/tests/ios-portability`. It deliberately does not claim to test Resource Core; it tests the first reusable storage-security primitives in isolation:

- lexical VFS-relative path normalization;
- descriptor-relative open/create and directory creation;
- no-follow handling for intermediate and final symlinks;
- metadata, rename, remove and directory enumeration.

The two CTest targets passed locally on Linux with Clang 17. A GitHub Actions workflow was added for Linux and macOS host compilers. These are host tests only; no Apple SDK or iOS device test has been run.

## Current acceptance status

- Catch2 infrastructure exists: yes.
- Existing ResourceManager test double is sufficient for core behavior: no.
- Dedicated host-independent Resource Core target exists: not identified.
- Resource lifecycle/dependency test coverage established: no.
- iOS test target or test run: no.
- GTA V integration tests run: no.

No production code or existing test target was modified by this audit.
