#pragma once
// cm_autobuild.h - native (reverse-engineered) layer of the City Mayor plugin.
//
// Everything here is gated on the exact game build (PE TimeDateStamp) AND on a
// byte-for-byte signature check of every site we are about to touch. On any
// mismatch the whole layer stays disabled and the plugin falls back to the
// safe dry-run planner - a game update must make this refuse, never corrupt.
//
// Build this targets:
//   SOVIET64.exe  PE TimeDateStamp = 0x6B05A574
//   ImageBase     0x140000000
//
// Facts confirmed statically against that build (see RE_NOTES.md):
//   * game-state pointer lives in a global at RVA 0x009DDC88
//       ctx = *(void**)(base + 0x009DDC88)
//   * placed-building vector on ctx: begin +0x11BB8, end +0x11BC0, stride 8
//   * building -> descriptor pointer at building +0x318
//   * descriptor -> type int +0x368, subtype int +0x36C, inline char[] ident +0
//   * building type descriptor registry on ctx: begin +0xD320, end +0xD328,
//     stride 0x2D0, searched by the game's own lookup at 0x14003d8d0
//   * building-tool placement wrapper 0x14050b290:
//       bool Place(ctx, const float pos[3], float rot, const char* ident,
//                  bool altPath, bool flag)
//     returns true when ctx+0x11AB0 == -1 (placed / no pending error)
//   * the wrapper drives the real building tool at 0x1402d77c0
//   * the per-frame tool dispatcher at 0x14032b8c0 runs on the game thread;
//     we hook its prologue to execute at most one queued action per frame

#include "tesmio_plugin.h"
#include "cm_log.h"
#include "cm_types.h"
#include <stdint.h>
#include <stddef.h>

