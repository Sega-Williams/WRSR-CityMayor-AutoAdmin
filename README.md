# WRSR City Mayor / Auto-Administration Mod (Workers & Resources: Soviet Republic)

This repository contains a **City Mayor / Auto-Administration** mod for *Workers & Resources: Soviet Republic* (Steam, `SOVIET64.exe`).

## What works (ready)

### 1) Vanilla script mod (works now, no loader needed)
Path: `script_mod/`

- Treats every **finished City Hall** as a city center.
- Scans **all cities in the republic** (all City Halls).
- Evaluates local service deficits in radius (default 900m) and posts prioritized mayor notifications:
  - housing, shop/grocery, water, sewage, heating, hospital/clinic, school/kindergarten, fire station
  - also counts police/sport/culture/kino/hotel/church/attraction
- Rotates reports across cities to reduce spam.
- Safe advisor mode: **does not place buildings** (vanilla script API cannot place/start construction).

Install (already copied to local game WIP folder during development):
- Copy `script_mod/*` to `...\Steam\steamapps\common\SovietRepublic\media_soviet\workshop_wip\city_mayor\`
- Load/run via the game's WIP script/workshop flow for your build.

### 2) Native DLL plugin (TesmioLoader) - real state + native placement path
Path: `src/`, `plugins/`, `dist_tesmioloader_plugin/`

- Exports `TsmPluginApiVersion`, `TsmPluginInit`, `TsmPluginTick`, `TsmPluginShutdown`.
- Reads the **real** game state through a signature-gated native layer:
  - game-state pointer at RVA `0x009DDC88`
  - placed-building vector `+0x11BB8/+0x11BC0`, descriptor `+0x318`, type `+0x368`
  - tallies every building type (houses, shops, schools, kindergartens, hospitals, fire stations, water/sewage/power, city halls)
- Plans deficits for the whole republic and logs every action.
- **Native placement** through the game's own building tool (`0x14050B290` -> `0x1402D77C0`), driven by the **game-thread hook** on the per-frame tool dispatcher (`0x14032B8C0`).

Safety (fail closed):
- Every site is checked against the exact PE TimeDateStamp (`0x6B05A574`) **and** a
  byte-for-byte prologue signature. Any mismatch disables the whole native layer -
  nothing is patched, nothing is placed.
- `dry_run = 1` by default. Native placement needs `dry_run = 0` **and**
  `auto_build = 1` **and** the timestamp/signature gate **and** the game-thread hook.
- Placement happens only on the game thread, at most one action per scan; a
  failure stops the scan (no retry storm). All calls are SEH-guarded.
- BACK UP SAVES before the first `auto_build=1` run.

Install (requires TesmioLoader):
1. Copy `dist_tesmioloader_plugin/city_mayor.dll` and `city_mayor.ini` to `<SovietRepublic>\tesmioloader\plugins\`
2. Add `city_mayor=1` to `<SovietRepublic>\tesmioloader\tesmioloader.ini`
3. Launch via `tesmiolauncher.exe`
4. Check `<SovietRepublic>\tesmioloader\city_mayor.log`

Hotkeys: `Ctrl+Alt+M` toggle, `Ctrl+Alt+R` report, `Ctrl+Alt+B` single test placement.

## Tests

Run:
```bat
run_tests.bat
```
or individually:
```bat
python tests\test_script_mod.py
python tests\test_dll_package.py
python tests\test_native_signatures.py
build_planner_test.bat   (optional; requires g++)
```

Covered:
- Script mod structure/instructions/types against local `SOVIETInstructions.txt`.
- DLL package presence/size/exports/config safety (`dry_run=1`, `auto_build=0`).
- **Native signature test**: every RVA and prologue signature the DLL hardcodes is
  re-checked against the installed `SOVIET64.exe`, plus the structural offsets the
  DLL relies on appear in the functions it calls.
- Planner logic unit test (C++): deficit detection, priority ordering, action cap.

## Honesty / limits
- In-game execution (actually seeing a building appear) **cannot be verified in
  this environment** - the game is not launched here. The repo's `run_tests.bat`
  verifies everything verifiable statically; the remaining step is a live run.
- The live run is intentionally a one-way, opt-in switch, with a single-shot test
  key (`Ctrl+Alt+B`), so a first in-game check is one safe action.
- No hardcoded offsets are applied blindly: the version gate plus per-site
  signature checks mean a game update turns this into a no-op, not a crash.

## Project layout
- `script_mod/` - vanilla in-game advisor mod (ready)
- `src/` - DLL plugin source (native layer + planner + executor)
- `plugins/city_mayor.ini` - DLL config
- `dist_tesmioloader_plugin/` - installable DLL package
- `tests/` - tests (script, package, native signatures, planner)
- `RE_NOTES.md` - reverse-engineering notes for the target build
- `PLAN.md` - rollout plan / status
