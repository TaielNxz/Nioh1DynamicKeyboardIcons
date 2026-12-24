# External icon configurator
Objective: Build the first standalone configurator for assignment-derived icons.
Branch: development | Delivery: one local work unit, approximately 350 authored lines | Tests: CMake/CTest (C++17)

## Specs
- S1. "Perfecto, empezá con el configurador externo". Accept an existing decoded assignment CSV or manual edits with Nioh closed. Use the existing action and profile identities.
- S2. Suggest keyboard and mouse icon identifiers per action and profile, and export a versioned configuration owned by the mod. Preserve missing bindings and independent modifiers.
- S3. Run independently of Nioh1ExtendedInput. Record when a stored binding requires an extension without asserting the extension is active.

## Tasks
- [ ] T1 (S1–S3, inline) Build and verify the first console configurator with an import → manual override → export flow. The core interfaces and existing CSV schema are known, and the tests use the public CLI.

## Log
- L1 (user request): "Perfecto, empezá con el configurador externo"
- The initial interface is a standalone console executable. It emits configuration JSON to stdout and uses the existing decoded CSV as read-only input. The local decoded samples contain both profiles and 120 rows. The editor presentation work remains in its existing task.
