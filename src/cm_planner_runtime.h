#pragma once
#include "cm_types.h"
#include "cm_planner.h"
#include "cm_log.h"
#include "cm_autobuild.h"
#include "tesmio_plugin.h"
#include <stdio.h>
#include <string.h>

namespace cm {

static void LogConfig(const PlannerConfig& cfg)
{
    CmLog("config: enabled=%d dry_run=%d auto_build=%d native_build=%d debug=%d self_test=%d scan_seconds=%d max_actions_per_scan=%d city_radius_m=%d",
        (int)cfg.enabled, (int)cfg.dryRun, (int)cfg.autoBuild, (int)cfg.nativeBuild, (int)cfg.debug, (int)cfg.selfTest,
        cfg.scanSeconds, cfg.maxActionsPerScan, cfg.cityRadiusM);
    CmLog("thresholds: houses=%d shops=%d water=%d sewage=%d heat=%d clinics=%d schools=%d kindergartens=%d fire=%d",
        cfg.minHouses, cfg.minShops, cfg.minWater, cfg.minSewage, cfg.minHeat, cfg.minClinics, cfg.minSchools, cfg.minKindergartens, cfg.minFireStations);
    CmLog("priorities: housing=%d shop=%d water=%d sewage=%d heat=%d health=%d education=%d fire=%d",
        cfg.prioHousing, cfg.prioShop, cfg.prioWater, cfg.prioSewage, cfg.prioHeat, cfg.prioHealth, cfg.prioEducation, cfg.prioFire);
    CmLog("hotkeys: toggle_vk=0x%02X report_vk=0x%02X test_build_vk=0x%02X modifier_mask=0x%X (1=Ctrl 2=Shift 4=Alt)",
        cfg.hotToggle, cfg.hotReport, cfg.hotTestBuild, cfg.hotModMask);
}

// Map a planned need to a runtime building type id used by the native layer.
static int NativeTypeForNeed(NeedKind k)
{
    switch (k) {
        case NEED_HOUSING: return CM_BT_LIVING;
        case NEED_SHOP:    return CM_BT_SHOP;
        case NEED_WATER:   return CM_BT_WATER_WELL;
        case NEED_SEWAGE:  return CM_BT_SEWAGE_PUMP;
        case NEED_HEALTH:  return CM_BT_HOSPITAL;
        case NEED_EDUCATION: return CM_BT_SCHOOL;
        case NEED_FIRE:    return CM_BT_FIRESTATION;
        case NEED_HEAT:    return -1; // heating plant type not mapped yet
        default:           return -1;
    }
}

// --- Game state adapters ---------------------------------------------------
// Reads real state through the signature-gated native layer when available.
// When the native layer is disabled it reports "no cities" rather than inventing
// data, so the planner never acts on fiction.

static int CollectCitySnapshots(CitySnapshot* out, int outMax)
{
    if (outMax <= 0) return 0;

    if (!NativeAvailable()) {
        CmLog("collector: native layer unavailable - no city data (safe idle)");
        return 0;
    }
    void* ctx = NativeCtx();
    if (!ctx) {
        CmLog("collector: game state not ready (no world loaded?)");
        return 0;
    }

    NativeCounts c;
    if (!NativeCountBuildings(ctx, c)) {
        CmLog("collector: building scan failed");
        return 0;
    }

    float pos[3] = {0,0,0};
    bool havePos = NativeCursorPos(ctx, pos);

    CitySnapshot& s = out[0];
    memset(&s, 0, sizeof(s));
    s.id = 0;
    strncpy_s(s.name, "REPUBLIC", _TRUNCATE);
    s.hasCityHall = c.cityHalls > 0;
    s.x = pos[0]; s.y = pos[1]; s.z = pos[2];
    s.m.houses = c.houses;
    s.m.shops = c.shops;
    s.m.waterSources = c.water;
    s.m.sewage = c.sewage;
    s.m.clinics = c.hospitals;
    s.m.schools = c.schools;
    s.m.kindergartens = c.kindergartens;
    s.m.fireStations = c.fireStations;

    CmLog("collector: ctx=%p cityHalls=%d totalBuildings=%d (houses=%d shops=%d water=%d sewage=%d hosp=%d school=%d kg=%d fire=%d) cursor=(%.0f,%.0f,%.0f)%s",
          ctx, c.cityHalls, c.total, c.houses, c.shops, c.water, c.sewage, c.hospitals, c.schools,
          c.kindergartens, c.fireStations, pos[0], pos[1], pos[2], havePos ? "" : " [no-pos]");
    return 1;
}

static void SelfTestPlanner(const PlannerConfig& cfg)
{
    CmLog("SELFTEST: running synthetic city planning checks");
    CitySnapshot city; memset(&city, 0, sizeof(city));
    city.id = 99; strncpy_s(city.name, "SELFTEST_CITY", _TRUNCATE); city.hasCityHall = true;
    city.m.houses = 0; city.m.shops = 0; city.m.waterSources = 1;

    PlannedAction actions[8];
    int n = PlanCityNeeds(city, cfg, actions, 8);
    CmLog("SELFTEST: planned_actions=%d", n);
    for (int i = 0; i < n; i++) {
        CmLog("SELFTEST: #%d city=%s need=%s action=%s target=%s prio=%d type=%d reason=%s",
            i + 1, actions[i].cityName, NeedName(actions[i].need), actions[i].action,
            actions[i].buildingType, actions[i].priority, NativeTypeForNeed(actions[i].need), actions[i].reason);
    }
}

static void ExecuteActionsDryRun(const PlannedAction* actions, int n, RuntimeStats& stats, bool debug)
{
    for (int i = 0; i < n; i++) {
        stats.actionsDryRun++;
        CmLog("DRY-RUN action: city=%s need=%s action=%s target=%s type=%d prio=%d reason=%s",
            actions[i].cityName, NeedName(actions[i].need), actions[i].action, actions[i].buildingType,
            NativeTypeForNeed(actions[i].need), actions[i].priority, actions[i].reason);
        if (debug) {
            CmLog("DRY-RUN note: no game calls; enable native_build to place for real");
        }
    }
}

// Real executor. Runs on the game thread (from the frame hook). Places at most
// one action per scan and stops at the first failure (fail closed).
static void ExecuteActionsNative(const PlannedAction* actions, int n, RuntimeStats& stats, bool debug)
{
    if (!NativeAvailable()) {
        CmLog("native exec: layer unavailable; %d action(s) left planned", n);
        stats.actionsFailed += (unsigned)n;
        return;
    }
    void* ctx = NativeCtx();
    if (!ctx) {
        CmLog("native exec: no game state; %d action(s) left planned", n);
        stats.actionsFailed += (unsigned)n;
        return;
    }

    for (int i = 0; i < n; i++) {
        int type = NativeTypeForNeed(actions[i].need);
        if (type < 0) {
            CmLog("native exec: need=%s has no mapped building type; skipped", NeedName(actions[i].need));
            stats.actionsFailed++;
            continue;
        }
        float pos[3];
        if (!NativeCursorPos(ctx, pos)) {
            CmLog("native exec: no valid anchor position; cannot place");
            stats.actionsFailed++;
            return;
        }
        float rot = NativeCursorRot(ctx);
        char ident[96];
        bool ok = NativePlaceByType(ctx, type, pos, rot, /*dry=*/false, ident, sizeof(ident));
        if (ok) {
            stats.actionsExecuted++;
            CmLog("native exec: placed need=%s type=%d ident='%s' at (%.1f,%.1f,%.1f) rot=%.3f",
                  NeedName(actions[i].need), type, ident, pos[0], pos[1], pos[2], rot);
        } else {
            stats.actionsFailed++;
            CmLog("native exec: placement FAILED need=%s type=%d - stopping this scan",
                  NeedName(actions[i].need), type);
            return; // one failure stops the scan; do not spam the game
        }
    }
}

// One manual, safe single-shot test placement (driven by hotkey). Returns true
// if a building was actually placed.
static bool RunSingleTestPlacement(int type, bool dry)
{
    if (!NativeAvailable()) { CmLog("test-place: native layer unavailable"); return false; }
    void* ctx = NativeCtx();
    if (!ctx) { CmLog("test-place: no game state (load a map first)"); return false; }
    float pos[3];
    if (!NativeCursorPos(ctx, pos)) { CmLog("test-place: no valid anchor position"); return false; }
    float rot = NativeCursorRot(ctx);
    char ident[96];
    bool ok = NativePlaceByType(ctx, type, pos, rot, dry, ident, sizeof(ident));
    CmLog("test-place: type=%d ident='%s' pos=(%.1f,%.1f,%.1f) dry=%d ok=%d",
          type, ident, pos[0], pos[1], pos[2], (int)dry, (int)ok);
    return ok;
}

static void ScanAndPlan(const PlannerConfig& cfg, RuntimeStats& stats)
{
    stats.scans++;
    CitySnapshot cities[8];
    int cityCount = CollectCitySnapshots(cities, 8);
    if (cityCount == 0) {
        CmLog("scan #%u: nothing to plan (no readable city state)", stats.scans);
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

        if (!cfg.nativeBuild || cfg.dryRun) {
            ExecuteActionsDryRun(actions, n, stats, cfg.debug);
        } else {
            ExecuteActionsNative(actions, n, stats, cfg.debug);
        }
    }

    if (totalPlanned == 0) {
        CmLog("scan result: nothing to do");
    }
}

} // namespace cm
