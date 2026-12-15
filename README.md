# WRSR City Mayor / Auto-Administration Mod (Workers & Resources: Soviet Republic)

This repository contains a **City Mayor / Auto-Administration** mod for *Workers & Resources: Soviet Republic* (Steam, `SOVIET64.exe`).

## What works now (ready)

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
- Load/run via the game’s WIP script/workshop flow for your build.
- Build at least one finished City Hall per city.

### 2) Native DLL plugin scaffold (3A dry-run planner) — compiled
Path: `src/`, `plugins/`, `dist_tesmioloader_plugin/`

- TesmioLoader plugin (`TsmPluginInit`/`TsmPluginTick`/`TsmPluginShutdown` exports).
- Configurable planner (thresholds/priorities/scan interval/hotkeys).
- Dry-run only (`auto_build` forced off). No game hooks, no memory patching, no construction calls.
- Built DLL: `build/city_mayor.dll` (MinGW-w64, exports verified).

Install (requires TesmioLoader):
1. Copy `dist_tesmioloader_plugin/city_mayor.dll` and `city_mayor.ini` to `<SovietRepublic>\tesmioloader\plugins\`
2. Add `city_mayor=1` to `<SovietRepublic>\tesmioloader\tesmioloader.ini`
3. Launch via `tesmiolauncher.exe`
4. Check `<SovietRepublic>\tesmioloader\city_mayor.log`

Hotkeys: `Ctrl+Alt+M` toggle, `Ctrl+Alt+R` report.

## Tests

Run:
```bat
python tests\test_script_mod.py
python tests\test_dll_package.py
build_planner_test.bat   (optional; requires g++)
```

Covered:
- Script mod structure/instructions/types against local `SOVIETInstructions.txt` (no unknown building types, no forbidden build-placement calls, braces balanced).
- DLL package presence/size/exports/config safety (`dry_run=1`, `auto_build=0`).
- Planner logic unit test (C++) for deficit detection, priority ordering, action cap, education aggregation.

## Limits / honesty
- Real **auto-construction** is not possible via vanilla scripts (API confirmed: no place/start-construction instruction).
- Real auto-construction via DLL requires reverse engineering of building placement/start-construction functions in the local `SOVIET64.exe` build (PE timestamp `0x6B05A574`, 2026-11-24 UTC). This must use signatures + version gate (no hardcoded offsets).
- This environment had no MSVC/TesmioLoader installed; MinGW-w64 was used to compile the 3A DLL. Actual in-game TesmioLoader runtime test was not possible here.

## Project layout
- `script_mod/` - vanilla in-game advisor mod (ready)
- `src/` - DLL plugin source (3A dry-run planner)
- `plugins/city_mayor.ini` - DLL config
- `dist_tesmioloader_plugin/` - installable DLL package
- `tests/` - tests
- `PLAN.md` - work plan / next steps for full auto-build (3B)