namespace cm {

// ---------------------------------------------------------------------------
// Version gate constants
// ---------------------------------------------------------------------------
static const uint32_t CM_EXPECT_TIMESTAMP = 0x6B05A574u;
static const uint32_t CM_CTX_GLOBAL_RVA   = 0x009DDC88u;

static const uint32_t CM_FN_TOOL_RVA      = 0x002D77C0u; // building tool
static const uint32_t CM_FN_PLACE_RVA     = 0x0050B290u; // place-at wrapper
static const uint32_t CM_FN_LOOKUP_RVA    = 0x0003D8D0u; // descriptor lookup
static const uint32_t CM_FN_FRAMEDISP_RVA = 0x0032B8C0u; // per-frame tool dispatch

// ctx field offsets
static const uint32_t CM_OFF_DESC_BEGIN = 0x000D320u;
static const uint32_t CM_OFF_DESC_END   = 0x000D328u;
static const uint32_t CM_DESC_STRIDE    = 0x2D0u;
static const uint32_t CM_DESC_TYPE      = 0x368u;
static const uint32_t CM_DESC_SUBTYPE   = 0x36Cu;

static const uint32_t CM_OFF_SELECTED   = 0x000D4C8u;
static const uint32_t CM_OFF_POS        = 0x0000F9Cu; // float x, y(+4), z(+8)
static const uint32_t CM_OFF_ROT        = 0x0000FC4u;
static const uint32_t CM_OFF_TOOLSTATE  = 0x0011AB0u;

static const uint32_t CM_OFF_BLD_BEGIN  = 0x0011BB8u;
static const uint32_t CM_OFF_BLD_END    = 0x0011BC0u;
static const uint32_t CM_OFF_BLD_DESC   = 0x318u;
// building world position: C3D_NODE is embedded at building+0x320 and
// C3D_NODE::GetPositionPointer returns node+0x80, so the C3DVECTOR3 lives at
// building+0x3A0 (x), +0x3A4 (y), +0x3A8 (z).
static const uint32_t CM_OFF_BLD_POS    = 0x3A0u;
static const uint32_t CM_OFF_BLD_FINISH = 0x000u; // unknown; city hall presence used instead

// building type ids as published to scripts (SOVIETInstructions.txt)
static const int CM_BT_LIVING        = 2;
static const int CM_BT_SHOP          = 3;
static const int CM_BT_SCHOOL        = 4;
static const int CM_BT_KINDERGARTEN  = 10;
static const int CM_BT_POWERPLANT    = 17;
static const int CM_BT_HOSPITAL      = 36;
static const int CM_BT_FIRESTATION   = 37;
static const int CM_BT_CITYHALL      = 39;
static const int CM_BT_WATER_WELL    = 92;
static const int CM_BT_SEWAGE_PUMP   = 93;

// ---------------------------------------------------------------------------
// Signatures (exact prologue bytes of the target build)
// ---------------------------------------------------------------------------
static const uint8_t CM_SIG_TOOL[] = {
    0x40,0x55,0x53,0x56,0x57,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,
    0x48,0x8d,0xac,0x24,0x88,0x53,0xff,0xff
};
static const uint8_t CM_SIG_PLACE[] = {
    0x48,0x89,0x5c,0x24,0x18,0x56,0x48,0x81,0xec,0x80,0x00,0x00,0x00,
    0xf3,0x0f,0x10,0x81,0x9c,0x0f,0x00,0x00,0x48,0x8b,0xd9
};
static const uint8_t CM_SIG_LOOKUP[] = {
    0x48,0x89,0x5c,0x24,0x08,0x48,0x89,0x74,0x24,0x10,0x48,0x89,0x7c,0x24,0x18,
    0x4c,0x8b,0x81,0x28,0xd3,0x00,0x00
};
static const uint8_t CM_SIG_FRAMEDISP[] = {
    0x40,0x55,0x41,0x54,0x41,0x55,0x41,0x56,0x41,0x57,
    0x48,0x8d,0xac,0x24,0xe0,0xdb,0xff,0xff
};

template <size_t N>
static bool CmBytesMatch(const uint8_t* p, const uint8_t (&sig)[N]) {
    if (!p) return false;
    for (size_t i = 0; i < N; i++) if (p[i] != sig[i]) return false;
    return true;
}

// ---------------------------------------------------------------------------
// Native bindings
// ---------------------------------------------------------------------------
struct NativeCounts {
    int total = 0;
    int cityHalls = 0;
    int houses = 0;
    int shops = 0;
    int schools = 0;
    int kindergartens = 0;
    int hospitals = 0;
    int fireStations = 0;
    int water = 0;
    int sewage = 0;
    int power = 0;
};

// bool Place(ctx, const float pos[3], float rot, const char* ident,
//            bool altPath, bool flag)
typedef bool (__fastcall *CmPlaceFn)(void*, const float*, float, const char*, bool, bool);
// void FrameDispatch(void* toolsCtx)
typedef void (__fastcall *CmFrameDispFn)(void*);

struct NativeBindings {
    bool    ok = false;
    uint8_t* ctxGlobal = nullptr;  // &(the global slot holding the game state)
    uint8_t* fnTool = nullptr;
    uint8_t* fnPlace = nullptr;
    uint8_t* fnLookup = nullptr;
    uint8_t* fnFrameDisp = nullptr;
    uint32_t timestamp = 0;
    bool     hookInstalled = false;
    void*    hookTrampoline = nullptr;
};

static NativeBindings g_native;

// Optional callback set by the plugin; invoked once per game frame from the
// hooked dispatcher. Kept in the native layer so the hook body stays trivial.
typedef void (*CmFrameCallback)();
static CmFrameCallback g_frameCallback = nullptr;

static uint32_t CmPeTimestamp() {
    if (!g_exeBase) return 0;
    uint32_t ts = 0;
#ifdef _MSC_VER
    __try {
        uint32_t e_lfanew = *(uint32_t*)(g_exeBase + 0x3C);
        ts = *(uint32_t*)(g_exeBase + e_lfanew + 8);
    } __except (EXCEPTION_EXECUTE_HANDLER) { ts = 0; }
#else
    uint32_t e_lfanew = *(uint32_t*)(g_exeBase + 0x3C);
    ts = *(uint32_t*)(g_exeBase + e_lfanew + 8);
#endif
    return ts;
}

static void InitNativeBindings() {
    g_native = NativeBindings{};
    if (!g_exeBase || g_exeSize < 0x100000) {
        CmLog("native: no exe base/size; native layer disabled");
        return;
    }

    g_native.timestamp = CmPeTimestamp();
    CmLog("native: exe timestamp=0x%08X (expect 0x%08X)", g_native.timestamp, CM_EXPECT_TIMESTAMP);

    g_native.ctxGlobal = g_exeBase + CM_CTX_GLOBAL_RVA;
    g_native.fnTool    = g_exeBase + CM_FN_TOOL_RVA;
    g_native.fnPlace   = g_exeBase + CM_FN_PLACE_RVA;
    g_native.fnLookup  = g_exeBase + CM_FN_LOOKUP_RVA;
    g_native.fnFrameDisp = g_exeBase + CM_FN_FRAMEDISP_RVA;

    bool sigTool   = CmBytesMatch(g_native.fnTool, CM_SIG_TOOL);
    bool sigPlace  = CmBytesMatch(g_native.fnPlace, CM_SIG_PLACE);
    bool sigLookup = CmBytesMatch(g_native.fnLookup, CM_SIG_LOOKUP);
    bool sigFrame  = CmBytesMatch(g_native.fnFrameDisp, CM_SIG_FRAMEDISP);

    CmLog("native: signature tool=%d place=%d lookup=%d framedispatch=%d",
          (int)sigTool, (int)sigPlace, (int)sigLookup, (int)sigFrame);

    if (g_native.timestamp != CM_EXPECT_TIMESTAMP) {
        CmLog("native: PE timestamp mismatch - native layer DISABLED (fail closed)");
        return;
    }
    if (!sigTool || !sigPlace || !sigLookup || !sigFrame) {
        CmLog("native: signature mismatch - native layer DISABLED (fail closed)");
        return;
    }
    g_native.ok = true;
    CmLog("native: all gates passed (timestamp + signatures). Read-only state access enabled.");
}

static bool NativeAvailable() { return g_native.ok; }

// Validate the game-state pointer before anybody dereferences it.
static void* NativeCtx() {
    if (!g_native.ok) return nullptr;
    void* ctx = nullptr;
#ifdef _MSC_VER
    __try { ctx = *(void**)g_native.ctxGlobal; }
    __except (EXCEPTION_EXECUTE_HANDLER) { return nullptr; }
#else
    ctx = *(void**)g_native.ctxGlobal;
#endif
    if (!ctx) return nullptr;
    if (!ReadablePtr(ctx, 0x12000)) return nullptr;

    // The placed-building vector must look sane if it is non-empty.
    uint8_t* begin = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_BEGIN);
    uint8_t* end   = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_END);
    if (begin || end) {
        if (end < begin) return nullptr;
        size_t count = (size_t)(end - begin) / 8;
        if (count > 500000) return nullptr;
        if (count && !ReadablePtr(begin, count * 8)) return nullptr;
    }
    return ctx;
}

