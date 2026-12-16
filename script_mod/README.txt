City Mayor - Auto Administration (W&R: Soviet Republic)
=======================================================

WHAT IT DOES (in-game)
- Treats every finished CITY HALL as a city center (all cities).
- Scans buildings in a radius around each city hall (default 900 m).
- Reports missing services: housing, shop/grocery, water, sewage, heating,
  hospital/clinic, school/kindergarten, fire station.
- Rotates detailed reports across cities to reduce spam.

HOW THE GAME LOADS IT
The game does not scan arbitrary folders. A script is a *workshop item*:

    media_soviet/workshop_wip/<numeric id>/workshopconfig.ini   (+ previewimage.png)
    media_soviet/workshop_subscribed/<numeric id>/...

workshopconfig.ini uses the engine's keys:
    $ITEM_TYPE WORKSHOP_ITEMTYPE_SCRIPT
    $ITEM_ID <id>
    $ITEM_NAME "..."
    $OWNER_ID <your steamid64>
    $RUNSCRIPT mayor.txt
    $END

INSTALL (two ways)
A) Automatic:
     python tools\install_workshop_item.py
   This creates the item under a chosen numeric id in both workshop folders.
B) The reliable way (item created by the game itself):
   1. In game: Steam Workshop -> "Create new item" -> type "Script".
      The game creates workshop_wip\<id>\workshopconfig.ini.
   2. Then run:
        python tools\install_workshop_item.py --attach
      It drops mayor.txt into that item and sets $RUNSCRIPT mayor.txt.

RUN IT
- FULLY restart the game (quit to desktop, not just to menu).
- The script is available in game; start it from the Scripts list
  ("Запустить этот скрипт?"). Check Steam Workshop -> "Your items (WIP)"
  ("Ваши предметы (в разработке)") to confirm the item exists (type: Script).

TUNE (edit mayor.txt)
- radius2 = 900.0 * 900.0;   city radius
- needHouses / needShops / ...   thresholds
- dt > 45.0                  scan interval (game seconds)

LIMIT (engine)
Vanilla scripts can read state and show notifications, but cannot place
buildings. Automatic construction is the separate DLL plugin (needs TesmioLoader).
