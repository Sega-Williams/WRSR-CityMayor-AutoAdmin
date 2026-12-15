#include "cm_types.h"
#include "cm_planner.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>

static int fails = 0;
#define T(name, cond) do { if (cond) { printf("OK  %s\n", name); } else { printf("FAIL %s\n", name); fails++; } } while(0)

int main() {
    cm::PlannerConfig cfg; // defaults from struct? no defaults in struct except initializers; yes has defaults
    // verify defaults reasonable
    T("default enabled", cfg.enabled == true);
    T("default dryRun", cfg.dryRun == true);
    T("default autoBuild false", cfg.autoBuild == false);
    T("default scanSeconds 30", cfg.scanSeconds == 30);

    cm::CitySnapshot city; memset(&city,0,sizeof(city));
    city.id=1; strncpy(city.name,"TestCity",sizeof(city.name)-1);
    city.hasCityHall=true;
    // empty city should produce deficits
    cm::PlannedAction actions[8]; memset(actions,0,sizeof(actions));
    int n = cm::PlanCityNeeds(city, cfg, actions, 8);
    T("empty city produces actions", n > 0);
    T("max actions capped", n <= cfg.maxActionsPerScan);
    T("first action is housing by default", n>0 && actions[0].need == cm::NEED_HOUSING);
    T("housing deficit reason", n>0 && strstr(actions[0].reason, "housing") != NULL);

    // city meets all thresholds
    cm::CitySnapshot okCity; memset(&okCity,0,sizeof(okCity));
    okCity.id=2; strncpy(okCity.name,"Stable",sizeof(okCity.name)-1);
    okCity.m.houses=5; okCity.m.shops=2; okCity.m.waterSources=2; okCity.m.sewage=1; okCity.m.heating=1; okCity.m.clinics=1; okCity.m.schools=1; okCity.m.kindergartens=1; okCity.m.fireStations=1;
    n = cm::PlanCityNeeds(okCity, cfg, actions, 8);
    T("stable city produces no actions", n == 0);

    // priority ordering
    cm::PlannerConfig cfg2 = cfg;
    cfg2.minHouses = 1; cfg2.minShops = 5; cfg2.prioShop = 200; cfg2.prioHousing = 10;
    cm::CitySnapshot c2; memset(&c2,0,sizeof(c2)); c2.id=3; strncpy(c2.name,"P",3);
    n = cm::PlanCityNeeds(c2, cfg2, actions, 8);
    T("higher priority wins", n>0 && actions[0].need == cm::NEED_SHOP);

    // education combines schools+kinder
    cm::PlannerConfig cfg3 = cfg;
    cfg3.minHouses=0; cfg3.minShops=0; cfg3.minWater=0; cfg3.minSewage=0; cfg3.minHeat=0; cfg3.minClinics=0; cfg3.minFireStations=0;
    cfg3.minSchools=1; cfg3.minKindergartens=1;
    cm::CitySnapshot c3; memset(&c3,0,sizeof(c3)); c3.id=4; strncpy(c3.name,"Edu",4);
    c3.m.schools=1; c3.m.kindergartens=0; // total 1, need 2
    n = cm::PlanCityNeeds(c3, cfg3, actions, 8);
    T("education deficit detected", n==1 && actions[0].need == cm::NEED_EDUCATION);

    printf("---\n");
    if (fails) { printf("FAILURES=%d\n", fails); return 1; }
    printf("ALL PLANNER TESTS PASSED\n");
    return 0;
}
