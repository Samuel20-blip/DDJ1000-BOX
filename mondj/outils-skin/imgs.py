"""Images SVG de la skin MonDJ v2 : knobs, faders, vu-metres, selecteur BEAT FX."""
import math, os

D = os.path.join(os.path.dirname(os.path.abspath(__file__)), "MonDJ", "img")
os.makedirs(D, exist_ok=True)


def ecrire(nom, contenu):
    open(os.path.join(D, nom), "w", encoding="utf-8").write(contenu)


SVG = '<svg xmlns="http://www.w3.org/2000/svg" width="{w}" height="{h}" viewBox="0 0 {w} {h}">{c}</svg>'

# ---- knob facon rekordbox : corps sombre, liseré, trait blanc -----------------
ecrire("knob_bg.svg", SVG.format(w=32, h=32, c=(
    '<defs><radialGradient id="g" cx="50%" cy="35%" r="65%">'
    '<stop offset="0" stop-color="#4a4a4a"/><stop offset="1" stop-color="#1c1c1c"/></radialGradient></defs>'
    '<circle cx="16" cy="16" r="11.2" fill="#0a0a0a"/>'
    '<circle cx="16" cy="16" r="10.3" fill="url(#g)" stroke="#5a5a5a" stroke-width="0.8"/>')))
ecrire("knob_ind.svg", SVG.format(w=32, h=32, c='<rect x="15.1" y="6.5" width="1.8" height="7" rx="0.9" fill="#ffffff"/>'))

# ---- faders -------------------------------------------------------------------
ecrire("fader_bg.svg", SVG.format(w=30, h=120, c=(
    ''.join(f'<rect x="3" y="{8 + i * 10.4:.1f}" width="6" height="1" fill="#3a3a3a"/>'
            f'<rect x="21" y="{8 + i * 10.4:.1f}" width="6" height="1" fill="#3a3a3a"/>' for i in range(11)) +
    '<rect x="13" y="4" width="4" height="112" rx="2" fill="#050505" stroke="#2e2e2e" stroke-width="0.8"/>')))
ecrire("fader_handle.svg", SVG.format(w=28, h=16, c=(
    '<defs><linearGradient id="h" x1="0" y1="0" x2="0" y2="1">'
    '<stop offset="0" stop-color="#5a5a5a"/><stop offset="0.5" stop-color="#2a2a2a"/><stop offset="1" stop-color="#1a1a1a"/></linearGradient></defs>'
    '<rect x="1" y="1" width="26" height="14" rx="2" fill="url(#h)" stroke="#0a0a0a"/>'
    '<rect x="2" y="7.2" width="24" height="1.6" fill="#ffffff"/>')))
ecrire("fader_h_bg.svg", SVG.format(w=200, h=22, c=(
    ''.join(f'<rect x="{8 + i * 23:.0f}" y="2" width="1" height="5" fill="#3a3a3a"/>' for i in range(9)) +
    '<rect x="4" y="9" width="192" height="4" rx="2" fill="#050505" stroke="#2e2e2e" stroke-width="0.8"/>')))
ecrire("fader_h_handle.svg", SVG.format(w=16, h=22, c=(
    '<defs><linearGradient id="h" x1="0" y1="0" x2="1" y2="0">'
    '<stop offset="0" stop-color="#5a5a5a"/><stop offset="0.5" stop-color="#2a2a2a"/><stop offset="1" stop-color="#1a1a1a"/></linearGradient></defs>'
    '<rect x="1" y="1" width="14" height="20" rx="2" fill="url(#h)" stroke="#0a0a0a"/>'
    '<rect x="7.2" y="2" width="1.6" height="18" fill="#ffffff"/>')))

# ---- vu-metres (segments comme sur le DDJ) --------------------------------------
N = 12


def segments(allume):
    out = []
    for i in range(N):
        y = 2 + i * 8
        niveau = N - 1 - i
        couleur = "#ff2a2a" if niveau >= 10 else "#ffb000" if niveau >= 8 else "#20d060"
        out.append(f'<rect x="1" y="{y}" width="6" height="6" rx="1" fill="{couleur if allume else "#1d1d1d"}"/>')
    return "".join(out)


ecrire("vu_back.svg", SVG.format(w=8, h=2 + N * 8, c=segments(False)))
ecrire("vu_fg.svg", SVG.format(w=8, h=2 + N * 8, c=segments(True)))

# ---- selecteur BEAT FX : noms en cercle autour du bouton, comme sur le DDJ -----
FX = ["LOW CUT ECHO", "ECHO", "MT DELAY", "SPIRAL", "REVERB", "TRANS", "ENIGMA JET",
      "FLANGER", "PHASER", "PITCH", "SLIP ROLL", "ROLL", "MOBIUS SAW", "MOBIUS TRI"]
