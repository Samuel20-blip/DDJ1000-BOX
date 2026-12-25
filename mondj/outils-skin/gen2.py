# DDJ-1000BOX : skin facon djay Pro (maquette validee le 2026-12-05).
# Genere res/skins/MonDJ/skin.xml, style.qss et les images de platine.
# Usage : python gen2.py  (depuis mondj/outils-skin)
import os
import sys

sys.path.insert(0, os.path.dirname(os.path.abspath(__file__)))
from bulles import FX, bulle, poser  # noqa: E402  bulles d'aide (fr / en)

S = "skins:MonDJ/"
RACINE = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..", "res", "skins", "MonDJ")
CENTRE = 372                               # largeur du centre (infos, mixeur, crossfader)
COUL = {1: "#8b6cf6", 2: "#22c3b5", 3: "#ff7a5c", 4: "#9bdc4a"}  # violet, turquoise, corail, vert lime
VAGUE = {1: ("#c8e8a317", "#c88b6cf6"), 2: ("#c83b82f6", "#c822c3b5")}  # translucide (alpha c8)
VAGUE[3], VAGUE[4] = VAGUE[1], VAGUE[2]


def gauche(d):
    return d in (1, 3)


# cote du DDJ affiche : 0 = deck 1 (ou 2), 1 = deck 3 (ou 4) ; suit les boutons DECK du DDJ
COTE = {1: "[Skin],mondj_cote_g", 2: "[Skin],mondj_cote_d"}


def visible_si(key, actif):
    """Connexion qui montre le groupe quand key > 0 (actif=True) ou quand key == 0 (actif=False)."""
    t = "" if actif else "<Transform><Not/></Transform>"
    return f"<Connection><ConfigKey>{key}</ConfigKey>{t}<BindProperty>visible</BindProperty></Connection>"


def selon_cote(cote, f, policy="me,me"):
    """Montre f(1)/f(3) a gauche, f(2)/f(4) a droite, selon le deck choisi sur le DDJ.
    WidgetStack : la bascule se fait d'un seul coup (pas de glitch du mixeur).
    policy "i,me" : la largeur ne depend pas du contenu (deck 1 et 3 gardent la meme largeur)."""
    return stack(COTE[cote], [(None, f(cote)), (None, f(cote + 2))], f"Cote{cote}", policy)


def esc(t):
    return t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;")


def group(layout, children, obj=None, policy=None, size=None, extra=""):
    o = f"<ObjectName>{obj}</ObjectName>" if obj else ""
    p = f"<SizePolicy>{policy}</SizePolicy>" if policy else ""
    s = f"<Size>{size}</Size>" if size else ""
    return f"<WidgetGroup>{o}<Layout>{layout}</Layout>{p}{s}<Children>{children}</Children>{extra}</WidgetGroup>"


def H(children, **k):
    return group("horizontal", children, **k)


def V(children, **k):
    return group("vertical", children, **k)


# bouton VIEW du DDJ : ce qui disparait quand la bibliotheque est agrandie
CACHER_VIEW = ("<Connection><ConfigKey>[Skin],show_maximized_library</ConfigKey>"
               "<Transform><Not/></Transform><BindProperty>visible</BindProperty></Connection>")
SP = "<WidgetGroup><SizePolicy>me,min</SizePolicy><Layout>horizontal</Layout></WidgetGroup>"
SPV = "<WidgetGroup><SizePolicy>min,me</SizePolicy><Layout>vertical</Layout></WidgetGroup>"


def label(text, obj="Lbl", size=None):
    s = f"<Size>{size}</Size>" if size else ""
    return f"<Label><ObjectName>{obj}</ObjectName>{s}<Text>{esc(text)}</Text></Label>"


def button(text, key, obj="Btn", size="0me,24f", states=1, right=None):
    st = "".join(f"<State><Number>{i}</Number><Text>{esc(text)}</Text></State>" for i in range(states))
    r = (f"<Connection><ConfigKey>{right}</ConfigKey><ButtonState>RightButton</ButtonState></Connection>" if right else "")
    return (f"<PushButton><ObjectName>{obj}</ObjectName><Size>{size}</Size><NumberStates>{states}</NumberStates>{st}"
            f"<Connection><ConfigKey>{key}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>{r}</PushButton>")


def toggle(text, key, obj="Toggle", size="0me,24f"):
    return button(text, key, obj, size, states=2)


def knob(key, size="30f,30f", obj="Knob", unipolar="false", color="#e9eaee"):
    rayon = int(size.split("f")[0]) // 2 - 2
    return (f"<KnobComposed><ObjectName>{obj}</ObjectName><Size>{size}</Size>"
            f"<Knob>{S}img/knob_ind.svg</Knob><BackPath>{S}img/knob_bg.svg</BackPath>"
            f"<MinAngle>-135</MinAngle><MaxAngle>135</MaxAngle><ArcRadius>{rayon}</ArcRadius>"
            f"<ArcUnipolar>{unipolar}</ArcUnipolar><ArcColor>{color}</ArcColor><ArcBgColor>#2a2b30</ArcBgColor>"
            "<ArcThickness>2.5</ArcThickness><ArcBgThickness>2.5</ArcBgThickness>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></KnobComposed>")


def knob_lbl(text, key, color="#e9eaee", unipolar="false", obj="KnobLbl"):
    return V(H(SP + knob(key, size="24f,24f", color=color, unipolar=unipolar) + SP, policy="me,min") + label(text, obj, "0me,10f"),
             obj="KnobBox", size="52f,33f")


def vu(key, size="6f,0me", obj="Vu"):
    return (f"<VuMeter><ObjectName>{obj}</ObjectName><Size>{size}</Size><PathVu>{S}img/vu_fg.svg</PathVu>"
            f"<PathBack>{S}img/vu_back.svg</PathBack><Horizontal>false</Horizontal>"
            "<PeakHoldSize>5</PeakHoldSize><PeakHoldTime>500</PeakHoldTime><PeakFallTime>50</PeakFallTime><PeakFallStep>2</PeakFallStep>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></VuMeter>")


def slider(key, horizontal=False, size="30f,0me"):
    hv = "true" if horizontal else "false"
    h = "fader_h" if horizontal else "fader"
    return (f"<SliderComposed><Size>{size}</Size><Slider scalemode=\"STRETCH\">{S}img/{h}_bg.svg</Slider>"
            f"<Handle>{S}img/{h}_handle.svg</Handle><Horizontal>{hv}</Horizontal>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></SliderComposed>")


def stack(key, pages, obj="Stack", policy="me,min"):
    kids = "".join(f'<WidgetGroup trigger="{t}"><Layout>vertical</Layout><SizePolicy>me,me</SizePolicy><Children>{c}</Children></WidgetGroup>'
                   if t else f'<WidgetGroup><Layout>vertical</Layout><SizePolicy>me,me</SizePolicy><Children>{c}</Children></WidgetGroup>'
                   for t, c in pages)
    return f'<WidgetStack currentpage="{key}"><ObjectName>{obj}</ObjectName><SizePolicy>{policy}</SizePolicy><Children>{kids}</Children></WidgetStack>'


# ------------------------------------------------------------------ barre du haut
def topbar():
    cpu = (V(H(label("CPU", "CpuLbl", "30f,14f") +
               "<VuMeter><ObjectName>Cpu</ObjectName><Size>90f,8f</Size>"
               f"<PathBack>{S}img/cpu_bg.svg</PathBack><PathVu>{S}img/cpu_fg.svg</PathVu><Horizontal>true</Horizontal>"
               "<PeakHoldSize>4</PeakHoldSize><PeakHoldTime>1500</PeakHoldTime><PeakFallTime>80</PeakFallTime><PeakFallStep>1</PeakFallStep>"
               "<Connection><ConfigKey>[App],audio_latency_usage</ConfigKey></Connection></VuMeter>",
               policy="min,min"), obj="CpuBox", policy="min,min",
             extra="<Connection><ConfigKey>[App],audio_latency_overload</ConfigKey><BindProperty>highlight</BindProperty></Connection>"))
    def zb(t, k, tip):
        return (f"<PushButton><ObjectName>ZoomBtn</ObjectName><Size>30f,24f</Size><NumberStates>1</NumberStates>"
                f"<State><Number>0</Number><Text>{t}</Text></State>"
                f"<Connection><ConfigKey>[Channel1],{k}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>"
                f"<Connection><ConfigKey>[Channel2],{k}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>"
                f"<Connection><ConfigKey>[Channel3],{k}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>"
                f"<Connection><ConfigKey>[Channel4],{k}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection></PushButton>")
    zoom = H(label("ZOOM", "ZoomLbl", "44f,24f") + zb("\u2212", "waveform_zoom_up", "waveform_zoom_up")
             + zb("+", "waveform_zoom_down", "waveform_zoom_down") + zb("\u21ba", "waveform_zoom_set_default", "waveform_zoom_set_default"),
             obj="ZoomBox", size="220f,0me")
    vue = (f"<PushButton><ObjectName>ViewBtn</ObjectName><Size>80f,24f</Size><LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>2</NumberStates>"
           "<State><Number>0</Number><Text>2 DECKS</Text></State><State><Number>1</Number><Text>4 DECKS</Text></State>"
           "<Connection><ConfigKey>[Skin],mondj_4decks</ConfigKey><ButtonState>LeftButton</ButtonState></Connection></PushButton>")
    vue = V(SPV + vue + SPV, policy="min,me")
    # (24 dec. 15 h 45) « ? » a droite du CPU : bulles d'aide. Pas de case ; gris, blanc quand c'est actif
    aide = toggle("?", "[Skin],mondj_aide", "HelpBtn", "18f,24f").replace(
        "<NumberStates>", "<LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>", 1)
    # le vide a gauche equilibre le REC a droite : le titre reste au centre
    return H(label("", "Gap", "14f,0me") + zoom + label("", "Gap", "10f,0me") + vue + label("", "Gap", "312f,0me") + SP
             + label("DDJ-1000BOX", "AppTitle", "170f,0me")
             + label("PRO", "AppPro", "64f,0me") + SP
             + H(SP + V(SPV + "<MondjRec><ObjectName>Rec</ObjectName><Group>[Recording]</Group><Size>240f,24f</Size></MondjRec>" + SPV, policy="min,me")
                 + label("", "Gap", "22f,0me") + V(SPV + "<MondjLimit><ObjectName>Limit</ObjectName><Group>[Main]</Group><Size>78f,24f</Size></MondjLimit>" + SPV, policy="min,me")
                 + label("", "Gap", "12f,0me") + cpu, size="612f,0me") + V(SPV + aide + SPV, policy="min,me") + label("", "Gap", "6f,0me"),
             obj="TopBar", size="0me,34f")


