# ADR-001 — GTA V iOS Host Integration Boundary

Status: BLOCKED — no supported host contract identified
Date: 2026-11-30
Branch: dyza16-ios

## Context

The FiveM source in this repository targets a desktop GTA V integration. Audits identify x64 game hooks, Windows process/device APIs, D3D11/DXGI rendering, Raw Input, and game-native invocation. These assumptions are not replaced by the generic POSIX component loader.

Public descriptions of Five Star Port identify its iOS target as a separately built ARM64/Metal game port. The public FAQ says source was available through v1.5.2 and that the v1.6.0 native engine was not published. A creator notice dated 2026-11-27 says the app/download/service was shut down following a cease-and-desist request from the rights holder.

References checked:
- https://github.com/kevinerikjs/gta5-ios-port
- https://fivestarport.site/faq/
- https://zorcha.com/l/fa7be1f9

## Decision

Do not implement a GTA host bridge, native invoker, renderer hook, or game-process loader against the iOS port until a documented and permitted integration contract is provided and verified.

Only these paths may be reconsidered:

1. **Documented host extension API:** the target host owner provides an API and matching SDK for lifecycle, render surface, input, game identity, and native calls, together with explicit permission to integrate.
2. **Controlled host build:** the project owner has the source and rights to build/modify the host engine and can provide a stable ABI contract. This is a separate host-engine integration project, not a normal plugin port.
3. **Standalone FiveM-derived services:** continue only with isolated resource metadata, networking, cache, or developer tools that do not claim to be a working GTA V FiveM client.

Current evidence does not satisfy path 1 or 2. Path 3 is technically possible as independent engineering, but it is not a playable FiveM iOS client.

## Consequences

- Phase 0 remains BLOCKED; no client bridge implementation is authorized by the current evidence.
- Keep the Windows build graph and upstream GTA components unchanged.
- Continue source audits and host-independent core isolation only where they produce independently testable value.
- Do not claim that an iOS compile, standalone UI, or network downloader proves GTA integration.
- Keep distribution and rights questions separate from engineering feasibility; this ADR is not legal advice.

## Reconsideration checklist

- [ ] Exact target app/product/version/build identified from the installed app.
- [ ] Host architecture and ABI documented by the host owner.
- [ ] Supported extension or controlled-build interface documented.
- [ ] Permission/rights to integrate and distribute reviewed.
- [ ] Lifecycle, renderer, input and native-call contracts supplied.
- [ ] Minimal non-invasive host capability proof succeeds.

## Verification labels

- Source-audited: desktop FiveM integration assumptions and public host descriptions.
- Host extension API verified: no.
- Host adapter implemented: no.
- iOS client compiled: no.
- FiveM connected to the iOS GTA host: no.