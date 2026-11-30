# Phase 0 — iOS GTA V Host Feasibility Checklist

Branch: `dyza16-ios`  
Status: evidence checklist; pending target-environment facts from the project owner.  
Purpose: determine whether a real FiveM client can integrate with the exact GTA V iOS runtime before implementation effort is spent on a launcher, renderer, or native bridge.

## 1. Current conclusion

The repository audits show that the current FiveM GTA V client expects a desktop game integration with x64-specific hooks and Windows graphics/input/process APIs. They do not identify a supported iOS GTA V host interface.

**Go/no-go is currently blocked.** No GTA V iOS product/build identifier, documented extension API, host ABI, or supported game lifecycle/render/input interface has been supplied or verified.

A launcher, UI mock-up, or successful compile of isolated portable code would not prove that FiveM can run inside or alongside the iOS game.

## 1A. Public target-project evidence checked 2026-11-30

The project notes identify Five Star Port as the intended GTA V iOS environment. A public-source check materially narrows the host feasibility question:

- The indexed project README describes the port as a native iPhone build using ARM64 and a Metal renderer. It states that the repository does not contain game files or game code.
- The project's FAQ says source availability covered versions up to v1.5.2, while the v1.6.0 native engine was not published.
- A public notice attributed to the creator and dated 2026-11-27 says the app, website, downloads and online service were shut down after a cease-and-desist request from Take-Two, and that the creator would not endorse continuations or rebrands.

Sources checked:
- Project README (indexed public result): https://github.com/kevinerikjs/gta5-ios-port
- Project FAQ: https://fivestarport.site/faq/
- Creator's discontinuation notice: https://zorcha.com/l/fa7be1f9

**Porting consequence:** the target is not shown to be a conventional desktop GTA V process with a documented plugin ABI. The public description instead indicates a separately built ARM64/Metal game engine, and the native engine source is not available in the indexed public source set. No supported FiveM extension, native-invocation, renderer, or input API has been identified. This strengthens the existing BLOCKED conclusion; it does not prove that no private or independently documented integration exists.

**Distribution consequence:** do not assume the previous Five Star Port release channel or creator support remains available. Any continuation, redistribution, or integration must be separately reviewed against applicable rights and permissions. This report is a technical feasibility record, not legal advice.

## 2. Evidence required

Fill only what is known. Unknown values should remain unknown; do not infer them from a launcher version.

| Required fact | What counts as useful evidence | Why it matters | Status |
|---|---|---|---|
| Exact GTA V iOS package/product | Product name, publisher/source, version/build shown by the app itself | Identifies the actual game/runtime being targeted | Pending |
| Game runtime ownership | Official product documentation or a clear statement whether it is a native iOS game, remote/streamed game, or compatibility wrapper | Determines whether a local client can access the game process and render/input lifecycle at all | Pending |
| Supported extension point | Official SDK/API or documented plugin/extension mechanism | Required for a supported game bridge | Not found |
| CPU/ABI | Official documentation or app diagnostics showing arm64/device architecture | Determines binary compatibility | Pending |
| Rendering integration | Documented renderer/surface API (e.g. Metal or supported host surface) | Required to compose FiveM UI with the game | Not found |
| Input integration | Documented API for touch/controller input delivery | Required to map mobile controls into the game | Not found |
| Game lifecycle | Documented callbacks or host API for ready, pause/background, resume and shutdown | Required for safe startup and resource lifecycle | Not found |
| Network/session boundary | Documentation for how the host game and FiveM session coexist | Prevents assuming that standalone server networking equals game integration | Pending |

## 3. What the project owner can provide

Please provide the following, in this order:

1. **Exact game name and version/build** as displayed in the GTA V app or its About/Settings page.
2. **Exact launcher name and version** (the project notes currently say Five Star Port v10; confirm whether that is still the launcher).
3. **How the game runs:** installed and rendered locally on the iPhone, streamed from another device/server, or another method.
4. **A public documentation/repository link** for the game or launcher integration API, if one exists.

If no public documentation exists, a screenshot of the app's About/version screen is enough to identify the product initially. Do not send Apple ID details, device identifiers, account tokens, certificates, private keys, or a full app package.

## 4. Safe inspection boundaries

- Inspect only documented app settings, public documentation, and diagnostics the app intentionally exposes.
- Do not bypass iOS sandboxing, code signing, app protections, or access controls.
- Do not attempt to inject into another app or patch its process.
- Do not assume that a jailbreak, dynamic library loader, or POSIX `dlopen` makes the GTA host compatible.
- Do not redistribute game binaries/assets or bundle them into this repository.

## 5. Decision criteria

### GO — host adapter work may begin

Only if there is a documented and permitted integration surface that provides the necessary host identity/lifecycle and supported access to rendering, input, and native/game functionality, with an ABI matching the target device.

Next deliverable: a minimal host-capability adapter specification and a small, non-invasive integration proof using the documented API.

### CONDITIONAL — standalone platform work only

If resource management, networking, or UI can run independently but no supported GTA host interface is available, continue only with clearly separated standalone components. Do not call this a working FiveM GTA V client.

### NO-GO — stop GTA client integration

If the target game is remote-streamed, closed to third-party integration, incompatible in ABI, or exposes no supported host interface, stop the GTA bridge work. Re-scope to a standalone mobile resource/network tool or another officially supported host.

## 6. Phase 0 acceptance record

Do not mark Phase 0 complete until each required fact has a source and the host integration point is verified. The record must include:

- Target product and build:
- Source/documentation URL:
- Runtime model:
- Architecture/ABI:
- Supported extension API:
- Render integration:
- Input integration:
- Lifecycle integration:
- Legal/permission review status:
- Decision: GO / CONDITIONAL / NO-GO
- Reviewer/date:

**Current decision: BLOCKED / INSUFFICIENT EVIDENCE.** This is not a conclusion that iOS FiveM is impossible; it means the required host contract has not been established.