# ------------------------------------------------------------------ grandes waveforms
def waveform(d, haut="48me", bande="13f"):
    a, b = VAGUE[d]
    return (f"<Visual><ObjectName>Wave{d}</ObjectName><Size>0me,{haut}</Size><Channel>{d}</Channel>"
            "<BgColor>#0b0b0e</BgColor><SignalColor>#ffffff</SignalColor>"
            "<SignalHighColor>#ffffff</SignalHighColor><SignalMidColor>#ffffff</SignalMidColor><SignalLowColor>#ffffff</SignalLowColor>"
            "<SignalRGBHighColor>#ffffff</SignalRGBHighColor><SignalRGBMidColor>#ffffff</SignalRGBMidColor><SignalRGBLowColor>#ffffff</SignalRGBLowColor>"
            "<BeatColor>#40ffffff</BeatColor><AxesColor>#00000000</AxesColor>"
            "<PlayPosColor>#ffffff</PlayPosColor><EndOfTrackColor>#ff3b3b</EndOfTrackColor>"
            "<DefaultMark><Align>top|left</Align><Color>#e8a317</Color><TextColor>#0b0b0e</TextColor><Text> %1 </Text></DefaultMark>"
            "<Mark><Control>cue_point</Control><Text>CUE</Text><Align>top|left</Align><Color>#ffffff</Color><TextColor>#0b0b0e</TextColor></Mark>"
            "<MarkRange><StartControl>loop_start_position</StartControl><EndControl>loop_end_position</EndControl>"
            "<EnabledControl>loop_enabled</EnabledControl><Color>#33d14a</Color><Opacity>0.35</Opacity>"
            "<DisabledColor>#ffffff</DisabledColor><DisabledOpacity>0.15</DisabledOpacity></MarkRange></Visual>"
            f"<SectionScroll><ObjectName>SectionScroll</ObjectName><Size>0me,{bande}</Size><Channel>{d}</Channel></SectionScroll>")


def waveforms():
    deux = V(selon_cote(1, waveform) + selon_cote(2, waveform), obj="Waves2", policy="me,me",
             extra=visible_si("[Skin],mondj_4decks", False))
    # 4 bandes de meme hauteur (Ignored vertical : la hauteur ne depend pas du contenu)
    quatre = V("".join(waveform(d, "31f", "9f") for d in (3, 1, 2, 4)), obj="Waves4", policy="me,me",
               extra=visible_si("[Skin],mondj_4decks", True))
    return V(deux + quatre, obj="Waveforms", size="0me,122me", extra=CACHER_VIEW)


# ------------------------------------------------------------------ infos + vue d'ensemble
def overview(d):
    a, b = VAGUE[d]
    return (f"<Overview><ObjectName>Overview</ObjectName><Size>0me,24f</Size><Channel>{d}</Channel>"
            "<BgColor>#0b0b0e</BgColor><SignalColor>#ffffff</SignalColor><PlayPosColor>#ffffff</PlayPosColor>"
            "<SignalHighColor>#ffffff</SignalHighColor><SignalMidColor>#ffffff</SignalMidColor><SignalLowColor>#ffffff</SignalLowColor>"
            "<SignalRGBHighColor>#ffffff</SignalRGBHighColor><SignalRGBMidColor>#ffffff</SignalRGBMidColor><SignalRGBLowColor>#ffffff</SignalRGBLowColor>"
            "<EndOfTrackColor>#ff3b3b</EndOfTrackColor><PlayedOverlayColor>#00000000</PlayedOverlayColor>"
            "<Mark><Control>cue_point</Control><Text>C</Text><Align>top|left</Align><Color>#ffffff</Color><TextColor>#0b0b0e</TextColor></Mark>"
            f"<Connection><ConfigKey>[Channel{d}],playposition</ConfigKey></Connection></Overview>")


def grille(d):
    ch = f"[Channel{d}]"
    b = lambda t, k, o="Grid": button(t, f"{ch},{k}", o, "0me,24f")
    return H(label("GRID", "GridLbl", "50f,24f") + b("\u25c0 beat", "beats_translate_earlier") + b("beat \u25b6", "beats_translate_later")
             + b("BPM \u2212", "beats_adjust_slower") + b("BPM +", "beats_adjust_faster")
             + b("Beat here", "beats_translate_curpos") + toggle("Lock", f"{ch},bpm_lock", "Grid", "0me,24f"),
             obj="GridEditor", policy="me,min",
             extra="<Connection><ConfigKey>[Skin],mondj_grille</ConfigKey><BindProperty>visible</BindProperty></Connection>")


def deck_info(d):
    ch = f"[Channel{d}]"
    titre = V(f"<TrackProperty><ObjectName>Title</ObjectName><Size>0me,20f</Size><Property>title</Property><Elide>right</Elide><Channel>{d}</Channel></TrackProperty>"
              + H(f"<TrackProperty><ObjectName>Artist</ObjectName><Size>0me,18f</Size><Property>artist</Property><Elide>right</Elide><Channel>{d}</Channel></TrackProperty>"
                  + f"<Number><ObjectName>BpmSmall</ObjectName><Size>56f,18f</Size><NumberOfDigits>1</NumberOfDigits><Connection><ConfigKey>{ch},bpm</ConfigKey></Connection></Number>"
                  + label("BPM", "Unit", "40f,18f"), policy="me,min"),
              obj="TitleBox", policy="me,min")
    temps = V(f"<NumberPos><ObjectName>Remain</ObjectName><Size>130f,20f</Size><Channel>{d}</Channel><Connection><ConfigKey>{ch},playposition</ConfigKey></Connection></NumberPos>"
              + f"<TrackProperty><ObjectName>Duration</ObjectName><Size>130f,16f</Size><Property>durationTextSeconds</Property><Channel>{d}</Channel></TrackProperty>",
              obj="TimeBox", policy="min,min")
    cle = V(f"<Key><ObjectName>KeyBig</ObjectName><Size>64f,20f</Size><Connection><ConfigKey>{ch},key</ConfigKey></Connection></Key>"
            + H(button("‹", f"{ch},pitch_down", "KeyArrow", "16f,16f") + label("KEY", "KeyTag", "32f,16f")
                + button("›", f"{ch},pitch_up", "KeyArrow", "16f,16f"), policy="min,min"),
            obj="KeyBox", policy="min,min")
    art = (label(str(d), f"DeckNum{d}", "16f,42f")
           + f"<CoverArt><ObjectName>Art</ObjectName><Size>42f,42f</Size><Channel>{d}</Channel></CoverArt>")
    ligne = H(art + titre + temps + cle, obj="InfoLine", policy="me,min")
    # bande des sections (remplie par l'analyse des phrases)
    sections = f"<SectionStrip><ObjectName>Sections</ObjectName><Size>0me,15f</Size><Channel>{d}</Channel></SectionStrip>"
    return V(ligne + overview(d) + sections + grille(d), obj=f"Info{d}", size="0me,0min")


# ------------------------------------------------------------------ centre : PHRASES / EFFETS
FX_NAMES = ["LOW CUT ECHO", "ECHO", "MT DELAY", "SPIRAL", "REVERB", "TRANS", "ENIGMA JET", "FLANGER",
            "PHASER", "PITCH", "SLIP ROLL", "ROLL", "MOBIUS SAW", "MOBIUS TRI"]
FX_CH = ["CH1", "CH2", "CH3", "CH4", "MASTER", "MIC", "SAMPLER"]
BEATS = ["1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16", "32"]
# PITCH : pourcentage comme Virtual DJ (-100 % ... 0 ... +100 %, pas de 5)
BEATS += [("+" if t > 0 else "") + str(t) + " %" for t in range(-100, 101, 5)]
# ENIGMA JET qui descend : valeurs BEAT negatives (rien d'autre ne change dans la skin)
BEATS += ["\u2212" + b for b in BEATS[:11]]
COLORFX = ["—", "DUB ECHO", "PITCH", "VOCAL", "FILTER"]


