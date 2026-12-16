// city_mayor.cpp - WRSR "City Mayor / Auto-Administration" DLL plugin.
//
// Target: Workers & Resources: Soviet Republic (SOVIET64.exe) via TesmioLoader.
//
// Two layers, one safe default:
//   * planner   - reads real game state (signature-gated) and decides what a
//                 city/republic is missing.
//   * executor  - places real construction through the game's own building tool
//                 (0x14050b290). Runs ONLY on the game thread, from a hook we
//                 install on the per-frame tool dispatcher, and ONLY when
//                 dry_run=0 AND auto_build=1 AND the version/signature gate
//                 passed. Otherwise every action is logged as a dry run.
//
// Fail-closed guarantees:
//   - wrong PE timestamp  -> native layer off
//   - wrong prologue byte -> native layer off, nothing hooked
//   - no game state       -> no planning, no placement
//   - placement failure   -> scan stops, no retry storm
//
// Build target (the one these signatures belong to):
//   SOVIET64.exe PE TimeDateStamp 0x6B05A574, image base 0x140000000.

#define CITY_MAYOR_VERSION "0.4-percity"
#define CM_INI "plugins\\city_mayor.ini"

#include "tesmio_plugin.h"
#include "cm_types.h"
#include "cm_config.h"
#include "cm_planner.h"
#include "cm_planner_runtime.h"
#include "cm_autobuild.h"

