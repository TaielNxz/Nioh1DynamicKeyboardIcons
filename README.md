# Nioh1DynamicInputIcons

A standalone Nioh 1 mod project for context-aware keyboard and mouse prompts that follow the player's control assignments.

Optional compatibility with Nioh1ExtendedInput is planned. The base mod must work with the original game independently.

## Development status

Stage 1 provides an offline C++17 assignment resolver for the documented Nioh 1.24.8.0 editor rows. It consumes current assignment snapshots supplied by a caller and distinguishes actions by their screen, group, row and profile. Keyboard and mouse alternatives retain their own required keyboard key. Composite prompts are classified for context-specific rendering in a later stage.

The resolver recognizes the original editor's key catalog and mouse selectors 0–8 with no external mod. Additional keyboard codes and side-button selectors 9 and 10 require individual confirmed capabilities. A future optional ExtendedInput adapter will supply those capabilities only while the corresponding features are active. The standalone resolver does not link against ExtendedInput.

The intended distribution is one mod DLL. A runtime compatibility adapter should verify the ExtendedInput interface version and readiness of each extension independently. A loaded module is insufficient evidence that its keyboard or mouse feature is active. If the interface is absent, incompatible or reports an unavailable feature, the resolver continues with the original-game capabilities. This also permits integration tests to exercise individual capabilities without loading the other mod.

Unsupported or ambiguous assignments have a fallback status indicating that the original prompt should be preserved. Compound prompts resolve row bindings but require additional screen-specific evidence before replacement. The core library does not render icons, load into the game or discover runtime capabilities yet.

## Build and test

From a C++17 development environment with CMake and a C++ compiler:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The test fixture records the numeric assignment fields and prompt shapes of all 120 rows from the workspace research snapshot (December 23, 2026). It is used to exercise both profiles and is independent of the installed game and ExtendedInput.
