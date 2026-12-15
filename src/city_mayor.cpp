// city_mayor.cpp - WRSR "City Mayor / Auto-Administration" DLL plugin (3A: dry-run planner)
//
// Target: Workers & Resources: Soviet Republic (SOVIET64.exe) via TesmioLoader.
// 3A STATUS (this build):
// - SAFE: no game hooks, no memory patches, no construction calls.
// - Loads config, runs periodic planning loop, logs dry-run actions.
// - Planner rules/thresholds are configurable in plugins/city_mayor.ini.
// 3B NEXT STEP:
// - Add signature-based readers for cities/buildings/needs from SOVIET64.exe.
// - Add executor that calls reverse-engineered construction placement functions.

#define CITY_MAYOR_VERSION "0.2-3A-dryrun"
#define CM_INI "plugins\\city_mayor.ini"

#include "tesmio_plugin.h"
#include "cm_types.h"
#include "cm_config.h"
#include "cm_planner.h"
#include "cm_planner_runtime.h"

namespace cm {

static int  g_modPrev = 0;
static int  g_modState = 0;
static volatile LONG g_running = 0;
static HANDLE g_thread = NULL;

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
    CmLog("enabled=%d dry_run=%d auto_build=%d", (int)g_cfg.enabled, (int)g_cfg.dryRun, (int)g_cfg.autoBuild);
    CmLog("ticks=%u scans=%u planned=%u dry_run_actions=%u executed=%u failed=%u",
        g_stats.ticks, g_stats.scans, g_stats.plans, g_stats.actionsDryRun, g_stats.actionsExecuted, g_stats.actionsFailed);
    CmLog("scan_seconds=%d max_actions_per_scan=%d city_radius_m=%d", g_cfg.scanSeconds, g_cfg.maxActionsPerScan, g_cfg.cityRadiusM);
    CmLog("mode=3A DRY-RUN PLANNER (no build placement).");
}

static void OnTick()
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
    if (!g_cfg.enabled) return;

    DWORD now = GetTickCount();
    DWORD intervalMs = (DWORD)g_cfg.scanSeconds * 1000u;
    if (g_stats.lastScanTick == 0 || (now - g_stats.lastScanTick) >= intervalMs) {
        g_stats.lastScanTick = now;
#ifdef _MSC_VER
        __try {
            ScanAndPlan(g_cfg, g_stats);
        }
        __except (EXCEPTION_EXECUTE_HANDLER) {
            CmLog("scan crashed with SEH exception 0x%08X", GetExceptionCode());
        }
#else
        ScanAndPlan(g_cfg, g_stats);
#endif
    }
}

static DWORD WINAPI WorkerThread(void*)
{
    CmLog("worker thread started");
    while (InterlockedCompareExchange(&g_running, 0, 0) == 1) {
#ifdef _MSC_VER
        __try { OnTick(); }
        __except (EXCEPTION_EXECUTE_HANDLER) { CmLog("worker tick SEH 0x%08X", GetExceptionCode()); }
#else
        OnTick();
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
    CmLog("SAFETY: 3A dry-run planner only. No hooks, no patches, no construction calls.");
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
    CmLog("City Mayor shutting down. ticks=%u scans=%u planned=%u dry_run_actions=%u",
        g_stats.ticks, g_stats.scans, g_stats.plans, g_stats.actionsDryRun);
    CmLogShutdown();
}

} // namespace cm

static void __cdecl CmFrameTick(void* /*ctx*/) { cm::OnTick(); }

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
    cm::CmLog("Init complete. Waiting for ticks (TsmPluginTick / frame hook by host).");
    return 1;
}

// Optional tick export (harmless if unused by loader).
extern "C" __declspec(dllexport) void TsmPluginTick(void* ctx) { CmFrameTick(ctx); }

extern "C" __declspec(dllexport) void TsmPluginShutdown(void) { cm::Shutdown(); }