namespace cm {

static int  g_modPrev = 0;
static int  g_modState = 0;
static volatile LONG g_running = 0;
static HANDLE g_thread = NULL;

// Set/cleared from the game thread inside the frame hook; the worker thread
// only ever reads it for reporting.
static volatile LONG g_gameFrameSeen = 0;
static volatile LONG g_lastGameScan = 0;
static volatile LONG g_lastWorkerScan = 0;
static volatile LONG g_pendingTest = 0;
static DWORD g_initTick = 0;
static const DWORD CM_WARMUP_MS = 20000; // let the world finish loading before building

static bool Edge(int vk) { return (g_modState & (1 << (vk & 31))) && !(g_modPrev & (1 << (vk & 31))); }

static void RefreshInput()
{
    g_modPrev = g_modState;
    g_modState = 0;
    HWND fg = GetForegroundWindow();
    if (!fg) return;
    DWORD pid = 0; GetWindowThreadProcessId(fg, &pid);
    if (pid != GetCurrentProcessId()) return;

    auto down = [](int vk) -> bool { return (GetAsyncKeyState(vk) & 0x8000) != 0; };
    if (down(VK_CONTROL)) g_modState |= (1 << 0);
    if (down(VK_SHIFT))   g_modState |= (1 << 1);
    if (down(VK_MENU))    g_modState |= (1 << 2);
    if (down(g_cfg.hotToggle)) g_modState |= (1 << (g_cfg.hotToggle & 31));
    if (down(g_cfg.hotReport)) g_modState |= (1 << (g_cfg.hotReport & 31));
    if (down(g_cfg.hotTestBuild)) g_modState |= (1 << (g_cfg.hotTestBuild & 31));
}

static bool ModHeld()
{
    bool needCtrl = (g_cfg.hotModMask & 1) != 0;
    bool needShift = (g_cfg.hotModMask & 2) != 0;
    bool needAlt = (g_cfg.hotModMask & 4) != 0;
    bool ctrl = (g_modState & (1 << 0)) != 0;
    bool shift = (g_modState & (1 << 1)) != 0;
    bool alt = (g_modState & (1 << 2)) != 0;
    return (ctrl == needCtrl) && (shift == needShift) && (alt == needAlt);
}

static void Report()
{
    CmLog("=== City Mayor report (%s) ===", CITY_MAYOR_VERSION);
    CmLog("enabled=%d dry_run=%d auto_build=%d native_build=%d",
          (int)g_cfg.enabled, (int)g_cfg.dryRun, (int)g_cfg.autoBuild, (int)g_cfg.nativeBuild);
    CmLog("native_available=%d frame_hook=%d game_frame_seen=%d",
          (int)NativeAvailable(), (int)NativeFrameHookInstalled(), (int)(g_gameFrameSeen != 0));
    CmLog("ticks=%u scans=%u planned=%u dry_run_actions=%u executed=%u builds_total=%u failed=%u",
        g_stats.ticks, g_stats.scans, g_stats.plans, g_stats.actionsDryRun, g_stats.actionsExecuted,
        g_stats.buildsTotal, g_stats.actionsFailed);
    CmLog("scan_seconds=%d max_actions_per_scan=%d city_radius_m=%d",
        g_cfg.scanSeconds, g_cfg.maxActionsPerScan, g_cfg.cityRadiusM);
    CmLog("mode=%s", (g_cfg.nativeBuild && !g_cfg.dryRun) ? "NATIVE AUTO-BUILD" : "DRY-RUN PLANNER");
}

// One manual test placement. Dry mode only resolves and logs; live mode makes
// a single real placement (LIVING) and is only reachable with the full gate on.
static void ProcessPendingTest()
{
    if (InterlockedCompareExchange(&g_pendingTest, 0, 0) == 0) return;
    InterlockedExchange(&g_pendingTest, 0);
    if (!NativeAvailable() || !NativeFrameHookInstalled()) {
        CmLog("test-place: ignored (native layer/hook unavailable)");
        return;
    }
    bool dry = g_cfg.dryRun || !g_cfg.nativeBuild;
    RunSingleTestPlacement(CM_BT_LIVING, dry);
}

// Runs on the game thread, once per frame, from the dispatcher hook.
static void OnGameFrame()
{
    InterlockedExchange(&g_gameFrameSeen, 1);

    // Manual single-shot test is handled first and is valid in dry-run too.
    ProcessPendingTest();

    // Only the game thread may touch the native executor. If the layer or the
    // hook is unavailable this is a no-op.
    if (!g_cfg.enabled || !g_cfg.nativeBuild || g_cfg.dryRun) return;
    if (!NativeAvailable() || !NativeFrameHookInstalled()) return;

    DWORD now = GetTickCount();
    if (g_initTick != 0 && (now - g_initTick) < CM_WARMUP_MS) return; // warmup
    DWORD last = (DWORD)InterlockedCompareExchange(&g_lastGameScan, 0, 0);
    DWORD intervalMs = (DWORD)g_cfg.scanSeconds * 1000u;
    if (last != 0 && (now - last) < intervalMs) return;

    InterlockedExchange(&g_lastGameScan, (LONG)now);
#ifdef _MSC_VER
    __try { ScanAndPlan(g_cfg, g_stats); }
    __except (EXCEPTION_EXECUTE_HANDLER) {
        CmLog("game-frame scan SEH 0x%08X", GetExceptionCode());
    }
#else
    ScanAndPlan(g_cfg, g_stats);
#endif
}

// Worker thread: handles hotkeys/logging and, when the frame hook is NOT
// installed, the read-only dry-run scan. It never calls into the game.
static void OnWorkerTick()
{
    g_stats.ticks++;
    RefreshInput();

    if (ModHeld() && Edge(g_cfg.hotToggle)) {
        g_cfg.enabled = !g_cfg.enabled;
        CmLog("mayor %s (runtime toggle; ini unchanged)", g_cfg.enabled ? "ENABLED" : "DISABLED");
    }
    if (ModHeld() && Edge(g_cfg.hotReport)) {
        Report();
    }
    if (ModHeld() && Edge(g_cfg.hotTestBuild)) {
        CmLog("hotkey: single test placement requested");
        if (!NativeAvailable()) {
            CmLog("test-place: disabled (native layer unavailable on this game build)");
        } else if (!NativeFrameHookInstalled()) {
            CmLog("test-place: disabled (game-thread hook not installed)");
        } else {
            // The actual call must happen on the game thread; queue it for the
            // next frame by flipping a flag the hook reads.
            InterlockedExchange(&g_pendingTest, 1);
        }
    }

    // Fallback dry-run scanning only when we cannot run on the game thread.
    if (!NativeFrameHookInstalled() && g_cfg.enabled) {
        DWORD now = GetTickCount();
        DWORD last = (DWORD)InterlockedCompareExchange(&g_lastWorkerScan, 0, 0);
        DWORD intervalMs = (DWORD)g_cfg.scanSeconds * 1000u;
        if (last == 0 || (now - last) >= intervalMs) {
            InterlockedExchange(&g_lastWorkerScan, (LONG)now);
#ifdef _MSC_VER
            __try { ScanAndPlan(g_cfg, g_stats); }
            __except (EXCEPTION_EXECUTE_HANDLER) { CmLog("worker scan SEH 0x%08X", GetExceptionCode()); }
#else
            ScanAndPlan(g_cfg, g_stats);
#endif
        }
    }
}

// Heartbeat from the optional TsmPluginTick export.
static void OnTickExternal()
{
    InterlockedExchange(&g_gameFrameSeen, 1);
    if (NativeFrameHookInstalled()) return; // hook is authoritative
    ProcessPendingTest();
}

static DWORD WINAPI WorkerThread(void*)
{
    CmLog("worker thread started");
    while (InterlockedCompareExchange(&g_running, 0, 0) == 1) {
#ifdef _MSC_VER
        __try { OnWorkerTick(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { CmLog("worker tick SEH 0x%08X", GetExceptionCode()); }
#else
        OnWorkerTick();
#endif
        Sleep(250);
    }
    CmLog("worker thread stopped");
    return 0;
}

static bool Init()
{
    CmLogInit();
    LoadConfig(CM_INI);
    CmLog("City Mayor plugin loaded (%s)", CITY_MAYOR_VERSION);
    CmLog("exe base=%p size=0x%llx", g_exeBase, (unsigned long long)g_exeSize);
    LogConfig(g_cfg);

    InitNativeBindings();
    if (!NativeAvailable()) {
        g_cfg.nativeBuild = false;
        g_cfg.dryRun = true;
        CmLog("SAFETY: native layer off - dry-run planner only.");
    } else {
        // The hook is what makes native placement safe (game thread). If it
        // cannot be installed, native placement stays off.
        bool hooked = NativeInstallFrameHook(&OnGameFrame);
        if (!hooked) {
            g_cfg.nativeBuild = false;
            g_cfg.dryRun = true;
            CmLog("SAFETY: game-thread hook unavailable - native placement locked, dry-run only.");
        } else {
            CmLog("native: frame hook installed; native placement %s",
                  (g_cfg.nativeBuild && !g_cfg.dryRun) ? "ARMED" : "available (dry_run/auto_build off)");
        }
    }

    g_initTick = GetTickCount();

    if (g_cfg.selfTest) {
#ifdef _MSC_VER
        __try { SelfTestPlanner(g_cfg); }
        __except (EXCEPTION_EXECUTE_HANDLER) { CmLog("self-test crashed with SEH 0x%08X", GetExceptionCode()); }
#else
        SelfTestPlanner(g_cfg);
#endif
    }

    InterlockedExchange(&g_running, 1);
    g_thread = CreateThread(NULL, 0, WorkerThread, NULL, 0, NULL);
    if (!g_thread) {
        InterlockedExchange(&g_running, 0);
        CmLog("ERROR: failed to create worker thread (%lu)", GetLastError());
        return false;
    }
    return true;
}

static void Shutdown()
{
    InterlockedExchange(&g_running, 0);
    if (g_thread) {
        WaitForSingleObject(g_thread, 3000);
        CloseHandle(g_thread);
        g_thread = NULL;
    }
    CmLog("City Mayor shutting down. ticks=%u scans=%u planned=%u executed=%u failed=%u",
          g_stats.ticks, g_stats.scans, g_stats.plans, g_stats.actionsExecuted, g_stats.actionsFailed);
    CmLogShutdown();
}

} // namespace cm

extern "C" __declspec(dllexport) unsigned TsmPluginApiVersion(void) { return TSM_API_VERSION; }

extern "C" __declspec(dllexport) int TsmPluginInit(const TsmHost* host, TsmPluginInfo* info)
{
    if (!host) return 0;
    TsmBind(host);

    if (info) {
        info->name = "City Mayor (Auto-Administration)";
        info->version = CITY_MAYOR_VERSION;
    }

    if (!cm::Init()) return 0;
    cm::CmLog("Init complete.");
    return 1;
}

// Optional export: the loader calls TsmPluginTick if it is present. We use it
// only as a heartbeat; the real game-thread work happens in the inline hook.
extern "C" __declspec(dllexport) void TsmPluginTick(void* /*ctx*/)
{
    cm::OnTickExternal();
}

extern "C" __declspec(dllexport) void TsmPluginShutdown(void) { cm::Shutdown(); }