W, H, CX, CY, R, RLX, RLY = 128, 86, 64, 45, 11, 21, 38


def angle(i):  # 0 = midi, sens horaire ; de -150 a +150 degres
    return -150 + i * 300 / (len(FX) - 1)


def texte(x, y, nom, on, couleur_on, cx=None):
    cx = CX if cx is None else cx
    s_ = math.copysign(1, x - cx) if abs(x - cx) > 3 else 0
    ancre = "end" if s_ < 0 else "start" if s_ > 0 else "middle"
    return (f'<text x="{x:.1f}" y="{y + 2.2:.1f}" text-anchor="{ancre}" font-family="Segoe UI, Arial" '
            f'font-size="{6.6 if on else 6.4}" font-weight="{700 if on else 400}" '
            f'fill="{couleur_on if on else "#9a9a9a"}">{nom}</text>')


def bouton(cx, cy, r, a_deg):
    a = math.radians(a_deg)
    return (f'<circle cx="{cx}" cy="{cy}" r="{r}" fill="#0c0c0c"/>'
            f'<circle cx="{cx}" cy="{cy}" r="{r - 2}" fill="#262626" stroke="#4a4a4a" stroke-width="0.8"/>'
            f'<line x1="{cx + 3 * math.sin(a):.1f}" y1="{cy - 3 * math.cos(a):.1f}" '
            f'x2="{cx + (r - 3) * math.sin(a):.1f}" y2="{cy - (r - 3) * math.cos(a):.1f}" '
            'stroke="#ffffff" stroke-width="2" stroke-linecap="round"/>')


def cadran(actif):
    c = []
    for i, nom in enumerate(FX):
        a = math.radians(angle(i))
        on = i == actif
        x1, y1 = CX + (R + 2) * math.sin(a), CY - (R + 2) * math.cos(a)
        x2, y2 = CX + (R + 5) * math.sin(a), CY - (R + 5) * math.cos(a)
        c.append(f'<line x1="{x1:.1f}" y1="{y1:.1f}" x2="{x2:.1f}" y2="{y2:.1f}" '
                 f'stroke="{"#00a3e0" if on else "#5a5a5a"}" stroke-width="1.1"/>')
        # ellipse un peu plus large que haute pour que les noms ne se touchent pas
        c.append(texte(CX + RLX * math.sin(a), CY - RLY * math.cos(a), nom, on, "#00c8ff"))
    c.append(bouton(CX, CY, R, angle(actif)))
    return SVG.format(w=W, h=H, c="".join(c))


for i in range(len(FX)):
    ecrire(f"fxsel_{i}.svg", cadran(i))

# ---- CH SELECT : positions du DDJ (sens horaire) ------------------------------------
# Index du mapping : 0 CH1, 1 CH2, 2 CH3, 3 CH4, 4 MASTER, 5 MIC, 6 SAMPLER
CH = ["CH1", "CH2", "CH3", "CH4", "MASTER", "MIC", "SAMPLER"]
HEURE = {"SAMPLER": -118, "MIC": -90, "CH3": -38, "CH1": -8, "CH2": 18, "CH4": 42, "MASTER": 90}
# comme sur le DDJ : numeros seuls, MIC / SP / MST
NOM_DDJ = {"CH1": "1", "CH2": "2", "CH3": "3", "CH4": "4", "MASTER": "MST", "MIC": "MIC", "SAMPLER": "SP"}


def cadran_ch(actif):
    w, h, cx, cy, r, rlx, rly = 128, 64, 64, 36, 11, 21, 25    # meme bouton que le selecteur d'effets
    c = []
    for i, nom in enumerate(CH):
        a = math.radians(HEURE[nom])
        c.append(texte(cx + rlx * math.sin(a), cy - rly * math.cos(a), NOM_DDJ[nom], i == actif, "#ffd000", cx))
    c.append(bouton(cx, cy, r, HEURE[CH[actif]]))
    return SVG.format(w=w, h=h, c="".join(c))


for i in range(len(CH)):
    ecrire(f"fxch_{i}.svg", cadran_ch(i))
# ---- echelle dB du vu-metre master ---------------------------------------------
DB = ["15", "12", "9", "6", "0", "-6", "-12", "-18", "-24"]
ecrire("vu_scale.svg", SVG.format(w=18, h=98, c="".join(
    f'<text x="9" y="{4 + i * 92 / (len(DB) - 1) + 2.5:.1f}" text-anchor="middle" font-family="Segoe UI, Arial" '
    f'font-size="6.5" fill="#9a9a9a">{t}</text>' for i, t in enumerate(DB))))
print("images ok")
