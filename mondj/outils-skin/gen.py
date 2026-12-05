import os
S = "skins:MonDJ/"
out = []
def w(x): out.append(x)

def button(label, key, obj="Btn", size="0me,24f", states=1, momentary=True, extra=""):
    st = "".join(f"<State><Number>{i}</Number><Text>{label}</Text></State>" for i in range(states))
    return (f"<PushButton><ObjectName>{obj}</ObjectName><Size>{size}</Size><NumberStates>{states}</NumberStates>{st}"
            f"<Connection><ConfigKey>{key}</ConfigKey><ButtonState>LeftButton</ButtonState></Connection>{extra}</PushButton>")

def toggle(label, key, obj="Toggle", size="0me,24f"):
    return button(label, key, obj, size, states=2)

def label(text, obj="Lbl", size=None):
    s = f"<Size>{size}</Size>" if size else ""
    return f"<Label><ObjectName>{obj}</ObjectName>{s}<Text>{text}</Text></Label>"

SP = "<WidgetGroup><SizePolicy>me,min</SizePolicy><Layout>horizontal</Layout></WidgetGroup>"

def knob(key, size="24f,24f", obj="Knob", unipolar="false", color="#00a3e0"):
    return (f"<KnobComposed><ObjectName>{obj}</ObjectName><Size>{size}</Size>"
            f"<Knob>{S}img/knob_ind.svg</Knob><BackPath>{S}img/knob_bg.svg</BackPath>"
            "<MinAngle>-135</MinAngle><MaxAngle>135</MaxAngle><ArcRadius>11</ArcRadius>"
            f"<ArcUnipolar>{unipolar}</ArcUnipolar><ArcColor>{color}</ArcColor><ArcBgColor>#2c2c2c</ArcBgColor>"
            "<ArcThickness>2.5</ArcThickness><ArcBgThickness>2.5</ArcBgThickness>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></KnobComposed>")

def knob_lbl(text, key, unipolar="false", color="#00a3e0"):
    # etiquette AU-DESSUS du knob, dans sa propre hauteur : plus de chevauchement
    return group("vertical", label(text, "KnobLbl", "44f,9f") + group("horizontal", SP + knob(key, unipolar=unipolar, color=color) + SP, obj="KnobRow", policy="me,min"),
                 obj="KnobBox", size="44f,33f")

def vu(key, size="8f,122f"):
    return (f"<VuMeter><ObjectName>Vu</ObjectName><Size>{size}</Size><PathVu>{S}img/vu_fg.svg</PathVu>"
            f"<PathBack>{S}img/vu_back.svg</PathBack><Horizontal>false</Horizontal>"
            "<PeakHoldSize>5</PeakHoldSize><PeakHoldTime>500</PeakHoldTime><PeakFallTime>50</PeakFallTime><PeakFallStep>2</PeakFallStep>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></VuMeter>")

def group(layout, children, obj=None, policy=None, size=None, extra=""):
    o = f"<ObjectName>{obj}</ObjectName>" if obj else ""
    p = f"<SizePolicy>{policy}</SizePolicy>" if policy else ""
    s = f"<Size>{size}</Size>" if size else ""
    return f"<WidgetGroup>{o}<Layout>{layout}</Layout>{p}{s}<Children>{children}</Children>{extra}</WidgetGroup>"

def stack(key, pages, obj="Stack", policy="me,min"):
    # pages: list of (trigger_name or None, children)
    kids = "".join(f'<WidgetGroup trigger="{t}"><Layout>vertical</Layout><SizePolicy>me,min</SizePolicy><Children>{c}</Children></WidgetGroup>'
                   if t else f'<WidgetGroup><Layout>vertical</Layout><SizePolicy>me,min</SizePolicy><Children>{c}</Children></WidgetGroup>'
                   for t, c in pages)
    return f'<WidgetStack currentpage="{key}"><ObjectName>{obj}</ObjectName><SizePolicy>{policy}</SizePolicy><Children>{kids}</Children></WidgetStack>'

