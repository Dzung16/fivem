# DEP-007 — NUI / CEF Portability Audit

Branch: `dyza16-ios`  
Status: source/build-rule audit; no CEF or iOS UI build was attempted.

## Scope

- `code/components/nui-core/component.json`
- `code/components/nui-core/component.lua`
- `code/components/nui-core/src/Component.cpp`
- Existing NUI findings in `COMPONENT_DEPENDENCY_AUDIT.md`

## Current dependency/build behavior

The NUI Core manifest depends on:

- `net:base`
- `vfs:core`
- `vendor:minhook`
- `legitimacy`
- `vendor:cpp-url`
- the unresolved bracketed `fx[2]` token

Its component build rule:

- adds the MSVC linker option `/DELAYLOAD:libcef.dll`;
- selects desktop `vendor/cef/Release` or `vendor/cef32/Release` directories depending on the selected game;
- links `libcef_dll`, `delayimp`, `libGLESv2`, `legitimacy`, and `libcef`;
- adds further Windows delay-load directives for WinRT and OLE DLLs.

This is a desktop CEF build configuration. It is not an iOS UI target and does not establish that the vendored CEF distribution contains an Apple iOS framework or arm64 iOS binaries. The component loader source also exports its component factory using `__declspec(dllexport)`, another Windows-specific detail that must be addressed in a separate platform target.

## Porting consequence

Do not attempt to link the current desktop CEF artifacts into an iOS app. A mobile UI implementation needs a separately designed host surface and lifecycle.

Possible implementation direction, subject to the target app's documented integration boundary:

- Use an iOS-native web view or another supported Apple UI surface for HTML/CSS/JS presentation.
- Recreate the CEF-facing browser lifecycle, frame/navigation events, resource loading, message passing, input, focus, clipboard, devtools policy, and error handling through an explicit NUI host adapter.
- Preserve the existing NUI resource/message contract only where behavior can be demonstrated by tests; do not assume full CEF API compatibility.
- Keep web content inside the app's permitted sandbox/network policy and define origin, navigation, and script-bridge security rules.
- Keep the existing desktop CEF implementation and Windows build rules unchanged.

A WKWebView-based replacement is a proposal, not an implementation or a guarantee that every current FiveM NUI resource will behave identically. Features depending on CEF-specific APIs, browser extensions, offscreen rendering, custom schemes, or native bindings need individual compatibility review.

## Required tests

| ID | Test | Acceptance |
|---|---|---|
| NUI-TEST-001 | Host surface lifecycle | Create, show, hide, background, resume and destroy the mobile web surface without leaks |
| NUI-TEST-002 | Resource loading | Local app-bundled and permitted remote resources load under the chosen sandbox policy |
| NUI-TEST-003 | JS/native message bridge | Request/response and event delivery are typed, origin-checked and deterministic |
| NUI-TEST-004 | Input/focus | Touch, keyboard/controller focus and text input behave correctly |
| NUI-TEST-005 | Navigation security | Unapproved origins, file URLs and unsafe navigation are rejected |
| NUI-TEST-006 | Existing NUI resource compatibility | Representative FiveM NUI pages render and communicate without CEF-only dependencies |
| NUI-TEST-007 | Memory/background behavior | Web content survives or reloads safely under iOS memory pressure and app lifecycle events |

## Current acceptance

- Existing NUI build rules source-audited: yes.
- Desktop CEF artifacts are iOS-compatible: not established.
- iOS webview host implemented: no.
- NUI message bridge ported: no.
- Existing NUI resource compatibility tested: no.
- iOS build/device verification: no.
