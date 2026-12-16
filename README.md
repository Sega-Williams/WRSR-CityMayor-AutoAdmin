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

### 2) Native DLL plugin (TesmioLoader) - a real mayor for every city
Path: `src/`, `plugins/`, `dist_tesmioloader_plugin/`

- Exports `TsmPluginApiVersion`, `TsmPluginInit`, `TsmPluginTick`, `TsmPluginShutdown`.
- **One mayor per finished City Hall.** Each scan, every mayor:
  - counts the services inside its city radius (default 900 m);
  - decides the biggest deficit (housing -> shop -> water -> sewage -> hospital -> school -> fire);
  - **builds it** near the City Hall using the game's own building tool.
- Reads the **real** game state through a signature-gated native layer:
  - game-state pointer at RVA `0x009DDC88`
  - placed-building vector `+0x11BB8/+0x11BC0`, descriptor `+0x318`, type `+0x368`
  - **building world position `+0x3A0`** (C3D_NODE at `+0x320` + `GetPositionPointer` returns `+0x80`)
- **Native placement** through the game's own building tool (`0x14050B290` -> `0x1402D77C0`), driven by the **game-thread hook** on the per-frame tool dispatcher (`0x14032B8C0`). Candidate spots are tried on rings (50/70/90/115 m) around the City Hall until the game's validator accepts one.

Safety (fail closed):
- Every site is checked against the exact PE TimeDateStamp (`0x6B05A574`) **and** a
  byte-for-byte prologue signature. Any mismatch disables the whole native layer -
  nothing is patched, nothing is placed.
- Shipped default is live auto-build (`dry_run=0`, `auto_build=1`); set
  `dry_run=1` to preview only. Real placement still requires the timestamp/signature
  gate **and** the game-thread hook to succeed.
- Placement happens only on the game thread, after a 20 s warm-up, at most one
  building per city per scan (capped by `max_actions_per_scan`) with a 45 s per-city
  cooldown and an optional `max_total_builds` hard stop. All calls are SEH-guarded.
- `Ctrl+Alt+M` toggles the whole mod at runtime.
- BACK UP SAVES before the first live run.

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
  this environment** - the game is not launched here. `run_tests.bat` verifies
  everything verifiable statically; the remaining step is a live run on a backup.
- Placement is "the game's own tool, driven by us": the building tool validates
  terrain/space, so odd spots simply fail and the mayor tries the next ring.
  Utility buildings (water/sewage/heating) may also need player-built pipe
  connections to actually do work - the mod places the building, the network is
  still the player's job (as in the base game).
- No hardcoded offsets are applied blindly: the version gate plus per-site
  signature checks mean a game update turns this into a no-op, not a crash.
- First in-game check can be one safe action with `dry_run=1` or the single-shot
  key `Ctrl+Alt+B`.

## What to expect in `city_mayor.log`

On a matching build with the DLL installed:
```
[..] City Mayor plugin loaded (0.4-percity)
[..] native: exe timestamp=0x6B05A574 (expect 0x6B05A574)
[..] native: signature tool=1 place=1 lookup=1 framedispatch=1
[..] native: all gates passed ...
[..] native: frame hook installed; native placement ARMED
[..] mayor #1: center=(1234,5678) houses=3 shops=0 water=1 ...
[..] City #2: planned=3 action(s)
[..] mayor City #2: placed 'shop_grocerystore' (type 3) at (1281,5700) ring=55
[..] native: Place returned ok=1 toolstate=-1
```
If the build does not match, you will instead see
`native: PE timestamp mismatch - native layer DISABLED (fail closed)` and only
dry-run lines - that is the safety working, not a broken install.

Troubleshooting:
- `native layer unavailable` -> wrong game build (timestamp/signature mismatch).
- `game-thread hook unavailable` -> the host refused the hook; placement locked off.
- `no City Hall - no mayor appointed yet` -> build/finish a City Hall.
- `no valid spot found ... near city centre` -> the 16 ring spots were all
  rejected by the game's validator (dense/sloped/water). It retries next scan.

## Project layout
- `script_mod/` - vanilla in-game advisor mod (ready)
- `src/` - DLL plugin source (native layer + planner + executor)
- `plugins/city_mayor.ini` - DLL config
- `dist_tesmioloader_plugin/` - installable DLL package
- `tests/` - tests (script, package, native signatures, planner)
- `RE_NOTES.md` - reverse-engineering notes for the target build
- `PLAN.md` - rollout plan / status
