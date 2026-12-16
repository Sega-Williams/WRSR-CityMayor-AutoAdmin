#pragma once
#include "cm_types.h"
#include "tesmio_plugin.h"
#include <stdio.h>
#include <string.h>
#include <stdlib.h>

namespace cm {

static PlannerConfig g_cfg;
static RuntimeStats g_stats;

static void CmStripInlineComment(char* v)
{
    if (!v) return;
    for (char* p = v; *p; p++)
        if ((*p == ';' || *p == '#') && p != v && (p[-1] == ' ' || p[-1] == '\t'))
        {
            *p = 0;
            while (p > v && (p[-1] == ' ' || p[-1] == '\t')) *--p = 0;
            return;
        }
}

static bool CmCfgRaw(const char* ini, const char* sec, const char* key, char* out, int n)
{
    if (!H || !H->configString) return false;
    if (!H->configString(ini, sec, key, out, n, "")) return false;
    CmStripInlineComment(out); Trim(out);
    return out[0] != 0;
}

static int CmCfgI(const char* ini, const char* sec, const char* key, int fb, int lo, int hi)
{
    char v[64];
    if (!CmCfgRaw(ini, sec, key, v, sizeof(v))) return fb;
    int base = 10; const char* p = v; bool neg = false;
    if (*p == '-') { neg = true; p++; }
    if (p[0] == '0' && (p[1] == 'x' || p[1] == 'X')) { base = 16; p += 2; }
    char* end = NULL; long l = strtol(p, &end, base);
    if (end == p || *end) return fb;
    if (neg) l = -l;
    if (l < lo) l = lo;
    if (l > hi) l = hi;
    return (int)l;
}

static bool CmCfgB(const char* ini, const char* sec, const char* key, bool fb)
{
    return CmCfgI(ini, sec, key, fb ? 1 : 0, 0, 1) != 0;
}

static void LoadConfig(const char* iniPath)
{
    g_cfg.enabled = CmCfgB(iniPath, "mayor", "enabled", true);
    g_cfg.dryRun = CmCfgB(iniPath, "mayor", "dry_run", true);
    g_cfg.autoBuild = CmCfgB(iniPath, "mayor", "auto_build", false);
    g_cfg.nativeBuild = g_cfg.autoBuild; // further gated by version/hook at runtime
    g_cfg.debug = CmCfgB(iniPath, "mayor", "debug", true);
    g_cfg.selfTest = CmCfgB(iniPath, "mayor", "self_test", false);
    g_cfg.scanSeconds = CmCfgI(iniPath, "mayor", "scan_seconds", 30, 5, 3600);
    g_cfg.maxActionsPerScan = CmCfgI(iniPath, "mayor", "max_actions_per_scan", 1, 1, 20);
    g_cfg.cityRadiusM = CmCfgI(iniPath, "mayor", "city_radius_m", 900, 100, 10000);
    g_cfg.maxTotalBuilds = CmCfgI(iniPath, "mayor", "max_total_builds", 0, 0, 1000000);

    g_cfg.minHouses = CmCfgI(iniPath, "thresholds", "min_houses", 2, 0, 9999);
    g_cfg.minShops = CmCfgI(iniPath, "thresholds", "min_shops", 1, 0, 9999);
    g_cfg.minWater = CmCfgI(iniPath, "thresholds", "min_water", 1, 0, 9999);
    g_cfg.minSewage = CmCfgI(iniPath, "thresholds", "min_sewage", 0, 0, 9999);
    g_cfg.minHeat = CmCfgI(iniPath, "thresholds", "min_heat", 0, 0, 9999);
    g_cfg.minClinics = CmCfgI(iniPath, "thresholds", "min_clinics", 0, 0, 9999);
    g_cfg.minSchools = CmCfgI(iniPath, "thresholds", "min_schools", 0, 0, 9999);
    g_cfg.minKindergartens = CmCfgI(iniPath, "thresholds", "min_kindergartens", 0, 0, 9999);
    g_cfg.minFireStations = CmCfgI(iniPath, "thresholds", "min_fire_stations", 0, 0, 9999);

    g_cfg.prioHousing = CmCfgI(iniPath, "priorities", "housing", 100, 0, 100000);
    g_cfg.prioShop = CmCfgI(iniPath, "priorities", "shop", 90, 0, 100000);
    g_cfg.prioWater = CmCfgI(iniPath, "priorities", "water", 80, 0, 100000);
    g_cfg.prioSewage = CmCfgI(iniPath, "priorities", "sewage", 70, 0, 100000);
    g_cfg.prioHeat = CmCfgI(iniPath, "priorities", "heat", 60, 0, 100000);
    g_cfg.prioHealth = CmCfgI(iniPath, "priorities", "health", 50, 0, 100000);
    g_cfg.prioEducation = CmCfgI(iniPath, "priorities", "education", 40, 0, 100000);
    g_cfg.prioFire = CmCfgI(iniPath, "priorities", "fire", 30, 0, 100000);

    g_cfg.hotToggle = CmCfgI(iniPath, "keys", "toggle_vk", 0x4D, 0x20, 0x7E);
    g_cfg.hotReport = CmCfgI(iniPath, "keys", "report_vk", 0x52, 0x20, 0x7E);
    g_cfg.hotTestBuild = CmCfgI(iniPath, "keys", "test_build_vk", 0x42, 0x20, 0x7E);
    g_cfg.hotModMask = CmCfgI(iniPath, "keys", "modifier_mask", 5, 0, 7);

    // Safety contract:
    //   dry_run=1 (default)             -> planner only, nothing is ever placed.
    //   dry_run=0 + auto_build=0        -> planner only (native path locked).
    //   dry_run=0 + auto_build=1        -> native placement allowed, but ONLY
    //                                      after the version/signature gate and
    //                                      the game-thread hook both succeed.
    if (!g_cfg.autoBuild) g_cfg.nativeBuild = false;
}

} // namespace cm
