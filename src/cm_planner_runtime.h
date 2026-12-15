#pragma once
#include "cm_types.h"
#include "cm_planner.h"
#include "tesmio_plugin.h"
#include <stdio.h>
#include <string.h>

namespace cm {

static HANDLE g_log = INVALID_HANDLE_VALUE;
static CRITICAL_SECTION g_logLock;
static bool g_logLockInit = false;

static void CmLogInit()
{
    if (!g_logLockInit) { InitializeCriticalSection(&g_logLock); g_logLockInit = true; }
    if (g_log == INVALID_HANDLE_VALUE) g_log = TsmOpenLog("city_mayor.log");
}

static void CmLogShutdown()
{
    if (g_log != INVALID_HANDLE_VALUE) { CloseHandle(g_log); g_log = INVALID_HANDLE_VALUE; }
    if (g_logLockInit) { DeleteCriticalSection(&g_logLock); g_logLockInit = false; }
}

static void CmLog(const char* fmt, ...)
{
    char line[1200];
    va_list ap; va_start(ap, fmt);
    int n = vsnprintf(line, sizeof(line), fmt, ap);
    va_end(ap);
    if (n < 0) { line[0]=0; n=0; }
    if (n >= (int)sizeof(line)) line[sizeof(line)-1] = 0;

    SYSTEMTIME st; GetLocalTime(&st);
    char full[1400];
    int m = _snprintf(full, sizeof(full),
        "[%02u:%02u:%02u.%03u] %s\r\n", st.wHour, st.wMinute, st.wSecond, st.wMilliseconds, line);
    if (m < 0) return;
    if (m >= (int)sizeof(full)) m = (int)sizeof(full)-1;

    if (g_logLockInit) EnterCriticalSection(&g_logLock);
    TsmWrite(g_log, full, m);
    if (g_logLockInit) LeaveCriticalSection(&g_logLock);
    if (H && H->log) H->log("[city_mayor] %s", line);
}

static void LogConfig(const PlannerConfig& cfg)
{
    CmLog("config: enabled=%d dry_run=%d auto_build=%d debug=%d self_test=%d scan_seconds=%d max_actions_per_scan=%d city_radius_m=%d",
        (int)cfg.enabled, (int)cfg.dryRun, (int)cfg.autoBuild, (int)cfg.debug, (int)cfg.selfTest,
        cfg.scanSeconds, cfg.maxActionsPerScan, cfg.cityRadiusM);
    CmLog("thresholds: houses=%d shops=%d water=%d sewage=%d heat=%d clinics=%d schools=%d kindergartens=%d fire=%d",
        cfg.minHouses, cfg.minShops, cfg.minWater, cfg.minSewage, cfg.minHeat, cfg.minClinics, cfg.minSchools, cfg.minKindergartens, cfg.minFireStations);
    CmLog("priorities: housing=%d shop=%d water=%d sewage=%d heat=%d health=%d education=%d fire=%d",
        cfg.prioHousing, cfg.prioShop, cfg.prioWater, cfg.prioSewage, cfg.prioHeat, cfg.prioHealth, cfg.prioEducation, cfg.prioFire);
    CmLog("hotkeys: toggle_vk=0x%02X report_vk=0x%02X modifier_mask=0x%X (1=Ctrl 2=Shift 4=Alt)", cfg.hotToggle, cfg.hotReport, cfg.hotModMask);
}

// --- Game state adapters (SCAFFOLD) ---
// In 3A we do not read game memory yet. These return placeholder snapshots so the planning
// pipeline can be tested safely. Replace with real readers (signature-based) in 3B.

static int CollectCitySnapshots(CitySnapshot* out, int outMax)
{
    if (outMax <= 0) return 0;
    // Placeholder "unknown city" snapshot. Keeps pipeline alive and visible in logs.
    CitySnapshot& c = out[0];
    memset(&c, 0, sizeof(c));
    c.id = 1;
    strncpy_s(c.name, "CITY_001", _TRUNCATE);
    c.hasCityHall = false; // unknown in scaffold
    // all metrics zero => planner will propose needs based on thresholds
    return 1;
}

static void SelfTestPlanner(const PlannerConfig& cfg)
{
    CmLog("SELFTEST: running synthetic city planning checks");
    CitySnapshot city; memset(&city, 0, sizeof(city));
    city.id = 99; strncpy_s(city.name, "SELFTEST_CITY", _TRUNCATE); city.hasCityHall = true;
    // Simulate a city missing housing and shop
    city.m.houses = 0; city.m.shops = 0; city.m.waterSources = 1;

    PlannedAction actions[8];
    int n = PlanCityNeeds(city, cfg, actions, 8);
    CmLog("SELFTEST: planned_actions=%d", n);
    for (int i = 0; i < n; i++) {
        CmLog("SELFTEST: #%d city=%s need=%s action=%s target=%s prio=%d reason=%s",
            i + 1, actions[i].cityName, NeedName(actions[i].need), actions[i].action, actions[i].buildingType, actions[i].priority, actions[i].reason);
    }
}

static void ExecuteActionsDryRun(const PlannedAction* actions, int n, RuntimeStats& stats, bool debug)
{
    for (int i = 0; i < n; i++) {
        stats.actionsDryRun++;
        CmLog("DRY-RUN action: city=%s need=%s action=%s target=%s prio=%d reason=%s",
            actions[i].cityName, NeedName(actions[i].need), actions[i].action, actions[i].buildingType, actions[i].priority, actions[i].reason);
        if (debug) {
            CmLog("DRY-RUN note: no game memory writes, no construction calls (scaffold)");
        }
    }
}

static void ScanAndPlan(const PlannerConfig& cfg, RuntimeStats& stats)
{
    stats.scans++;
    CitySnapshot cities[8];
    int cityCount = CollectCitySnapshots(cities, 8);
    CmLog("scan #%u: cities_detected=%d (scaffold collector)", stats.scans, cityCount);
    if (cityCount == 0) {
        CmLog("scan result: no cities detected (collector stub). 3B will read real CityHall/building data.");
        return;
    }

    int totalPlanned = 0;
    for (int i = 0; i < cityCount; i++) {
        PlannedAction actions[8];
        int n = PlanCityNeeds(cities[i], cfg, actions, 8);
        totalPlanned += n;
        stats.plans += (unsigned)n;
        if (n == 0) {
            CmLog("city=%s: no deficits by current thresholds", cities[i].name);
            continue;
        }
        CmLog("city=%s: planned=%d action(s)", cities[i].name, n);
        if (cfg.dryRun || !cfg.autoBuild) {
            ExecuteActionsDryRun(actions, n, stats, cfg.debug);
        } else {
            // Future (3B): real executor calling reverse-engineered build placement.
            // Kept unreachable because config loader forces autoBuild off in this scaffold.
            CmLog("WARN: auto_build executor not implemented; skipping %d action(s)", n);
            stats.actionsFailed += (unsigned)n;
        }
    }

    if (totalPlanned == 0) {
        CmLog("scan result: nothing to do");
    }
}

} // namespace cm
