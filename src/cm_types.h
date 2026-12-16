#pragma once
#include <windows.h>
#include <stdint.h>

namespace cm {

enum NeedKind : int {
    NEED_HOUSING = 0,
    NEED_SHOP = 1,
    NEED_WATER = 2,
    NEED_SEWAGE = 3,
    NEED_HEAT = 4,
    NEED_HEALTH = 5,
    NEED_EDUCATION = 6,
    NEED_FIRE = 7,
    NEED_COUNT = 8
};

struct CityMetrics {
    int houses = 0;
    int shops = 0;
    int waterSources = 0;
    int sewage = 0;
    int heating = 0;
    int clinics = 0;
    int schools = 0;
    int kindergartens = 0;
    int fireStations = 0;
    int populationCapacity = 0; // unknown in scaffold
    int jobs = 0;               // unknown in scaffold
};

struct CitySnapshot {
    int id = -1;
    char name[64] = {0};
    float x = 0.0f;
    float y = 0.0f;
    float z = 0.0f;
    bool hasCityHall = false;
    void* runtimeRef = nullptr; // native city-hall building pointer (identity)
    CityMetrics m;
};

struct NeedScore {
    NeedKind kind = NEED_HOUSING;
    int deficit = 0;      // simple scalar deficit
    int priority = 0;     // higher = more important
    bool active = false;
};

struct PlannedAction {
    int cityId = -1;
    char cityName[64] = {0};
    NeedKind need = NEED_HOUSING;
    char action[64] = {0};      // e.g. BUILD_LIVING
    char buildingType[64] = {0}; // e.g. BUILDINGTYPE_LIVING
    int priority = 0;
    char reason[256] = {0};
};

struct PlannerConfig {
    bool enabled = true;
    bool dryRun = true;
    bool autoBuild = false;      // native placement allowed at all
    bool nativeBuild = false;    // resolved: autoBuild && native layer ready
    bool debug = true;
    bool selfTest = false;
    int scanSeconds = 30;
    int maxActionsPerScan = 1;
    int cityRadiusM = 900;
    int maxTotalBuilds = 0;      // 0 = unlimited; else hard stop after N buildings

    // thresholds (minimum counts in city radius)
    int minHouses = 2;
    int minShops = 1;
    int minWater = 1;
    int minSewage = 0;
    int minHeat = 0;
    int minClinics = 0;
    int minSchools = 0;
    int minKindergartens = 0;
    int minFireStations = 0;

    // priorities
    int prioHousing = 100;
    int prioShop = 90;
    int prioWater = 80;
    int prioSewage = 70;
    int prioHeat = 60;
    int prioHealth = 50;
    int prioEducation = 40;
    int prioFire = 30;

    // keys
    int hotToggle = 0x4D;    // M
    int hotReport = 0x52;    // R
    int hotTestBuild = 0x42; // B - single test placement
    int hotModMask = 5;      // Ctrl+Alt
};

struct RuntimeStats {
    unsigned ticks = 0;
    unsigned scans = 0;
    unsigned plans = 0;
    unsigned actionsDryRun = 0;
    unsigned actionsExecuted = 0;
    unsigned actionsFailed = 0;
    unsigned buildsTotal = 0;
    DWORD lastScanTick = 0;
};

static inline const char* NeedName(NeedKind k) {
    switch (k) {
        case NEED_HOUSING: return "housing";
        case NEED_SHOP: return "shop";
        case NEED_WATER: return "water";
        case NEED_SEWAGE: return "sewage";
        case NEED_HEAT: return "heat";
        case NEED_HEALTH: return "health";
        case NEED_EDUCATION: return "education";
        case NEED_FIRE: return "fire";
        default: return "unknown";
    }
}

} // namespace cm
