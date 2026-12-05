# DDJ1000-BOX (nom de travail : MonDJ)

Version personnelle de Mixxx 2.6 pour le Pioneer DDJ-1000.

- `res/controllers/Mon DDJ-1000 Vocal.midi.xml` + `Mon-DDJ-1000-Vocal.js` : mapping DDJ-1000
  (connexion mode rekordbox, Beat FX logiciels, ecran Beat FX, Pad FX, Echo Out, stems...).
  Base : mapping PR #17174 (`Pioneer-DDJ-1000-scripts-PR17174.js`).
- `res/controllers/Pioneer DDJ-1000 Screens.*` : envoi des infos de decks au service des ecrans des jogs.
- `res/skins/MonDJ` : skin MonDJ (generee par `mondj/outils-skin/gen.py` et `imgs.py`).
- Compilation : `.github/workflows` limite a Windows x64 ; l'installateur (.msi) est publie
  comme artefact de chaque compilation de la branche `mondj`.

Logiciel libre sous GPL-2.0-or-later, comme Mixxx.