def slider(key, horizontal=False, size="30f,0me"):
    hv = "true" if horizontal else "false"
    h = "fader_h" if horizontal else "fader"
    return (f"<SliderComposed><Size>{size}</Size><Slider scalemode=\"STRETCH\">{S}img/{h}_bg.svg</Slider>"
            f"<Handle>{S}img/{h}_handle.svg</Handle><Horizontal>{hv}</Horizontal>"
            f"<Connection><ConfigKey>{key}</ConfigKey></Connection></SliderComposed>")

PAD_LBL = {
    "padfx1": ["ECHO", "REVERB", "FLANGER", "ECHO OUT", "ROLL 1/16", "ROLL 1/8", "ROLL 1/4", "ROLL 1/2"],
    "padfx2": ["BRAKE", "SPINBACK", "REVERSE", "ROLL 3/4", "PHASER", "BITCRUSH", "TREMOLO", "UNIT 4"],
    "keyboard": ["+4", "+5", "+6", "+7", "0", "+1", "+2", "+3"],
    "keyshift": ["+4", "+5", "+6", "+7", "0", "+1", "+2", "+3"],
}
MODES = [("HOT CUE", "hotcue"), ("PAD FX1", "padfx1"), ("BEAT JUMP", "beatjump"), ("STEMS", "stems"),
         ("KEYBOARD", "keyboard"), ("PAD FX2", "padfx2"), ("BEAT LOOP", "beatloop"), ("KEY SHIFT", "keyshift")]

def pads(d):
    ch = f"[Channel{d}]"
    def grid(cells):
        return group("vertical", group("horizontal", "".join(cells[:4]), obj="PadRow") +
                     group("horizontal", "".join(cells[4:]), obj="PadRow"), obj="PadGrid")
    pages = []
    hc = [f"<HotcueButton><ObjectName>Pad{i}</ObjectName><Size>0me,34f</Size><Group>{ch}</Group><Hotcue>{i}</Hotcue>"
          f"<NumberStates>3</NumberStates><State><Number>0</Number><Text>{i}</Text></State>"
          f"<State><Number>1</Number><Text>{i}</Text></State><State><Number>2</Number><Text>{i}</Text></State></HotcueButton>"
          for i in range(1, 9)]
    pages.append(grid(hc))
    def reglable(i, titre, cle, valeurs):
        # clic droit : change le reglage (garde d'une session a l'autre)
        st = "".join(f"<State><Number>{k}</Number><Text>{titre}\n{v}</Text></State>" for k, v in enumerate(valeurs))
        return (f"<PushButton><ObjectName>PadReg{i}</ObjectName><Size>0me,34f</Size><NumberStates>{len(valeurs)}</NumberStates>{st}"
                f"<Connection><ConfigKey>[Skin],{cle}_r</ConfigKey><ButtonState>LeftButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                f"<Connection><ConfigKey>[Skin],{cle}_r</ConfigKey><ButtonState>RightButton</ButtonState><ConnectValueToWidget>false</ConnectValueToWidget></Connection>"
                f"<Connection><ConfigKey>[Skin],{cle}</ConfigKey><ConnectValueFromWidget>false</ConnectValueFromWidget></Connection></PushButton>")
    fx1 = [label(t, f"Pad{i+1}", "0me,34f") for i, t in enumerate(PAD_LBL["padfx1"])]
    fx1[0] = reglable(1, "ECHO", "mondj_echo", ["1/2", "3/4", "1", "2"])
    fx1[3] = reglable(4, "ECHO OUT", "mondj_echoout", ["CONTINUE", "STOP 4", "STOP 8", "STOP 16"])
    pages.append(grid(fx1))
    pages_saut = []
    for echelle in (1, 4, 16):          # PARAMETER < / > du DDJ : 1-8, 4-32, 16-128
        bj = []
        for i, base in enumerate([1, 1, 2, 2, 4, 4, 8, 8]):
            n = base * echelle
            direction = "backward" if i % 2 == 0 else "forward"
            sign = "-" if i % 2 == 0 else "+"
            bj.append(button(f"{sign}{n}", f"{ch},beatjump_{n}_{direction}", f"Jump{n}", "0me,34f"))
        pages_saut.append((None, grid(bj)))
    pages.append(stack(f"[Skin],ddj_jump_{d}", pages_saut, "JumpStack"))
    st = []
    for s, name in enumerate(["DRUMS", "BASS", "OTHER", "VOCALS"], 1):
        st.append(toggle(name, f"[Channel{d}_Stem{s}],mute", f"Stem{s}", "0me,34f"))
    st += [group("vertical", knob(f"[Channel{d}_Stem{s}],volume", "30f,30f", "StemKnob", "true"), obj="StemVol") for s in range(1, 5)]
    pages.append(grid(st))
    pages.append(grid([label(t, "PadKey", "0me,34f") for t in PAD_LBL["keyboard"]]))
    pages.append(grid([label(t, f"Pad{i+1}", "0me,34f") for i, t in enumerate(PAD_LBL["padfx2"])]))
    bl = [toggle(str(n).replace("0.25", "1/4").replace("0.5", "1/2"), f"{ch},beatloop_{n}_toggle", "Loop", "0me,34f")
          for n in ["0.25", "0.5", "1", "2", "4", "8", "16", "32"]]
    pages.append(grid(bl))
    pages.append(grid([label(t, "PadKey", "0me,34f") for t in PAD_LBL["keyshift"]]))
    tabs1 = "".join(button(n, f"[Skin],ddj_pads_{d}_{k}", "Tab", "0me,20f") for n, k in MODES[:4])
    tabs2 = "".join(button(n, f"[Skin],ddj_pads_{d}_{k}", "Tab", "0me,20f") for n, k in MODES[4:])
    st = stack(f"[Skin],ddj_pads_{d}", [(f"[Skin],ddj_pads_{d}_{k}", p) for (_, k), p in zip(MODES, pages)], "PadStack")
    return group("vertical", group("horizontal", tabs1, obj="TabRow") + group("horizontal", tabs2, obj="TabRow") + st,
                 obj="PadBox", policy="me,min")

