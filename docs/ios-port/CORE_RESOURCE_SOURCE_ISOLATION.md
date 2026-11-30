# CORE-002 — Resource Core Source Isolation Map

Branch: dyza16-ios  
Status: focused source review; proposed seams only. No code refactor or iOS compile has been performed.

## 1. Scope inspected

The review covered these files under code/components/citizen-resources-core:

- src/Resource.cpp
- src/ResourceManager.cpp
- src/ResourceDependencyLoader.cpp
- src/NormalizePath.cpp
- src/Component.cpp
- include/ResourceManagerImpl.h

This is a focused sample of the resource-core implementation, not a complete review of every source file or all code reached through StdInc.h.

## 2. Responsibilities visible in the source

| File | Current responsibility | Portability observation |
|---|---|---|
| Resource.cpp | Resource state transitions; metadata load; start/stop/run/destroy events; manager association | The inspected implementation uses C++ standard types, callbacks and framework events. No direct Win32 or GTA native call appears in this file. |
| ResourceManager.cpp | Resource registry; mounter selection by URI; asynchronous resource loading; provides lookup; reset/remove/tick; current-manager tracking | Uses std::recursive_mutex, thread_local, PPLX tasks and skyr URL parsing. No direct GTA native call appears in the inspected file. PPLX and framework dependencies remain platform concerns. |
| ResourceDependencyLoader.cpp | Reads dependency metadata; starts dependencies; tracks dependants; stops dependants when a dependency stops; handles reset | Uses framework event hooks, static maps and Resource Manager APIs. It is lifecycle orchestration, but global static state and recursive stop behavior deserve dedicated tests. |
| NormalizePath.cpp | Normalizes separators, dot segments, quoted paths and environment/build tokens | Mostly self-contained string processing. It deliberately recognizes Windows drive paths and several environment-token syntaxes; preserve behavior with tests rather than replacing it with a platform path API blindly. |
| ResourceManagerImpl.h | Declares resource maps, mounter list, mutexes, manager methods | Exposes PPLX task types in the manager API, so asynchronous abstraction is not fully separated from the concrete PPLX library. |
| Component.cpp | Component entry points; runs InitFunction and HookFunction registries | The component lifecycle invokes global hook registration. Whether those hooks are host/game-specific must be established by tracing registrations; this file alone does not establish an iOS-safe bootstrap. |

## 3. Candidate seams for a host-independent resource core

### A. Resource state machine

Keep the existing resource lifecycle semantics initially:

- Uninitialized → Stopped when metadata loads successfully.
- Stopped → Starting → Started when start callbacks succeed.
- Failed start returns to Stopped unless a callback has already moved it to Started.
- Started → Stopped when stop callbacks succeed.
- Destroy resets to Uninitialized and emits removal.

Do not rewrite the state machine during the first platform extraction. Add tests around the existing behavior first.

### B. Resource manager storage and mounters

Potential boundary:
- Resource registry and provides index.
- Mounter registration and URI scheme dispatch.
- Reset/remove ordering.
- Current-manager context.

Keep mounter-specific I/O outside the manager. The manager should coordinate resource lifecycle; a platform storage adapter should supply actual file/archive access.

### C. Dependency orchestration

Potential boundary:
- Resolve metadata dependency names.
- Check constraints.
- Start dependencies before dependants.
- Stop dependants when a dependency stops.
- Clear dependency indexes on reset.

The current implementation stores dependency relationships in static maps captured by event callbacks. A future refactor could make this state an owned manager-scoped service, but only after tests define the current behavior and reset semantics.

### D. Path normalization

Keep path normalization deterministic and independent of the device filesystem. Add tests for:
- / and backslash separators.
- Repeated separators and ./.
- Parent segments ../.
- Drive prefixes such as C:/.
- Quoted paths.
- Premake, Windows, Visual Studio and Unix variable tokens.
- Leading/trailing whitespace.

The current function normalizes syntax; it does not enforce sandbox containment. Sandbox/path-traversal validation belongs in the filesystem adapter and must happen after resolving the final virtual path.

## 4. Portability concerns that need explicit handling

1. **PPLX in public API:** ResourceManagerImpl::AddResource and AddResourceWithError expose pplx::task. This makes PPLX part of the resource manager contract rather than an internal implementation detail. Decide whether to keep PPLX and port its threading backend, or introduce a narrower async interface.
2. **Thread-local manager context:** g_currentManager is thread_local. Verify that the target compiler/runtime supports the required C++ thread-local semantics and that callbacks always execute on the expected manager context.
3. **Recursive mutexes:** manager methods use recursive mutexes and callbacks can re-enter manager operations. Preserve lock ordering and add deadlock/reentrancy tests before changing synchronization.
4. **Static dependency indexes:** dependency maps are static across manager instances in the inspected file. Test multiple managers, reset, removal, and repeated resource names; consider moving state to a manager-owned component if cross-manager coupling is unintended.
5. **URI parsing:** resource scheme dispatch uses skyr::make_url from cpp-url. Keep URI parsing separate from filesystem path normalization.
6. **Component hooks:** InitFunctionBase::RunAll and HookFunction::RunAll are global registries. Trace all registrations before using this component bootstrap in a mobile host.

## 5. Proposed test-first extraction plan

| Step | Work | Acceptance |
|---|---|---|
| CORE-002-A | Add tests for Resource state transitions | Start/stop/load/destroy success and failure paths match current behavior |
| CORE-002-B | Add tests for manager registry and provides lookup | Add/get/remove/reset and duplicate/provides behavior covered |
| CORE-002-C | Add dependency ordering tests | Dependency starts before dependant; failure blocks dependant; stop propagates; reset clears relationships |
| CORE-002-D | Add path normalization tests | All listed path/token cases pass on the host test target |
| CORE-002-E | Define narrow async and storage seams | Proposed interfaces documented without changing existing Windows implementation |
| CORE-002-F | Build a standalone resource-core test target | No GTA game components, renderer, input hooks or native invoker required by the test target |

## 6. Verification

- Source-audited: yes, for the six listed files.
- Unit tests added/run: no.
- Refactor performed: no.
- Compiled for iOS: no.
- Tested on iOS device: no.
- Verified inside GTA V: no.
