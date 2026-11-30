# NET-001 — net:base and net:packet Portability Audit

Branch: `dyza16-ios`  
Status: static source audit; no Apple SDK build or network test.

## Scope

- `code/components/net-base/component.json`
- `code/components/net-base/component.lua`
- `code/components/net-base/src/NetAddress.cpp`
- `code/components/net-base/src/NetAddress.Posix.cpp`
- `code/components/net-base/src/NetAddress.Win32.cpp`
- `code/components/net-base/src/NetInitialization.Posix.cpp`
- `code/components/net-base/src/NetInitialization.Win32.cpp`
- `code/components/net-packet/component.json`
- `code/components/net-packet/component.lua`
- `code/tools/build/init/platform_files.lua`

## Build source selection

The shared `platform_files.lua` excludes `*.Posix.cpp` on Windows and excludes `*.Win32.cpp` on all non-Windows systems. There is no iOS-specific selector in this rule. An iOS Premake target would therefore inherit the generic POSIX implementation unless a dedicated Apple filter is introduced.

This can be a useful starting point for POSIX socket code, but it is not evidence that every POSIX source or compile flag is supported by the iOS SDK.

## net:base findings

- The manifest depends on the unresolved bracketed token `fx[2]`; the resolver behavior is documented in `BUILD_DEPENDENCY_RESOLUTION_AUDIT.md`.
- The component build rule links `ws2_32` only under `system:windows`.
- `NetAddress.cpp` uses standard socket address structures, `getaddrinfo`, `freeaddrinfo`, `inet_pton`, and `inet_ntop` for IPv4/IPv6 address handling.
- `NetInitialization.Posix.cpp` has an empty `EnsureNetInitialized` because initialization is not needed on the POSIX target.
- `NetAddress.Posix.cpp::PeerAddress::LookupServiceRecord` is a stub that returns an empty optional. By contrast, the Windows implementation queries DNS SRV records using `DnsQuery`.

### iOS implication

Basic POSIX socket address parsing and resolution are plausible candidates for an Apple target, subject to an arm64 SDK compile and IPv4/IPv6 tests. However, the current generic POSIX implementation does not perform the SRV lookup used by the Windows path. This may affect FiveM server address resolution where the `_cfx._udp` service record is expected.

Do not silently treat a normal A/AAAA lookup as equivalent to SRV resolution. Decide whether the iOS client needs SRV support; if so, add an Apple-supported resolver implementation behind the existing `LookupServiceRecord` contract and test target/port extraction, empty records, multiple records, DNS failure, and cancellation.

## net:packet findings

- `net:packet` depends on `net:base` plus the same unresolved bracketed `fx[2]` token.
- Its component build rule adds link-time optimization only on Windows.
- The inspected component definition contains no iOS-specific platform source or compile configuration.
- Packet serialization/data structures are likely easier to reuse than game transport/session integration, but the full source set still needs target compile and endian/packing tests.

## Required tests

| ID | Test | Acceptance |
|---|---|---|
| NET-TEST-001 | IPv4 literal parse | Correct address and port |
| NET-TEST-002 | IPv6 literal parse | Bracketed/unbracketed inputs parse consistently |
| NET-TEST-003 | Hostname resolution | A/AAAA lookup works on an iOS device with network access |
| NET-TEST-004 | SRV lookup | Required `_cfx._udp` SRV record resolves target host and port, or the feature is explicitly unsupported |
| NET-TEST-005 | DNS failure | Timeout/failure propagates without stale address state |
| NET-TEST-006 | Packet serialization | Existing packet encode/decode tests pass on arm64 |
| NET-TEST-007 | IPv6-only network | Connection setup does not assume IPv4 availability |

## Current acceptance status

- Source selection behavior audited: yes.
- Generic POSIX address handling source-audited: yes.
- Apple target compile: not demonstrated.
- SRV lookup on iOS: not implemented/verified.
- IPv4/IPv6 device tests: not run.
- FiveM server handshake: not tested.
