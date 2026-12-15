#pragma once
#include "cm_types.h"
#include <string.h>
#include <stdio.h>

namespace cm {

static void AddNeed(NeedScore* out, int& n, NeedKind kind, int have, int want, int prio)
{
    if (n >= 16) return;
    int deficit = want - have;
    if (deficit <= 0) return;
    out[n].kind = kind;
    out[n].deficit = deficit;
    out[n].priority = prio * deficit; // simple score: priority * deficit
    out[n].active = true;
    n++;
}

static void SortNeeds(NeedScore* needs, int n)
{
    for (int i = 0; i < n; i++) {
        for (int j = i + 1; j < n; j++) {
            if (needs[j].priority > needs[i].priority) {
                NeedScore tmp = needs[i]; needs[i] = needs[j]; needs[j] = tmp;
            }
        }
    }
}

static const char* SuggestedBuildingForNeed(NeedKind k)
{
    switch (k) {
        case NEED_HOUSING: return "BUILDINGTYPE_LIVING";
        case NEED_SHOP: return "BUILDINGTYPE_SHOP";
        case NEED_WATER: return "BUILDINGTYPE_WATER_SOURCE_OR_TREATMENT";
        case NEED_SEWAGE: return "BUILDINGTYPE_SEWAGE";
        case NEED_HEAT: return "BUILDINGTYPE_HEATING_PLANT";
        case NEED_HEALTH: return "BUILDINGTYPE_HOSPITAL";
        case NEED_EDUCATION: return "BUILDINGTYPE_SCHOOL_OR_KINDERGARTEN";
        case NEED_FIRE: return "BUILDINGTYPE_FIRESTATION";
        default: return "UNKNOWN";
    }
}

static const char* SuggestedActionForNeed(NeedKind k)
{
    switch (k) {
        case NEED_HOUSING: return "PLAN_BUILD_HOUSING";
        case NEED_SHOP: return "PLAN_BUILD_SHOP";
        case NEED_WATER: return "PLAN_BUILD_WATER";
        case NEED_SEWAGE: return "PLAN_BUILD_SEWAGE";
        case NEED_HEAT: return "PLAN_BUILD_HEAT";
        case NEED_HEALTH: return "PLAN_BUILD_HEALTH";
        case NEED_EDUCATION: return "PLAN_BUILD_EDUCATION";
        case NEED_FIRE: return "PLAN_BUILD_FIRE";
        default: return "PLAN_UNKNOWN";
    }
}

static int PlanCityNeeds(const CitySnapshot& city, const PlannerConfig& cfg, PlannedAction* outActions, int outMax)
{
    if (outMax <= 0) return 0;
    NeedScore needs[16]; int nNeeds = 0;
    memset(needs, 0, sizeof(needs));

    AddNeed(needs, nNeeds, NEED_HOUSING,   city.m.houses, cfg.minHouses, cfg.prioHousing);
    AddNeed(needs, nNeeds, NEED_SHOP,      city.m.shops, cfg.minShops, cfg.prioShop);
    AddNeed(needs, nNeeds, NEED_WATER,     city.m.waterSources, cfg.minWater, cfg.prioWater);
    AddNeed(needs, nNeeds, NEED_SEWAGE,    city.m.sewage, cfg.minSewage, cfg.prioSewage);
    AddNeed(needs, nNeeds, NEED_HEAT,      city.m.heating, cfg.minHeat, cfg.prioHeat);
    AddNeed(needs, nNeeds, NEED_HEALTH,    city.m.clinics, cfg.minClinics, cfg.prioHealth);
    // education: combine schools/kindergartens for simple MVP
    AddNeed(needs, nNeeds, NEED_EDUCATION, city.m.schools + city.m.kindergartens, cfg.minSchools + cfg.minKindergartens, cfg.prioEducation);
    AddNeed(needs, nNeeds, NEED_FIRE,      city.m.fireStations, cfg.minFireStations, cfg.prioFire);

    SortNeeds(needs, nNeeds);
    int emitted = 0;
    for (int i = 0; i < nNeeds && emitted < outMax && emitted < cfg.maxActionsPerScan; i++) {
        PlannedAction& a = outActions[emitted];
        memset(&a, 0, sizeof(a));
        a.cityId = city.id;
        strncpy_s(a.cityName, city.name, _TRUNCATE);
        a.need = needs[i].kind;
        a.priority = needs[i].priority;
        strncpy_s(a.action, SuggestedActionForNeed(needs[i].kind), _TRUNCATE);
        strncpy_s(a.buildingType, SuggestedBuildingForNeed(needs[i].kind), _TRUNCATE);
        _snprintf_s(a.reason, _TRUNCATE, "deficit=%d (have<threshold) for %s", needs[i].deficit, NeedName(needs[i].kind));
        emitted++;
    }
    return emitted;
}

} // namespace cm
