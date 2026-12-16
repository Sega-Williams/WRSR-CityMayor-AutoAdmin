# RE Notes (SOVIET64.exe local build)

## Target binary
- Path: C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\SOVIET64.exe
- PE timestamp: 0x6B05A574 (2026-11-24 14:55:48 UTC)
- Image base: 0x140000000

## Confirmed strings / xrefs (static)
- infra_construction_start (.rdata RVA 0x8C0BE8, VA 0x1408C0BE8)
  - xref: 0x140096E7C (LEA rdx,[rip+0x829D65])
- construction_fundrub (RVA 0x8C0C88)
  - xref: 0x140096A59
- construction_fundusd (RVA 0x8C0C18)
  - xref: 0x140096C89
- infra_construction_cancel (RVA 0x8C2830)
  - xrefs: 0x1400A01F0, 0x1400A0208
- COStartRoadBuild (RVA 0x8C0C30)
  - xref: 0x140096FBB
- BuyBuildingResources (RVA 0x92D718) xref 0x14064EAA9

## Observed command/UI handler pattern
Around 0x140096E7C (construction start path):
- Calls FUN_140422E60 (0x140422E60) with (rcx=game/ui ctx, rdx=command string, r8b=1)
- Iterates construction selection arrays in bp (+0x08/+0x10 index list, +0x20/+0x28 object list)
- Calls FUN_14054C260 or FUN_14054BF10 per selected construction object depending on mode flag.

FUN_140422E60 prologue (signature candidate):
- 48 89 5C 24 10 48 89 6C 24 18 57 48 83 EC 30 80 79 3C 00 ...
- Uses rcx+0xFDB0 / rcx+0xFDA8 (UI/audio/command subsystem).

FUN_14054C260 prologue:
- 48 8B C4 44 88 40 18 88 50 10 55 53 56 57 41 54 41 55 41 56 41 57 48 83 EC 70 ...
- Iterates construction entries in cx+0x2B0..+0x2B8 (8-byte pointers), checks entry+0x140 flag and +0x124 index.

FUN_14054BF10 prologue:
- 48 8B C4 88 50 10 55 53 56 57 41 54 41 55 41 56 41 57 48 83 EC 80 ...

## What is still missing for full auto-placement
- Function that creates a new construction/building site from building type + world position + orientation.
- Building type registry mapping (buildingtypes.ini/bin ids to runtime type ids used by construction creation).
- Placement validation call used by UI before creation.
- Safe global game context pointer discovery for calling creation from plugin thread.

## Resolved: game-state context and placed-building registry (local build)
- Global slot holding the game-state pointer: **RVA 0x009DDC88** (in `.data`).
    ctx = *(void**)(base + 0x009DDC88)
  Confirmed by code that loads that slot and then reads `[rcx+0xF9C]`,
  `[rcx+0xFA4]` and `[rcx+0x11BB8]` (e.g. 0x14024892A, 0x1404FC5BF).
- Placed-building vector on ctx: begin `+0x11BB8`, end `+0x11BC0`, stride 8
  (vector of pointers). Count helper used by the engine is `0x1400186C0`
  (`(end-begin)/8`), element access `0x1400186B0` (`*(begin)+i*8`).
- Building -> descriptor pointer at building `+0x318`.
- Descriptor: type int `+0x368`, subtype int `+0x36C`, inline char[] ident `+0`.
  Building-type ids seen: 0x11, 0x12C, 0x13, 0x14, 0x23, 0x2A, 0x2F, 0x5C(=92
  WATER_WELL), matching the script BUILDINGTYPE_* constants.
- Building-type descriptor registry on ctx: begin `+0xD320`, end `+0xD328`,
  stride `0x2D0`; lookup by ident string is `0x14003D8D0` (compares inline
  descriptor string byte-by-byte).

## Resolved: building placement tool chain (local build)
- Building tool: `0x1402D77C0` (size 0x1D7B5, contains 33 `xor dil,dil`
  validity blocks). Entry sets `[ctx+0x11AB0]=-1`, `[ctx+0x11AB4]=-1`,
  `[ctx+0x11AB8]=0`; returns success when `[ctx+0x11AB0] == -1` at the end.
- Place-at wrapper: `0x14050B290`
    bool Place(void* ctx, const float pos[3], float rot, const char* ident,
               bool altPath, bool flag)
  - saves/restores ctx position `+0xF9C..+0xFA4` and rotation `+0xFC4`
  - snaps Y to terrain via `C3D_TERRAIN::CollisionTerrainHeightOverPoint`
  - if ident != null, resolves descriptor via `0x14003D8D0` and stores it at
    `[ctx+0xD4C8]`
  - calls `0x1402D5CC0` (prepare) then loops `0x1402D77C0` (up to 15x) while
    `[ctx+0x11AB0] == 0xA`; returns `[ctx+0x11AB0] == -1`
  - arg list: arg2 (xmm2) = rotation, arg3 (r9) = type ident, arg5/arg6 stack
    bytes; UI callers pass arg5=0, arg6=1.
- The per-frame tool dispatcher `0x14032B8C0` is called once per frame from
  `0x14011D9D5`; its prologue (18 bytes) is a clean hook site so the executor can
  run on the game thread.

## Resolved: building world position (local build)
- A building embeds a `C3D_NODE` at `building + 0x320` (seen as `lea rcx,[rsi+0x320]`
  at RVA `0x146306`).
- The IAT slot `0x1408B2038` resolves to
  `?GetPositionPointer@C3D_NODE@@QEAAPEAVC3DVECTOR3@@XZ` in `C3DDLL64.dll`, whose
  body is `lea rax,[rcx+0x80]` (RVA `0xB8EA0`).
- Therefore the building's world position `C3DVECTOR3` is at
  **`building + 0x3A0`** (x `+0x3A0`, y `+0x3A4`, z `+0x3A8`).
- `tests/test_native_signatures.py` verifies the `lea rcx,[rsi+0x320]`, the IAT
  name, and the `lea rax,[rcx+0x80]` body against the installed files.

## Per-city ("mayor") design
- City = a building whose descriptor type is `39` (BUILDINGTYPE_CITYHALL).
- Services of a city = buildings within `city_radius_m` of the City Hall,
  counted by descriptor type.
- The executor places one building per city per scan near the City Hall, trying
  ring offsets (50/70/90/115 m, 8 angles) until the game's tool accepts a spot.
- Per-city identity for cooldowns is the native City Hall pointer.

## Practical conclusion
- Implemented and compiled: real state reader (building tallies) + native
  placement executor, all gated on PE timestamp 0x6B05A574 + exact prologue
  signatures + a game-thread hook, dry-run by default.
- Remaining work is in-game validation on a save backup: the calling context of
  `0x14050B290` outside the UI (tool-active assumptions, subtype) can only be
  confirmed live. `tests/test_native_signatures.py` re-verifies every static
  assumption against the installed EXE.
