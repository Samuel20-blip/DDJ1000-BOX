#!/usr/bin/env python3
"""Logo DDJ-1000BOX d'apres le dessin du DJ (ddj1000box-source.jpg) : le DDJ-1000 dans une boite,
trait blanc sur noir. Trois niveaux de detail : grand (demarrage, installateur), moyen, petit."""
import math, sys
import numpy as np

def homographie(src, dst):
    A = []
    for (x, y), (u, v) in zip(src, dst):
        A.append([x, y, 1, 0, 0, 0, -u*x, -u*y, -u]); A.append([0, 0, 0, x, y, 1, -v*x, -v*y, -v])
    H = np.linalg.svd(np.array(A, float))[2][-1].reshape(3, 3)
    return lambda x, y: tuple((lambda p: (p[0]/p[2], p[1]/p[2]))(H @ [x, y, 1]))

def dessin(detail, taille=1000, trait=None):
    # coins de la boite (repere 1000 x 1000) ; plus trapue pour l'icone
    if detail == "grand":
        W, H = 190, 100
        TL, TR, BR, BL = (45, 318), (715, 440), (711, 826), (49, 668)
        FT, FR, FB = (300, 186), (955, 278), (951, 616)
    else:
        W, H = 158, 100
        TL, TR, BR, BL = (62, 330), (672, 462), (668, 890), (66, 722)
        FT, FR, FB = (330, 118), (938, 214), (934, 612)
    M = homographie([(0, 0), (W, 0), (W, H), (0, H)], [TL, TR, BR, BL])
    e = trait or {"grand": 7, "moyen": 17, "petit": 40}[detail]
    out = []
    def poly(pts, ferme=True, w=e, fill="none"):
        d = "M" + "L".join("%.1f %.1f" % p for p in pts) + ("Z" if ferme else "")
        out.append(f'<path d="{d}" fill="{fill}" stroke="#fff" stroke-width="{w:.1f}" stroke-linejoin="round" stroke-linecap="round"/>')
    rect = lambda x, y, w, h, t=e, fill="none": poly([M(x, y), M(x+w, y), M(x+w, y+h), M(x, y+h)], True, t, fill)
    cercle = lambda x, y, r, t=e, fill="none": poly([M(x+r*math.cos(a), y+r*math.sin(a)) for a in np.linspace(0, 2*math.pi, 73)[:-1]], True, t, fill)
    ligne = lambda x1, y1, x2, y2, t=e: poly([M(x1, y1), M(x2, y2)], False, t)
    # la boite
    poly([TL, FT, FR, TR]); poly([TR, FR, FB, BR]); poly([TL, TR, BR, BL])
    if detail == "petit":
        for x in (41, 117): cercle(x, 50, 23, e*0.5, "#fff")
        return out
    fin = e * (0.62 if detail == "grand" else 0.75)
    if detail == "grand":
        for x0 in (0, 130):
            cercle(x0+30, 38, 25.5, e); cercle(x0+30, 38, 21.5, fin); cercle(x0+30, 38, 8.5, fin)
            for y in (73.5, 87): cercle(x0+7.5, y, 4.6, fin)
            for i in range(4):
                for y in (69, 81): rect(x0+15.5+i*8.6, y, 7, 9.5, fin)
            ligne(x0+54.5, 62, x0+54.5, 93, fin); rect(x0+52, 76, 5, 4.5, fin, "#fff")
        for x in (60, 130): ligne(x, 0, x, 100, fin)
        for i in range(4):
            x = 69.5 + i*17
            for y in (12, 25, 38, 51): cercle(x, y, 3.7, fin)
            ligne(x, 61, x, 82, fin); rect(x-3.6, (70, 64, 73, 67)[i], 7.2, 4.5, fin, "#fff")
        ligne(82, 91, 108, 91, fin); rect(92.5, 87.6, 5, 6.8, fin, "#fff")
        # DDJ-1000 sur le cote
        S = homographie([(0, 0), (100, 0), (100, 100), (0, 100)], [TR, FR, FB, BR])
        out.append(texte(S, "DDJ-1000", 10, 90, 41, 60))
    else:
        for x0 in (0, 102):
            cercle(x0+28, 36, 21.5, e); cercle(x0+28, 36, 6.5, fin, "#fff")
            for i in range(4): rect(x0+9+i*10, 72, 6.6, 15, fin*0.8, "#fff")
        for x in (56, 102): ligne(x, 0, x, 100, fin)
        for x, y in ((71, 46), (87, 58)):
            ligne(x, 16, x, 84, fin); rect(x-4.6, y, 9.2, 9, fin, "#fff")
    return out

def texte(S, mot, x0, x1, y0, y1):
    from matplotlib.textpath import TextPath
    from matplotlib.font_manager import FontProperties
    from matplotlib.path import Path
    tp = TextPath((0, 0), mot, size=100, prop=FontProperties(family=["Liberation Sans", "Arimo", "DejaVu Sans"], weight="bold"))
    b = tp.get_extents(); d = ""
    f = lambda p: "%.1f %.1f" % S(x0 + (p[0]-b.x0)/b.width*(x1-x0), y1 - (p[1]-b.y0)/b.height*(y1-y0))
    for v, c in tp.iter_segments():
        n = v.reshape(-1, 2)
        d += {Path.MOVETO: "M", Path.LINETO: "L", Path.CURVE3: "Q", Path.CURVE4: "C", Path.CLOSEPOLY: "Z"}[c] + (" ".join(map(f, n)) if c != Path.CLOSEPOLY else "")
    return f'<path d="{d}" fill="#fff"/>'

def svg(detail, fond=True, rond=True):
    f = f'<rect width="1000" height="1000" rx="{190 if rond else 0}" fill="#0b0b0d"/>' if fond else ""
    g = "\n".join(dessin(detail))
    if fond and detail != "grand": g = f'<g transform="translate(500 500) scale({0.98 if detail=="moyen" else 1.0}) translate(-500 -504)">{g}</g>'
    return f'<svg xmlns="http://www.w3.org/2000/svg" viewBox="0 0 1000 1000">{f}{g}</svg>'

if __name__ == "__main__":
    import cairosvg, pathlib
    d = pathlib.Path(sys.argv[1]); d.mkdir(exist_ok=True)
    (d/"logo-grand.svg").write_text(svg("grand", False)); (d/"icone-moyen.svg").write_text(svg("moyen")); (d/"icone-petit.svg").write_text(svg("petit"))
    for n in (512, 256, 128, 64, 48, 32, 24, 16):
        cairosvg.svg2png(bytestring=svg("moyen" if n > 32 else "petit").encode(), write_to=str(d/f"icone-{n}.png"), output_width=n, output_height=n)
    cairosvg.svg2png(bytestring=svg("grand", False).encode(), write_to=str(d/"logo-grand.png"), output_width=1000, output_height=1000, background_color="#0b0b0d")