def centre():
    onglets = H(SP + button("PHRASES", "[Skin],mondj_centre_0", "TabL", "66f,17f") + label("", "Gap", "12f,10f") +
                button("EFFECTS", "[Skin],mondj_centre_1", "TabR", "66f,17f") + SP, policy="me,min")
    phrases = H(V(label("DECK A", "FxTitle", "0me,13f")
                  + f"<PhraseCounter><ObjectName>PhraseA</ObjectName><SizePolicy>me,me</SizePolicy><Channel>1</Channel></PhraseCounter>",
                  obj="FxCard", policy="me,me")
                + V(label("DECK B", "FxTitle", "0me,13f")
                    + f"<PhraseCounter><ObjectName>PhraseB</ObjectName><SizePolicy>me,me</SizePolicy><Channel>2</Channel></PhraseCounter>",
                    obj="FxCard", policy="me,me"),
                obj="Phrases", policy="me,me")
    nom = stack("[Skin],ddj_fx_pos", [(None, label(n, "FxName", "0me,18f")) for n in FX_NAMES], "FxStack", "me,min")
    beat = stack("[Skin],ddj_fx_beat", [(None, label(n, "FxBeat", "56f,18f")) for n in BEATS], "FxStack", "min,min")
    canal = stack("[Skin],ddj_fx_ch", [(None, label("CH : " + n, "FxSmall", "0me,12f")) for n in FX_CH], "FxStack", "me,min")
    on = stack("[Skin],ddj_fx_on", [(None, label("OFF", "FxOff", "30f,13f")), (None, label("ON", "FxOn", "30f,13f"))], "FxStack", "min,min")
    # PITCH : monte et descend (±) ou monte seulement (+), comme Virtual DJ
    ptog = button("PITCH ±", "[Skin],mondj_pitch_haut", "FxMode", "48f,13f", states=2).replace(
        "<State><Number>1</Number><Text>PITCH ±</Text></State>", "<State><Number>1</Number><Text>PITCH +</Text></State>")
    # BPM sur lequel joue l'effet (comme l'ecran Beat FX de Virtual DJ)
    bpmfx = ("<Number><ObjectName>FxBpm</ObjectName><Size>44f,12f</Size><NumberOfDigits>1</NumberOfDigits>"
             "<Connection><ConfigKey>[Skin],mondj_fx_bpm</ConfigKey></Connection></Number>"
             + label("BPM", "FxSmall", "24f,12f"))
    beatfx = V(H(label("BEAT FX", "FxTitle", "0me,13f") + ptog + on, policy="me,min") + H(nom + beat, policy="me,min")
               + H(canal + bpmfx, policy="me,min"),
               obj="FxCard", policy="me,me", extra=bulle("beatfx"))
    cfx = stack("[Skin],ddj_colorfx", [(None, label(n, "FxName", "0me,18f")) for n in COLORFX], "FxStack", "me,min")
    colorfx = V(label("COLOR FX", "FxTitle", "0me,13f") + cfx + label("", "Gap", "0me,12f"),
                obj="FxCard", policy="me,me", extra=bulle("colorfx"))
    effets = H(beatfx + colorfx, obj="Effets", policy="me,me")
    pages = stack("[Skin],mondj_centre", [("[Skin],mondj_centre_0", phrases), ("[Skin],mondj_centre_1", effets)], "CentreStack", "me,me")
    return V(onglets + pages, obj="Centre", size=f"{CENTRE}f,0me")


# ------------------------------------------------------------------ pads (synchronises avec le DDJ)
PAD_LBL = {
    "padfx1": ["ECHO", "REVERB", "FLANGER", "ECHO OUT", "ROLL 1/16", "ROLL 1/8", "ROLL 1/4", "ROLL 1/2"],
    "padfx2": ["BRAKE", "SPINBACK", "REVERSE", "ROLL 3/4", "PHASER", "VINYL BRAKE", "TREMOLO", "FILTER LFO"],
    "keyboard": ["+4", "+5", "+6", "+7", "0", "+1", "+2", "+3"],
    "keyshift": ["+4", "+5", "+6", "+7", "0", "+1", "+2", "+3"],
}
MODES = [("HOT CUE", "hotcue"), ("PAD FX1", "padfx1"), ("BEAT JUMP", "beatjump"), ("STEMS", "stems"),
         ("KEYBOARD", "keyboard"), ("PAD FX2", "padfx2"), ("BEAT LOOP", "beatloop"), ("KEY SHIFT", "keyshift")]


