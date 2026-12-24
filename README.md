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

## External configurator

The build includes the standalone `Nioh1IconConfigurator` executable. It reads decoded controls CSV files and manual changes, and writes a versioned JSON configuration. In PowerShell 7, set `$configurator` to the built executable.

```powershell
$configurator = '.\build\Release\Nioh1IconConfigurator.exe'
& $configurator --import .\muestra-controles.csv > .\icons.json
& $configurator --import .\muestra-controles.csv --set 0 0 1 0x39 - - - > .\icons-edited.json
& $configurator --set 0 0 1 - - 4 - > .\icons-manual.json
```

With a single-configuration generator such as Ninja, the executable is directly under the build directory. In Windows PowerShell 5.1, pipe the output to `Out-File -Encoding utf8` to export UTF-8.

Each `--set` takes group, row, profile, key, keyboard modifier, mouse selector, and mouse modifier. Use decimal or `0x` codes and `-` for an empty field. The second example sets Weak Attack to Space in the keyboard and mouse profile. The third suggests a left mouse click using manual input alone. Repeat `--set` to edit additional rows. Group and row refer to the action catalog. Profile `0` is keyboard only. Profile `1` supports keyboard and mouse.

Import accepts UTF-8 CSV with one row per action and this header:

```text
grupo,fila,etiqueta,perfil_guardado,tecla0,tecla1,adicional0,adicional1,adicional_mouse,mouse
```

The export preserves the imported profile and includes a record for each action and profile supplied. A missing binding is `null`. For a binding, `key-39` and `mouse-04` are examples of suggested icon identifiers derived from the input code. Modifiers remain separate. `requiresExtendedInput` identifies a binding outside the original game's catalog. The executable can run without Nioh or ExtendedInput. Displaying the exported suggestions in-game is pending.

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

## Experimental live editor module

Build with x64 MSVC and set `NIOH_BUILD_EDITOR_INTEGRATION=ON`, `NIOH_MINHOOK_SOURCE_DIR` to a local MinHook v1.3.4 checkout, and `BUILD_SHARED_LIBS=OFF`. The `Nioh1DynamicInputIconsEditor.dll` build uses the native mod loader and links MinHook statically. Place the DLL and `MinHook-LICENSE.txt` in a separate folder under the loader's `mods/` directory.

The module checks the Nioh 1.24.8.0 executable hash and the loaded editor code before activating. It looks up one of 120 actions in five groups and displays a single binding for the active profile. Headings and unsupported prompts retain the original text. Conditional wording, required modifiers and continuation markers remain visible on assigned rows.

In the mixed profile, the last binding observed to change for that action wins. Clearing one binding shows the remaining one. The editor record has no timestamp. When both bindings are present without history, keyboard wins. Unchanged redraws and simultaneous changes retain the previous choice. Selecting the same value again is indistinguishable from a redraw.

The mod saves mixed preferences in `EditorIconHistory.txt` beside the editor DLL. It compares these snapshots with current bindings on restart. The file is local to this installation. If saving fails, the log reports the failure and preferences continue in memory. Close Nioh and move the file aside to reset preferences. Game assignments are never modified.

An empty numbered variant displays the first assigned member of its family in catalog order, including when only the second variant has a binding. Each assigned row keeps its own label. Entirely empty families stay blank. Separate sections and unrelated actions sharing a controller symbol remain independent.

The modifier list is separate from the action tables. The editor log reports whether the hook activated. To uninstall, close Nioh and move the experimental module's folder outside `mods/`.

To remove the diagnostic, close Nioh and remove the diagnostic DLL and its log from that dedicated directory.

## Experimental graphical editor

The local 1.24.08 graphics test pairs the editor DLL with the existing 3DMigoto position preview. Keep its two original pixel shader wrappers and replace the custom includes and buttons.ini with native/graphics contents. Put assets/icons/atlas48.dds beside them in DynamicInputIconsPreview. This replaces the F7 comparison. Keep backups and close the game before switching versions. The asset package alone does not activate the renderer.

The DLL emits private DII000–DII154 inline names on recognized editor rows. Each uses the panel's own layout and clipping. The game supplies a normal symbol binding and the custom quad uses reserved UV ranges to address the atlas. Ordinary UVs follow the original shader. The renderer can display extended assignments that are already present. It does not unlock controls.

Check EditorIntegration.log for atlas activation. Missing local graphics prerequisites leave the editor in text mode. Activation does not confirm that the GPU loaded the shaders. Verify a single key, a mouse button, a combination, reassignment and scrolling in game. Check that controller prompts outside the editor are unchanged. To return to text mode, restore the previous DLL and preview files with Nioh closed. Keep EditorIconHistory.txt.
