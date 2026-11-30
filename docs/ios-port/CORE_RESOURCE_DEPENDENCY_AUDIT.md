# CORE-001 — Resource Core Dependency Closure

Branch: `dyza16-ios`  
Status: source-audited from component manifests and vendor Premake rules; not compiled or tested for iOS.  
Scope: `citizen:resources:core` and the immediate dependency closure visible in the checked-in component/vendor definitions.

## 1. Direct dependency declaration

Source: `code/components/citizen-resources-core/component.json`

```json
{
  "name": "citizen:resources:core",
  "dependencies": [
    "fx[2]",
    "net:base",
    "net:packet",
    "vendor:cpp-url",
    "vendor:msgpack-c",
    "vendor:pplx",
    "vendor:tbb",
    "vendor:boost_system",
    "vfs:core"
  ]
}
```

Its `component.lua` additionally calls `add_dependencies {'vendor:eastl', 'net:base'}`. Therefore EASTL is also an explicit build dependency even though it is not listed in the JSON manifest.

## 2. Dependency map

```text
citizen:resources:core
├── fx[2]                         [bracketed optional token; skipped if no matching component]
├── net:base
│   └── fx[2]
│       └── Windows-only link: ws2_32
├── net:packet
│   └── net:base
│       └── fx[2]
├── vendor:cpp-url
│   └── range-v3 headers
├── vendor:msgpack-c
│   └── msgpack-c + msgpack-cpp sources/headers
├── vendor:pplx
│   ├── common pplx/threadpool sources
│   ├── Linux-only pplxlinux.cpp
│   └── Windows-only pplxwin.cpp
├── vendor:tbb
│   └── oneTBB/TBB source set
├── vendor:boost_system
│   └── boost-system error_code.cpp
├── vfs:core
│   ├── fx[2]
│   ├── vendor:minizip
│   │   └── vendor:zlib (dependency added by minizip include rule)
│   ├── vendor:zlib
│   └── links Botan; Botan source selection is in vendor:botan rules
└── vendor:eastl                    [added by component.lua]
    └── EABase headers
```

Notes:
- The diagram records dependencies declared by the inspected files, not every possible transitive dependency introduced by the global build system.
- The build resolver in `code/tools/build/components.lua` ignores an unmatched dependency token containing `[` rather than expanding it or failing. In the checked-in configuration inspected here, `fx[2]` is therefore not a concrete dependency edge and must not be counted as an audited framework closure.
- `vfs:core/component.lua` links `botan` and adds Botan include paths, but its JSON manifest does not declare `vendor:botan` directly. The actual Botan target/link relationship must be reconciled against the global Premake/build graph in a later pass.
- Minizip's `include()` rule adds either `vendor:zlib` or `vendor:zlib-crt`, depending on its argument. The ordinary VFS manifest also directly lists `vendor:zlib`.

## 3. iOS-relevant source findings

