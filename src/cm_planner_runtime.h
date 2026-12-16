#pragma once
#include "cm_types.h"
#include "cm_planner.h"
#include "cm_log.h"
#include "cm_autobuild.h"
#include "tesmio_plugin.h"
#include <stdio.h>
#include <string.h>
#include <math.h>

namespace cm {

static void LogConfig(const PlannerConfig& cfg)
{
    CmLog("config: enabled=%d dry_run=%d auto_build=%d native_build=%d debug=%d self_test=%d scan_seconds=%d max_actions_per_scan=%d city_radius_m=%d max_total_builds=%d",
        (int)cfg.enabled, (int)cfg.dryRun, (int)cfg.autoBuild, (int)cfg.nativeBuild, (int)cfg.debug, (int)cfg.selfTest,
        cfg.scanSeconds, cfg.maxActionsPerScan, cfg.cityRadiusM, cfg.maxTotalBuilds);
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
// One city = one finished City Hall; services are counted in its radius. When
// the native layer is disabled it reports "no cities" rather than inventing
// data, so the planner never acts on fiction.

static const int CM_MAX_BUILDINGS = 4096;
static const int CM_MAX_CITIES    = 32;
static const DWORD CM_CITY_COOLDOWN_MS = 45000;

// Cooldown table so a mayor does not spam one city: keyed by city-hall pointer.
struct CityCooldown { void* hall; DWORD lastMs; };
static CityCooldown g_cityCool[CM_MAX_CITIES];

static DWORD CityLastBuild(void* hall) {
    for (int i = 0; i < CM_MAX_CITIES; i++)
        if (g_cityCool[i].hall == hall) return g_cityCool[i].lastMs;
    return 0;
}
static void CitySetLastBuild(void* hall, DWORD ms) {
    for (int i = 0; i < CM_MAX_CITIES; i++) {
        if (g_cityCool[i].hall == hall) { g_cityCool[i].lastMs = ms; return; }
    }
    for (int i = 0; i < CM_MAX_CITIES; i++) {
        if (g_cityCool[i].hall == nullptr) { g_cityCool[i].hall = hall; g_cityCool[i].lastMs = ms; return; }
    }
}

// Service classification for a native building type id.
static void CountService(int type, CityMetrics& m) {
    switch (type) {
        case CM_BT_LIVING:       m.houses++; break;
        case CM_BT_SHOP:         m.shops++; break;
        case CM_BT_WATER_WELL:   m.waterSources++; break;
        case 97:                 m.waterSources++; break; // WATER_TREATMENT
        case CM_BT_SEWAGE_PUMP:  m.sewage++; break;
        case 98:                 m.sewage++; break;       // SEWAGE_TREATMENT
        case CM_BT_HOSPITAL:     m.clinics++; break;
        case CM_BT_SCHOOL:       m.schools++; break;
        case CM_BT_KINDERGARTEN: m.kindergartens++; break;
        case CM_BT_FIRESTATION:  m.fireStations++; break;
        default: break;
    }
}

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

    // Persistent buffer: scanning a large republic should not blow the stack.
    static NativeBuilding s_buf[CM_MAX_BUILDINGS];
    int n = 0;
    if (!NativeCollectBuildings(ctx, s_buf, CM_MAX_BUILDINGS, n)) {
        CmLog("collector: building scan failed");
        return 0;
    }
    if (n == 0) {
        CmLog("collector: no buildings in the republic yet");
        return 0;
    }

    float radius = (float)g_cfg.cityRadiusM;
    if (radius < 100.0f) radius = 100.0f;
    float r2 = radius * radius;

    int cities = 0;
    for (int i = 0; i < n && cities < outMax; i++) {
        if (s_buf[i].type != CM_BT_CITYHALL) continue;

        CitySnapshot& s = out[cities];
        memset(&s, 0, sizeof(s));
        s.id = cities;
        _snprintf(s.name, sizeof(s.name), "City #%d", cities + 1);
        s.name[sizeof(s.name) - 1] = 0;
        s.hasCityHall = true;
        s.runtimeRef = s_buf[i].ptr;
        s.x = s_buf[i].x; s.y = s_buf[i].y; s.z = s_buf[i].z;

        // Tally services within the city radius.
        for (int j = 0; j < n; j++) {
            if (s_buf[j].type == CM_BT_CITYHALL) continue;
            float dx = s_buf[j].x - s.x;
            float dz = s_buf[j].z - s.z;
            if (dx * dx + dz * dz <= r2) CountService(s_buf[j].type, s.m);
        }

        CmLog("mayor #%d: center=(%.0f,%.0f) houses=%d shops=%d water=%d sewage=%d hosp=%d school=%d kg=%d fire=%d",
              cities + 1, s.x, s.z, s.m.houses, s.m.shops, s.m.waterSources, s.m.sewage,
              s.m.clinics, s.m.schools, s.m.kindergartens, s.m.fireStations);
        cities++;
    }

    if (cities == 0)
        CmLog("collector: %d building(s), but no City Hall - no mayor appointed yet", n);
    else
        CmLog("collector: %d building(s), %d city/cities (mayor per City Hall)", n, cities);
    return cities;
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

// Try to place one building of `ident` near the city centre. The game's own
// building tool validates every candidate, so we walk a few ring offsets and
// take the first spot it accepts. Returns true on a placed building.
static bool NativePlaceNearCity(void* ctx, int type, const char* ident, const CitySnapshot& city)
{
    // Two rings x 8 angles = 16 candidate spots. The first acceptance stops the
    // search, so a free plot costs a single game call.
    static const float kRings[] = { 55.0f, 90.0f };
    const int kPerRing = 8;
    const float twoPi = 6.2831853f;

    for (int r = 0; r < (int)(sizeof(kRings) / sizeof(kRings[0])); r++) {
        float rad = kRings[r];
        for (int k = 0; k < kPerRing; k++) {
            float a = twoPi * (float)k / (float)kPerRing;
            float pos[3];
            pos[0] = city.x + rad * cosf(a);
            pos[1] = city.y;
            pos[2] = city.z + rad * sinf(a);
            if (NativePlaceIdent(ctx, ident, pos, 0.0f, /*dry=*/false)) {
                CmLog("mayor %s: placed '%s' (type %d) at (%.0f,%.0f) ring=%.0f",
                      city.name, ident, type, pos[0], pos[2], rad);
                return true;
            }
        }
    }
    return false;
}

// Real executor. Runs on the game thread (from the frame hook). One building per
// city per scan, capped by max_actions_per_scan, with a per-city cooldown.
static void ExecuteActionsNative(void* ctx, const CitySnapshot& city, const PlannedAction* actions, int n,
                                 RuntimeStats& stats, int& budget)
{
    if (budget <= 0) return;

    DWORD now = GetTickCount();
    if (city.runtimeRef) {
        DWORD last = CityLastBuild(city.runtimeRef);
        if (last != 0 && (now - last) < CM_CITY_COOLDOWN_MS) {
            CmLog("mayor %s: cooling down (%us since last build)", city.name,
                  (unsigned)((now - last) / 1000));
            return;
        }
    }

    for (int i = 0; i < n && budget > 0; i++) {
        int type = NativeTypeForNeed(actions[i].need);
        if (type < 0) {
            CmLog("mayor %s: need=%s has no mapped building type; skipped", city.name, NeedName(actions[i].need));
            continue;
        }
        char ident[96];
        if (!NativeFindIdentByType(ctx, type, ident, sizeof(ident))) {
            CmLog("mayor %s: no runtime descriptor for building type %d (%s)",
                  city.name, type, NeedName(actions[i].need));
            stats.actionsFailed++;
            continue;
        }

        if (NativePlaceNearCity(ctx, type, ident, city)) {
            stats.actionsExecuted++;
            stats.buildsTotal++;
            budget--;
            if (city.runtimeRef) CitySetLastBuild(city.runtimeRef, now);
            return; // one building per city per scan
        } else {
            CmLog("mayor %s: no valid spot found for '%s' (type %d) near city centre",
                  city.name, ident, type);
            stats.actionsFailed++;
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
    CitySnapshot cities[CM_MAX_CITIES];
    int cityCount = CollectCitySnapshots(cities, CM_MAX_CITIES);
    if (cityCount == 0) {
        CmLog("scan #%u: nothing to plan (no readable city state)", stats.scans);
        return;
    }

    bool live = (cfg.nativeBuild && !cfg.dryRun);
    if (live && cfg.maxTotalBuilds > 0 && stats.buildsTotal >= (unsigned)cfg.maxTotalBuilds) {
        CmLog("scan #%u: total build budget reached (%u) - native placement stopped",
              stats.scans, stats.buildsTotal);
        return;
    }
    void* ctx = live ? NativeCtx() : nullptr;
    if (live && !ctx) {
        CmLog("scan #%u: no game state on the game thread; skipping placement", stats.scans);
        return;
    }
    int budget = cfg.maxActionsPerScan;

    int totalPlanned = 0;
    for (int i = 0; i < cityCount; i++) {
        PlannedAction actions[8];
        int n = PlanCityNeeds(cities[i], cfg, actions, 8);
        totalPlanned += n;
        stats.plans += (unsigned)n;
        if (n == 0) {
            CmLog("%s: no deficits by current thresholds", cities[i].name);
            continue;
        }
        CmLog("%s: planned=%d action(s)", cities[i].name, n);

        if (!live) {
            ExecuteActionsDryRun(actions, n, stats, cfg.debug);
        } else {
            ExecuteActionsNative(ctx, cities[i], actions, n, stats, budget);
            if (budget <= 0) {
                CmLog("scan #%u: per-scan budget (%d) reached", stats.scans, cfg.maxActionsPerScan);
                break;
            }
        }
    }

    if (totalPlanned == 0) {
        CmLog("scan result: nothing to do");
    }
}

} // namespace cm
