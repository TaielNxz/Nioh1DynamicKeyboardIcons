# Graphical editor prompts
Render the proposal 02 catalog at the native inline symbol position.
Branch development | ask-on-risk, one local unit (~330 authored lines) | CTest, FXC, live editor
## Specs
- S1. "Perfecto, avanzá con la integración de los iconos en el editor de Nioh." Use the approved catalog for live bindings. Check reassignment, numbered variants, modifiers, scrolling and unrelated controller prompts. Assume the existing local 3DMigoto test setup and Nioh 1.24.08.
## Tasks
- [ ] T1 (S1, inline) One coupled native-to-shader path. Risk 5 (local deployment). Verify atlas mapping and composition before the manual test.
## Log
- L1: Perfecto, avanzá con la integración de los iconos en el editor de Nioh.
- L2: Baseline b0bb851 plus the previously generated catalog. Existing editor text path knows row identity. The position preview only covered one rectangle. Use an inline symbol with private texture coordinates and preserve layout through the normal UI pass.
- L3: RED missing enableIcons, GREEN 9/9 CTest and both FXC profiles. Independent verifier matched 155 atlas entries, 9,176 assertions and 19,968 unchanged text cases. Native ABI and UV order checked. Game closed. Only the runtime atlas is needed from the generated art package.