def deck(d):
    ch = f"[Channel{d}]"
    side = "A" if d == 1 else "B"
    info = group("horizontal",
        label(side, "DeckLetter", "22f,64f") +
        f"<Spinny><ObjectName>Cover</ObjectName><Size>64f,64f</Size><Channel>{d}</Channel>"
        f"<PathBackground>{S}img/spinny_bg.svg</PathBackground><PathForeground>{S}img/spinny_fg.svg</PathForeground>"
        "<ShowCover>true</ShowCover></Spinny>" +
        group("vertical",
              f"<TrackProperty><ObjectName>Title</ObjectName><Size>0me,26f</Size><Property>title</Property><Elide>right</Elide><Channel>{d}</Channel></TrackProperty>"
              f"<TrackProperty><ObjectName>Artist</ObjectName><Size>0me,20f</Size><Property>artist</Property><Elide>right</Elide><Channel>{d}</Channel></TrackProperty>"
              f"<NumberPos><ObjectName>Time</ObjectName><Size>0me,18f</Size><Channel>{d}</Channel><Connection><ConfigKey>{ch},playposition</ConfigKey></Connection></NumberPos>",
              obj="TitleBox", policy="me,min") +
        group("vertical",
              f"<Number><ObjectName>Bpm</ObjectName><Size>110f,34f</Size><NumberOfDigits>2</NumberOfDigits><Connection><ConfigKey>{ch},bpm</ConfigKey></Connection></Number>"
              f"<Key><ObjectName>Key</ObjectName><Size>110f,22f</Size><Connection><ConfigKey>{ch},key</ConfigKey></Connection></Key>",
              obj="BpmBox", policy="min,min"),
        obj="DeckInfo", policy="me,min")
    overview = (f"<Overview><ObjectName>Overview</ObjectName><Size>0me,44f</Size><Channel>{d}</Channel>"
                "<BgColor>#111111</BgColor><SignalColor>#00a3e0</SignalColor><PlayPosColor>#ffffff</PlayPosColor>"
                "<EndOfTrackColor>#ff0000</EndOfTrackColor><PlayedOverlayColor>#b0000000</PlayedOverlayColor>"
                "<DefaultMark><Align>top|left</Align><Color>#ff8000</Color><TextColor>#ffffff</TextColor><Text>%1</Text></DefaultMark>"
                "<Mark><Control>cue_point</Control><Text>C</Text><Align>top|left</Align><Color>#ff8000</Color><TextColor>#ffffff</TextColor></Mark>"
                f"<Connection><ConfigKey>[Channel{d}],playposition</ConfigKey></Connection>"   # le curseur suit la chanson
                "</Overview>")
    transport = group("horizontal",
        button("CUE", f"{ch},cue_default", "Cue", "70f,30f") + toggle("▶ ❚❚", f"{ch},play", "Play", "70f,30f") +
        toggle("SYNC", f"{ch},sync_enabled", "Sync", "70f,30f") +
        group("horizontal", button("IN", f"{ch},loop_in", "Loop", "40f,30f") + button("OUT", f"{ch},loop_out", "Loop", "40f,30f") +
              toggle("4", f"{ch},beatloop_4_toggle", "Loop", "34f,30f") + toggle("RELOOP", f"{ch},reloop_toggle", "Loop", "60f,30f"),
              obj="LoopBox") +
        toggle("KEY LOCK", f"{ch},keylock", "Small", "70f,30f") + toggle("SLIP", f"{ch},slip_enabled", "Small", "50f,30f"),
        obj="Transport", policy="me,min")
    rate = group("vertical", label("TEMPO", "KnobLbl") + slider(f"{ch},rate", size="26f,0me"), obj="RateBox", policy="min,me")
    body = group("horizontal", group("vertical", info + overview + pads(d) + transport, policy="me,me") + rate, policy="me,me")
    return group("vertical", body, obj=f"Deck{d}", policy="me,me")

