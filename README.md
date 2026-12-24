# Nioh1DynamicInputIcons

A standalone Nioh 1 mod project for context-aware keyboard and mouse prompts that follow the player's control assignments.

Optional compatibility with Nioh1ExtendedInput is planned. The base mod must work with the original game independently.

## Development status

Stage 1 provides an offline C++17 assignment resolver for the documented Nioh 1.24.8.0 editor rows. It consumes current assignment snapshots supplied by a caller and distinguishes actions by their screen, group, row and profile. Keyboard and mouse alternatives retain their own required keyboard key. Composite prompts are classified for context-specific rendering in a later stage.

The resolver recognizes the original editor's key catalog and mouse selectors 0–8 with no external mod. Additional keyboard codes and side-button selectors 9 and 10 require individual confirmed capabilities. A future optional ExtendedInput adapter will supply those capabilities only while the corresponding features are active. The standalone resolver does not link against ExtendedInput.

The intended distribution is one mod DLL. A runtime compatibility adapter should verify the ExtendedInput interface version and readiness of each extension independently. A loaded module is insufficient evidence that its keyboard or mouse feature is active. If the interface is absent, incompatible or reports an unavailable feature, the resolver continues with the original-game capabilities. This also permits integration tests to exercise individual capabilities without loading the other mod.

Unsupported or ambiguous assignments have a fallback status indicating that the original prompt should be preserved. Compound prompts resolve row bindings but require additional screen-specific evidence before replacement. The core library does not render icons, load into the game or discover runtime capabilities yet.

The stage-2 text presenter is implemented for the initial assignment-editor prototype: action group 0, row 0, symbol control 11 and the documented single SQUARE marker. It accepts the editor's current profile and a snapshot of the assignment fields. For example, the captured keyboard/mouse profile yields `LMB`; reassignment to Space yields `Space`. Modifiers and alternative bindings remain distinct in the owned UTF-16 result. The first version uses concise English key names and preserves the original for a missing label or a context mismatch.

Live integration is pending. The game-facing adapter must verify the current editor row, selected editing profile, original prompt, and text ownership/lifetime before passing these values to the presenter. A test in the open editor must confirm that the attack prompt changes while other actions using SQUARE remain unaffected, and that the resulting text fits the control.

## Build and test

From a C++17 development environment with CMake and a C++ compiler:

```sh
cmake -S . -B build -DBUILD_TESTING=ON
cmake --build build --config Release
ctest --test-dir build -C Release --output-on-failure
```

The test fixture records the numeric assignment fields and prompt shapes of all 120 rows from the workspace research snapshot (December 23, 2026). It is used to exercise both profiles and is independent of the installed game and ExtendedInput. The editor presenter test also covers the vanilla keyboard label catalog, supported mouse buttons, context guards, changes of assignment and optional capabilities.

## Diagnostic module

The optional Windows x64 diagnostic DLL verifies the supported Nioh 1.24.8.0 executable identity and runs the presenter against four owned input fixtures. It checks loading and the core's expected output inside the game environment. The fixtures are explicitly distinguished from live editor observations; the runtime editor adapter is still pending.

Build from an x64 MSVC development environment:

```sh
cmake -S . -B build-diagnostic -DBUILD_TESTING=ON -DNIOH_BUILD_DIAGNOSTIC=ON
cmake --build build-diagnostic --config Release
ctest --test-dir build-diagnostic -C Release --output-on-failure
```

With the existing Nioh Native Mod Loader, use a separate `mods/Nioh1DynamicInputIcons/` directory containing the built `Nioh1DynamicInputIconsDiagnostic.dll`. Launch the game manually and check `Nioh1DynamicInputIconsDiagnostic.log` in that directory. A supported host produces `Host identity: Nioh 1.24.8.0 verified` followed by the fixture status and `Diagnostic finished`. An unsupported host reports its status and skips the fixtures.

To remove the diagnostic, close Nioh and remove the diagnostic DLL and its log from that dedicated directory.
