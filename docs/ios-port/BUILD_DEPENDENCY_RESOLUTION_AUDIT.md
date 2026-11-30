# Build Dependency Resolver Audit — Optional Tokens and Manifest Edges

Branch: `dyza16-ios`  
Status: static inspection of the component resolver and selected manifests; no Premake generation was executed.

## Scope

- `code/tools/build/components.lua`
- `code/premake5.lua`
- `code/components/citizen-resources-core/component.json`
- `code/components/citizen-resources-core/component.lua`
- `code/components/vfs-core/component.json`
- `code/components/vfs-core/component.lua`
- `code/components/citizen-resources-client/component.json`
- `code/components/citizen-resources-client/component.lua`

## Resolver behavior

The component loader reads each `component.json`, registers components, and resolves declared dependencies using `find_match` and `process_dependencies`.

Observed rules:

1. An exact component name is matched first.
2. A partial component identifier can match a component name prefix using `id_matches`.
3. Matched dependencies are recursively expanded, linked, and have their include/dependency hooks applied.
4. If a dependency cannot be matched and its token does **not** contain `[`, the resolver prints an unresolved-dependency message and fails.
5. If a dependency cannot be matched and its token **does** contain `[`, the resolver does not fail and does not add a matched component to the dependency list.

Therefore `fx[2]` is not a concrete component edge in the inspected resolver unless a separate component name actually matches it. In the current checked-in component registry, the token is treated as an unresolved bracketed/optional dependency marker rather than an expanded component. Do not count it as a known library or use it as evidence that framework dependencies have been audited.

## Manifest/build-rule mismatch to resolve

The VFS manifest declares `fx[2]`, `vendor:minizip`, and `vendor:zlib`. Its `component.lua` also adds Botan include paths and links Botan. Since `vendor:botan` is not explicitly declared through the same manifest dependency list in the inspected files, the generated link can depend on global component-registration/build ordering or another implicit setup. This needs a generated project/build-graph check; static inspection alone does not prove the dependency is always available.

The Resource Core and Resource Client `component.lua` files also add dependencies beyond their JSON manifests (EASTL for Resource Core; OpenSSL crypto for Resource Client). These edges must remain part of the dependency inventory.

## Porting implications

- Treat JSON and Lua dependency declarations together.
- Record implicit link/include hooks as dependency edges, not just manifest entries.
- Separate required component dependencies from bracketed optional tokens that the resolver silently skips.
- Generate the Premake project on the existing supported host and inspect the actual link/include graph before writing an iOS-specific graph.
- Do not use a successful Premake generation as proof of an iOS build; it only confirms the generator accepted the current host configuration.
- Add a consistency check that fails when a component build rule links a vendor library that is not reachable through a declared/registered dependency edge.

## Current status

- Resolver behavior source-audited: yes.
- Full generated dependency graph captured: no.
- `fx[2]` expanded to concrete dependencies: no; it is not expanded by the inspected resolver path.
- VFS Botan dependency mismatch resolved: no.
- iOS Premake configuration or project generation: no.
