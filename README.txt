City Mayor DLL (WRSR) - 3A Dry-Run Planner
==========================================

Status (3A)
- SAFE scaffold: no hooks, no memory patches, no construction calls.
- Implements the "mayor" planning pipeline in DLL form:
  config -> city snapshot collector (stub) -> deficit evaluation -> prioritized action plan -> dry-run execution/logging.
- `auto_build` is intentionally forced off.

Why this is 3A
- You selected 3A: build the planner first (safe), then connect real game actions in 3B.
- Real auto-construction requires reverse-engineered building placement functions in SOVIET64.exe for your exact build.

Your local game build (checked)
- C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe
- PE timestamp: 0x6B05A574 (2026-11-24 14:55:48 UTC)
- This differs from the SovietKit reference build mentioned in docs (0x6A3EB6AD), so offsets must not be hardcoded.

Files
- src/city_mayor.cpp          Plugin entrypoint (init/tick/hotkeys/report)
- src/cm_types.h              Data model (city metrics, needs, planned actions)
- src/cm_config.h             INI config loading
- src/cm_planner.h            Rule engine (deficits -> prioritized actions)
- src/cm_planner_runtime.h    Logging + scan loop + dry-run executor + self-test
- plugins/city_mayor.ini      Rules/thresholds/priorities/hotkeys
- build-city-mayor.bat        MSVC x64 build script

Build
1. Install Visual Studio C++ x64 / Build Tools.
2. Open "x64 Native Tools Command Prompt for VS".
3. Run:
   build-city-mayor.bat

Install (TesmioLoader)
1. Install TesmioLoader compatible with your game version.
2. Copy build\city_mayor.dll   -> <SovietRepublic>\tesmioloader\plugins\
3. Copy plugins\city_mayor.ini -> <SovietRepublic>\tesmioloader\plugins\
4. Add to <SovietRepublic>\tesmioloader\tesmioloader.ini:
   city_mayor=1
5. Start game via tesmiolauncher.exe

Hotkeys (default)
- Ctrl+Alt+M : toggle planner enabled/disabled (runtime)
- Ctrl+Alt+R : write status report to log

Logs
- <SovietRepublic>\tesmioloader\city_mayor.log
- <SovietRepublic>\tesmioloader\tesmioloader.log

What the 3A planner does now
- Every `scan_seconds`, creates a city snapshot (stub collector).
- Evaluates deficits against thresholds (housing/shop/water/sewage/heat/health/education/fire).
- Scores needs by `priority * deficit`.
- Emits top actions (limited by `max_actions_per_scan`).
- Logs DRY-RUN actions only.

How to tune behavior
Edit plugins/city_mayor.ini:
- [thresholds] min_* values
- [priorities] weights
- [mayor] scan_seconds, max_actions_per_scan, city_radius_m
- [mayor] self_test=1 for startup synthetic planning test

3B roadmap (real auto-build, next)
1. Reverse-engineer SOVIET64.exe (Ghidra/IDA/x64dbg), build-specific:
   - building placement/start-construction function chain
   - validation checks (terrain/collision/ownership/roads/utilities)
   - building type/subtype IDs and orientation/position args
2. Implement signature-based locators (no hardcoded offsets) + version gate by PE timestamp.
3. Replace CollectCitySnapshots() with real game-state reader:
   - enumerate cities/city halls
   - compute real metrics (population/housing capacity, water/sewage, heat, services, jobs)
4. Implement SiteSelector:
   - spiral/grid search around city center/road
   - terrain flatness and collision checks
5. Implement Executor (still dry-run first):
   - one action per tick, cooldowns, budget guard, SEH around game calls
   - explicit "dry_run=0 AND auto_build=1" gate
6. Start with one building type (residential) and one test city, then scale.

Safety notes
- Backup saves before any 3B native execution tests.
- Keep dry-run default on.
- Expect breakage after game updates until signatures are updated.
