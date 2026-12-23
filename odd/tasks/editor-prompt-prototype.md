# Editor prompt prototype
Objective: Display a textual keyboard/mouse assignment in the first verified editor row.
Branch: development | Delivery: local work-unit commits | Tests: CMake/CTest (C++17)

## Specs
- S1. "Perfecto, continua con la segunda etapa." Stage 2 from the accepted plan is "Validar una indicación de texto dinámica en el editor de controles." The research proposes a single editor row and a fixed keyboard/mouse presentation first. Use only the editor's group 0, row 0, control 11, and verified original symbol. Resolve the selected profile and preserve the original for unknown context, unsupported fields or labels.
- S2. Preserve the stage-1 standalone design and allow optional, independently confirmed ExtendedInput capabilities.
- S3. Validate actual editor behavior, including profile selection, the correct row and original text handoff, before enabling a live presentation path. The research distinguishes these pending observations from static evidence.

## Tasks
- [x] T1 (S1–S2, inline) Implemented and tested the single-row editor text presenter against captured and reassigned input snapshots. RED and GREEN observed. Commit 677e360.
- [ ] T2 (S3, live validation) Connect the presenter to the game editor after validating the live context and text handoff. Pending live game test.

## Log
- L1 (user request): "Perfecto, continua con la segunda etapa."
- Evidence: research/to-verify/interfaz/prototipo.md recommends group/row and profile verification before live substitution. Research/knowledge-base/paso-3/interfaz/evidencia.md documents the editor's symbol delivery to control 11; input assignments and native label comparison are separate. Nioh is currently closed. The first unit is an owned UTF-16 text presenter, independent of a native game object and ready for a verified adapter; live validation remains pending.
- L2: RED with compiled stub (EditorPromptPresenterTest failed, Expected a replacement prompt; AssignmentResolverTest passed). GREEN with implementation (CTest 2/2 passed; all 80 vanilla editor labels covered; focused executable passed). MSVC x64 Release C++17 via Ninja. The presenter uses concise English text labels for the prototype, keeps composite/other-row prompts unchanged, and rejects unsupported or unlabeled assignments. Runtime validation: unavailable because the game is closed and a live adapter is still to be validated. Rollback: remove the new editor presenter, test, CMake target additions and related README content together.
- L3: Live acceptance requires observing the selected profile, confirming the attack row's original prompt and text ownership, checking captured mouse and reassigned keyboard text in the correct control, and verifying that another SQUARE row and the neighboring action label remain unchanged. Confirm width and recomposition before expanding coverage.
- L4: The installed local game executable was verified read-only as product version 1.24.8.0, SHA-256 0C3508C6B4D0696D84423949DF9FACCB3F9C6D93833854E1E17A78D66DEFC389, matching the disk build recorded by the research. It is not running. The native module and live test are pending; installation has not been authorized for this mod. Assessment of 677e360 against ffded73: medium, review_due false, under_budget.
