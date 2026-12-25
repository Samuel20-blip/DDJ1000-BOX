#!/usr/bin/env python3
"""Bulles d'aide de la skin MonDJ : UNE seule liste, anglais (source) et francais.

- gen2.py appelle poser(xml) : chaque bouton recoit son <TooltipId>.
- python3 bulles.py : ecrit src/skin/legacy/mondjtooltips.inc, met a jour mixxx_fr.ts / .qm et
  mondj/BULLES.md (la liste a relire).
Une bulle = un titre puis des phrases courtes (une ligne chacune). Termes DJ en anglais partout.
"""
import os
import re
import subprocess
import sys

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
L10 = [("Shortens this effect (in beats).", "Raccourcit cet effet (en temps)."),
       ("Lengthens this effect (in beats).", "Allonge cet effet (en temps).")]
# id : [(anglais, francais), ...] ; la 1re ligne est le titre
B = {
    # --- barre du haut
    "help": [("Help bubbles", "Bulles d'aide"), ("Explains the button under the mouse.", "Explique le bouton sous la souris."),
             ("Gray: off. White: on.", "Gris : éteint. Blanc : allumé.")],
    "zoom_out": [("Zoom out", "Zoom arrière"), ("Shows more of the song in the waveforms.", "Montre une plus grande partie de la chanson.")],
    "zoom_in": [("Zoom in", "Zoom avant"), ("Shows the waveforms in more detail.", "Montre les waveforms de plus près.")],
    "zoom_reset": [("Normal zoom", "Zoom normal"), ("Returns to the default zoom.", "Revient au zoom de départ.")],
    "decks": [("2 / 4 DECKS", "2 / 4 DECKS"), ("Shows two or four waveforms.", "Montre deux ou quatre waveforms.")],
    "rec": [("REC", "REC"), ("Records your mix. Starts when music plays on the MASTER.", "Enregistre ton mix. Part quand la musique sort au MASTER."),
            ("Click again to stop and save.", "Un autre clic arrête et sauvegarde.")],
    "limit": [("LIMIT", "LIMIT"), ("Keeps the MASTER from clipping.", "Empêche le MASTER de saturer."),
              ("Click to set the ceiling and compression.", "Clique pour régler le plafond et la compression.")],
    "cpu": [("CPU", "CPU"), ("Shows how hard the computer is working.", "Montre l'effort de l'ordinateur."),
            ("Near the red, the sound may crackle.", "Près du rouge, le son peut craquer.")],
    # --- waveforms et infos
    "wave": [("Waveform", "Waveform"), ("Drag with the mouse to scratch.", "Glisse avec la souris pour scratcher."),
             ("Mouse wheel: zoom.", "Roulette : zoom.")],
    "overview": [("Whole song", "Chanson complète"), ("Click to jump to that spot.", "Clique pour aller à cet endroit.")],
    "sections": [("Song sections", "Sections de la chanson"), ("Click: go to that section. Drag: swap two sections.", "Clic : aller à la section. Glisser : échanger deux sections."),
                 ("Right-click: restore the original order.", "Clic droit : remettre l'ordre d'origine.")],
    "sections_scroll": [("Song sections", "Sections de la chanson"), ("Colored parts, lined up with the waveform.", "Les parties en couleur, alignées sur la waveform.")],
    "time": [("Time", "Temps"), ("Click to switch between elapsed, remaining, or both.", "Clique pour voir le temps écoulé, restant, ou les deux.")],
    "bpm": [("BPM", "BPM"), ("Current speed of the song.", "Vitesse actuelle de la chanson.")],
    "key": [("Song key", "Tonalité"), ("Songs in the same or a neighboring key blend well.", "Deux chansons de même tonalité, ou voisines, se mixent bien.")],
    "key_down": [("Key down", "Baisser la tonalité"), ("Lowers the key by one semitone. The tempo does not change.", "Baisse d'un demi-ton. Le tempo ne change pas.")],
    "key_up": [("Key up", "Monter la tonalité"), ("Raises the key by one semitone. The tempo does not change.", "Monte d'un demi-ton. Le tempo ne change pas.")],
    # --- grille
    "grid_earlier": [("Beat grid", "Beat grid"), ("Moves the grid slightly earlier.", "Déplace la grille un peu plus tôt.")],
    "grid_later": [("Beat grid", "Beat grid"), ("Moves the grid slightly later.", "Déplace la grille un peu plus tard.")],
    "grid_slower": [("Beat grid", "Beat grid"), ("Slightly lowers the BPM of the grid.", "Baisse un peu le BPM de la grille.")],
    "grid_faster": [("Beat grid", "Beat grid"), ("Slightly raises the BPM of the grid.", "Monte un peu le BPM de la grille.")],
    "grid_here": [("Beat grid", "Beat grid"), ("Puts a beat right at the playhead.", "Place un temps juste sous la tête de lecture.")],
    "grid_lock": [("Beat grid", "Beat grid"), ("Protects the BPM and the grid from any change.", "Protège le BPM et la grille contre tout changement.")],
    # --- centre
    "tab_phrases": [("PHRASES", "PHRASES"), ("Shows where each deck is in its current section.", "Montre où chaque deck est rendu dans sa section.")],
    "tab_effects": [("EFFECTS", "EFFETS"), ("Shows the Beat FX and Color FX of your controller.", "Montre le Beat FX et le Color FX de ton contrôleur.")],
    "beatfx": [("BEAT FX", "BEAT FX"), ("Selected effect, its length in beats and its channel.", "L'effet choisi, sa durée en temps et son canal."),
               ("Everything is set from the controller.", "Tout se règle sur le contrôleur.")],
    "pitch_mode": [("PITCH", "PITCH"), ("PITCH ±: goes up and down.", "PITCH ± : monte et descend."), ("PITCH +: only goes up.", "PITCH + : monte seulement.")],
    "colorfx": [("COLOR FX", "COLOR FX"), ("Effect selected on the controller.", "L'effet choisi sur le contrôleur."),
                ("Turn a channel's COLOR knob to hear it.", "Tourne le knob COLOR d'un canal pour l'entendre.")],
    # --- tempo et jog
    "tempo": [("TEMPO", "TEMPO"), ("Speeds the song up or slows it down.", "Accélère ou ralentit la chanson.")],
    "tempo_info": [("Tempo change and range", "Variation de tempo et plage"), ("On the DDJ, SHIFT + MASTER TEMPO changes the range.", "Sur le DDJ, SHIFT + MASTER TEMPO change la plage.")],
    "keylock": [("KEY LOCK", "KEY LOCK"), ("Keeps the key when you change the tempo.", "Garde la tonalité quand tu changes le tempo.")],
    "vinyl": [("VINYL", "VINYL"), ("On: touching the top of the jog scratches.", "Allumé : le dessus du jog scratche."),
              ("Off: the jog only nudges the tempo.", "Éteint : le jog pousse ou retient le tempo.")],
    "platter": [("Jog", "Jog"), ("Shows the needle, the BPM and the current section.", "Montre l'aiguille, le BPM et la section en cours.")],
    "quantize": [("QUANTIZE", "QUANTIZE"), ("Cues, loops and jumps land right on the beat.", "Les cues, les loops et les sauts tombent sur le temps.")],
    "sync": [("SYNC", "SYNC"), ("Matches the tempo and beats of the other deck.", "Suit le tempo et les temps de l'autre deck.")],
    "master": [("MASTER", "MASTER"), ("The reference deck. Click to pick another one.", "Le deck de référence. Clique pour en choisir un autre.")],
    # --- pads
    "page_prev": [("Previous page", "Page précédente")],
    "page_next": [("Next page", "Page suivante")],
    "pad_mode": [("TRIGGER / TOGGLE", "TRIGGER / TOGGLE"), ("TRIGGER: the pad works while you hold it.", "TRIGGER : le pad agit tant que tu le tiens."),
                 ("TOGGLE: press once for on, again for off.", "TOGGLE : un coup allume, un autre éteint.")],
    "section_jump": [("JUMP", "JUMP"), ("With QUANTIZE on, a section jump waits for", "Avec QUANTIZE, le saut de section attend"),
                     ("the next 1, 4, 16 or 32 beats.", "les prochains 1, 4, 16 ou 32 temps.")],
    "edit": [("EDIT", "ÉDITER"), ("Opens the beat grid and section editor.", "Ouvre l'éditeur de beat grid et de sections.")],
    "hotcue": [("HOT CUE", "HOT CUE"), ("Click: set the cue, or jump to it.", "Clic : poser le cue, ou y aller."), ("Right-click: delete it.", "Clic droit : l'effacer.")],
    "section_pad": [("SECTION", "SECTION"), ("Jumps to this part of the song.", "Va à cette partie de la chanson.")],
    "length_less": [("Shorter", "Plus court"), L10[0]],
    "length_more": [("Longer", "Plus long"), L10[1]],
    "fx_echo": [("ECHO", "ECHO"), ("Repeats the sound on the beat.", "Répète le son sur le temps.")],
    "fx_reverb": [("REVERB", "REVERB"), ("Makes it sound like a large room.", "Donne l'effet d'une grande salle.")],
    "fx_flanger": [("FLANGER", "FLANGER"), ("Rising and falling sweep, like a jet.", "Balayage qui monte et descend, comme un jet.")],
    "fx_echoout": [("ECHO OUT", "ECHO OUT"), ("Cuts the song and lets its echo fade away.", "Coupe la chanson et laisse son écho s'éteindre.")],
    "fx_roll": [("ROLL", "ROLL"), ("Repeats a short piece of the song.", "Répète un petit bout de la chanson."), ("On release, the song is right where it should be.", "Au relâchement, la chanson est rendue où elle doit être.")],
    "fx_brake": [("BRAKE", "BRAKE"), ("Stops the song instantly.", "Arrête la chanson net.")],
    "fx_spinback": [("SPINBACK", "SPINBACK"), ("Throws the record backwards.", "Lance le disque vers l'arrière.")],
    "fx_reverse": [("REVERSE", "REVERSE"), ("Plays the song backwards.", "Fait jouer la chanson à l'envers.")],
    "fx_phaser": [("PHASER", "PHASER"), ("Soft swirling sweep, in time with the beat.", "Balayage doux qui tourne, sur le temps.")],
    "fx_vinylbrake": [("VINYL BRAKE", "VINYL BRAKE"), ("Slows down to a stop, like a turntable.", "Ralentit jusqu'à l'arrêt, comme une table tournante.")],
    "fx_tremolo": [("TREMOLO", "TREMOLO"), ("Makes the volume pulse quickly.", "Fait battre le volume rapidement.")],
    "fx_lfo": [("FILTER LFO", "FILTER LFO"), ("Opens and closes a filter in time with the beat.", "Ouvre et ferme un filtre sur le temps.")],
    "jump_back": [("BEAT JUMP", "BEAT JUMP"), ("Jumps back by this many beats.", "Recule de ce nombre de temps.")],
    "jump_forward": [("BEAT JUMP", "BEAT JUMP"), ("Jumps ahead by this many beats.", "Avance de ce nombre de temps.")],
    "pad_page": [("PADS", "PADS"), ("Chooses what the 8 pads do.", "Choisit ce que font les 8 pads."), ("The controller changes too.", "Le contrôleur change aussi.")],
    "stem_fx": [("FX", "FX"), ("This part of the song gets BEAT FX and PAD FX.", "Cette partie de la chanson reçoit BEAT FX et PAD FX."), ("None chosen: the whole song.", "Aucune choisie : toute la chanson.")],
    "stem": [("STEMS", "STEMS"), ("Mutes this part of the song, or brings it back.", "Coupe cette partie de la chanson, ou la ramène."), ("The pads blink while the song is separated.", "Les pads clignotent pendant la séparation.")],
    "stem_volume": [("STEMS", "STEMS"), ("Volume of this part of the song.", "Volume de cette partie de la chanson.")],
    "keyboard": [("KEYBOARD", "KEYBOARD"), ("Plays the hot cue at another pitch.", "Joue le hot cue à une autre hauteur."), ("Use the pads on the controller.", "Avec les pads du contrôleur.")],
    "loop_pad": [("BEAT LOOP", "BEAT LOOP"), ("Loops this many beats. Click again to exit.", "Répète ce nombre de temps. Un autre clic pour sortir.")],
    "keyshift": [("KEY SHIFT", "KEY SHIFT"), ("Raises the key by this many semitones. 0: original key.", "Monte la tonalité de ce nombre de demi-tons. 0 : d'origine."), ("Use the pads on the controller.", "Avec les pads du contrôleur.")],
    # --- mixeur
    "vu": [("Channel level", "Niveau du canal"), ("Keep it out of the red.", "Garde-le hors du rouge.")],
    "volume": [("Channel fader", "Fader du canal"), ("Volume of this deck in the mix.", "Volume de ce deck dans le mix.")],
    "pfl": [("CUE (headphones)", "CUE (écouteurs)"), ("Sends this deck to your headphones.", "Envoie ce deck dans tes écouteurs.")],
    "gain": [("GAIN", "GAIN"), ("Sets the level of the song before the fader.", "Règle le niveau de la chanson avant le fader.")],
    "high": [("HIGH", "HIGH"), ("Highs: cymbals and brightness.", "Les aigus : cymbales et brillance.")],
    "mid": [("MID", "MID"), ("Mids: voices and melodies.", "Les médiums : voix et mélodies.")],
    "low": [("LOW", "LOW"), ("Lows: kick and bass.", "Les basses : kick et bass.")],
    "color": [("COLOR FX", "COLOR FX"), ("Amount of the selected Color FX. Center: off.", "Dosage du Color FX choisi. Au centre : rien.")],
    "master_vu": [("MASTER", "MASTER"), ("Level sent to the speakers. Keep it out of the red.", "Niveau envoyé aux haut-parleurs. Garde-le hors du rouge.")],
    "crossfader": [("CROSSFADER", "CROSSFADER"), ("Blends from one side to the other.", "Passe d'un côté à l'autre.")],
    # --- transport
    "play": [("PLAY / PAUSE", "PLAY / PAUSE"), ("Starts or pauses the song.", "Part la chanson ou la met en pause.")],
    "cue": [("CUE", "CUE"), ("Playing: stops and returns to the cue point.", "En lecture : arrête et revient au point cue."),
            ("Paused: sets the cue point.", "En pause : pose le point cue."), ("On the point: plays while you hold it.", "Sur le point : joue tant que tu le tiens.")],
    "loop_half": [("LOOP", "LOOP"), ("Cuts the loop length in half.", "Coupe la longueur de la loop en deux.")],
    "loop_double": [("LOOP", "LOOP"), ("Doubles the loop length.", "Double la longueur de la loop.")],
    "loop": [("LOOP", "LOOP"), ("Turns the loop on or off.", "Allume ou éteint la loop.")],
}