// Read a descriptor's inline ident string. Returns false if it does not look
// like a clean ASCII token (stale pointer, garbage, ...).
static bool NativeDescIdent(const void* desc, char* out, int n) {
    if (!desc || n <= 1) return false;
    const char* s = (const char*)desc;
    if (!ReadablePtr(s, 1)) return false;
    int i = 0;
    for (; i < n - 1; i++) {
        char c = 0;
#ifdef _MSC_VER
        __try { c = s[i]; } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#else
        c = s[i];
#endif
        if (c == 0) break;
        if ((unsigned char)c < 32 || (unsigned char)c > 126) return false;
        out[i] = c;
    }
    out[i] = 0;
    return i > 0;
}

// One placed building: enough to count services and locate a city.
// Plain POD (no default initializers) so a large static buffer lands in .bss.
struct NativeBuilding {
    void* ptr;
    int   type;
    int   subtype;
    float x, y, z;
};

// Copy the placed-building vector into a caller-supplied array (bounded).
static bool NativeCollectBuildings(void* ctx, NativeBuilding* out, int maxOut, int& count) {
    count = 0;
    if (!ctx || !out || maxOut <= 0) return false;

    uint8_t* begin = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_BEGIN);
    uint8_t* end   = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_END);
    if (!begin || !end || end < begin) return true; // empty vector is valid
    size_t total = (size_t)(end - begin) / 8;
    if (total > 500000) return false;
    if (total > (size_t)maxOut) total = (size_t)maxOut;

#ifdef _MSC_VER
    __try {
#endif
        for (size_t i = 0; i < total; i++) {
            void* b = *(void**)(begin + i * 8);
            if (!b || !ReadablePtr(b, CM_OFF_BLD_POS + 12)) continue;
            void* desc = *(void**)((uint8_t*)b + CM_OFF_BLD_DESC);
            if (!desc || !ReadablePtr(desc, CM_DESC_TYPE + 8)) continue;
            NativeBuilding& nb = out[count++];
            nb.ptr = b;
            nb.type = *(int*)((uint8_t*)desc + CM_DESC_TYPE);
            nb.subtype = *(int*)((uint8_t*)desc + CM_DESC_SUBTYPE);
            nb.x = *(float*)((uint8_t*)b + CM_OFF_BLD_POS);
            nb.y = *(float*)((uint8_t*)b + CM_OFF_BLD_POS + 4);
            nb.z = *(float*)((uint8_t*)b + CM_OFF_BLD_POS + 8);
        }
#ifdef _MSC_VER
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        CmLog("native: SEH 0x%08X while collecting buildings", GetExceptionCode());
        return false;
    }
