import os, subprocess, sys, struct
root=r"C:\Users\SeGa9\Documents\WRSR_CityMayor_DLL"
dll=os.path.join(root,'build','city_mayor.dll')
ini=os.path.join(root,'plugins','city_mayor.ini')
pkg=os.path.join(root,'dist_tesmioloader_plugin')
fails=[]
def ok(n,c,m=""):
    if c: print("OK ",n)
    else: fails.append(n+": "+m)
ok('dll exists', os.path.exists(dll), dll)
ok('dll size > 20KB', os.path.exists(dll) and os.path.getsize(dll) > 20000, str(os.path.getsize(dll) if os.path.exists(dll) else 0))
ok('ini exists', os.path.exists(ini))
ok('dist package exists', os.path.exists(os.path.join(pkg,'city_mayor.dll')))
ok('dist ini exists', os.path.exists(os.path.join(pkg,'city_mayor.ini')))
ok('install txt exists', os.path.exists(os.path.join(pkg,'INSTALL.txt')))
# check PE export names
b=open(dll,'rb').read()
for name in [b'TsmPluginApiVersion', b'TsmPluginInit', b'TsmPluginShutdown', b'TsmPluginTick']:
    ok('exports contain '+name.decode(), name in b)
# check no auto_build forced off in config loader text maybe not in binary, but check ini
ini_txt=open(ini,'r',encoding='utf-8',errors='ignore').read()
# Shipped default is auto-build (per user choice), but the safety gate lives in
# the DLL: wrong build -> fail closed to dry-run. The keys must be explicit.
ok('ini sets dry_run', 'dry_run =' in ini_txt)
ok('ini sets auto_build', 'auto_build =' in ini_txt)
ok('ini has thresholds', '[thresholds]' in ini_txt)
ok('ini has priorities', '[priorities]' in ini_txt)
ok('ini has max_total_builds', 'max_total_builds' in ini_txt)
# Safety must be documented for the live mode.
install=open(os.path.join(pkg,'INSTALL.txt'),'r',encoding='utf-8',errors='ignore').read().lower()
ok('INSTALL warns to back up saves', 'back up' in install or 'backup' in install)
# ensure script mod installed in game
game=r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\media_soviet\workshop_wip\city_mayor"
ok('game script_mod installed', os.path.exists(os.path.join(game,'mayor.txt')))
ok('game script_mod ini installed', os.path.exists(os.path.join(game,'script.ini')))
# ensure wip dll copy exists
game2=r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic\media_soviet\workshop_wip\city_mayor_dll_3a"
ok('game dll_3a copy exists', os.path.exists(os.path.join(game2,'build','city_mayor.dll')))
print('---')
if fails:
    print('FAILURES='+str(len(fails)))
    for f in fails: print(' -',f); sys.exit(1)
print('ALL DLL/PACKAGE TESTS PASSED')
