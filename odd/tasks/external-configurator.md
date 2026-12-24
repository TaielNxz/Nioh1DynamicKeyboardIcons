# External icon configurator
Objective: Build the first standalone configurator for assignment-derived icons.
Branch: development | Delivery: one local work unit, approximately 350 authored lines | Tests: CMake/CTest (C++17)

## Specs
- S1. "Perfecto, empezá con el configurador externo". Accept an existing decoded assignment CSV or manual edits with Nioh closed. Use the existing action and profile identities.
- S2. Suggest keyboard and mouse icon identifiers per action and profile, and export a versioned configuration owned by the mod. Preserve missing bindings and independent modifiers.
- S3. Run independently of Nioh1ExtendedInput. Record when a stored binding requires an extension without asserting the extension is active.

## Tasks
- [x] T1 (S1–S3, inline) Built and verified the console configurator with CSV import, manual overrides, and JSON export. Commit 484ce8e.

## Log
- L1 (user request): "Perfecto, empezá con el configurador externo"
- The initial interface is a standalone console executable. It emits configuration JSON to stdout and uses the existing decoded CSV as read-only input. The local decoded samples contain both profiles and 120 rows. The editor presentation work remains in its existing task.
- RED: `ctest --test-dir build-configurator -R '^IconConfiguratorTest$' --output-on-failure` failed against the stub. GREEN: the focused check passed and the full Release x64 MSVC C++17 suite (`ctest --test-dir build-configurator --output-on-failure`) passed 7/7.
- Runtime harness: imported both workspace CSV snapshots with the compiled CLI. Each yielded 240 records with selected profile 1. The second produced `key-3b` and `mouse-0a` for Esquivar (2). Input hashes were identical before and after export.
- Risk: none. Native assessment of 484ce8e against ffded73 recorded medium, review_due false, under_budget. Rollback boundary: the standalone CLI target, its source and test, the README section, and this log. The assignment resolver and diagnostic DLL behavior are unaffected.