| Dependency | Checked-in build behavior | iOS assessment |
|---|---|---|
| `net:base` | `ws2_32` is linked only under Windows; generic POSIX source handles socket addresses, but `NetAddress.Posix.cpp` leaves SRV lookup as a stub. | Candidate POSIX socket code, but Apple compile and `_cfx._udp` SRV resolution remain unverified; see `NET_BASE_PORTABILITY_AUDIT.md`. |
| `net:packet` | Link-time optimization is enabled only for Windows. | No obvious iOS-specific setting in this component rule. Source/API portability remains unverified. |
| `cpp-url` | Compiles C++ sources; non-Windows branch injects `-include algorithm`. | The non-Windows branch is not an iOS target definition. Validate compiler compatibility and dependencies such as range-v3 on the selected Apple SDK. |
| `msgpack-c` | Generates two headers from CMake templates and compiles C/C++ sources. | Likely a candidate for a normal target build, but generated-header writes and endian assumptions need validation in a reproducible iOS build. |
| `pplx` | Common sources plus Linux-only `pplxlinux.cpp` or Windows-only `pplxwin.cpp`; no Apple-specific source selection. | **Unresolved platform gap.** Confirm whether common sources suffice or an Apple threading backend is required; do not silently treat an unselected platform file as supported. |
| `tbb` | All non-Windows targets receive `USE_PTHREAD` and compiler flags `-mrtm -mwaitpkg`. | **High-risk ARM64 blocker.** Those x86-specific flags are not an iOS/arm64 configuration and must be gated by actual CPU/compiler capability, not merely non-Windows. |
| `boost_system` | Compiles Boost.System `error_code.cpp`. | No explicit platform-specific source in this rule; target compile/link still required. |
| `eastl` | Compiles EASTL and uses EABase headers. | No explicit iOS branch; validate target compiler, atomics, alignment and allocator behavior. |
| `vfs:core` | Depends on minizip/zlib; component rule links Botan. | VFS is not just a portable interface: archive, compression, crypto and file backends must all build for the target. |
| `minizip` | Includes common sources; adds Windows OS/stream files only on Windows. | No Apple-specific OS/stream implementation is selected by this rule. Inspect the actual VFS call paths to determine whether the common implementation is sufficient. |
| `zlib` | Compiles generic C sources; defines `WIN32` only on Windows. | Promising portability candidate, but not yet built for iOS. |
| `botan` | Windows builds compile Botan source set; Linux builds compile `botan_sv/src/linux/*.cpp`; the inspected rule has no Apple source-selection branch. Non-Windows branch adds `-msse -msse2`. | **High-risk blocker.** The checked-in rule does not define an Apple target build; SSE flags are not an ARM64 iOS configuration. Also resolve why VFS links Botan without declaring it in its JSON dependencies. |
| `fx[2]` | Framework token referenced by resource core, net base, net packet and VFS. | **Not yet expanded.** This is a known gap in this audit, not evidence of portability. |

## 4. Findings and recommended actions

### Blockers to resolve before calling Resource Core iOS-buildable

1. **TBB compiler flags:** replace the broad non-Windows rule with architecture/capability-specific flags. ARM64 iOS must not receive x86 RTM/WAITPKG flags.
2. **Botan target:** define a real Apple/arm64 build configuration and correct CPU feature selection, or replace the dependency behind a crypto abstraction. Resolve the missing manifest edge from VFS to Botan.
3. **PPLX threading:** verify the supported Apple threading implementation. Add a dedicated Apple source/backend only if required by the actual PPLX version and target.
4. **Minizip OS I/O:** verify which OS/stream functions VFS calls. Add an Apple backend or use a supported generic file I/O implementation if the common sources do not cover those calls.
5. **Optional-token semantics:** do not count unmatched `fx[2]` as a resolved dependency. Audit the actual matched components and all additional dependencies injected by component.lua.
6. **Reproducible build proof:** build each candidate library for the exact iOS device ABI and SDK; a generic macOS/Linux build is not sufficient.

### Candidates to test early

- zlib
- MessagePack
- Boost.System
- EASTL/EABase
- cpp-url/range-v3

These are candidates based on the inspected source/build rules, not confirmed iOS-compatible binaries.

## 5. Next audit steps

1. Resolve the `fx[2]` framework dependency and identify any Win32/POSIX assumptions it imports.
2. Inspect VFS source call sites for Botan, minizip and zlib to define the minimum required API surface.
3. Inspect PPLX/TBB call sites inside Resource Core to decide whether these dependencies can be removed, replaced, or isolated behind a small scheduler/parallelism interface.
4. Produce a minimal standalone target containing only resource metadata/lifecycle code and unit tests, with no GTA natives or game process integration.
5. Only after the above, attempt an Apple target compile.

## 6. Verification labels

- **Source-audited:** yes, for the files named in this report.
- **Dependency closure complete:** no; global build-system edges and implicit component.lua edges remain to be reconciled.
- **Compiled for iOS:** no.
- **Tested on iOS device:** no.
- **Verified inside GTA V:** no.
