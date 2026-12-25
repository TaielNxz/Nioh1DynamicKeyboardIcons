# Game interface icons
Extend the verified editor atlas beyond the assignment screen.
development | ask-on-risk | first unit ~230 authored lines | CTest and live UI
## Specs
- S1. "Los iconos se ven increibles, ahora el siguiente paso seria que estos iconos nuevos se vean en el resto de la interfaz del juego." Check active bindings and retain ambiguous originals.
- S2. "En los menus, Pantallas de Carga, al apretar el boton de posturas durante el juego, al acercarse a un item que pide interactuar, etc." Verify each surface separately.
- S3. "Ya probé y los 8 iconos se muestran correctamente. Avanzá con la integración de las asignaciones dinámicas." Resolve the eight verified slots from current assignments, including profile changes.
## Tasks
- [ ] T1 (S1, S2, inline) Extend the single inline renderer to named actions and matching menu choices. Risk 5 (test deployment). Baseline f6bfc55.
- [x] T2 (S2, inline) User confirmed eight calibration placements on 54c1919. Other screens remain unverified.
- [x] T3 (S3, inline) Single CPU-to-shader binding table, ~220 lines. Risk 4/5, render synchronization and local installation. CTest, FXC, WARP, live reassignment.
## Log
- L1: Los iconos se ven increibles, ahora el siguiente paso seria que estos iconos nuevos se vean en el resto de la interfaz del juego.
En los menus, Pantallas de Carga, al apretar el boton de posturas durante el juego, al acercarse a un item que pide interactuar, etc.
- L2: Editor visuals confirmed by user. Active profile C+0xC44. Code 08 uses context scale +8B8/+8BC. DECIDE and CANCEL also appear in group 4. Assume no global mapping for literal buttons.
- L3: T1 RED missing InterfaceIcons.h. Corrected the mixed-profile fixture. GREEN focused test and 9/9 CTest. Independent verification passed 127 checks and 4320 baseline comparisons, parent repeated 127. Only named symbols with a single tile can change. InterfaceSymbols.log records up to 512 events per run. Screen coverage pending.
- L4: T1 54c1919 medium under_budget. Installed and verified E24EA061, previous DLL in build-configurator/editor-54c1919-rollback. T2 pending live test.
- L5 (2026-12-24): "Al apuntar se ven los botones \"X\" y \"Y\" de mando, actualmente estan asignados las teclas \"U\" e \"I\"" and "Al apretar el boton de \"Postura (cambiar postura)\" el cual tiene asignada la \"Q\"" and "Para la subfuncion B se ve el icono \"Y\" de mando, en lugar del boton medio del mouse, lo mismo con la subfuncion A donde se ve \"X\" en lugar de la tecla \"J\" que esta actualmente asignada." Screenshot 1 and editor.csv establish A=Y=MMB and B=X=J. Confirm/cancel/pause visible. No semantic HUD events in 409 lines of baseline.
- L6: T2 temporary diagnostics only, build-configurator/hud-preview-54c1919, fixed captured values and 1080p footer. 22 WARP checks and FXC 4/5 passed twice. Three files installed, backup wrappers under rollback. F10 pending. Restore wrappers and retire HudProbe.hlsl when replacing this probe with dynamic mappings. No DLL edits.
- L7: Ya probé y los 8 iconos se muestran correctamente. Avanzá con la integración de las asignaciones dinámicas.
- L8: T3 RED missing HudTiles; GREEN focused and 9/9 CTest, FXC /WX and 56 WARP checks twice. Immediate PS t70 marker replaced by eight R8_UNORM values (tile+1 or zero), refreshed at 100ms. Deferred context experiment did not intercept. Footer still calibrated for 1080p. Rollback restores the 54c1919 DLL and calibration shaders together.
- L9: Seven files installed and verified. DLL 23CA9CB8. Backup build-configurator/dynamic-hud-54c1919-rollback/deployment.json. Original wrappers restored; HudProbe.hlsl is inactive. Working assessment medium under_budget. T3 awaits live test. Cumulative 437 changed lines, confirm chain strategy before commit.
- L10: Sí, me parece bien mantener los commits separados en development y hacer una única integración a main cuando terminemos. Commiteá los cambios. Tambien los assets
- L11: Feature branch chain on development. Separate runtime and generated artwork commits. One eventual integration into main. No remote operation.
- L12: Live test on `feat/dynamic-hud` revealed two D3D11 interception issues: 3DMigoto's `load_library_redirect=2` redirected `LoadLibraryW(System32\d3d11.dll)` back to 3DMigoto's proxy `HackerContext`, and `nioh.exe` uses `ID3D10Multithread::SetMultithreadProtected(TRUE)`, causing Windows `d3d11.dll` to swap `ID3D11DeviceContext::PSSetShaderResources` through 4 immediate vtables (+1 deferred). Updated `native/HudBindings.h` to resolve the real `System32\d3d11.dll` by full module path and hook all 5 distinct `PSSetShaderResources` implementations with `HudBindingsTest` covering WARP and hardware (10/10 CTest). User confirmed live dynamic updates working (`slot=2`, `mt=on`, `t70 active`).