FX = {"ECHO": "fx_echo", "REVERB": "fx_reverb", "FLANGER": "fx_flanger", "ECHO OUT": "fx_echoout", "BRAKE": "fx_brake",
      "SPINBACK": "fx_spinback", "REVERSE": "fx_reverse", "PHASER": "fx_phaser", "VINYL BRAKE": "fx_vinylbrake",
      "TREMOLO": "fx_tremolo", "FILTER LFO": "fx_lfo"}
# (motif cherche dans l'element, bulle) ; le premier qui convient gagne
CLES = [(r"\],waveform_zoom_up<", "zoom_out"), (r"\],waveform_zoom_down<", "zoom_in"), (r"\],waveform_zoom_set_default<", "zoom_reset"),
        (r"mondj_4decks<", "decks"), (r"mondj_aide<", "help"), (r"\],pitch_down<", "key_down"), (r"\],pitch_up<", "key_up"),
        (r"beats_translate_earlier", "grid_earlier"), (r"beats_translate_later", "grid_later"), (r"beats_adjust_slower", "grid_slower"),
        (r"beats_adjust_faster", "grid_faster"), (r"beats_translate_curpos", "grid_here"), (r"bpm_lock", "grid_lock"),
        (r"mondj_centre_0<", "tab_phrases"), (r"mondj_centre_1<", "tab_effects"), (r"mondj_pitch_haut", "pitch_mode"),
        (r"\],keylock<", "keylock"), (r"ddj_\w+page_\d_moins", "page_prev"), (r"ddj_\w+page_\d_plus", "page_next"),
        (r"mondj_pad_mode", "pad_mode"), (r"mondj_section_q", "section_jump"), (r">PadArr<.*_moins<", "length_less"), (r">PadArr<.*_plus<", "length_more"),
        (r"beatjump_\d+_backward", "jump_back"), (r"beatjump_\d+_forward", "jump_forward"), (r"_Stem\d\],mondj_fx", "stem_fx"), (r"_Stem\d\],mute", "stem"), (r"_Stem\d\],volume", "stem_volume"),
        (r"\],beatloop_[\d.]+_toggle", "loop_pad"), (r"mondj_ks_", "keyshift"), (r"mondj_vinyl_\d<", "vinyl"), (r"mondj_master_\d<", "master"), (r"\],quantize<", "quantize"),
        (r"sync_enabled", "sync"), (r"\],pfl<", "pfl"), (r"\],play<", "play"), (r"cue_default", "cue"), (r"loop_halve", "loop_half"),
        (r"loop_double", "loop_double"), (r"beatloop_activate", "loop"), (r"\],rate<", "tempo"), (r"crossfader", "crossfader"),
        (r"\[Channel\d\],volume<", "volume"), (r"\],pregain<", "gain"), (r"parameter3<", "high"), (r"parameter2<", "mid"), (r"parameter1<", "low"),
        (r"QuickEffectRack1.*super1<", "color"), (r"audio_latency_usage", "cpu"), (r"\[Main\],vu_meter", "master_vu"), (r"\[Channel\d\],vu_meter", "vu"),
        (r"\],key<", "key"), (r"\],bpm<", "bpm")]
