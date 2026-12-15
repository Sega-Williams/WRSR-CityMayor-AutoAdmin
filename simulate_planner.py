# Quick logic simulation for City Mayor 3A planner (no game needed)
cfg = {
    "min_houses":2,"min_shops":1,"min_water":1,"min_sewage":0,"min_heat":0,"min_clinics":0,"min_schools":0,"min_kindergartens":0,"min_fire_stations":0,
    "prio_housing":100,"prio_shop":90,"prio_water":80,"prio_sewage":70,"prio_heat":60,"prio_health":50,"prio_education":40,"prio_fire":30,
    "max_actions_per_scan":1
}
city = {"name":"CITY_001","houses":0,"shops":0,"waterSources":0,"sewage":0,"heating":0,"clinics":0,"schools":0,"kindergartens":0,"fireStations":0}
needs=[]
def add(name,have,want,prio):
    d=want-have
    if d>0: needs.append((name,d,prio*d))
add("housing",city["houses"],cfg["min_houses"],cfg["prio_housing"])
add("shop",city["shops"],cfg["min_shops"],cfg["prio_shop"])
add("water",city["waterSources"],cfg["min_water"],cfg["prio_water"])
add("sewage",city["sewage"],cfg["min_sewage"],cfg["prio_sewage"])
add("heat",city["heating"],cfg["min_heat"],cfg["prio_heat"])
add("health",city["clinics"],cfg["min_clinics"],cfg["prio_health"])
add("education",city["schools"]+city["kindergartens"],cfg["min_schools"]+cfg["min_kindergartens"],cfg["prio_education"])
add("fire",city["fireStations"],cfg["min_fire_stations"],cfg["prio_fire"])
needs.sort(key=lambda x:x[2], reverse=True)
print("planned:")
for n in needs[:cfg["max_actions_per_scan"]]:
    print(n)
print("all deficits:")
for n in needs:
    print(n)
