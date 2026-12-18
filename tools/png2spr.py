#!/usr/bin/env python3
"""
png2spr.py — convertit une suite de PNG (ou un GIF animé) en fichier .spr
pour le firmware KartCam (format lu par firmware/src/sprites/GifManager).

Exemples :
  python tools/png2spr.py assets/export/coin_*.png -o firmware/data/sprites/coin.spr --ms 120
  python tools/png2spr.py assets/export/itembox.gif -o firmware/data/sprites/itembox.spr
  python tools/png2spr.py assets/export/boost/ -o boostpad.spr --pingpong --anchor center

Le nom du fichier .spr (sans extension) = le nom utilisé dans game/SpawnTable.cpp.
Copier les .spr dans /sprites sur la carte SD, ou dans firmware/data/sprites puis
"pio run -t uploadfs" pour la flash.

Dépendance : Pillow  (pip install pillow)
"""
import argparse
import glob
import os
import struct
import sys

from PIL import Image

MAX_DIM = 128      # = cfg::SPR_MAX_DIM
MAX_FRAMES = 8     # = cfg::SPR_MAX_FRAMES
FLAG_LOOP, FLAG_PINGPONG = 1, 2


def load_frames(inputs):
    """Renvoie [(image RGBA, durée_ms ou None)]."""
    files = []
    for item in inputs:
        if os.path.isdir(item):
            files += sorted(glob.glob(os.path.join(item, "*.png")))
        else:
            matched = sorted(glob.glob(item))
            files += matched if matched else [item]
    frames = []
    for path in files:
        img = Image.open(path)
        n = getattr(img, "n_frames", 1)
        for i in range(n):           # GIF animé : chaque image + sa durée
            img.seek(i)
            frames.append((img.convert("RGBA"), img.info.get("duration") if n > 1 else None))
    return frames


def rgb565_camera(r, g, b):
    """RGB565 dans l'ordre d'octets de la caméra (gros-boutiste)."""
    v = ((r >> 3) << 11) | ((g >> 2) << 5) | (b >> 3)
    return struct.pack(">H", v)


def main():
    ap = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    ap.add_argument("inputs", nargs="+", help="PNG (dans l'ordre), dossier de PNG, ou GIF")
    ap.add_argument("-o", "--output", required=True, help="fichier .spr à écrire")
    ap.add_argument("--ms", type=int, default=120, help="durée par image si non fournie (ms)")
    ap.add_argument("--once", action="store_true", help="jouer une seule fois (pas de boucle)")
    ap.add_argument("--pingpong", action="store_true", help="aller-retour 0..n..0")
    ap.add_argument("--anchor", choices=["bottom", "center"], default="bottom",
                    help="point posé au sol : bas-centre (objets debout) ou centre (décalques)")
    ap.add_argument("--scale", type=float, default=1.0, help="redimensionner (plus proche voisin)")
    ap.add_argument("--threshold", type=int, default=0,
                    help="alpha < seuil → transparent ; 0 = garder l'alpha doux")
    args = ap.parse_args()

    frames = load_frames(args.inputs)
    if not frames:
        sys.exit("aucune image trouvée")
    if len(frames) > MAX_FRAMES:
        sys.exit(f"{len(frames)} images : maximum {MAX_FRAMES}")

    if args.scale != 1.0:
        frames = [(im.resize((max(1, round(im.width * args.scale)), max(1, round(im.height * args.scale))),
                             Image.NEAREST), d) for im, d in frames]
    w = max(im.width for im, _ in frames)
    h = max(im.height for im, _ in frames)
    if w > MAX_DIM or h > MAX_DIM:
        sys.exit(f"{w}x{h} : maximum {MAX_DIM}x{MAX_DIM} (utilise --scale)")

    flags = (0 if args.once else FLAG_LOOP) | (FLAG_PINGPONG if args.pingpong else 0)
    ax, ay = (w // 2, h - 1) if args.anchor == "bottom" else (w // 2, h // 2)

    out = bytearray()
    out += b"KSPR" + struct.pack("<HHHHHHH", 1, w, h, len(frames), flags, ax, ay)
    out += bytes(32 - len(out))
    for _, d in frames:
        out += struct.pack("<H", int(d) if d else args.ms)
    for im, _ in frames:
        canvas = Image.new("RGBA", (w, h), (0, 0, 0, 0))   # centré bas si tailles différentes
        canvas.paste(im, ((w - im.width) // 2, h - im.height))
        px = canvas.load()
        colors, alpha = bytearray(), bytearray()
        for y in range(h):
            for x in range(w):
                r, g, b, a = px[x, y]
                if args.threshold:
                    a = 255 if a >= args.threshold else 0
                colors += rgb565_camera(r, g, b)
                alpha.append(a)
        out += colors + alpha

    os.makedirs(os.path.dirname(os.path.abspath(args.output)), exist_ok=True)
    with open(args.output, "wb") as f:
        f.write(out)
    print(f"{args.output} : {w}x{h}, {len(frames)} images, {len(out)} octets")


if __name__ == "__main__":
    main()