#endif
    return true;
}

// Walk the placed-building vector and tally by building type.
static bool NativeCountBuildings(void* ctx, NativeCounts& out) {
    out = NativeCounts{};
    if (!ctx) return false;

    uint8_t* begin = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_BEGIN);
    uint8_t* end   = *(uint8_t**)((uint8_t*)ctx + CM_OFF_BLD_END);
    if (!begin || !end || end < begin) return true; // empty vector is valid
    size_t count = (size_t)(end - begin) / 8;
    if (count > 500000) return false;

#ifdef _MSC_VER
    __try {
#endif
        for (size_t i = 0; i < count; i++) {
            void* b = *(void**)(begin + i * 8);
            if (!b) continue;
            if (!ReadablePtr(b, CM_OFF_BLD_DESC + 8)) continue;
            void* desc = *(void**)((uint8_t*)b + CM_OFF_BLD_DESC);
            if (!desc || !ReadablePtr(desc, CM_DESC_TYPE + 8)) continue;
            int type = *(int*)((uint8_t*)desc + CM_DESC_TYPE);
            out.total++;
            switch (type) {
                case CM_BT_CITYHALL:    out.cityHalls++; break;
                case CM_BT_LIVING:      out.houses++; break;
                case CM_BT_SHOP:        out.shops++; break;
                case CM_BT_SCHOOL:      out.schools++; break;
                case CM_BT_KINDERGARTEN: out.kindergartens++; break;
                case CM_BT_HOSPITAL:    out.hospitals++; break;
                case CM_BT_FIRESTATION: out.fireStations++; break;
                case CM_BT_WATER_WELL:  out.water++; break;
                case CM_BT_SEWAGE_PUMP: out.sewage++; break;
                case CM_BT_POWERPLANT:  out.power++; break;
                default: break;
            }
        }
#ifdef _MSC_VER
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        CmLog("native: SEH 0x%08X while counting buildings", GetExceptionCode());
        return false;
    }
#endif
    return true;
}

// Find a descriptor of the given building type in the ctx registry and copy its
// runtime ident (the string the engine keys building types on).
static bool NativeFindIdentByType(void* ctx, int type, char* out, int n) {
    out[0] = 0;
    if (!ctx) return false;

    uint8_t* begin = *(uint8_t**)((uint8_t*)ctx + CM_OFF_DESC_BEGIN);
    uint8_t* end   = *(uint8_t**)((uint8_t*)ctx + CM_OFF_DESC_END);
    if (!begin || !end || end < begin) return false;
    size_t count = (size_t)(end - begin) / CM_DESC_STRIDE;
    if (count > 100000) return false;

#ifdef _MSC_VER
    __try {
#endif
        for (size_t i = 0; i < count; i++) {
            uint8_t* d = begin + i * CM_DESC_STRIDE;
            if (!ReadablePtr(d, CM_DESC_TYPE + 8)) continue;
            if (*(int*)(d + CM_DESC_TYPE) != type) continue;
            if (NativeDescIdent(d, out, n)) return true;
        }
#ifdef _MSC_VER
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        CmLog("native: SEH 0x%08X in descriptor scan", GetExceptionCode());
        return false;
    }
#endif
    return false;
}

// Place one building using an already-resolved type ident. This is the low
// level call used by the city executor for each candidate position.
static bool NativePlaceIdent(void* ctx, const char* ident, const float pos[3], float rot, bool dry) {
    if (!g_native.ok || !ctx || !ident || !ident[0]) return false;
    if (dry) {
        CmLog("native: DRY - would call Place(ctx=%p, pos=(%.1f,%.1f,%.1f), rot=%.3f, '%s')",
              ctx, pos[0], pos[1], pos[2], rot, ident);
        return true;
    }
    CmPlaceFn fn = (CmPlaceFn)g_native.fnPlace;
    bool ok = false;
#ifdef _MSC_VER
    __try {
        ok = fn(ctx, pos, rot, ident, false, true);
    } __except (EXCEPTION_EXECUTE_HANDLER) {
        CmLog("native: SEH 0x%08X during placement call", GetExceptionCode());
        ok = false;
    }
#else
    ok = fn(ctx, pos, rot, ident, false, true);
#endif
    return ok;
}

