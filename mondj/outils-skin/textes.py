#!/usr/bin/env python3
"""Textes propres a DDJ-1000BOX (hors bulles) : (anglais, francais).
python3 textes.py : met a jour mixxx_fr.ts / .qm (contextes MonDJ et MonDJSkin)."""
import os
import re
import subprocess

R = os.path.join(os.path.dirname(os.path.abspath(__file__)), "..", "..")
SKIN = [("GRID", "GRILLE"), ("\u25c0 beat", "\u25c0 temps"), ("beat \u25b6", "temps \u25b6"), ("Beat here", "Temps ici"), ("Lock", "Verrou"),
        ("EFFECTS", "EFFETS")] + [(f"JUMP : {n} B", f"JUMP : {n} T") for n in (1, 4, 16, 32)]
T = [
    # menu Aide
    ("Help &Bubbles", "&Bulles d'aide"), ("Automatic (Windows language)", "Automatique (langue de Windows)"),
    ("The language will change the next time you open the software.", "La langue changera à la prochaine ouverture du logiciel."),
    # demarrage
    ("Aligning MP3 files (one time only) %1 / %2", "recalage des MP3 (une seule fois) %1 / %2"),
    ("The DDJ-1000 is getting its audio ready…\nTrying again automatically, one moment.", "Le DDJ-1000 prépare son audio…\nLe logiciel réessaie tout seul, un instant."),
    # egaliseur
    ("31-Band Equalizer", "Égaliseur 31 bandes"), ("31 bands", "31 bandes"),
    ("31-band room equalizer (third octave), after the limiter. The volume drops just enough to avoid clipping when a band is raised.",
     "Égaliseur de salle à 31 bandes (tiers d'octave), après le limiteur. Le volume baisse juste assez pour ne pas saturer quand une bande est montée."),
    ("Reset to flat", "Remettre à plat"), ("Preset:", "Préréglage :"), ("Save as…", "Enregistrer sous…"), ("Delete", "Supprimer"),
    ("The preset could not be saved: %1", "Le préréglage n'a pas pu être enregistré : %1"), ("Current setting", "Réglage actuel"),
    ("Overall volume: %1 dB (to avoid clipping)", "Volume général : %1 dB (pour ne pas saturer)"), ("Overall volume: unchanged", "Volume général : inchangé"),
    ("Save preset", "Enregistrer le préréglage"), ("Name (for example Tent):", "Nom (par exemple Chapiteau) :"), ("Equalizer", "Égaliseur"),
    ("“%1” already exists. Replace it?", "« %1 » existe déjà. Le remplacer ?"), ("Delete “%1”?", "Supprimer « %1 » ?"),
    # menus des sections et de la grille
    ("Section: %1  (%2 beats)", "Section : %1  (%2 temps)"), ("Change type", "Changer le type"), ("Lengthen by one bar  (+4 beats)", "Allonger d'une mesure  (+4 temps)"),
    ("Shorten by one bar  (-4 beats)", "Raccourcir d'une mesure  (-4 temps)"), ("Split the section here", "Couper la section ici"), ("Delete the section", "Supprimer la section"),
    ("This is a “1” (downbeat)", "Ici c'est un « 1 » (temps fort)"), ("Undo the flip (original order)", "Annuler le flip (ordre d'origine)"),
    ("Return to the automatic analysis", "Revenir a l'analyse automatique"), ("Structure", "Structure"), ("Analyzing sections…", "Analyse des phrases en cours..."),
    ("No song loaded", "Aucune piste chargee"), ("Beat grid", "Grille (beatgrid)"), ("Move the grid earlier", "Decaler la grille plus tot"), ("Move the grid later", "Decaler la grille plus tard"),
    ("Slower BPM", "BPM plus lent"), ("Faster BPM", "BPM plus rapide"), ("Put a beat at the playhead", "Placer un temps a la tete de lecture"), ("Lock the grid", "Verrouiller la grille"),
    ("Show the grid buttons under the deck", "Afficher les boutons de grille sous le deck"), ("Analyzing…", "Analyse des phrases..."), ("✎  EDIT", "✎  EDITER"),
    # LIMIT
    ("Master compressor-limiter", "Compresseur-limiteur du master"), ("On (nothing can clip)", "Actif (rien ne peut clipper)"), ("Ceiling: %1 on the VU meter", "Plafond : %1 sur le vu-mètre"),
    ("Compression: %1", "Compression : %1"), ("none (limiter only)", "aucune (limiteur seul)"), ("soft (%1 %)", "douce (%1 %)"), ("medium (%1 %)", "moyenne (%1 %)"), ("strong (%1 %)", "forte (%1 %)"),
    ("Current reduction: %1 dB", "Réduction en ce moment : %1 dB"),
    # editeur
    ("No song in this deck", "Aucune piste dans ce deck"), ("● Saved", "● Enregistré"),
    ("Slip: the whole grid earlier (2 ms, Shift = 20 ms). Everything follows.", "Slip : toute la grille plus tôt (2 ms, Maj = 20 ms). Tout suit."),
    ("Slip: the whole grid later (2 ms, Shift = 20 ms). Everything follows.", "Slip : toute la grille plus tard (2 ms, Maj = 20 ms). Tout suit."),
    ("The beat under the playhead becomes a “1”, right here (X).\nThe grid is corrected from this point on; what comes before does not move.\nHot cues, loops, sections and phrases follow.",
     "Le temps sous la tête de lecture devient un « 1 », pile ici (X).\nLa grille se corrige à partir de ce point ; ce qui est avant ne bouge pas.\nHot cues, loops, sections et phrases suivent."),
    ("Grid with a constant tempo (electro, house)", "Grille à tempo constant (électro, house)"),
    ("Grid that follows every real beat (live musicians, changing tempo)", "Grille qui suit chaque vrai temps (musiciens, tempo qui varie)"),
    ("Original: the order of the file (edit the grid and sections here).\nRestructured: the rearranged version, as it plays.",
     "Original : l'ordre du fichier (on y corrige la grille et les sections).\nRestructured : la version restructurée, comme elle joue."),
    ("Previous marker", "Repère précédent"), ("Next marker", "Repère suivant"), ("Average gap between the grid and the kick drum", "Écart moyen entre la grille et les coups de grosse caisse"),
    ("Selected area", "Zone sélectionnée"), ("Name", "Nom"),
    ("Analyzes the sections and phrases again (brand new analysis; your corrections are replaced)", "Refait l'analyse des sections et des phrases (nouvelle analyse, tes corrections sont remplacées)"),
    ("Puts the grid and structure back to what the analysis first found", "Remet la grille et la structure comme l'analyse les avait trouvées"),
    ("Brings back one of the last 3 versions of the sections you corrected by hand", "Ravoir une des 3 dernières versions de tes sections corrigées à la main"),
    ("  (most recent)", "  (la plus récente)"), ("Analyzing again starts a brand new analysis of the song.\n\nAnalyze again?", "Réanalyser refait une analyse toute neuve de la chanson.\n\nRéanalyser ?"),
    ("Analyzing again starts a brand new analysis of the song.\n\nYour corrections (sections, names, flip) will be LOST in the current version. The last 3 corrected versions stay in “Restore my sections ▾”, with their dates.\n\nAnalyze again?",
     "Réanalyser refait une analyse toute neuve de la chanson.\n\nTes corrections (sections, noms, flip) vont être PERDUES dans la version actuelle. Les 3 dernières versions corrigées restent dans « Restore my sections ▾ », datées.\n\nRéanalyser ?"),
    ("Returning to the analysis replaces your corrections with the original analysis.\n\nYou can bring them back with “Restore my sections ▾” (the last 3 versions, with their dates).\n\nContinue?",
     "Revenir à l'analyse remplace tes corrections par l'analyse d'origine.\n\nTu pourras les ravoir avec « Restore my sections ▾ » (les 3 dernières versions, datées).\n\nContinuer ?"),
    ("Sections corrected by hand", "Sections corrigées à la main"), ("Analyze the song again", "Réanalyser la chanson"), ("No song", "Aucune piste"), ("Editor — %1 — %2", "Éditeur — %1 — %2"),
    ("Undo: %1", "Annuler : %1"), ("Redo: %1", "Rétablir : %1"), ("Choose a marker", "Choisis un repère"), ("All 8 Hot Cues (A to H) are already used", "Les 8 Hot Cues (A à H) sont déjà pris"),
    ("Space: play / pause\n← →: one beat (the selected marker, or the playhead)\nShift + ← →: one bar\nCtrl + ← →: Slip by 1 ms (Shift: 10 ms)\nX: Set Downbeat at the playhead\n"
     "1 to 8: hot cue A to H (sets it if empty)\nDelete: remove the selected marker\nCtrl + Z / Ctrl + Y: Undo / Redo\nWheel: zoom · Shift + wheel: scroll\nAlt + drag on the waveform: Slip\n"
     "Overview: click = move the view, double-click = play from here\nDouble-click in the cue track: new hot cue",
     "Espace : lecture / pause\n← → : un temps (le repère choisi, sinon la lecture)\nMaj + ← → : une mesure\nCtrl + ← → : Slip de 1 ms (Maj : 10 ms)\nX : Set Downbeat sous la tête de lecture\n"
     "1 à 8 : hot cue A à H (le pose s'il est vide)\nSuppr : effacer le repère choisi\nCtrl + Z / Ctrl + Y : Undo / Redo\nMolette : zoom · Maj + molette : défiler\nAlt + glisser sur la waveform : Slip\n"
     "Vue d'ensemble : clic = déplacer la vue, double-clic = lecture ici\nDouble-clic dans la piste des cues : nouveau hot cue"),
    # actions de l'editeur
    ("Downbeat moved", "Downbeat déplacé"), ("Downbeat deleted", "Downbeat supprimé"), ("Hot Cue %1 added", "Hot Cue %1 ajouté"), ("%1 %2 added", "%1 %2 ajoutée"), ("%1 moved", "%1 déplacé"),
    ("%1 renamed", "%1 renommé"), ("%1 deleted", "%1 supprimé"), ("Start of %1 moved", "Début de %1 déplacé"), ("This song has no sections yet", "Pas encore de sections pour ce morceau"),
    ("Outside the sections: move the playhead into the song", "Hors des sections : place la lecture dans le morceau"), ("A section already starts here", "Une section commence déjà ici"),
    ("Section %1 added", "Section %1 ajoutée"), ("Selection too short", "Sélection trop courte"), ("Section %1 deleted", "Section %1 supprimée"), ("Phrase added", "Phrase ajoutée"),
    # stems (Preferences)
    ("Separate the songs", "Séparer les chansons"), ("Separate the songs when I load them on a deck", "Séparer les chansons quand je les charge sur un deck"),
    ("The song plays right away. The STEMS pads blink while it is being separated, then light up when the stems are ready.",
     "La chanson joue tout de suite. Les pads STEMS clignotent pendant la séparation, puis restent allumés quand les stems sont prêts."),
    ("Keep the stems on the disk", "Garder les stems sur le disque"), ("Keep the stems for the next time", "Garder les stems pour la prochaine fois"),
    ("Maximum space", "Espace maximum"), ("Used", "Utilisé"), ("Empty", "Vider"), ("Folder", "Dossier"), ("Change…", "Changer…"), ("%1 GB", "%1 Go"),
    ("%1 GB of %2 GB, %3 songs", "%1 Go sur %2 Go, %3 chansons"),
    ("When the space is full, the stems you have not used for the longest time are erased. Your songs are never touched.",
     "Quand l'espace est plein, les stems qui n'ont pas servi depuis le plus longtemps s'effacent. Tes chansons ne sont jamais touchées."),
    ("On the decks", "Sur les decks"), ("Bring back all the stems when I load a new song", "Remettre tous les stems quand je charge une nouvelle chanson"),
    ("Graphics card", "Carte graphique"), ("%1, ready.", "%1, prête."), ("About %1 seconds for a 4-minute song.", "Environ %1 secondes pour une chanson de 4 minutes."),
    ("Getting ready…", "Préparation…"), ("No NVIDIA graphics card was found: the songs cannot be separated on this computer.",
     "Aucune carte graphique NVIDIA trouvée : les chansons ne peuvent pas être séparées sur cet ordinateur."),
    ("The separation could not start. Click OK to try again, or restart the software.", "La séparation n'a pas pu démarrer. Clique sur OK pour réessayer, ou redémarre le logiciel."),
    ("The stem separation is off, or not installed on this computer.", "La séparation des stems est désactivée, ou pas installée sur cet ordinateur."),
    ("Folder for the stems", "Dossier pour les stems"),
    ("Phrase moved", "Phrase déplacée"), ("Phrase deleted", "Phrase supprimée"),
]
assert len({e for e, _ in T}) == len(T) == len({f for _, f in T})


def ecrire():
    ts = os.path.join(R, "res/translations/mixxx_fr.ts")
    s = open(ts, encoding="utf-8").read()
    x = lambda t: t.replace("&", "&amp;").replace("<", "&lt;").replace(">", "&gt;").replace('"', "&quot;").replace("'", "&apos;")
    for ctx, l in (("MonDJ", T), ("MonDJSkin", SKIN)):
        s = re.sub(rf"<context>\n    <name>{ctx}</name>\n.*?</context>\n", "", s, flags=re.S)
        s = s.replace("</TS>", f"<context>\n    <name>{ctx}</name>\n" + "".join(
            f"    <message>\n        <source>{x(e)}</source>\n        <translation>{x(f)}</translation>\n    </message>\n" for e, f in l) + "</context>\n</TS>")
    open(ts, "w", encoding="utf-8").write(s)
    subprocess.run(["pyside6-lrelease", ts, "-qm", ts[:-2] + "qm"], check=True, stdout=subprocess.DEVNULL, stderr=subprocess.DEVNULL)
    print(len(T), "textes,", len(SKIN), "mots de la skin")


if __name__ == "__main__":
    ecrire()
