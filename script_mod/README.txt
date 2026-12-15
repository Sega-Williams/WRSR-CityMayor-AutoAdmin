City Mayor - Auto Administration (W&R: Soviet Republic)
=======================================================

STATUS: Finished as vanilla "mayor advisor" mod (works now). Native auto-build DLL (3A) is compiled as a safe dry-run planner scaffold; real auto-construction requires RE/hooking (3B).

WHAT IT DOES (in-game, now)
- Treats every finished CITY HALL as a city center (whole republic, all cities).
- Scans buildings in a radius around each city hall (default 900m).
- Prioritizes and reports missing basic services via notifications:
  housing, shop/grocery, water, sewage, heating, hospital/clinic, school/kindergarten, fire station.
- Also counts police/sport/culture buildings for city status.
- Rotates detailed reports across cities to reduce notification spam.

IMPORTANT LIMIT (engine)
- Vanilla WRSR scripts CAN read game state and show notifications/objectives,
  but CANNOT place buildings or start construction automatically.
- Therefore this script mod is a real administration/advisor layer, not an autonomous builder.

INSTALL / USE
- Folder is already in: ...\media_soviet\workshop_wip\city_mayor
- Files: script.ini, mayor.txt
- Load/run the script in-game (workshop WIP/script workflow for your build).
- Build at least one finished City Hall per city.

TUNE (edit mayor.txt)
- radius2 = 900.0 * 900.0;      (city radius)
- needHouses/needShops/...      (thresholds)
- dt > 45.0                     (scan interval, game seconds)
- Script_Sleep(10.0)            (loop sleep)

NATIVE AUTO-BUILD (3B, optional future)
- DLL scaffold (compiled): C:\Users\SeGa9\Documents\WRSR_CityMayor_DLL\build\city_mayor.dll
- Source/package copy: ...\workshop_wip\city_mayor_dll_3a\
- Needs TesmioLoader + reverse-engineered building placement functions for SOVIET64.exe (PE timestamp 0x6B05A574).
- Do not hardcode offsets; use signatures + version gate. Test on save backups.