SEUL = {"MondjRec": "rec", "MondjLimit": "limit", "Visual": "wave", "Overview": "overview", "SectionStrip": "sections", "SectionScroll": "sections_scroll",
        "NumberPos": "time", "TempoInfo": "tempo_info", "MondjPlatter": "platter", "MondjEditMenu": "edit", "MondjPadMenu": "pad_page", "CuePad": "hotcue", "SectionPad": "section_pad"}
OBLIGE = ("PushButton", "KnobComposed", "SliderComposed", "VuMeter")


def poser(xml):
    """Ajoute les <TooltipId> ; refuse un bouton sans bulle."""
    def met(tag, corps, nom):
        assert nom in B, nom
        return f"<{tag}><TooltipId>mondj_{nom}</TooltipId>{corps}</{tag}>"

    for tag in list(SEUL) + ["PushButton", "KnobComposed", "SliderComposed", "VuMeter", "Key", "Number"]:
        def un(m, tag=tag):
            corps = m.group(1)
            if tag in SEUL:
                return met(tag, corps, SEUL[tag])
            if "mondj_clic_" in corps and "mondj_ks_" not in corps:  # pad d'effet : la bulle de l'effet
                return met(tag, corps, FX.get(re.search(r"<Text>(.*?)</Text>", corps).group(1), "fx_roll"))
            for motif, nom in CLES:
                if re.search(motif, corps):
                    return met(tag, corps, nom)
            assert tag not in OBLIGE, "bouton sans bulle : " + corps[:300]
            return m.group(0)
        xml = re.sub(rf"<{tag}>(.*?)</{tag}>", un, xml, flags=re.S)
    xml = re.sub(r"<Label>((?:(?!</Label>).)*?>PadKey<.*?)</Label>", lambda m: met("Label", m.group(1), "keyboard"), xml)
    return xml


