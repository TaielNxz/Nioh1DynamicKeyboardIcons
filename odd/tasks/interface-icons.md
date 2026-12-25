# Game interface icons
Extend the verified editor atlas beyond the assignment screen.
development | ask-on-risk | first unit ~230 authored lines | CTest and live UI
## Specs
- S1. "Los iconos se ven increibles, ahora el siguiente paso seria que estos iconos nuevos se vean en el resto de la interfaz del juego." Check active bindings and retain ambiguous originals.
- S2. "En los menus, Pantallas de Carga, al apretar el boton de posturas durante el juego, al acercarse a un item que pide interactuar, etc." Verify each surface separately.
## Tasks
- [ ] T1 (S1, S2, inline) Extend the single inline renderer to named actions and matching menu choices. Risk 5 (test deployment). Baseline f6bfc55.
- [ ] T2 (S2, inline) Check live coverage and identify remaining screen-specific prompts from evidence. Same coupled renderer.
## Log
- L1: Los iconos se ven increibles, ahora el siguiente paso seria que estos iconos nuevos se vean en el resto de la interfaz del juego.
En los menus, Pantallas de Carga, al apretar el boton de posturas durante el juego, al acercarse a un item que pide interactuar, etc.
- L2: Editor visuals confirmed by user. Active profile C+0xC44. Code 08 uses context scale +8B8/+8BC. DECIDE and CANCEL also appear in group 4. Assume no global mapping for literal buttons.
- L3: T1 RED missing InterfaceIcons.h. Corrected the mixed-profile fixture. GREEN focused test and 9/9 CTest. Independent verification passed 127 checks and 4320 baseline comparisons, parent repeated 127. Only named symbols with a single tile can change. InterfaceSymbols.log records up to 512 events per run. Screen coverage pending.