def pads(d):
    ch = f"[Channel{d}]"

    def case(i, cell):
        # (21 dec. soir) taille FIXE identique pour toutes les cases, sur toutes les pages
        return (f"<WidgetGroup><ObjectName>PadCell</ObjectName><Layout>vertical</Layout><Size>69f,60f</Size>"
                f"<Children><WidgetGroup><ObjectName>PadRing</ObjectName><Layout>vertical</Layout><SizePolicy>me,me</SizePolicy>"
                f"<Children>{cell}</Children></WidgetGroup></Children><Connection><ConfigKey>[Skin],ddj_pad_{d}_{i + 1}</ConfigKey>"
                f"<BindProperty>highlight</BindProperty></Connection></WidgetGroup>")

    def grid(cells):
        # pads compacts (52 px de haut) avec de l'espace autour et entre eux
        cells = [case(i, c) for i, c in enumerate(cells)]
        return V(SPV + H(SP + "".join(cells[:4]) + SP, obj="PadRow", size="0me,60f")
                 + label("", "Gap", "0me,9f")
                 + H(SP + "".join(cells[4:]) + SP, obj="PadRow", size="0me,60f") + SPV,
                 obj="PadGrid", policy="me,e")
    pages = []
    # HOT CUE : 2 pages (cues 1-8 et 9-16), page choisie par le logiciel ([Skin],ddj_hcpage_d)
    hc_pages = []
    for debut in (1, 9):
        hc = [f"<CuePad><ObjectName>CuePad</ObjectName><Size>0e,0e</Size><Channel>{d}</Channel><Index>{i}</Index></CuePad>"
              for i in range(debut, debut + 8)]
        hc_pages.append((None, grid(hc)))
    pages.append(stack(f"[Skin],ddj_hcpage_{d}", hc_pages, "JumpStack", "me,e"))

    def reglable(i, titre, cle, valeurs):
        st = "".join(f"<State><Number>{k}</Number><Text>{titre}\n{v}</Text></State>" for k, v in enumerate(valeurs))
        return (f"<PushButton><ObjectName>PadReg{i}</ObjectName><Size>0e,0e</Size><NumberStates>{len(valeurs)}</NumberStates>{st}"
                f"<Connection><ConfigKey>[Skin],{cle}_r</ConfigKey><ButtonState>LeftButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                f"<Connection><ConfigKey>[Skin],{cle}_r</ConfigKey><ButtonState>RightButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                f"<Connection><ConfigKey>[Skin],{cle}</ConfigKey><ConnectValueFromWidget>false</ConnectValueFromWidget></Connection></PushButton>")
    # PAD FX (21 dec. soir) : le nom de chaque effet est remonte (tous sur la meme ligne) ;
    # dessous, une mini barre < valeur > pour les pads reglables (bulle « Length »)
    # clic sur un pad de la skin = le meme pad du DDJ (le mapping ecoute [Skin],mondj_clic_<deck>_<pad>)
    def clic(i):
        return f"<Connection><ConfigKey>[Skin],mondj_clic_{d}_{i + 1}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>"

    def fxcase(nom, obj, i, reg=None):
        if reg:
            cle, valeurs = reg
            barre = H(f"<PushButton><ObjectName>PadArr</ObjectName><Size>10f,12f</Size><NumberStates>1</NumberStates>"
                      f"<State><Number>0</Number><Text>‹</Text></State><Connection><ConfigKey>[Skin],{cle}_moins</ConfigKey>"
                      f"<ButtonState>LeftButton</ButtonState></Connection></PushButton>"
                      + stack(f"[Skin],{cle}", [(None, label(v, "PadVal", "0e,12f")) for v in valeurs], "PadValStack", "e,min")
                      + f"<PushButton><ObjectName>PadArr</ObjectName><Size>10f,12f</Size><NumberStates>1</NumberStates>"
                      f"<State><Number>0</Number><Text>›</Text></State><Connection><ConfigKey>[Skin],{cle}_plus</ConfigKey>"
                      f"<ButtonState>LeftButton</ButtonState></Connection></PushButton>",
                      obj="PadBar", size="0e,12f")
        else:
            # meme structure (et meme largeur minimale) que la barre des pads reglables
            barre = H(label("", "PadBarVide", "10f,12f") + label("", "PadBarVide", "0e,12f") + label("", "PadBarVide", "10f,12f"),
                      obj="PadBar", size="0e,12f")
        # la case elle-meme reste « me » (min-width egale pour toutes, dans le QSS) ; seul son
        # contenu ignore sa largeur : les 4 cases d'une rangee ont donc la meme largeur
        touche = (f"<PushButton><ObjectName>{obj}</ObjectName><Size>0e,0e</Size><LeftClickIsPushButton>true</LeftClickIsPushButton><NumberStates>1</NumberStates>"
                  f"<State><Number>0</Number><Text>{nom}</Text></State>{clic(i)}</PushButton>")
        return V(touche + barre + label("", "PadBas", "0e,3f"), obj="PadFxBox", policy="e,e", extra=bulle(FX.get(nom, "fx_roll")))
    REG = {"ECHO": ("mondj_echo", ["1/4", "1/2", "3/4", "1"]),
           "ECHO OUT": ("mondj_echoout", ["2", "4", "8"]),
           "SPINBACK": ("mondj_spin", ["2", "4", "8"]),
           "VINYL BRAKE": ("mondj_vinyl_len", ["1", "2", "4", "8"]),
           "FILTER LFO": ("mondj_lfo", ["1/2", "1", "2", "4"]),
           # (21 dec. 23 h 15) selecteurs de temps, comme les Beat FX
           "REVERB": ("mondj_reverb", ["2", "4", "8"]),
           "FLANGER": ("mondj_flanger", ["1", "2", "4", "8", "16"]),
           "PHASER": ("mondj_phaser", ["1/4", "1/2", "1", "2", "4"])}
    fx1 = [fxcase(t, f"PadFx{i + 1}", i, REG.get(t)) for i, t in enumerate(PAD_LBL["padfx1"])]
    pages.append(grid(fx1))
    pages_saut = []
    for echelle in (1, 4, 16):
        bj = []
        for i, base in enumerate([1, 1, 2, 2, 4, 4, 8, 8]):
            n = base * echelle
            direction = "backward" if i % 2 == 0 else "forward"
            sign = "-" if i % 2 == 0 else "+"
            bj.append(button(f"{sign}{n}", f"{ch},beatjump_{n}_{direction}", f"JumpP{(1, 4, 16).index(echelle) + 1}C{i // 2 + 1}", "0e,0e"))
        pages_saut.append((None, grid(bj)))
    pages.append(stack(f"[Skin],ddj_jump_{d}", pages_saut, "JumpStack", "me,e"))
    st = []
    for s, name in enumerate(["DRUMS", "BASS", "OTHER", "VOCALS"], 1):
        st.append(toggle(name, f"[Channel{d}_Stem{s}],mute", f"Stem{s}", "0e,0e"))
    # (25 dec.) bas : ce stem recoit BEAT FX et PAD FX (plus de potards de volume)
    st += [toggle(f"FX\n{name}", f"[Channel{d}_Stem{s}],mondj_fx", f"StemFx{s}", "0e,0e")
           for s, name in enumerate(["DRUMS", "BASS", "OTHER", "VOCALS"], 1)]
    pages.append(grid(st))
    pages.append(grid([label(t, "PadKey", "0e,0e") for t in PAD_LBL["keyboard"]]))
    pages.append(grid([fxcase(t, f"Pad{i + 1}", i, REG.get(t)) for i, t in enumerate(PAD_LBL["padfx2"])]))
    def boucle(n):
        t = str(n).replace("0.25", "1/4").replace("0.5", "1/2")
        return (f"<PushButton><ObjectName>Loop</ObjectName><Size>0e,0e</Size><NumberStates>2</NumberStates>"
                f"<State><Number>0</Number><Text>{t}</Text></State><State><Number>1</Number><Text>{t}</Text></State>"
                f"<Connection><ConfigKey>{ch},beatloop_{n}_toggle</ConfigKey><ButtonState>LeftButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                f"<Connection><ConfigKey>{ch},beatloop_{n}_enabled</ConfigKey><ConnectValueFromWidget>false</ConnectValueFromWidget></Connection></PushButton>")
    bl = [boucle(n) for n in ["0.25", "0.5", "1", "2", "4", "8", "16", "32"]]
    pages.append(grid(bl))
    ks = [(f"<PushButton><ObjectName>KeySh</ObjectName><Size>0e,0e</Size><LeftClickIsPushButton>true</LeftClickIsPushButton><NumberStates>2</NumberStates>"
           f"<State><Number>0</Number><Text>{t}</Text></State><State><Number>1</Number><Text>{t}</Text></State>"
           f"<Connection><ConfigKey>[Skin],mondj_ks_{d}_{i + 1}</ConfigKey><ConnectValueFromWidget>false</ConnectValueFromWidget></Connection>"
           + clic(i).replace("</Connection>", "<ConnectValueToWidget>false</ConnectValueToWidget></Connection>") + "</PushButton>")
          for i, t in enumerate(PAD_LBL["keyshift"])]
    pages.append(grid(ks))
    # page SECTIONS (SHIFT + HOT CUE) : les 8 pads sautent aux sections de la chanson
    sec = [f"<SectionPad><ObjectName>SecPad</ObjectName><Size>0e,0e</Size><Channel>{d}</Channel><Index>{i}</Index></SectionPad>"
           for i in range(8)]
    pages.append(grid(sec))
    modes = MODES + [("SECTIONS", "sections")]
    pile = stack(f"[Skin],ddj_pads_{d}", [(f"[Skin],ddj_pads_{d}_{k}", p) for (_, k), p in zip(modes, pages)], "PadStack", "me,e")
    # (25 dec.) le nom de la page est un bouton : il ouvre la liste des pages (et le DDJ suit)
    nom = (label("", "Gap", "6f,20f") + f"<MondjPadMenu><ObjectName>EditBtn</ObjectName><Size>96f,20f</Size><Channel>{d}</Channel></MondjPadMenu>" + SP)
    edit = f"<MondjEditMenu><ObjectName>EditBtn</ObjectName><Size>78f,20f</Size><Channel>{d}</Channel></MondjEditMenu>"
    # page SECTIONS : attente du saut avec QUANTIZE (1/4/16/32 temps) ; aussi PARAMETER < > du DDJ
    qbtn = (f"<PushButton><ObjectName>QuantBtn</ObjectName><Size>78f,20f</Size><LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>4</NumberStates>"
            + "".join(f"<State><Number>{i}</Number><Text>JUMP : {t} B</Text></State>" for i, t in enumerate(["1", "4", "16", "32"]))
            + f"<Connection><ConfigKey>{ch},mondj_section_q</ConfigKey><ButtonState>LeftButton</ButtonState></Connection></PushButton>")
    mode_btn = (f"<PushButton><ObjectName>PadModeBtn</ObjectName><Size>78f,20f</Size><NumberStates>2</NumberStates>"
                "<State><Number>0</Number><Text>TRIGGER</Text></State><State><Number>1</Number><Text>TOGGLE</Text></State>"
                f"<Connection><ConfigKey>[Skin],mondj_pad_mode_{d}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection></PushButton>")
    avec_mode = {"padfx1", "padfx2", "stems"}

    def pager(quoi, valeurs):
        cle = f"ddj_{quoi}page_{d}"
        val = f"ddj_hcpage_{d}" if quoi == "hc" else f"ddj_jump_{d}"
        fl = lambda t, s: (f"<PushButton><ObjectName>PageArr</ObjectName><Size>16f,20f</Size><NumberStates>1</NumberStates>"
                           f"<State><Number>0</Number><Text>{t}</Text></State><Connection><ConfigKey>[Skin],{cle}_{s}</ConfigKey>"
                           f"<ButtonState>LeftButton</ButtonState></Connection></PushButton>")
        return H(fl("‹", "moins") + stack(f"[Skin],{val}", [(None, label(v, "PageVal", "34f,20f")) for v in valeurs], "PageStack", "min,min")
                 + fl("›", "plus"), obj="Pager", size="66f,20f")
    special = {"hotcue": pager("hc", ["1/2", "2/2"]), "beatjump": pager("jump", ["1/3", "2/3", "3/3"])}
    quant = stack(f"[Skin],ddj_pads_{d}",
                  [(None, special[k] if k in special else (mode_btn if k in avec_mode else label("", "Gap", "1f,20f"))) for _, k in MODES]
                  + [(None, qbtn)],
                  "QuantStack", "min,min")
    titre = H(nom + quant + label("", "Gap", "6f,20f") + edit + label("", "Gap", "8f,20f"), obj="PadHead", size="0me,26f")
    return V(titre + pile, obj="PadBox", size="312f,0me")


def tempo(d):
    ch = f"[Channel{d}]"
    # tout centre sur le meme axe : BPM, +x %, plage, fader et KEY LOCK
    def centre(w, pol="me,min"):
        return H(SP + w + SP, policy=pol)
    return V(label("", "Gap", "0me,6f")
             + centre(f"<Number><ObjectName>BpmBig</ObjectName><Size>70f,20f</Size><NumberOfDigits>1</NumberOfDigits><Connection><ConfigKey>{ch},bpm</ConfigKey></Connection></Number>")
             + centre(f"<TempoInfo><ObjectName>TempoInfo</ObjectName><Size>70f,24f</Size><Channel>{d}</Channel></TempoInfo>")
             + centre(slider(f"{ch},rate", size="24f,0e"), "me,e")
             + centre(toggle("KEY LOCK", f"{ch},keylock", "Small", "70f,17f")),
             obj="TempoBox", size="72f,0me")


def platine(d):
    ch = f"[Channel{d}]"
    jog = f"<MondjPlatter><ObjectName>Platter</ObjectName><Size>154f,154f</Size><Channel>{d}</Channel></MondjPlatter>"
    # SYNC discret tout pres de la jog : vers 5 h a gauche, vers 7 h a droite (gris ; blanc quand il est actif)
    sync = toggle("SYNC", f"{ch},sync_enabled", "SyncText", "62f,16f").replace(
        "<NumberStates>", "<LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>", 1)
    # QUANTIZE a l'oppose du SYNC (vers 7 h a gauche, vers 5 h a droite), meme style
    quant = toggle("QUANTIZE", f"{ch},quantize", "SyncText", "62f,16f").replace(
        "<NumberStates>", "<LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>", 1)
    gap = label("", "Gap", "4f,10f")
    # (21 dec. 22 h 52) QUANTIZE et SYNC de meme largeur, texte centre : leurs centres sont a
    # 45 px de part et d'autre du centre de la jog (7 h / 5 h), en miroir
    milieu = label("", "Gap", "28f,10f")
    bas = H(SP + quant + milieu + sync + SP, policy="me,min") if gauche(d) else \
        H(SP + sync + milieu + quant + SP, policy="me,min")
    # VINYL (mode vinyle de la jog, SHIFT + SLIP sur le DDJ) : vers 2 h a gauche, vers 10 h
    # a droite (miroir, comme SYNC / QUANTIZE) ; blanc quand il est actif
    vinyl = toggle("VINYL", f"[Skin],mondj_vinyl_{d}", "SyncText", "50f,16f").replace(
        "<NumberStates>", "<LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>", 1)
    # MASTER (24 dec.) : deck de reference, en face de VINYL (vers 10 h a gauche, 2 h a droite)
    master = toggle("MASTER", f"[Skin],mondj_master_{d}", "SyncText", "50f,16f").replace(
        "<NumberStates>", "<LeftClickIsToggle>true</LeftClickIsToggle><NumberStates>", 1)
    haut = H(gap + master + SP + vinyl + gap, policy="me,min") if gauche(d) else \
        H(gap + vinyl + SP + master + gap, policy="me,min")
    return V(haut + H(SP + jog + SP, policy="me,min") + bas + SPV, obj="PlatterBox", size="156f,0me")


def deck(d):
    # (21 dec. 22 h 45) symetrie : colonnes de largeur fixe ; le vide entre les pads et la jog
    # compense le vide de chaque cote du fader dans sa colonne, pour que l'espace fader -> pads
    # soit le meme que pads -> jog, en miroir sur les deux decks
    ecart = label("", "Gap", "23f,10f")
    corps = tempo(d) + SP + pads(d) + SP + ecart + platine(d)
    if not gauche(d):
        corps = platine(d) + ecart + SP + pads(d) + SP + tempo(d)
    return H(corps, obj=f"Deck{d}", policy="me,me")


# ------------------------------------------------------------------ mixeur (anglais)
def egaliseur(d):
    """GAIN, HIGH, MID, LOW, COLOR FX du deck d (colonne pres du vu-metre master)."""
    ch = f"[Channel{d}]"
    eq = f"[EqualizerRack1_[Channel{d}]_Effect1]"
    knobs = (knob_lbl("GAIN", f"{ch},pregain") + knob_lbl("HIGH", f"{eq},parameter3") + knob_lbl("MID", f"{eq},parameter2")
             + knob_lbl("LOW", f"{eq},parameter1")
             + knob_lbl("COLOR FX", f"[QuickEffectRack1_[Channel{d}]],super1", color="#e8a317", obj="KnobLblFx"))
    return V(knobs, obj="KnobCol", size="54f,0me")


def voie(d):
    """Fader d'une voie avec son numero en haut, son vu-metre et son CUE en bas."""
    ch = f"[Channel{d}]"
    vu_ = vu(f"{ch},vu_meter", "6f,0e")
    fader = slider(f"{ch},volume", size="26f,0e")
    # fader centre au-dessus de son CUE : vu-metre d'un cote, espace de meme largeur de l'autre
    vide = label("", "Gap", "6f,10f")
    corps = vu_ + SP + fader + SP + vide if gauche(d) else vide + SP + fader + SP + vu_
    return V(label(str(d), f"ChanNum{d}", "0me,12f")
             + H(corps, policy="me,e")
             + H(SP + toggle("CUE", f"{ch},pfl", "Pfl", "38f,20f") + SP, policy="me,min"),
             obj="FaderCol", size="42f,0me")


def mixer():
    # ordre des faders comme sur le DDJ : 3, 1 | egaliseurs | MASTER | egaliseurs | 2, 4
    # les egaliseurs suivent les decks choisis avec DECK 1/3 et 2/4
    master = V(label("MASTER", "KnobLbl", "30f,12f") + H(vu("[Main],vu_meter_left", "6f,0me") + vu("[Main],vu_meter_right", "6f,0me"),
               obj="MasterVu", policy="min,me"), obj="MasterBox", size="30f,0me")
    return H(SP + voie(3) + voie(1) + selon_cote(1, egaliseur) + master + selon_cote(2, egaliseur)
             + voie(2) + voie(4) + SP, obj="Mixer", size=f"{CENTRE}f,0me")


# ------------------------------------------------------------------ transport
def transport(d):
    ch = f"[Channel{d}]"
    play = toggle("▶", f"{ch},play", "Play", "64f,28f")
    # 2 etats : jaune tant que CUE est tenu (souris ou DDJ) ; la souris reste un bouton momentane
    cue = button("CUE", f"{ch},cue_default", "Cue", "64f,28f", states=2).replace(
        "<NumberStates>", "<LeftClickIsPushButton>true</LeftClickIsPushButton><NumberStates>", 1)
    pas = label("", "Gap", "5f,10f")
    taille = (f"<Number><ObjectName>LoopSize</ObjectName><Size>34f,26f</Size><NumberOfDigits>0</NumberOfDigits>"
              f"<Connection><ConfigKey>{ch},beatloop_size</ConfigKey></Connection></Number>")
    # le chiffre de la boucle passe au vert quand une boucle joue
    taille = (f"<WidgetGroup><ObjectName>LoopSizeBox</ObjectName><Layout>horizontal</Layout><Size>34f,26f</Size>"
              f"<Children>{taille}</Children><Connection><ConfigKey>{ch},loop_enabled</ConfigKey>"
              f"<BindProperty>highlight</BindProperty></Connection></WidgetGroup>")
    boucle = V(H(button("‹", f"{ch},loop_halve", "Seg", "24f,26f") + pas + taille + pas
                 + button("›", f"{ch},loop_double", "Seg", "24f,26f") + pas
                 + (f"<PushButton><ObjectName>SegLoop</ObjectName><Size>28f,26f</Size><NumberStates>2</NumberStates>"
                    "<State><Number>0</Number><Text>⟳</Text></State><State><Number>1</Number><Text>⟳</Text></State>"
                    f"<Connection><ConfigKey>{ch},beatloop_activate</ConfigKey><ButtonState>LeftButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                    f"<Connection><ConfigKey>{ch},loop_enabled</ConfigKey><ConnectValueFromWidget>false</ConnectValueFromWidget></Connection></PushButton>"), policy="min,min")
               + label("LOOP", "Tiny", "0me,11f"), policy="min,min")
    ecart = label("", "Gap", "14f,10f")
    loin = label("", "Gap", "40f,10f")
    # (21 dec. 22 h 45) memes colonnes que le deck : PLAY centre sous le fader, CUE au bord
    # des pads, et la boucle centree sous la grille de pads
    col_tempo = H(SP + play + SP, size="72f,0me")
    vide_cue = label("", "Gap", "64f,10f")
    if gauche(d):
        col_pads = H(cue + SP + boucle + SP + vide_cue, size="312f,0me")
        return H(col_tempo + SP + col_pads + SP + label("", "Gap", "179f,10f"), obj="Transport", policy="me,min")
    col_pads = H(vide_cue + SP + boucle + SP + cue, size="312f,0me")
    return H(label("", "Gap", "179f,10f") + SP + col_pads + SP + col_tempo, obj="Transport", policy="me,min")


def xfader():
    return H(SP + slider("[Master],crossfader", True, "200f,30f") + SP, obj="Xfader", size=f"{CENTRE}f,0me")


# ------------------------------------------------------------------ bibliotheque
def library():
    return ("<Splitter><ObjectName>LibSplit</ObjectName><SizePolicy>me,me</SizePolicy><SplitSizes>1,4</SplitSizes>"
            "<SplitSizesConfigKey>[Skin],mondj_lib_split</SplitSizesConfigKey><Collapsible>0,0</Collapsible><Children>"
            + V("<SearchBox></SearchBox><LibrarySidebar></LibrarySidebar>", obj="SideBox", policy="me,me")
            + "<Library><ShowButtonText>false</ShowButtonText></Library></Children></Splitter>")


# ------------------------------------------------------------------ assemblage
def skin():
    attrs = "".join(f'<attribute config_key="[Skin],{k}">0</attribute>' for k in
                    ["ddj_pads_1", "ddj_pads_2", "ddj_pads_3", "ddj_pads_4", "ddj_fx_on", "ddj_colorfx",
                     ]
                    + [f"ddj_pad_{d}_{i}" for d in (1, 2, 3, 4) for i in range(1, 9)]
                    )
    attrs += ('<attribute config_key="[Skin],ddj_fx_pos">1</attribute>'
              '<attribute config_key="[Skin],ddj_fx_ch">4</attribute>'
              '<attribute config_key="[Skin],ddj_fx_beat">5</attribute>'
              '<attribute config_key="[Skin],mondj_fx_bpm">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_spin">1</attribute>'
              + "".join(f'<attribute persist="true" config_key="[Skin],ddj_jump_{d}">0</attribute>'
                        f'<attribute config_key="[Skin],ddj_hcpage_{d}">0</attribute>'
                        + "".join(f'<attribute config_key="[Skin],ddj_{q}page_{d}_{s}">0</attribute>' for q in ("hc", "jump") for s in ("moins", "plus"))
                        + "".join(f'<attribute config_key="[Skin],mondj_ks_{d}_{i}">0</attribute>' for i in range(1, 9))
                        for d in (1, 2, 3, 4)) +
              '<attribute persist="true" config_key="[Skin],mondj_vinyl_len">2</attribute>'
              + "".join(f'<attribute config_key="[Skin],{c}_{s}">0</attribute>'
                        for c in ("mondj_echo", "mondj_echoout", "mondj_spin", "mondj_vinyl_len", "mondj_lfo",
                                  "mondj_reverb", "mondj_flanger", "mondj_phaser") for s in ("moins", "plus")) +
              # (22 dec.) deck affiche de chaque cote, garde d'une session a l'autre (comme le DDJ)
              '<attribute persist="true" config_key="[Skin],mondj_cote_g">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_cote_d">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_reverb">1</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_flanger">3</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_phaser">2</attribute>' +
              '<attribute persist="true" config_key="[Skin],mondj_lfo">1</attribute>' +
              '<attribute persist="true" config_key="[Skin],mondj_centre">1</attribute>'
              '<attribute config_key="[Skin],mondj_grille">0</attribute>'
              '<attribute config_key="[Skin],show_maximized_library">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_pitch_haut">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_echo">1</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_echoout">1</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_pad_mode_1">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_pad_mode_2">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_pad_mode_3">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_pad_mode_4">0</attribute>'
              '<attribute persist="true" config_key="[Skin],mondj_4decks">0</attribute>'
              '<attribute config_key="[Skin],mondj_echo_r">0</attribute>'
              '<attribute config_key="[Skin],mondj_echoout_r">0</attribute>')
    attrs += "".join(f'<attribute config_key="[Skin],mondj_vinyl_{d}">1</attribute>' for d in range(1, 5))
    attrs += "".join(f'<attribute config_key="[Skin],mondj_master_{d}">0</attribute>' for d in range(1, 5))
    infos = H(selon_cote(1, deck_info, "i,me") + centre() + selon_cote(2, deck_info, "i,me"), obj="InfoRow", size="0me,96f")
    # bouton VIEW du DDJ ([Skin],show_maximized_library) : on cache les decks et le transport
    # (et les waveforms) pour agrandir la bibliotheque ; seules les infos des morceaux restent
    decks = H(selon_cote(1, deck, "i,me") + mixer() + selon_cote(2, deck, "i,me"), obj="DeckRow", size="0me,192f", extra=CACHER_VIEW)
    trans = H(selon_cote(1, transport, "i,me") + xfader() + selon_cote(2, transport, "i,me"), obj="TransportRow", size="0me,46f", extra=CACHER_VIEW)
    return f"""<!DOCTYPE skin>
<skin>
  <manifest>
    <title>MonDJ</title>
    <author>DDJ-1000BOX</author>
    <version>2.0</version>
    <description>DDJ-1000BOX : disposition facon djay Pro, synchronisee avec le DDJ-1000.</description>
    <language>fr</language>
    <license>GPL</license>
    <attributes>
      <attribute config_key="[App],num_decks">4</attribute>
      <attribute config_key="[App],num_samplers">16</attribute>
      {attrs}
    </attributes>
  </manifest>
  <ObjectName>Mixxx</ObjectName>
  <Style src="skin:style.qss"/>
  <MinimumSize>1280,720</MinimumSize>
  <SizePolicy>me,me</SizePolicy>
  <Layout>vertical</Layout>
  <Children>
    {topbar()}
    {waveforms()}
    {infos}
    {decks}
    {trans}
    {V(library(), obj="LibArea", policy="me,me")}
  </Children>
</skin>
"""


def images():
    d = os.path.join(RACINE, "img")
    for n, c in COUL.items():
        open(os.path.join(d, f"platter_bg_{n}.svg"), "w").write(
            '<svg xmlns="http://www.w3.org/2000/svg" width="172" height="172" viewBox="0 0 172 172">'
            f'<circle cx="86" cy="86" r="82" fill="#0b0b0e" stroke="{c}" stroke-width="4"/>'
            f'<circle cx="86" cy="86" r="84" fill="none" stroke="{c}" stroke-opacity="0.25" stroke-width="2"/>'
            '<circle cx="86" cy="86" r="56" fill="#26272c"/></svg>')
        open(os.path.join(d, f"platter_fg_{n}.svg"), "w").write(
            '<svg xmlns="http://www.w3.org/2000/svg" width="172" height="172" viewBox="0 0 172 172">'
            f'<rect x="82" y="2" width="8" height="26" rx="3" fill="{c}"/></svg>')
    open(os.path.join(d, "cpu_bg.svg"), "w").write(
        '<svg xmlns="http://www.w3.org/2000/svg" width="90" height="8"><rect width="90" height="8" rx="2" fill="#2a2b30"/></svg>')
    open(os.path.join(d, "cpu_fg.svg"), "w").write(
        '<svg xmlns="http://www.w3.org/2000/svg" width="90" height="8"><defs><linearGradient id="g">'
        '<stop offset="0" stop-color="#33d14a"/><stop offset="0.65" stop-color="#e8d317"/><stop offset="1" stop-color="#ff4d4d"/>'
        '</linearGradient></defs><rect width="90" height="8" rx="2" fill="url(#g)"/></svg>')


QSS = """/* DDJ-1000BOX - theme facon djay Pro */
#Mixxx, WWidget, QWidget { font-family: "Segoe UI", Inter, Arial; color: #e9eaee; }
#Mixxx { background-color: #141417; }
#TopBar { background-color: #1b1c20; border-bottom: 1px solid #26272c; }
#TopBtn { font-size: 11px; border-radius: 6px; }
#Grid { font-size: 10px; border-radius: 4px; }
#GridLbl { font-size: 9px; font-weight: bold; color: #e8a317; }
#PhraseNav { background: transparent; border: none; font-size: 11px; color: #c9ccd3; }
#Logo { font-size: 13px; font-weight: bold; color: #8b8e97; padding-left: 12px; }
WMainMenuBar, QMenuBar { background-color: #141417; color: #e9eaee; font-size: 13px; }
WMainMenuBar::item, QMenuBar::item { background: transparent; color: #e9eaee; padding: 4px 10px; }
WMainMenuBar::item:selected, QMenuBar::item:selected { background-color: #2f6bff; color: #ffffff; border-radius: 4px; }
WMainMenuBar::item:disabled, QMenuBar::item:disabled { color: #8b8e97; }
QMenu { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
QMenu::item:selected { background-color: #2f6bff; }
#ZoomLbl { font-size: 10px; font-weight: 600; color: #8b8e97; qproperty-alignment: AlignCenter; }
#ZoomBtn { font-size: 14px; border-radius: 5px; margin: 0px 1px; }
#AppTitle { font-size: 18px; font-weight: bold; color: #e9eaee; qproperty-alignment: 'AlignRight|AlignVCenter'; }
#AppPro { font-size: 18px; color: #8b8e97; padding-left: 6px; qproperty-alignment: 'AlignLeft|AlignVCenter'; }
#PadHead { background-color: #141417; }
#EditBtn { font-size: 11px; }
#KnobCol, #FaderCol, #VuCol { padding-top: 4px; }
#CpuBox { padding-right: 12px; }
#CpuBox[highlight="1"] #CpuLbl { color: #ff4d4d; }
#CpuLbl { font-size: 10px; font-weight: bold; color: #8b8e97; }
#Waveforms { background-color: #0b0b0e; border-bottom: 1px solid #26272c; }
#InfoRow, #DeckRow, #TransportRow { border-bottom: 1px solid #26272c; }
#Info1, #Info2, #Info3, #Info4 { padding: 6px 10px 4px 10px; }
WLabel#DeckNum1, WLabel#DeckNum2, WLabel#DeckNum3, WLabel#DeckNum4 { font-size: 11px; font-weight: 700; qproperty-alignment: AlignCenter; }
WLabel#DeckNum1 { color: #8b6cf6; }
WLabel#DeckNum2 { color: #22c3b5; }
WLabel#DeckNum3 { color: #ff7a5c; }
WLabel#DeckNum4 { color: #9bdc4a; }
WPushButton#ViewBtn, WPushButton#ViewBtn[displayValue="0"], WPushButton#ViewBtn[displayValue="1"] {
  font-size: 10px; font-weight: 600; border: 1px solid #2f3036; border-radius: 5px; color: #e9eaee; background-color: #26272c; }
WPushButton#ViewBtn:hover { border-color: #5b5e68; }
#Title { font-size: 15px; font-weight: 600; color: #e9eaee; padding-left: 10px; }
#Artist, #Duration, #Unit, #BpmSmall { font-size: 12px; color: #a4a7b0; padding-left: 10px; }
#Unit { padding-left: 4px; }
#BpmSmall { qproperty-alignment: 'AlignRight|AlignVCenter'; }
#Remain { font-size: 15px; color: #e9eaee; qproperty-alignment: AlignRight; }
#Duration { qproperty-alignment: AlignRight; }
#KeyBox { border-left: 1px solid #2a2b30; padding-left: 8px; }
#KeyBig { font-size: 15px; color: #e9eaee; qproperty-alignment: AlignCenter; }
#KeyTag { font-size: 9px; color: #c9ccd3; border: 1px solid #3a3b42; qproperty-alignment: AlignCenter; }
#KeyArrow { background: transparent; border: none; color: #c9ccd3; font-size: 13px; }
#Centre { border-left: 1px solid #26272c; border-right: 1px solid #26272c; }
#TabL, #TabR { font-size: 9px; font-weight: bold; border: none; background-color: #2a2b30; color: #c9ccd3; }
#TabL { border-top-left-radius: 5px; border-bottom-left-radius: 5px; }
#TabR { border-top-right-radius: 5px; border-bottom-right-radius: 5px; }
#TabL[displayValue="1"], #TabR[displayValue="1"] { background-color: #e9eaee; color: #0d0d10; }
#FxCard { background-color: #1d1e23; border-radius: 6px; margin: 3px; padding: 2px 7px; }
#FxTitle { font-size: 9px; font-weight: bold; color: #8b8e97; }
#FxName { font-size: 14px; font-weight: bold; color: #e9eaee; }
#FxBeat { font-size: 14px; font-weight: bold; color: #e8a317; qproperty-alignment: AlignCenter; }
#FxSmall { font-size: 9px; color: #a4a7b0; }
#FxBpm { font-size: 9px; color: #e9eaee; qproperty-alignment: 'AlignRight|AlignVCenter'; padding-right: 3px; }
#FxOn { font-size: 9px; font-weight: bold; color: #0d0d10; background-color: #33d14a; border-radius: 3px; qproperty-alignment: AlignCenter; }
#FxOff { font-size: 9px; font-weight: bold; color: #8b8e97; background-color: #2a2b30; border-radius: 3px; qproperty-alignment: AlignCenter; }
#FxMode { font-size: 9px; font-weight: bold; color: #a4a7b0; background-color: #1d1e23; border: 1px solid #2a2b30; border-radius: 3px; margin-right: 4px; padding: 0px; }
#FxMode[displayValue="1"] { color: #e8a317; border-color: #e8a317; }
#Deck1, #Deck2, #Deck3, #Deck4 { background-color: #141417; }
#TempoBox { padding-top: 8px; }
#Sync { font-size: 13px; font-weight: bold; border-radius: 6px; border: 1px solid #3a3b42; background-color: #1f2024; }
#Sync[displayValue="1"] { background-color: #e9eaee; color: #0d0d10; }
#BpmBig { font-size: 17px; color: #e9eaee; qproperty-alignment: AlignCenter; }
#Rate { font-size: 11px; color: #a4a7b0; qproperty-alignment: AlignCenter; }
#Small { font-size: 9px; border-radius: 4px; }
WPushButton#Small, WPushButton#Small[displayValue="0"] { background-color: #1d1e23; color: #a4a7b0; border: 1px solid #2f3036; }
WPushButton#Small[displayValue="1"] { background-color: #1d1e23; color: #e8a317; border: 1px solid #e8a317; }
#PadBox { border-left: 1px solid #26272c; border-right: 1px solid #26272c; }
#PadMode { font-size: 11px; color: #a4a7b0; padding-left: 10px; }
#PadGrid { background-color: transparent; qproperty-layoutContentsMargins: rect(3 0 3 0); }
#PadRow { qproperty-layoutSpacing: 9; }
WPushButton { background-color: #26272c; border: 1px solid #2f3036; border-radius: 6px; font-size: 12px; font-weight: bold; color: #e9eaee; }
WPushButton:hover { border-color: #5b5e68; }
WPushButton[displayValue="1"] { background-color: #e9eaee; color: #0d0d10; }
WHotcueButton { font-size: 13px; font-weight: 500; border-radius: 5px; margin: 0px; background-color: #1d1e23; color: #c9ccd3; text-align: left; padding: 6px; }
#Pad1, #Pad2, #Pad3, #Pad4, #Pad5, #Pad6, #Pad7, #Pad8, #PadFx1, #PadFx2, #PadFx3, #PadFx4, #PadFx5, #PadFx6, #PadFx7, #PadFx8, #PadKey, #SecPad { border-radius: 5px; font-weight: bold; margin: 0px; qproperty-alignment: AlignCenter; }
#Pad1 { color: #ff5c5c; background-color: #1d1e23; } #Pad2 { color: #ffb03d; background-color: #1d1e23; }
#Pad3 { color: #ffe14d; background-color: #1d1e23; } #Pad4 { color: #5ee07a; background-color: #1d1e23; }
#Pad5 { color: #3ddcff; background-color: #1d1e23; } #Pad6 { color: #5c8aff; background-color: #1d1e23; }
#Pad7 { color: #b07aff; background-color: #1d1e23; } #Pad8 { color: #ff6fcf; background-color: #1d1e23; }
/* PAD FX1 : memes couleurs que les hot cues, mais decalees de 4 places (jamais la meme au meme pad) */
#PadFx1 { color: #3ddcff; background-color: #1d1e23; } #PadFx2 { color: #5c8aff; background-color: #1d1e23; }
#PadFx3 { color: #b07aff; background-color: #1d1e23; } #PadFx4 { color: #ff6fcf; background-color: #1d1e23; }
#PadFx5 { color: #ff5c5c; background-color: #1d1e23; } #PadFx6 { color: #ffb03d; background-color: #1d1e23; }
#PadFx7 { color: #ffe14d; background-color: #1d1e23; } #PadFx8 { color: #5ee07a; background-color: #1d1e23; }
WPushButton#Pad1, WPushButton#Pad1:hover, WPushButton#Pad1:pressed, WPushButton#Pad2, WPushButton#Pad2:hover, WPushButton#Pad2:pressed, WPushButton#Pad3, WPushButton#Pad3:hover, WPushButton#Pad3:pressed, WPushButton#Pad4, WPushButton#Pad4:hover, WPushButton#Pad4:pressed, WPushButton#Pad5, WPushButton#Pad5:hover, WPushButton#Pad5:pressed, WPushButton#Pad6, WPushButton#Pad6:hover, WPushButton#Pad6:pressed, WPushButton#Pad7, WPushButton#Pad7:hover, WPushButton#Pad7:pressed, WPushButton#Pad8, WPushButton#Pad8:hover, WPushButton#Pad8:pressed, WPushButton#PadFx1, WPushButton#PadFx1:hover, WPushButton#PadFx1:pressed, WPushButton#PadFx2, WPushButton#PadFx2:hover, WPushButton#PadFx2:pressed, WPushButton#PadFx3, WPushButton#PadFx3:hover, WPushButton#PadFx3:pressed, WPushButton#PadFx4, WPushButton#PadFx4:hover, WPushButton#PadFx4:pressed, WPushButton#PadFx5, WPushButton#PadFx5:hover, WPushButton#PadFx5:pressed, WPushButton#PadFx6, WPushButton#PadFx6:hover, WPushButton#PadFx6:pressed, WPushButton#PadFx7, WPushButton#PadFx7:hover, WPushButton#PadFx7:pressed, WPushButton#PadFx8, WPushButton#PadFx8:hover, WPushButton#PadFx8:pressed { border: none; padding: 0px; font-size: 11px; }
#PadKey { background-color: transparent; color: #b07aff; }
#JumpP1C1, #JumpP1C2, #JumpP1C3, #JumpP1C4, #JumpP2C1, #JumpP2C2, #JumpP2C3, #JumpP2C4, #JumpP3C1, #JumpP3C2, #JumpP3C3, #JumpP3C4, #Loop, #KeySh, #Stem1, #Stem2, #Stem3, #Stem4, #StemFx1, #StemFx2, #StemFx3, #StemFx4 { border-radius: 5px; margin: 0px; border: none; background-color: transparent; }
/* BEAT JUMP : texte de la couleur des pads du DDJ (page 1 cyan/vert/bleu/violet, pages 2-3 variantes) */
WPushButton#JumpP1C1, WPushButton#JumpP1C1[displayValue="0"] { color: #3ddcff; }
WPushButton#JumpP1C2, WPushButton#JumpP1C2[displayValue="0"] { color: #5ee07a; }
WPushButton#JumpP1C3, WPushButton#JumpP1C3[displayValue="0"] { color: #5c8aff; }
WPushButton#JumpP1C4, WPushButton#JumpP1C4[displayValue="0"] { color: #b07aff; }
WPushButton#JumpP2C1, WPushButton#JumpP2C1[displayValue="0"] { color: #3dbdff; }
WPushButton#JumpP2C2, WPushButton#JumpP2C2[displayValue="0"] { color: #b8e04d; }
WPushButton#JumpP2C3, WPushButton#JumpP2C3[displayValue="0"] { color: #6b6bff; }
WPushButton#JumpP2C4, WPushButton#JumpP2C4[displayValue="0"] { color: #e05cff; }
WPushButton#JumpP3C1, WPushButton#JumpP3C1[displayValue="0"] { color: #4da6ff; }
WPushButton#JumpP3C2, WPushButton#JumpP3C2[displayValue="0"] { color: #5ee07a; }
WPushButton#JumpP3C3, WPushButton#JumpP3C3[displayValue="0"] { color: #5c8aff; }
WPushButton#JumpP3C4, WPushButton#JumpP3C4[displayValue="0"] { color: #b07aff; }
/* KEY SHIFT : la tonalite choisie reste allumee (comme sur le DDJ) */
WPushButton#KeySh, WPushButton#KeySh[displayValue="0"] { color: #ff6fcf; background-color: transparent; }
WPushButton#KeySh[displayValue="1"] { color: #0d0d10; background-color: #ff6fcf; }
/* indicateur de page en haut des pads (HOT CUE, BEAT JUMP) */
#Pager { qproperty-layoutContentsMargins: rect(0 0 0 0); qproperty-layoutSpacing: 0; }
WPushButton#PageArr, WPushButton#PageArr[displayValue="0"] { font-size: 14px; font-weight: bold; color: #8a8d96; background-color: transparent; border: none; padding: 0px; }
WPushButton#PageArr:hover { color: #ffffff; }
WPushButton#PageArr:pressed { color: #e8a317; }
#PageVal { font-size: 11px; color: #c9ccd3; qproperty-alignment: AlignCenter; }
#StemFx1[displayValue="1"], #StemFx2[displayValue="1"], #StemFx3[displayValue="1"], #StemFx4[displayValue="1"] { background-color: #f5a623; color: #0a0a0c; }
#Stem1[displayValue="1"], #Stem2[displayValue="1"], #Stem3[displayValue="1"], #Stem4[displayValue="1"] { background-color: #333; color: #777; }
#Loop[displayValue="1"] { background-color: #33d14a; color: #0d0d10; }
#Mixer { background-color: #141417; padding-top: 6px; }
#KnobLbl { font-size: 8px; font-weight: bold; color: #a4a7b0; qproperty-alignment: AlignCenter; }
#KnobLblFx { font-size: 8px; font-weight: bold; color: #e8a317; qproperty-alignment: AlignCenter; }
#Pfl { font-size: 10px; border-radius: 4px; }
WLabel#ChanNum1, WLabel#ChanNum2, WLabel#ChanNum3, WLabel#ChanNum4 { font-size: 10px; font-weight: 700; qproperty-alignment: AlignCenter; }
WLabel#ChanNum1 { color: #8b6cf6; }
WLabel#ChanNum2 { color: #22c3b5; }
WLabel#ChanNum3 { color: #ff7a5c; }
WLabel#ChanNum4 { color: #9bdc4a; }
#Pfl[displayValue="1"] { background-color: #e8a317; color: #0d0d10; }
#TransportRow { padding: 0px 0px; }
#Play { font-size: 13px; border: 2px solid #33d14a; background-color: #121314; border-radius: 6px; }
#Play[displayValue="1"] { background-color: #33d14a; color: #0d0d10; }
#Cue { font-size: 12px; border: none; border-radius: 6px; }
WPushButton#Cue[displayValue="0"] { background-color: #26272c; color: #e9eaee; }
WPushButton#Cue[displayValue="1"] { background-color: #e8a317; color: #0d0d10; }
#SyncText, #SyncText:hover, #SyncText:pressed { font-size: 11px; font-weight: bold; background-color: #141417; border: none; border-radius: 0px; color: #6b6e77; padding: 0px; }
#SyncText[displayValue="1"], #SyncText[displayValue="1"]:hover { background-color: #141417; color: #ffffff; }
#HelpBtn, #HelpBtn:hover, #HelpBtn:pressed { font-size: 13px; font-weight: bold; background-color: #1b1c20; border: none; border-radius: 0px; color: #6b6e77; padding: 0px; }
#HelpBtn[displayValue="1"], #HelpBtn[displayValue="1"]:hover { background-color: #1b1c20; color: #ffffff; }
#Seg, #SegLoop { border-radius: 6px; border: none; font-size: 13px; }
#PadCell { qproperty-layoutContentsMargins: rect(0 0 0 0); border: none; }
#PadRing { qproperty-layoutContentsMargins: rect(2 2 2 2); border: 2px solid #3a3b42; border-radius: 7px; background-color: #1d1e23; }
/* texte des pads plus fin pour l'anneau d'illumination */
#PadRing WLabel, #PadRing WPushButton { font-size: 10px; font-weight: 600; }
#PadCell[highlight="1"] #PadRing { border: 2px solid #ffffff; background-color: rgba(255, 255, 255, 40); }
/* PAD MODE : toujours gris, comme EDITER */
WPushButton#PadModeBtn, WPushButton#PadModeBtn[displayValue="0"], WPushButton#PadModeBtn[displayValue="1"] {
  font-size: 10px; font-weight: 600; border: none; border-radius: 5px; color: #c9ccd3; background-color: #25262b; margin: 0px; padding: 0px; qproperty-alignment: AlignCenter; text-align: center; }
WPushButton#PadModeBtn:hover { background-color: #33353c; }
/* ECHO et ECHO OUT (reglables) : comme les autres pads, quel que soit le reglage */
WPushButton#PadReg1, WPushButton#PadReg1[displayValue="0"], WPushButton#PadReg1[displayValue="1"],
WPushButton#PadReg1[displayValue="2"], WPushButton#PadReg1[displayValue="3"] {
  color: #3ddcff; background-color: #1d1e23; border: none; border-radius: 5px; font-size: 9px; font-weight: 600; }
WPushButton#PadReg4, WPushButton#PadReg4[displayValue="0"], WPushButton#PadReg4[displayValue="1"],
WPushButton#PadReg4[displayValue="2"], WPushButton#PadReg4[displayValue="3"] {
  color: #ff6fcf; background-color: #1d1e23; border: none; border-radius: 5px; font-size: 9px; font-weight: 600; }
WPushButton#PadReg1:hover, WPushButton#PadReg4:hover { background-color: #26272c; }
/* PAD FX (21 dec. soir) : nom remonte, mini barre < valeur > dessous (meme ligne partout) */
#PadFxBox { background-color: transparent; border: none; qproperty-layoutContentsMargins: rect(0 0 0 0); qproperty-layoutSpacing: 0; }
#PadFxBox WLabel { background-color: transparent; border-radius: 0px; font-size: 9px; qproperty-alignment: 'AlignHCenter|AlignBottom'; padding-bottom: 2px; }
#PadBar { qproperty-layoutContentsMargins: rect(2 0 2 0); qproperty-layoutSpacing: 0; }
#PadFxBox WLabel#PadVal { font-size: 9px; font-weight: 600; color: #c9ccd3; qproperty-alignment: AlignCenter; padding: 0px; }
#PadFxBox WLabel#PadBarVide, #PadFxBox WLabel#PadBas { padding: 0px; }
WPushButton#PadArr, WPushButton#PadArr[displayValue="0"] { font-size: 11px; font-weight: bold; color: #8a8d96; background-color: transparent; border: none; padding: 0px; margin: 0px; min-width: 10px; max-width: 10px; }
WPushButton#PadArr:hover { color: #ffffff; }
WPushButton#PadArr:pressed { color: #e8a317; }
/* JUMP (page SECTIONS) : meme bouton gris que PAD MODE, quelle que soit la valeur */
WPushButton#QuantBtn, WPushButton#QuantBtn[displayValue="0"], WPushButton#QuantBtn[displayValue="1"],
WPushButton#QuantBtn[displayValue="2"], WPushButton#QuantBtn[displayValue="3"] {
  font-size: 10px; font-weight: 600; border: none; border-radius: 5px; color: #c9ccd3; background-color: #25262b; padding: 0px; }
WPushButton#QuantBtn:hover { background-color: #33353c; }
#SegLoop[displayValue="1"] { background-color: #33d14a; color: #0d0d10; }
#LoopSize { font-size: 14px; color: #e9eaee; qproperty-alignment: AlignCenter; background-color: #26272c; border-radius: 4px; }
#LoopSizeBox[highlight="1"] #LoopSize { color: #33d14a; }
#Tiny { font-size: 9px; color: #8b8e97; qproperty-alignment: AlignCenter; }
#LibArea { background-color: #141417; }
WLibraryTextBrowser, QTextBrowser { background-color: #141417; color: #e9eaee; border: none; padding: 16px; font-size: 14px; }
WLibrary, WLibrarySidebar, WTrackTableView, QTreeView, QTableView { background-color: #141417; alternate-background-color: #17181b;
  color: #e9eaee; selection-background-color: #2f6bff; selection-color: #ffffff; border: none; font-size: 13px; }
QHeaderView { background-color: #141417; }
WLibrary QPushButton { background-color: #25262b; color: #e9eaee; border: 1px solid #2f3036; border-radius: 5px; padding: 3px 10px; }
WLibrary QPushButton:hover { background-color: #33353c; }
WLibrary QPushButton:disabled { color: #6b6e77; }
QHeaderView::section { background-color: #141417; color: #c9ccd3; border: none; border-bottom: 1px solid #26272c; padding: 4px; font-weight: bold; }
WSearchLineEdit { background-color: #26272c; border: none; border-radius: 6px; color: #e9eaee; padding: 4px 8px; }
QScrollBar::add-line, QScrollBar::sub-line { height: 0px; width: 0px; border: none; background: none; }
QScrollBar::add-page, QScrollBar::sub-page { background: none; }
QScrollBar#SidebarLeftScroll { width: 12px; background: #141417; border: none; }
#TempoInfo { font-size: 11px; }
QScrollBar:vertical { background: #141417; width: 16px; margin: 0px; }
QScrollBar::handle:vertical { background: #4a4c55; min-height: 60px; border-radius: 4px; margin: 1px 3px; }
QScrollBar::handle:vertical:hover, QScrollBar::handle:vertical:pressed { background: #2f6bff; }
QScrollBar:horizontal { background: #141417; height: 14px; margin: 0px; }
QScrollBar::handle:horizontal { background: #4a4c55; min-width: 60px; border-radius: 4px; margin: 3px 1px; }
QMenu { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
QMenu::item:selected { background-color: #2f6bff; color: #ffffff; }
QToolTip { background-color: #1d1e23; color: #e9eaee; border: 1px solid #3a3b42; }
"""

if __name__ == "__main__":
    os.makedirs(os.path.join(RACINE, "img"), exist_ok=True)
    images()
    open(os.path.join(RACINE, "skin.xml"), "w", encoding="utf-8").write(poser(skin()))
    open(os.path.join(RACINE, "style.qss"), "w", encoding="utf-8").write(QSS)
    print("ok")
