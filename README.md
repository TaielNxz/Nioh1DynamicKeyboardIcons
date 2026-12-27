# Nioh1DynamicInputIcons

A standalone Nioh 1 mod project for context-aware keyboard and mouse prompts that follow the player's control assignments.

The mod works with the original game and does not require Nioh1ExtendedInput. The graphical editor can also draw extended assignments that are already present. Detecting ExtendedInput and its active features at runtime is planned.

## Development status

The [experimental editor module](#experimental-live-editor-module) replaces prompts inside Nioh 1.24.8.0. The core library stays independent of the game so that its rules can be tested offline.

Stage 1 provides an offline C++17 assignment resolver for the documented Nioh 1.24.8.0 editor rows. It consumes current assignment snapshots supplied by a caller and distinguishes actions by their screen, group, row and profile. Keyboard and mouse alternatives retain their own required keyboard key. Composite prompts are classified for context-specific rendering in a later stage.

The resolver recognizes the original editor's key catalog and mouse selectors 0–8 with no external mod. Additional keyboard codes and side-button selectors 9 and 10 require individual confirmed capabilities. A future optional ExtendedInput adapter will supply those capabilities only while the corresponding features are active. The standalone resolver does not link against ExtendedInput.

The intended distribution is one mod DLL. A runtime compatibility adapter should verify the ExtendedInput interface version and readiness of each extension independently. A loaded module is insufficient evidence that its keyboard or mouse feature is active. If the interface is absent, incompatible or reports an unavailable feature, the resolver continues with the original-game capabilities. This also permits integration tests to exercise individual capabilities without loading the other mod.

Unsupported or ambiguous assignments have a fallback status indicating that the original prompt should be preserved. Compound prompts resolve row bindings but require additional screen-specific evidence before replacement. The core library does not render icons, load into the game or discover runtime capabilities.

The stage-2 text presenter is implemented for the initial assignment-editor prototype: action group 0, row 0, symbol control 11 and the documented single SQUARE marker. It accepts the editor's current profile and a snapshot of the assignment fields. For example, the captured keyboard/mouse profile yields `LMB`; reassignment to Space yields `Space`. Modifiers and alternative bindings remain distinct in the owned UTF-16 result. The first version uses concise English key names and preserves the original for a missing label or a context mismatch.

The editor module supplies the current row, profile, original prompt and assignments to this presenter. It keeps the original text when any of them cannot be verified.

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

### Reference Release build

Open an **x64 MSVC developer shell** at the repository root with CMake, CTest and Ninja available (declared CMake minimum 3.20). The [local presets](CMakePresets.json) select Ninja and MSVC's `cl` for a C++17 Release build. Ninja runs the compiler from the shell. The MSVC environment determines the target architecture, so the preset name alone does not guarantee x64.

The pilot builds `AssignmentResolverTest`, `EditorPromptPresenterTest` and `Nioh1IconConfigurator`. CTest runs the two test executables and `IconConfiguratorTest`, a script that exercises the configurator. Both optional DLLs are disabled in this profile.

For the [configurator examples](#external-configurator), set `$configurator` to the executable in the chosen build directory. With the default Ninja preset, use `.\build\release-base\Nioh1IconConfigurator.exe`.

**Clean build.** Use these commands only if `build/release-base` does not exist. Configure with `release-base`, then build and test with `release-pilot`. Stop on any error. Check the inventory and confirm all three selected names before building. Check the executable and script paths again before running the tests.

```powershell
cmake --preset release-base
ctest --test-dir build/release-base --show-only=json-v1
ctest --preset release-pilot --show-only=json-v1
cmake --build --preset release-pilot --verbose
ctest --preset release-pilot --show-only=json-v1
ctest --preset release-pilot
```

**Existing build or historical results.** Preserve the entire original directory. Choose an unused path below and apply the same checks. Both `release-pilot` presets still point to `build/release-base` after a configure with `-B`, so use the new path explicitly for every subsequent command.

```powershell
$out = 'build/repeat-01'
if (Test-Path -LiteralPath $out) { throw 'Choose an unused build directory.' }
$filter = '^(AssignmentResolverTest|EditorPromptPresenterTest|IconConfiguratorTest)$'
cmake --preset release-base -B $out
ctest --test-dir $out --show-only=json-v1
ctest --test-dir $out --show-only=json-v1 -R $filter
cmake --build $out --target AssignmentResolverTest EditorPromptPresenterTest Nioh1IconConfigurator --verbose
ctest --test-dir $out --show-only=json-v1 -R $filter
ctest --test-dir $out -R $filter --no-tests=error --output-on-failure
```

The pilot is a repeatable subset. For other changes, build the affected targets and select the relevant tests from the inventory.

### Generic build

For a separate C++17 build with CMake's default generator, use a fresh directory such as `build-generic`. This builds the default targets and runs all tests registered for that configuration. The compiler, output layout and test selection can differ from the reference. With single-configuration generators such as Ninja, choose Release at configure time. Multi-configuration generators use `--config Release` and `-C Release` at build and test time.

```sh
cmake -S . -B build-generic -DBUILD_TESTING=ON -DCMAKE_BUILD_TYPE=Release
cmake --build build-generic --config Release
ctest --test-dir build-generic -C Release --output-on-failure
```

For the optional [diagnostic DLL](#diagnostic-module) or [experimental live editor DLL](#experimental-live-editor-module), use separate, unused build directories and x64 MSVC. The editor also requires local MinHook sources. These configurations have additional tests and prerequisites.

The test fixture records the numeric assignment fields and prompt shapes of all 120 rows from the workspace research snapshot (December 23, 2026). It is used to exercise both profiles and is independent of the installed game and ExtendedInput. The editor presenter test also covers the vanilla keyboard label catalog, supported mouse buttons, context guards, changes of assignment and optional capabilities.

## Diagnostic module

The optional Windows x64 diagnostic DLL verifies the supported Nioh 1.24.8.0 executable identity and runs the presenter against four owned input fixtures. It checks loading and the core's expected output inside the game environment. The fixtures are explicitly distinguished from live editor observations; the separate editor module handles live prompts.

Build from an x64 MSVC development environment:

```sh
cmake -S . -B build-diagnostic -DBUILD_TESTING=ON -DNIOH_BUILD_DIAGNOSTIC=ON
cmake --build build-diagnostic --config Release
ctest --test-dir build-diagnostic -C Release --output-on-failure
```

With the existing Nioh Native Mod Loader, use a separate `mods/Nioh1DynamicInputIcons/` directory containing the built `Nioh1DynamicInputIconsDiagnostic.dll`. Launch the game manually and check `Nioh1DynamicInputIconsDiagnostic.log` in that directory. A supported host produces `Host identity: Nioh 1.24.8.0 verified` followed by the fixture status and `Diagnostic finished`. An unsupported host reports its status and skips the fixtures. To remove the diagnostic, close Nioh and delete the DLL and its log from that directory.

## Experimental live editor module

Build with x64 MSVC and set `NIOH_BUILD_EDITOR_INTEGRATION=ON`, `NIOH_MINHOOK_SOURCE_DIR` to a local MinHook v1.3.4 checkout, and `BUILD_SHARED_LIBS=OFF`. The `Nioh1DynamicInputIconsEditor.dll` build uses the native mod loader and links MinHook statically. Place the DLL and `MinHook-LICENSE.txt` in a separate folder under the loader's `mods/` directory.

The module checks the Nioh 1.24.8.0 executable hash and the loaded editor code before activating. It looks up one of 120 actions in five groups and displays a single binding for the active profile. Headings and unsupported prompts retain the original text. Conditional wording, required modifiers and continuation markers remain visible on assigned rows.

In the mixed profile, the last binding observed to change for that action wins. Clearing one binding shows the remaining one. The editor record has no timestamp. When both bindings are present without history, keyboard wins. Unchanged redraws and simultaneous changes retain the previous choice. Selecting the same value again is indistinguishable from a redraw.

The mod saves mixed preferences in `EditorIconHistory.txt` beside the editor DLL. It compares these snapshots with current bindings on restart. The file is local to this installation. If saving fails, the log reports the failure and preferences continue in memory. To back up the preferences, copy the file while Nioh is closed. Copy it back to restore them, or move it aside to reset them. Moving the whole module folder keeps the file with it. Game assignments are never modified.

An empty numbered variant displays the first assigned member of its family in catalog order, including when only the second variant has a binding. Each assigned row keeps its own label. Entirely empty families stay blank. Separate sections and unrelated actions sharing a controller symbol remain independent.

The modifier list is separate from the action tables. `EditorIntegration.log`, beside the DLL, reports which features activated and the reason for any that did not. To uninstall, close Nioh and move the experimental module's folder outside `mods/`.

### Interface symbol trace

Set `NIOH_TRACE_INTERFACE_SYMBOLS=ON` in a separate editor build to investigate which symbols the game requests. That build writes up to 512 symbol names per session to `InterfaceSymbols.log`, beside the DLL. It records no translated text or input. The option is off by default.

## Experimental graphical editor

The local 1.24.08 graphics test pairs the editor DLL with the existing 3DMigoto position preview. Keep its two original pixel shader wrappers (`5e67cf9d8f543409-ps_replace.txt` and `f0eccd5df771e1a1-ps_replace.txt`). Copy everything in native/graphics, including `buttons.ini`, the shared `EditorAtlas.hlsl` and `HudIcons.hlsl`, and the `5050ec8dea4505b4` wrapper. Put assets/icons/atlas48.dds beside them in DynamicInputIconsPreview. This replaces the F7 comparison. Keep backups and close the game before switching versions. The asset package alone does not activate the renderer.

The DLL emits private DII000–DII154 inline names on recognized editor rows. Each uses the panel's own layout and clipping. The game supplies a normal symbol binding and the custom quad uses reserved UV ranges to address the atlas. Ordinary UVs follow the original shader. The renderer can display extended assignments that are already present. It does not unlock controls.

Check EditorIntegration.log for atlas activation. Missing local graphics prerequisites leave the editor in text mode. The log names the missing prerequisite. The DLL does not check the `5050ec8dea4505b4` files, which only affect some in-world and loading prompts. Activation does not confirm that the GPU loaded the shaders. Verify a single key, a mouse button, a combination, reassignment and scrolling in game. Then check menus, stance and ammunition prompts, interactions and dialogue. The controller diagram and controls table must keep their controller icons. To return to text mode, restore the previous DLL and preview files with Nioh closed. Keep EditorIconHistory.txt.

## License

The source code, shaders, tests, build files and project documentation are available under the [MIT License](LICENSE), copyright (c) 2026 Taiel Alen Nunes.

The MIT License does not cover the contents of `assets/icons/`, including the images, atlases and catalog. No license is granted for them.

The experimental editor module links MinHook, which has its own BSD license. The build copies `MinHook-LICENSE.txt` beside the DLL. Include that file and `LICENSE` when distributing the module.
