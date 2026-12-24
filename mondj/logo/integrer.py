#!/usr/bin/env python3
"""Fabrique toutes les images du logiciel a partir du logo (a lancer depuis la racine du depot)."""
import io, os, sys
sys.path.insert(0, os.path.dirname(__file__))
import cairosvg
from PIL import Image
from dessiner import dessin, svg, texte, homographie
NOM = sys.argv[1] if len(sys.argv) > 1 else "DDJ-1000BOX"
NOIR = "#0b0b0d"
def png(s, w, h=None):
    return Image.open(io.BytesIO(cairosvg.svg2png(bytestring=s.encode(), output_width=w, output_height=h or w))).convert("RGBA")
def horizontal(fond, rayon=0):
    # dessin complet a gauche, nom a droite ; repere 1500 x 460
    plat = homographie([(0, 0), (100, 0), (100, 100), (0, 100)], [(640, 0), (1440, 0), (1440, 460), (640, 460)])
    f = f'<rect width="1500" height="460" rx="{rayon}" fill="{NOIR}"/>' if fond else ""
    return (f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1500 460" width="1500" height="460">{f}'
            f'<g transform="translate(30 -65) scale(0.58)">' + "\n".join(dessin("grand", trait=9)) + "</g>" + texte(plat, NOM, 0, 100, 38, 62) + "</svg>")
def vertical():
    return ('<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 155 312"><rect width="155" height="312" fill="' + NOIR + '"/>'
            '<g transform="translate(9 62) scale(0.137)">' + "\n".join(dessin("grand", trait=13)) + "</g>"
            + texte(homographie([(0, 0), (100, 0), (100, 100), (0, 100)], [(14, 190), (141, 190), (141, 220), (14, 220)]), NOM, 0, 100, 20, 80) + "</svg>")
I = "res/images/"
open(I + "ddj1000box-demarrage.svg", "w").write(horizontal(False))
open(I + "mixxx_logo.svg", "w").write(horizontal(True, 60))
for f in ("mixxx.svg",): open(I + "icons/scalable/apps/" + f, "w").write(svg("petit").replace("<svg ", '<svg width="512" height="512" ', 1))
ic = {n: png(svg("moyen" if n > 32 else "petit"), n) for n in (16, 24, 32, 48, 64, 128, 256, 512)}
for n in (32, 64, 128, 256, 512): ic[n].save(f"{I}icons/{n}x{n}/apps/mixxx.png")
ic[256].save(I + "icons/ic_mixxx.ico", sizes=[(n, n) for n in (16, 24, 32, 48, 64, 128, 256)], append_images=[ic[n] for n in (16, 24, 32, 48, 64, 128)])
W = "packaging/wix/images/"
d = Image.new("RGB", (493, 312), "white"); d.paste(png(vertical(), 155, 312).convert("RGB"), (0, 0)); d.save(W + "dialog.bmp")
b = Image.new("RGB", (493, 58), "white"); i = png(svg("moyen"), 48); b.paste(i, (437, 5), i); b.save(W + "banner.bmp")
m = Image.new("RGB", (160, 54), NOIR); h = png(horizontal(False), 160, 49); m.paste(h, (0, 2), h); m.save(I + "mixxx_install_logo.bmp")
