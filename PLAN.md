# PLAN - City Mayor / Auto-Administration (WRSR)

## Status snapshot (current)
- [x] Confirm game install and modding surfaces (`SOVIET64.exe`, `media_soviet/scripts`, workshop_wip).
- [x] Confirm vanilla script API limitation: no building placement / start-construction calls.
- [x] Implement vanilla script mayor advisor mod for **all cities** (all finished City Halls).
- [x] Validate script mod against local `SOVIETInstructions.txt` (types/instructions/structure tests pass).
- [x] Implement DLL 3A dry-run planner scaffold (config, rules, logging, hotkeys, worker thread).
- [x] Compile DLL (`build/city_mayor.dll`) and verify exports.
- [x] Add planner unit tests and package tests (all passing).
- [x] Package installable TesmioLoader plugin dist.
- [x] 3B-1/3B-2 native layer: source-of-truth state reader + native placement path implemented.
- [x] Per-city "mayor": one per City Hall, services counted in radius, builds near the hall.
- [x] Building world position resolved (`building+0x3A0`) for radius math and site selection.
- [x] Sig/version gate + game-thread hook + SEH + warmup + cooldown + budget + fail-closed.
- [x] Static verification test vs installed EXE (`tests/test_native_signatures.py`).
- [x] Shipped default: live auto-build (dry_run=0, auto_build=1), reset to dry_run=1 to preview.
- [ ] Runtime test in actual game with TesmioLoader (not available in this environment).

## Phase A - stabilize current deliverable (safe)
1. In-game smoke test script mod:
   - load `workshop_wip/city_mayor` on a save with 0/1/multiple City Halls.
   - verify no script errors, notifications appear, scan cadence ok, no spam flood.
2. Tune thresholds/radius from feedback (housing/shop/water/sewage/heat/health/education/fire).
3. Add optional per-city cooldown and one-issue-per-city-per-scan mode (already partially implemented).

## Phase B - TesmioLoader runtime validation (3A DLL)
1. Install TesmioLoader matching local game build.
2. Copy `dist_tesmioloader_plugin/*` to `tesmioloader/plugins/` and set `city_mayor=1`.
3. Launch via `tesmiolauncher.exe`; confirm `city_mayor.log` shows init/self-test/scan ticks.
4. Validate hotkeys (`Ctrl+Alt+M`, `Ctrl+Alt+R`) and no crashes over 10+ minutes.

## Phase C - 3B real auto-build (native, version-gated)
> Goal: mayor actually places construction (starting with 1 test city, then all cities).

1. **Reverse engineering (Ghidra/IDA/x64dbg) on local `SOVIET64.exe`**
   - PE timestamp: `0x6B05A574` (2026-11-24 UTC) — version gate required.
   - Find signatures for:
     - construction placement/start function chain (UI "build" path)
     - placement validation (terrain slope/collision/ownership/road access/utilities where required)
     - building type/subtype ID mapping / template lookup
     - world<->grid/height/orientation conversion
   - Document calling convention/args/side effects.

2. **Safe executor design**
   - Keep `dry_run=1` default.
   - Real build only when `dry_run=0 AND auto_build=1 AND version_gate_ok=1`.
   - One action per tick, queue + cooldowns + budget cap.
   - SEH/exception guards around game calls; fail closed (disable executor on error).

3. **Real city state collector**
   - Replace stub `CollectCitySnapshots()` with real readers:
     - enumerate City Halls/cities
     - count buildings/services by type in city radius
     - (later) population/housing capacity/jobs/utilities connectivity.
   - Use signature-based reads only.

4. **Site selection**
   - Spiral/grid search near city hall / roads.
   - Validate flatness/space/collisions via game validation function.
   - Prefer deterministic placement.

5. **Incremental rollout (required)**
   - 3B.1: dry-run logs real planned placements (no calls).
   - 3B.2: place **one residential building** in **one test city** via hotkey/manual trigger.
   - 3B.3: auto-place residential only, all cities, strict limits.
   - 3B.4: add shop/water/sewage/heat/health/education/fire.
   - 3B.5: add road/access/utilities-aware placement heuristics.

## Safety / test rules
- Always backup saves before 3B native tests.
- Never hardcode offsets; use signatures + PE timestamp/version gate.
- Log every planned/executed action with city, target type, position, result.
- On unknown version/signature mismatch: disable auto-build, keep dry-run logging only.

## Definition of done (full auto-build)
- On a test republic, with TesmioLoader enabled, mayor plugin automatically places valid construction sites for missing services in all cities (within configured limits) without crashes over a 30+ minute session, and logs actions/audit trail.
