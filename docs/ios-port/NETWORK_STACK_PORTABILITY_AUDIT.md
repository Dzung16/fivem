# DEP-001 / DEP-002 — HTTP, libuv, curl and TLS Portability Audit

Branch: dyza16-ios
Status: static build-rule/source audit; no iOS library build or network test.

## Scope
- code/vendor/curl.lua
- code/vendor/curl-crt.lua
- code/vendor/openssl_crypto.lua
- code/vendor/libuv.lua
- code/components/http-client/component.json
- code/components/http-client/component.lua
- code/components/http-client/src/HttpClient.cpp
- code/components/http-client/include/HttpClient.h

## Dependency and build facts

### curl
The checked-in curl-crt.lua rule builds curl source and bundled OpenSSL dependencies only for Windows. Its non-Windows branch links curl and adds the absolute Linux path /usr/lib/libcurl.so; the vendor project itself becomes a dummy static library.
The generic non-Windows rule is not an iOS build. It assumes a host-installed curl shared library and does not select an Apple SDK build, static archive, or Apple TLS backend.

### OpenSSL
The openssl_crypto.lua rule builds bundled OpenSSL source only on Windows. For non-Windows it links crypto and creates a dummy static target. It does not provide an iOS OpenSSL build or establish a supported Apple crypto provider.
The HTTP component also adds vendor:openssl_crypto through its component.lua; the actual target link behavior therefore needs to be validated against the generated project, not inferred from the dependency name.

### libuv
The libuv.lua vendor rule uses prebuilt libuv.lib/libuv.dll for Windows; downloads and links libuv.so as uv for every non-Windows target; and has no Apple/arm64 iOS branch.
This cannot be linked as-is into an iOS app. Build libuv from a pinned source revision with the Apple toolchain or use a verified arm64 iOS static build.

### HttpClient
The implementation uses libcurl multi-socket callbacks integrated with libuv poll handles and timers, with work dispatched through the CitizenFX UV loop manager and TBB concurrent queues. The existing API supports request headers, progress, streaming, response metadata, redirects, timeout, abort, file output to VFS, request weights, and completion callbacks.
This is a reusable high-level shape, but it depends on a working Apple build of curl, TLS, libuv, and the threading/task system. Its loop creation and shutdown behavior must be integrated with iOS app lifecycle. The inspected destructor is empty, and constructor loop setup is enqueued with a lambda capturing this; this needs an explicit ownership/shutdown audit before use in a long-lived mobile app.

### Additional HTTP component build edges
The HTTP component manifest lists fx[2], VFS, curl and TBB. Its component.lua adds net:tcp-server and declares rage-device through the build DSL. Those extra edges must be included in the generated dependency graph and separated from any host-specific device behavior.

## Security issue — TLS verification disabled
As recorded in CORE_RESOURCE_CLIENT_AUDIT.md, SetupCURLHandle explicitly sets CURLOPT_SSL_VERIFYPEER = 0 and CURLOPT_SSL_VERIFYHOST = 0.
The shared request setup therefore disables certificate-chain and hostname verification for HTTPS. A mobile port must not preserve this default. Before enabling network downloads, require a verified trust configuration and tests proving that invalid chains and hostname mismatches fail closed. A successful transfer with verification disabled is not acceptable TLS evidence.

## Recommended port strategy
1. Pin exact versions/revisions for curl, libuv, OpenSSL or the selected Apple TLS backend, and their transitive dependencies.
2. Build libuv and curl for the exact iOS arm64 SDK/deployment target; avoid host /usr/lib paths and Linux .so binaries.
3. Choose one supported TLS provider. If using Apple's platform trust facilities, implement and test the integration explicitly; if using OpenSSL, provide a real Apple-target build and a maintained CA bundle/trust strategy.
4. Change the HTTP request setup so certificate and hostname verification are enabled by default. Any exceptional trust override must be explicit, scoped, and documented; do not provide a silent global disable.
5. Define cancellation, request lifetime, callback queue/thread, loop shutdown, background/resume and file-write semantics.
6. Keep the HTTP API independent from GTA connection-token acquisition and Rage file/device access. Supply those through explicit host/resource adapters.
7. Run tests for GET/POST, redirect policy, progress, max file size, cancellation, concurrent requests, VFS file output, TLS failure, DNS IPv4/IPv6, app background/resume and shutdown.

## Required tests
| ID | Test | Acceptance |
|---|---|---|
| HTTP-TEST-001 | Apple dependency build | curl, libuv, TLS and required threading dependencies build/link for exact arm64 iOS target |
| HTTP-TEST-002 | HTTPS valid certificate | Valid chain and hostname succeed |
| HTTP-TEST-003 | Invalid certificate | Invalid/untrusted chain is rejected |
| HTTP-TEST-004 | Hostname mismatch | Certificate for another hostname is rejected |
| HTTP-TEST-005 | Redirect handling | Redirect policy and final URL are deterministic |
| HTTP-TEST-006 | Cancellation | Abort during connect/body transfer completes exactly once and releases resources |
| HTTP-TEST-007 | VFS file download | Partial file is not exposed as committed cache data after failure |
| HTTP-TEST-008 | App lifecycle | Requests are cancelled or safely resumed under background/foreground policy |
| HTTP-TEST-009 | Shutdown | UV loop, timers, poll handles, curl handles and callbacks are fully drained before destruction |

## Current acceptance
- curl vendor rule source-audited: yes; iOS build path absent.
- libuv vendor rule source-audited: yes; generic non-Windows path downloads Linux .so.
- OpenSSL vendor rule source-audited: yes; non-Windows target is a dummy and links system crypto.
- HttpClient high-level flow source-audited: partial.
- TLS verification enabled: no, current source disables it.
- Apple dependency build: not demonstrated.
- HTTPS tests: not run.
- iOS device network test: not run.