def channel(d):
    ch = f"[Channel{d}]"
    eq = f"[EqualizerRack1_[Channel{d}]_Effect1]"
    knobs = (knob_lbl("TRIM", f"{ch},pregain") + knob_lbl("HI", f"{eq},parameter3") + knob_lbl("MID", f"{eq},parameter2") +
             knob_lbl("LOW", f"{eq},parameter1") + knob_lbl("COLOR", f"[QuickEffectRack1_[Channel{d}]],super1", color="#ffb000"))
    # comme sur le DDJ : le vu-metre du canal a gauche des knobs, le fader en dessous
    haut = group("horizontal", vu(f"{ch},vu_meter", "8f,165f") + group("vertical", knobs, policy="min,min"), policy="min,min")
    fader = group("horizontal", SP + slider(f"{ch},volume", size="26f,80f") + SP, obj="FaderRow", policy="me,min")
    return group("vertical",
        haut + toggle(f"CUE {d}", f"{ch},pfl", "Pfl", "0me,18f") + fader,
        obj="Channel", size="60f,0min")

FX_NAMES = ["LOW CUT ECHO", "ECHO", "MT DELAY", "SPIRAL", "REVERB", "TRANS", "ENIGMA JET", "FLANGER",
            "PHASER", "PITCH", "SLIP ROLL", "ROLL", "MOBIUS SAW", "MOBIUS TRI"]
FX_CH = ["CH1", "CH2", "CH3", "CH4", "MASTER", "MIC", "SAMPLER"]
BEATS = ["1/16", "1/8", "1/4", "1/2", "3/4", "1", "2", "4", "8", "16", "32"]
# PITCH : le selecteur BEAT choisit la tonalite (pages 11+ de la meme pile)
BEATS += [("+" if t > 0 else "") + str(t) for t in list(range(-12, 13))]
COLORFX = ["—", "DUB ECHO", "PITCH", "VOCAL", "FILTER"]

