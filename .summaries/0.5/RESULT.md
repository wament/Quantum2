# RESULT: B4c — Simulation Lab surface (restored, gate green, check shipped)

## §0 — A9 #5 answer (recorded, not re-opened)

The Lab is **a MODE, `AppMode::Simulation`, not a dashboard panel.** The project's
standing rule is that anything with its own state machine owns a mode, and the Lab has
one: setup → run → progress → results. Menu placement: the main-menu row is **appended
last** (`MenuOption::SimulationLab` after `LoadShoeCode`, `AppMode::Simulation` after
`ReplayFork`) — numeric order drives dispatch and the label tables, so nothing is
inserted mid-range. #12 stays **unanswered**, deferred with the postponed #10; this
round does not touch it.

## Red proof (before any implementation existed)

Command: `cmake --build build -j8` after copying the preserved TU and registering it.
Exit code 2. Compiler line:

    tests/test_sim_lab_surface.cpp:21:10: fatal error: SimLabSurface.hpp: No such file or directory

Test id: `SimLab surface: the results rows come from the run's own data` `[SimLab][Surface]`
(`tests/test_sim_lab_surface.cpp`). Suite before: 559 registered, build red.