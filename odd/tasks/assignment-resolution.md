# Assignment resolution
Objective: Resolve current Nioh 1 bindings by action context, independently of ExtendedInput.
Branch: development | Delivery: local work-unit commit | Tests: CMake/CTest (C++17)

## Specs
- S1. "Continua con la creación del repositorio y el desarrollo de la primera etapa." The accepted stage 1 is "Resolver las asignaciones actuales por acción y contexto." Use the documented 120 editor rows and both profiles as captured evidence. Accept a context and snapshot of six assignment fields. Preserve the distinctions between keyboard alternatives, mouse alternatives, required modifiers, unknown context, unknown input, missing assignment and missing symbol. The first stage is the offline resolver described by the research; live editor integration is stage 2.
- S2. "la idea del mod es que funcione independientemente de `Nioh1ExtendedInput`." Vanilla resolution must run with no ExtendedInput dependency. Additional codes may be recognized only through explicitly supplied capabilities, individually. Runtime discovery/activation is a later integration.
- S3. "Si, me parece bien Nioh1DynamicInputIcons." Create repository at workspace/mods/Nioh1DynamicInputIcons, first commit on main, then development.

## Tasks
- [x] T1 (S3, inline) Initialize the independent repository. Commit ffded73 (main); development created.
- [x] T2 (S1, S2, inline) Implemented the context-aware assignment resolver and optional input capabilities. RED and GREEN observed. Commit 87f4d1b.

## Log
- L1 (user request):

Si, me parece bien Nioh1DynamicInputIcons. Continua con la creación del repositorio y el desarrollo de la primera etapa.
La idea de contemplar `Nioh1ExtendedInput` desde la primera etapa me parece buena, ya que eventualmente pensaba en que los iconos dinámicos tambien funcionen con los botones adicionales del mod, pero la idea del mod es que funcione independientemente de `Nioh1ExtendedInput`.
De forma tal que, si un jugador quiere los IconosDinamicos y no quiere instalar el otro mod.
¿Que recomendas? ¿Crear dos versiones del mod o que el mismo mod pueda generar 2 compilados distintos? ¿Desarrollar un modulo aparte que se encarge exclusivamente de la compatibilidad con `Nioh1ExtendedInput`? ¿Que el mod ya contemple desde el principio `Nioh1ExtendedInput` y tenga la logica ya integrada pero que esta no se "active" a menos que detecte `Nioh1ExtendedInput`? ¿alguna otra alternativa? Pensa rigurosamente acerca de esta situacion.

- Evidence: research/knowledge-base/paso-3/interfaz/prototipo/filas.csv and entrada/asignaciones.md; research/to-verify/interfaz/prototipo.md; ExtendedInput's MouseInput.h and KeyboardCatalog.h. Integration proof remains pending. Design: one distributable mod with an internal optional capabilities adapter, no dependency on ExtendedInput for vanilla resolution.
- L2: RED with the compiled resolver stub: CTest failed (Incorrect captured prompt shape). GREEN after implementing the resolver: 1/1 CTest passed; direct executable reports 120 action rows and both profiles, including context and capability cases. MSVC 19.44 x64, Release, CMake Ninja. Visual Studio generator configuration failed to identify the compiler; the explicitly initialized VS 2022 developer environment and Ninja worked. No game execution or runtime module discovery is part of this unit. Rollback: remove the stage-1 library, test fixture/test/CMake target and README additions as one unit.
- L3: Commit 87f4d1b assessed against ffded73 (native tier medium, review_due false, under_budget). The generated fixture contributes 122 lines of captured data. The compile flags explicitly use C++17. Stage 1 is complete; live editor observation and texture rendering remain future stages.
