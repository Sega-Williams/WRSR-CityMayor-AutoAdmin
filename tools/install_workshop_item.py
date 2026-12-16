#!/usr/bin/env python3
"""Install the City Mayor script mod as a *local workshop item* the game can see.

The game does not scan arbitrary folders. It enumerates workshop items as:

    media_soviet/workshop_wip/<numeric id>/workshopconfig.ini   (+ previewimage.png)
    media_soviet/workshop_subscribed/<numeric id>/...

and workshopconfig.ini must use the engine's keys ($ITEM_TYPE
WORKSHOP_ITEMTYPE_SCRIPT, $ITEM_ID, $ITEM_NAME, $OWNER_ID, $RUNSCRIPT, ...).

Usage:
    python install_workshop_item.py [--game "C:\\...\\SovietRepublic"] [--id 3760000001]

Then fully restart the game and look under Workshop / mods.
"""
import argparse
import os
import shutil
import struct
import sys
import zlib

DEFAULT_GAME = r"C:\Program Files (x86)\Steam\steamapps\common\SovietRepublic"
DEFAULT_ID = "3760000001"
# Primary Steam account found in Steam config/loginusers.vdf (AutoLogin=1).
DEFAULT_OWNER = "76561198054017727"

HERE = os.path.dirname(os.path.abspath(__file__))
SRC = os.path.join(os.path.dirname(HERE), "script_mod")  # repo layout: <root>/script_mod
if not os.path.isdir(SRC):
    SRC = os.path.join(HERE, "script_mod")

def write_png(path, w, h, top_rgb, bottom_rgb):
    raw = bytearray()
    for y in range(h):
        raw.append(0)  # filter type 0
        rgb = top_rgb if y < h // 2 else bottom_rgb
        raw.extend(bytes(rgb) * w)

    def chunk(typ, data):
        return (struct.pack(">I", len(data)) + typ + data +
                struct.pack(">I", zlib.crc32(typ + data) & 0xFFFFFFFF))

    sig = b"\x89PNG\r\n\x1a\n"
    ihdr = struct.pack(">IIBBBBB", w, h, 8, 2, 0, 0, 0)  # 8-bit RGB
    out = sig + chunk(b"IHDR", ihdr) + chunk(b"IDAT", zlib.compress(bytes(raw), 9)) + chunk(b"IEND", b"")
    with open(path, "wb") as f:
        f.write(out)

def config_text(item_id, owner_id, run_script):
    return (
        "$ITEM_TYPE WORKSHOP_ITEMTYPE_SCRIPT\r\n"
        "$ITEM_ID %s\r\n"
        "$ITEM_NAME \"City Mayor - Auto Administration\"\r\n"
        "$ITEM_DESC \"Per-city mayor: scans every finished City Hall, evaluates the city's "
        "service needs and reports them. Advisor layer; native auto-build via the optional DLL.\"\r\n"
        "$OWNER_ID %s\r\n"
        "$VISIBILITY 1\r\n"
        "$RUNSCRIPT %s\r\n"
        "$END\r\n"
    ) % (item_id, owner_id, run_script)

def install_item(root, item_id, owner_id, run_script, script_text):
    d = os.path.join(root, item_id)
    os.makedirs(d, exist_ok=True)
    with open(os.path.join(d, "workshopconfig.ini"), "w", encoding="utf-8", newline="") as f:
        f.write(config_text(item_id, owner_id, run_script))
    with open(os.path.join(d, run_script), "w", encoding="utf-8", newline="\n") as f:
        f.write(script_text)
    write_png(os.path.join(d, "previewimage.png"), 256, 256, (120, 30, 30), (30, 30, 30))
    return d

def newest_script_item(base):
    """Find the newest game-created WIP item folder (created via the in-game
    Workshop -> Create new item -> Script)."""
    root = os.path.join(base, "workshop_wip")
    best = None
    if not os.path.isdir(root):
        return None
    for name in os.listdir(root):
        d = os.path.join(root, name)
        cfg = os.path.join(d, "workshopconfig.ini")
        if os.path.isdir(d) and os.path.exists(cfg):
            m = os.path.getmtime(cfg)
            if best is None or m > best[0]:
                best = (m, d)
    return best[1] if best else None

def attach_to_item(d, script_text):
    cfg_path = os.path.join(d, "workshopconfig.ini")
    raw = open(cfg_path, "r", encoding="utf-8", errors="ignore").read()
    lines = [l for l in raw.replace("\r\n", "\n").split("\n")
             if l.strip() and not l.strip().upper().startswith("$RUNSCRIPT")]
    # force the run-script line, keep $END last
    if any(l.strip().upper() == "$END" for l in lines):
        idx = next(i for i, l in enumerate(lines) if l.strip().upper() == "$END")
        lines.insert(idx, "$RUNSCRIPT mayor.txt")
    else:
        lines.append("$RUNSCRIPT mayor.txt")
        lines.append("$END")
    with open(cfg_path, "w", encoding="utf-8", newline="\r\n") as f:
        f.write("\n".join(lines) + "\r\n")
    with open(os.path.join(d, "mayor.txt"), "w", encoding="utf-8", newline="\n") as f:
        f.write(script_text)
    if not os.path.exists(os.path.join(d, "previewimage.png")):
        write_png(os.path.join(d, "previewimage.png"), 256, 256, (120, 30, 30), (30, 30, 30))
    return d

def main():
    ap = argparse.ArgumentParser()
    ap.add_argument("--game", default=DEFAULT_GAME)
    ap.add_argument("--id", default=DEFAULT_ID)
    ap.add_argument("--owner", default=DEFAULT_OWNER)
    ap.add_argument("--script", default=None, help="path to mayor.txt (default: repo script_mod)")
    ap.add_argument("--attach", action="store_true",
                    help="attach to the newest item the game created (workshop_wip)")
    args = ap.parse_args()

    src_script = args.script or os.path.join(SRC, "mayor.txt")
    if not os.path.exists(src_script):
        print("script not found:", src_script); return 1
    script_text = open(src_script, "r", encoding="utf-8", errors="ignore").read()

    base = os.path.join(args.game, "media_soviet")
    if not os.path.isdir(base):
        print("game media_soviet not found under:", args.game); return 1

    if args.attach:
        d = newest_script_item(base)
        if not d:
            print("No game-created workshop item found in:")
            print("  ", os.path.join(base, "workshop_wip"))
            print("Create one first: in game -> Steam Workshop -> 'Create new item' -> 'Script'.")
            return 1
        attach_to_item(d, script_text)
        print("Attached City Mayor to the newest workshop item:")
        print("  ", d)
        for name in sorted(os.listdir(d)):
            print("      -", name)
        print()
        print("FULLY restart the game, then start the script from the in-game Scripts list.")
        return 0

    made = []
    for sub in ("workshop_wip", "workshop_subscribed"):
        root = os.path.join(base, sub)
        os.makedirs(root, exist_ok=True)
        made.append(install_item(root, args.id, args.owner, "mayor.txt", script_text))

    print("Installed City Mayor as a local workshop item:")
    for d in made:
        print("  ", d)
        for name in sorted(os.listdir(d)):
            print("      -", name)
    print()
    print("Now FULLY restart the game and look for 'City Mayor - Auto Administration'")
    print("in the Workshop / mods list (WIP / local items).")
    print("If it does not appear, create a Script item via the in-game Workshop menu")
    print("and re-run:  python install_workshop_item.py --attach")
    return 0

if __name__ == "__main__":
    sys.exit(main())
