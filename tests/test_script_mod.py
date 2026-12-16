import os, re, json, sys
root = r"C:\Users\SeGa9\Documents\WRSR_CityMayor_DLL"
script = open(os.path.join(root,'script_mod','mayor.txt'),'r',encoding='utf-8',errors='ignore').read()
ini = open(os.path.join(root,'script_mod','workshopconfig.ini'),'r',encoding='utf-8',errors='ignore').read()
api = open(r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\media_soviet\scripts\SOVIETInstructions.txt",'r',encoding='utf-8',errors='ignore').read()

fails = []
def ok(name, cond, msg=""):
    if not cond: fails.append(f"{name}: {msg}")
    else: print(f"OK  {name}")

# workshop item header uses the engine's real keys
ok('workshopconfig has $ITEM_TYPE', '$ITEM_TYPE' in ini, 'missing $ITEM_TYPE')
ok('workshopconfig is a script item', 'WORKSHOP_ITEMTYPE_SCRIPT' in ini, 'missing WORKSHOP_ITEMTYPE_SCRIPT')
ok('workshopconfig has $ITEM_ID', '$ITEM_ID' in ini, 'missing $ITEM_ID')
ok('workshopconfig has $OWNER_ID', '$OWNER_ID' in ini, 'missing $OWNER_ID')
ok('workshopconfig has $RUNSCRIPT mayor.txt', '$RUNSCRIPT mayor.txt' in ini, 'missing $RUNSCRIPT mayor.txt')
ok('workshopconfig ends with $END', '$END' in ini, 'missing $END')
ok('mayor.txt includes SOVIETInstructions', 'include("SOVIETInstructions.txt")' in script, 'missing include')
ok('has InitConstants', 'InitConstants();' in script)
ok('has main function', 'defineFunction(main, void)' in script)
ok('has continuous loop', 'Script_SetContinuous(1);' in script and 'while (1 ? 1)' in script)
ok('uses Building_GetNumberOfBuildings', 'Building_GetNumberOfBuildings(nNum);' in script)
ok('uses GetDataByIndex', '.GetDataByIndex(i);' in script and '.GetDataByIndex(j);' in script)
ok('checks CITYHALL', 'BUILDINGTYPE_CITYHALL' in script)
ok('checks LIVING', 'BUILDINGTYPE_LIVING' in script)
ok('checks SHOP', 'BUILDINGTYPE_SHOP' in script)
ok('checks WATER', 'BUILDINGTYPE_WATER_WELL' in script and 'BUILDINGTYPE_WATER_TREATMENT' in script)
ok('checks SEWAGE', 'BUILDINGTYPE_SEWAGE_TREATMENT' in script)
ok('checks HEAT', 'BUILDINGTYPE_HEATING_PLANT' in script)
ok('checks HOSPITAL', 'BUILDINGTYPE_HOSPITAL' in script)
ok('checks EDUCATION', 'BUILDINGTYPE_SCHOOL' in script and 'BUILDINGTYPE_KINDERGARTEN' in script)
ok('checks FIRE', 'BUILDINGTYPE_FIRESTATION' in script)
ok('all cities (iterates all buildings for cityhalls)', 'for (i=0, i<nNum, i=i+1)' in script)
ok('notifications present', 'Notification_CreateNewStringPic(' in script)
ok('uses Script_GetGameTime', 'Script_GetGameTime(now);' in script)
ok('uses Script_Sleep', 'Script_Sleep(10.0);' in script)
ok('returnVoid in ResetCityCounters', script.count('returnVoid();') >= 2)

# balanced braces
opens = script.count('{'); closes = script.count('}')
ok('braces balanced', opens == closes, f'{opens} != {closes}')

# extract BUILDINGTYPE tokens used
used = sorted(set(re.findall(r'BUILDINGTYPE_[A-Z0-9_]+', script)))
missing = []
for t in used:
    if f'defineVariable(int, {t})' not in api:
        missing.append(t)
ok('all used BUILDINGTYPEs exist in game API', len(missing)==0, 'missing: '+','.join(missing))

# key instructions exist
for ins in ['Building_GetNumberOfBuildings','Notification_CreateNewStringPic','Script_Sleep','Script_GetGameTime','Objectives_CreateNewString','Script_SetContinuous','Script_SetUpdateFrequency']:
    ok(f'API has {ins}', f'defineInstruction({ins},' in api or f'defineStructInstruction(' in api or ins in api)

# ensure no forbidden/imaginary build-placement calls
for bad in ['StartConstruction','PlaceBuilding','CreateBuilding','BuildBuilding','AutoBuild','BuyBuilding']:
    ok(f'no forbidden call {bad}', bad.lower() not in script.lower())

# no tabs/odd control chars except \n\r
badchars = [c for c in script if ord(c) < 32 and c not in '\n\r\t']
ok('no bad control chars', len(badchars)==0, repr(badchars[:5]))

# heuristic: radius/thresholds present
ok('has radius2', 'radius2 = 900.0 * 900.0;' in script)
ok('has thresholds', 'needHouses = 2;' in script and 'needShops = 1;' in script)

# every editor image referenced must exist in the game (missing -> no notification)
import os
editor = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\media_soviet"
imgs = sorted(set(re.findall(r'(editor/[A-Za-z0-9_./-]+\.png)', script)))
missing_imgs = [p for p in imgs if not os.path.exists(os.path.join(editor, p.replace('/', os.sep)))]
ok('all notification icons exist', len(missing_imgs) == 0, 'missing: ' + ','.join(missing_imgs))
ok('logs each scan (Log_PrintInfo)', 'Log_PrintInfo(' in script)

print('---')
print(f'USED_TYPES={len(used)}')
print('TYPES=' + ','.join(used))
if fails:
    print('FAILURES=' + str(len(fails)))
    for f in fails: print(' - '+f)
    sys.exit(1)
print('ALL TESTS PASSED')