def fxsection():
    sel = stack("[Skin],ddj_fx_pos", [(None, f"<WidgetGroup><ObjectName>FxDial</ObjectName><Size>126f,84f</Size>"
                f"<BackPath scalemode=\"STRETCH_ASPECT\">{S}img/fxsel_{i}.svg</BackPath><Layout>horizontal</Layout></WidgetGroup>") for i in range(len(FX_NAMES))], "FxDialStack", "min,min")
    chs = stack("[Skin],ddj_fx_ch", [(None, f"<WidgetGroup><ObjectName>FxDial</ObjectName><Size>126f,62f</Size>"
                f"<BackPath scalemode=\"STRETCH_ASPECT\">{S}img/fxch_{i}.svg</BackPath><Layout>horizontal</Layout></WidgetGroup>") for i in range(len(FX_CH))], "FxDialStack", "min,min")
    name = stack("[Skin],ddj_fx_pos", [(None, label(n, "FxName", "0me,17f")) for n in FX_NAMES], "FxStack", "me,min")
    beat = stack("[Skin],ddj_fx_beat", [(None, label(n, "FxBeat", "30f,15f")) for n in BEATS], "FxStack", "min,min")
    canal = stack("[Skin],ddj_fx_ch", [(None, label(n.replace("MASTER", "MST").replace("SAMPLER", "SP"), "FxCh", "28f,15f")) for n in FX_CH], "FxStack", "min,min")
    ligne = group("horizontal", SP + label("BEAT", "FxSmall", "24f,15f") + beat + canal + SP, policy="me,min")
    ecran = group("vertical", name + ligne, obj="FxScreen", policy="me,min")
    on = stack("[Skin],ddj_fx_on", [(None, label("ON / OFF", "FxOff", "0me,22f")), (None, label("ON", "FxOn", "0me,22f"))], "FxStack", "me,min")
    cfx = stack("[Skin],ddj_colorfx", [(None, group("vertical",
            group("horizontal", label("D.ECHO", "Cfx1" if m == 1 else "Cfx", "0me,14f") + label("PITCH", "Cfx1" if m == 2 else "Cfx", "0me,14f")) +
            group("horizontal", label("VOCAL", "Cfx1" if m == 3 else "Cfx", "0me,14f") + label("FILTER", "Cfx1" if m == 4 else "Cfx", "0me,14f"))))
            for m in range(5)], "FxStack", "me,min")
    return group("vertical",
        label("BEAT FX", "FxTitle", "0me,12f") + ecran + label("\u25C0  BEAT  \u25B6", "FxArrows", "0me,11f") + sel +
        label("CH SELECT", "FxSmallC", "0me,9f") + chs +
        group("horizontal", knob_lbl("LEVEL/DEPTH", "[EffectRack1_EffectUnit1],mix", "true") + group("vertical", on, policy="me,min")) +
        label("SOUND COLOR FX", "FxTitle", "0me,12f") + cfx,
        obj="FxSection", size="132f,0min")

def mixer():
    echelle = (f"<WidgetGroup><ObjectName>VuScale</ObjectName><Size>18f,165f</Size>"
               f"<BackPath scalemode=\"STRETCH\">{S}img/vu_scale.svg</BackPath><Layout>horizontal</Layout></WidgetGroup>")
    master = group("vertical", label("MASTER", "FxSmallC", "36f,11f") +
                   group("horizontal", vu("[Main],vu_meter_left", "8f,165f") + echelle + vu("[Main],vu_meter_right", "8f,165f"), obj="MasterVu") +
                   label("L  dB  R", "FxSmallC", "36f,11f"),
                   obj="MasterBox", policy="min,min")
    xf = group("horizontal", "<WidgetGroup><SizePolicy>me,min</SizePolicy><Layout>horizontal</Layout></WidgetGroup>" +
               slider("[Master],crossfader", True, "110f,18f") +
               "<WidgetGroup><SizePolicy>me,min</SizePolicy><Layout>horizontal</Layout></WidgetGroup>", obj="Xfader", policy="me,min")
    tranche = group("vertical", group("horizontal", channel(1) + channel(2), policy="min,min") + xf, policy="min,min")
    # canaux et master centres, colonne BEAT FX collee au deck B
    # meme largeur de chaque cote des canaux : le crossfader tombe au centre de l'ecran
    # (les potards du casque sont sur le DDJ : ils agissent dans le controleur, pas dans le logiciel)
    gauche = group("horizontal", SP + master, size="132f,0min")
    return group("horizontal", gauche + tranche + fxsection(), obj="Mixer", policy="min,min")