// Resolve a type ident then place once (used by the single-shot test hotkey).
static bool NativePlaceByType(void* ctx, int type, const float pos[3], float rot, bool dry, char* usedIdent, int identN) {
    if (usedIdent && identN > 0) usedIdent[0] = 0;
    if (!g_native.ok || !ctx) return false;

    char ident[96];
    if (!NativeFindIdentByType(ctx, type, ident, sizeof(ident))) {
        CmLog("native: no descriptor for building type %d", type);
        return false;
    }
    if (usedIdent && identN > 0) {
        int k = 0;
        for (; ident[k] && k < identN - 1; k++) usedIdent[k] = ident[k];
        usedIdent[k] = 0;
    }
    CmLog("native: resolved type %d -> ident '%s'", type, ident);
    bool ok = NativePlaceIdent(ctx, ident, pos, rot, dry);
    if (!dry) {
        int state = -999;
#ifdef _MSC_VER
        __try { state = *(int*)((uint8_t*)ctx + CM_OFF_TOOLSTATE); }
        __except (EXCEPTION_EXECUTE_HANDLER) { state = -999; }
#else
        state = *(int*)((uint8_t*)ctx + CM_OFF_TOOLSTATE);
#endif
        CmLog("native: Place returned ok=%d toolstate=%d", (int)ok, state);
    }
    return ok;
}

// Read the current cursor/tool world position from ctx (used as the placement
// anchor for the single-shot experiment).
static bool NativeCursorPos(void* ctx, float out[3]) {
    out[0] = out[1] = out[2] = 0.0f;
    if (!ctx) return false;
#ifdef _MSC_VER
    __try {
        out[0] = *(float*)((uint8_t*)ctx + CM_OFF_POS);
        out[1] = *(float*)((uint8_t*)ctx + CM_OFF_POS + 4);
        out[2] = *(float*)((uint8_t*)ctx + CM_OFF_POS + 8);
    } __except (EXCEPTION_EXECUTE_HANDLER) { return false; }
#else
    out[0] = *(float*)((uint8_t*)ctx + CM_OFF_POS);
    out[1] = *(float*)((uint8_t*)ctx + CM_OFF_POS + 4);
    out[2] = *(float*)((uint8_t*)ctx + CM_OFF_POS + 8);
#endif
    // Reject obvious garbage.
    for (int i = 0; i < 3; i++) {
        if (!(out[i] > -1.0e7f && out[i] < 1.0e7f)) return false;
    }
    return true;
}

static float NativeCursorRot(void* ctx) {
    if (!ctx) return 0.0f;
#ifdef _MSC_VER
    __try { return *(float*)((uint8_t*)ctx + CM_OFF_ROT); }
    __except (EXCEPTION_EXECUTE_HANDLER) { return 0.0f; }
#else
    return *(float*)((uint8_t*)ctx + CM_OFF_ROT);
#endif
}

// ---------------------------------------------------------------------------
// Game-thread execution hook
// ---------------------------------------------------------------------------
// We splice the prologue of the per-frame tool dispatcher so our callback runs
// on the game's own thread, once per frame. Only the hook runs native game
// calls; the background worker thread never does.
static void __fastcall CmFrameDispatchDetour(void* toolsCtx) {
    // Let the game's own per-frame tool dispatch run first, with pristine
    // state, then run our callback on the same (game) thread.
    CmFrameDispFn next = (CmFrameDispFn)g_native.hookTrampoline;
    if (next) next(toolsCtx);
    if (g_frameCallback) {
#ifdef _MSC_VER
        __try { g_frameCallback(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { }
#else
        g_frameCallback();
#endif
    }
}

static bool NativeInstallFrameHook(CmFrameCallback cb) {
    if (!g_native.ok) return false;
    if (g_native.hookInstalled) return true;
    g_frameCallback = cb;
    // stolen = 17 bytes (five pushes + lea rbp,[rsp-0x2420]), ends on a boundary
    bool ok = InstallInlineHook(g_native.fnFrameDisp, (void*)&CmFrameDispatchDetour,
                                &g_native.hookTrampoline, CM_SIG_FRAMEDISP, 18,
                                "city_mayor_frame_dispatch");
    g_native.hookInstalled = ok;
    CmLog("native: frame hook install=%d trampoline=%p", (int)ok, g_native.hookTrampoline);
    if (!ok) g_frameCallback = nullptr;
    return ok;
}

static bool NativeFrameHookInstalled() { return g_native.hookInstalled; }

} // namespace cm