def bulle(nom):
    assert nom in B, nom
    return f"<TooltipId>mondj_{nom}</TooltipId>"


def ecrire():
    c = lambda s: s.replace("\\", "\\\\").replace('"', '\\"')
    h = ["// Fichier genere par mondj/outils-skin/bulles.py : ne pas modifier a la main.",
         "// Inclus dans Tooltips::addStandardTooltips(). Textes anglais, traduits par res/translations."]
    for nom, l in B.items():
        h.append(f'add("mondj_{nom}")')
        h += [f'        << tr("{c(en)}")' for en, _ in l]
        h[-1] += ";"
    open(os.path.join(R, "src/skin/legacy/mondjtooltips.inc"), "w", encoding="utf-8").write("\n".join(h) + "\n")
    # traduction francaise
    ts = os.path.join(R, "res/translations/mixxx_fr.ts")
    s = open(ts, encoding="utf-8").read()
    x = lambda t: t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;").replace("'", "&apos;")
    debut, fin = "    <!-- bulles MonDJ -->\n", "    <!-- fin bulles MonDJ -->\n"
    s = re.sub(re.escape(debut) + ".*?" + re.escape(fin), "", s, flags=re.S)
    paires = {}
    for l in B.values():
        for en, fr in l:
            assert paires.setdefault(en, fr) == fr, "deux traductions pour : " + en
    i = s.index("<name>Tooltips</name>\n") + len("<name>Tooltips</name>\n")
    ctx = s[i:s.index("</context>", i)]
    deja = [en for en in paires if f"<source>{x(en)}</source>" in ctx]
    for en in deja:
        vieux = re.search(re.escape(f"<source>{x(en)}</source>") + r"\s*<translation[^>]*>(.*?)</translation>", ctx, re.S)
        print("deja dans Mixxx :", en, "->", vieux and vieux.group(1), "| le notre :", paires[en])
    msgs = "".join(f"    <message>\n        <source>{x(en)}</source>\n        <translation>{x(fr)}</translation>\n    </message>\n"
                   for en, fr in paires.items() if en not in deja)
    s = s[:i] + debut + msgs + fin + s[i:]
    open(ts, "w", encoding="utf-8").write(s)
    subprocess.run(["pyside6-lrelease", ts, "-qm", ts[:-2] + "qm"], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    md = ["# Bulles d'aide", "", "| Français | English |", "|---|---|"]
    for l in B.values():
        md.append("| **" + l[0][1] + "** : " + " ".join(f for _, f in l[1:]) + " | **" + l[0][0] + "**: " + " ".join(e for e, _ in l[1:]) + " |")
    open(os.path.join(R, "mondj/BULLES.md"), "w", encoding="utf-8").write("\n".join(md) + "\n")
    long_ = [(t, len(t)) for l in B.values() for p in l for t in p if len(t) > 62]
    print(len(B), "bulles,", len(paires), "textes ; lignes longues :", long_)


if __name__ == "__main__":
    ecrire()