def waveforms():
    def vis(d, color):
        return (f"<Visual><ObjectName>Wave{d}</ObjectName><SizePolicy>me,me</SizePolicy><Channel>{d}</Channel>"
                f"<BgColor>#0d0d0d</BgColor><SignalColor>{color}</SignalColor><BeatColor>#555555</BeatColor>"
                "<AxesColor>#333333</AxesColor><PlayPosColor>#ffffff</PlayPosColor><EndOfTrackColor>#ff0000</EndOfTrackColor>"
                "<DefaultMark><Align>bottom|left</Align><Color>#ff8000</Color><TextColor>#ffffff</TextColor><Text> %1 </Text></DefaultMark>"
                "<Mark><Control>cue_point</Control><Text>CUE</Text><Align>top|left</Align><Color>#ff8000</Color><TextColor>#ffffff</TextColor></Mark>"
                "<MarkRange><StartControl>loop_start_position</StartControl><EndControl>loop_end_position</EndControl>"
                "<EnabledControl>loop_enabled</EnabledControl><Color>#00c040</Color><Opacity>0.5</Opacity>"
                "<DisabledColor>#ffffff</DisabledColor><DisabledOpacity>0.2</DisabledOpacity></MarkRange></Visual>")
    return group("vertical", vis(1, "#00a3e0") + vis(2, "#ff7a00"), obj="Waveforms", size="0me,130f")

def library():
    return ("<Splitter><ObjectName>LibSplit</ObjectName><SizePolicy>me,me</SizePolicy><SplitSizes>1,4</SplitSizes>"
            "<SplitSizesConfigKey>[Skin],mondj_lib_split</SplitSizesConfigKey><Collapsible>0,0</Collapsible><Children>"
            + group("vertical", "<SearchBox></SearchBox><LibrarySidebar></LibrarySidebar>", obj="SideBox", policy="me,me")
            + "<Library><ShowButtonText>false</ShowButtonText></Library></Children></Splitter>")

attrs = "".join(f'<attribute config_key="[Skin],{k}">0</attribute>' for k in
                ["ddj_pads_1", "ddj_pads_2", "ddj_pads_3", "ddj_pads_4", "ddj_fx_pos", "ddj_fx_ch", "ddj_fx_beat", "ddj_fx_on", "ddj_colorfx",
                 "ddj_jump_1", "ddj_jump_2", "ddj_jump_3", "ddj_jump_4"])
attrs += ('<attribute persist="true" config_key="[Skin],mondj_echo">0</attribute>'
          '<attribute persist="true" config_key="[Skin],mondj_echoout">0</attribute>'
          '<attribute config_key="[Skin],mondj_echo_r">0</attribute>'
          '<attribute config_key="[Skin],mondj_echoout_r">0</attribute>')
skin = f"""<!DOCTYPE skin>
<skin>
  <manifest>
    <title>MonDJ</title>
    <author>Mon logiciel DJ</author>
    <version>0.1</version>
    <description>Disposition inspiree de Virtual DJ / rekordbox, synchronisee avec le DDJ-1000.</description>
    <language>fr</language>
    <license>GPL</license>
    <attributes>
      <attribute config_key="[App],num_decks">4</attribute>
      <attribute config_key="[App],num_samplers">16</attribute>
      <attribute config_key="[Skin],ddj_fx_pos">1</attribute>
      <attribute config_key="[Skin],ddj_fx_ch">4</attribute>
      <attribute config_key="[Skin],ddj_fx_beat">5</attribute>
      {attrs}
    </attributes>
  </manifest>
  <ObjectName>Mixxx</ObjectName>
  <Style src="{S}style.qss"/>
  <MinimumSize>1280,700</MinimumSize>
  <SizePolicy>me,me</SizePolicy>
  <Layout>vertical</Layout>
  <Children>
    {waveforms()}
    {group("horizontal", deck(1) + mixer() + deck(2), obj="DeckArea", policy="me,min")}
    {group("vertical", library(), obj="LibArea", policy="me,me")}
  </Children>
</skin>
"""
# the generic 0-attrs duplicate the 3 explicit ones; drop duplicates
for k in ["ddj_fx_pos", "ddj_fx_ch", "ddj_fx_beat"]:
    skin = skin.replace(f'<attribute config_key="[Skin],{k}">0</attribute>', "")
open("MonDJ/skin.xml", "w", encoding="utf-8").write(skin)
print(len(skin))
