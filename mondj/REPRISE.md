# Fiche de reprise — DDJ-1000BOX (14 décembre 2026)

À lire au début d'une nouvelle conversation pour reprendre le travail exactement où on était.

## Règles de travail (demandées par l'utilisateur)
- **Plan d'abord, puis attendre « go »** avant toute action (« Tu ne pars à rien sans que je te l'ai dit »).
- Demander la permission avant d'agir sur son ordinateur, puis terminer le travail commencé.
- Tester soi-même dans le logiciel avant de lui donner (ouvrir le logiciel brièvement seulement).
- **Ne jamais approuver une fenêtre UAC de Windows.** Il installe lui-même les .msi.
- Répondre en français. Termes techniques DJ en anglais dans le logiciel.
- Texte petit et fin dans le skin (« pas un logiciel Fisher-Price »).

## Projet
- Dépôt : `Samuel20-blip/DDJ1000-BOX`, branche `mondj` (fork de Mixxx 2.6). Clone de travail : `/home/claude/ddj1000-box`.
- CI GitHub Actions : le .msi Windows prend ~17–20 min ; artefact `mixxx-2.6-beta-NNN-g<hash>-amd64.msi`.
- Contrôleur Pioneer DDJ-1000 ; ordi Windows DESKTOP-GCO7EM1 (GTX 1060).

## Fichiers déployés directement chez l'utilisateur (pas besoin de nouvelle version)
- Skin : `C:\Users\Utilisateur\AppData\Local\Mixxx\skins\MonDJ\` (skin.xml, style.qss) — généré par `mondj/outils-skin/gen2.py` → `res/skins/MonDJ/`.
- Mapping : `C:\Users\Utilisateur\AppData\Local\Mixxx\controllers\Mon-DDJ-1000-Vocal.js` (surcouche de `Pioneer-DDJ-1000-scripts-PR17174.js`) et `Pioneer-DDJ-1000-Screens-script.js`. Mixxx recharge le mapping tout seul quand le fichier change.
- Écrans des jogs : `C:\Users\Utilisateur\Desktop\Mon logiciel DJ\ecrans\ecrans_ddj1000.py` (source : `mondj/ecrans/`) ; redémarrer le logiciel pour le recharger.
- Journal : `C:\Users\Utilisateur\AppData\Local\Mixxx\mixxx.log` (+ .1 à .10) ; lignes `[MonDJ]`.

## Méthode de déploiement (sans rien écraser)
1. `device_stage_files` du fichier installé → noter `mtimeMs`.
2. Vérifier que la copie installée = `git show HEAD:<fichier>` (sinon, comprendre la différence avant).
3. Copier la nouvelle version dans `/mnt/user-data/outputs/vNN/` (dernier dossier utilisé : v40).
4. `device_commit_files` avec `expectedMtimeMs`. Puis commit + push sur `mondj`.
- Banc d'essai Node du mapping : charger PR17174.js + Mon-DDJ-1000-Vocal.js avec des stubs `engine`/`midi` (voir l'historique, ex. tests jog/backspin).

## État au 14 décembre 2026 (tout confirmé par l'utilisateur sauf mention)
- Vue 2/4 decks (bouton en haut ; le libellé = mode actuel), bascule DECK 1/3 et 2/4 du DDJ sans glitch, largeur des panneaux fixe. OK.
- Waveform « petite » = gain (TRIM) bas : comportement normal de Mixxx, gardé tel quel.
- Craquements deck 1 (unités d'effets 2-4 restées branchées après le test métronome) : corrigé, le mapping les débranche au démarrage. OK.
- Jog : backspin (vers l arriere seulement, remontee en rampe, securite 4 s), scratch start et lacher vers l avant = lecture normale tout de suite, rattrapage par la main, bruit ±1 ignore. v40 installee 14 dec. : a confirmer (bug « chanson reste ralentie » apres lacher vers l avant).
- Écran de la jog : needle qui recule avant le début (position signée, un tour = 1800 ms). OK.
- Écrans des jogs s'allument au premier démarrage. OK.
- Grille beat ~90 % justes (recalage MP3 v2 + grilles Engine DJ). Waveforms sans OpenGL (choix de l'utilisateur).
- **Version 570** : pads de section avec QUANTIZE — plus de boucle au ré-appui (saut effacé dès que la tête fait un bond). **À confirmer.**
- **Version suivante (commit « needle de la jog du logiciel »)** : l'aiguille du plateau dessiné dans le logiciel (`WMondjPlatter`, src/widget/wmondjsections.cpp) n'extrapole plus pendant un scratch → plus de sautillement. **À installer et confirmer.**

## Prochaines étapes (dans cet ordre, plan d'abord)
1. **Analyse des phrases** plus précise : l'utilisateur prépare une playlist de chansons dont il a corrigé les sections à la main (faciles et « tricky » ; en hip-hop, « Drop » au lieu de chorus). Comparer l'analyse automatique à ses corrections, trouver les erreurs (demi-temps, temps cachés avant la drop, étiquettes), ajuster, retester sur la playlist avant de compiler. Lui demander le nom de la playlist.
2. Analyse en batch limitée (3 tâches, priorité basse) pour que la souris reste fluide — proposé, pas encore approuvé.
3. Plus tard : Pad FX et backspin comme Virtual DJ, effet Spiral, enregistrements d'effets « mx- », limiteur master, éditeur de grille/structure (déjà très apprécié).

## Notes de l'utilisateur — 14 déc. 2026 au soir (1 h de mix, aucun bug ; v40 OK)
À traiter plus tard (plan d'abord, puis « go ») :
1. **Écran des jogs, tempo :** quand on bouge le pitch fader, l'affichage du BPM/tempo sur les jogs est fluide si la chanson joue, mais saccadé si elle est arrêtée.
2. **Needle de la jog dans le logiciel :** correct, mais pourrait être encore plus doux pendant le scratch.
3. **Pads du skin :** petites différences d'affichage entre deck 1 et 3 (et 2 et 4) ; les pads doivent être identiques.
4. **Couleurs Pad FX1 sur le DDJ :** ne doivent pas être identiques à celles des hot cues ; retravailler les couleurs des pads dans le logiciel pour qu'elles correspondent aux nouvelles couleurs Pad FX.
5. **Effets :** Trans = très bien ; Flanger = surprenant, du mordant, il aime ; Rolls = corrects ; **Enigma Jet = à refaire** ; **Phaser = à refaire** ; Mobius Triangle ressemble beaucoup à un phaser (à revoir).
6. **Ensuite : analyse des chansons** — beaucoup de chansons ont une outro qui n'est pas détectée.

## Corrections de la liste (18 déc.)
- Déjà faits et fonctionnels : limiteur-compresseur master, carrés de hot cues sur les jogs, flipper les sections en direct (glisser). Écran Beat FX sur les jogs : abandonné (pas nécessaire).
- Cues intelligents : se placent bien au début des sections ; le problème vient des sections mal placées (→ analyse des phrases).

## Version du 18 déc. (en cours)
- Noms de sections : Structure (Intro, Outro, Break, Trim), Song Form (Verse, Pre-Chorus, Chorus, Post-Chorus, Bridge, Instrumental), Energy (Breakdown, Buildup, Drop, Groove), couleurs ; pads intelligents : Chorus/Post-Chorus = Drop, Pre-Chorus = Buildup, Breakdown/Bridge = Break, Verse/Instrumental = Groove, Trim = Intro.
- Analyse en batch : 3 tâches max, priorité basse.
- Needle de la jog du logiciel : vitesse réelle + lissage en scratch.
- Écran des jogs : tempo envoyé dès qu'il bouge, même à l'arrêt.
- Decks 3/4 : page SECTIONS (SHIFT + HOT CUE) comme les decks 1/2.
- Backspin : -3 dB (pregain x0,7) pendant que la musique suit le plateau, restauré après (le TRIM bougé entre-temps est gardé).
- Boucle manuelle IN/OUT : 1/2X et 2X déplacent la fin de boucle si la taille n'est pas standard.
- Sans le DDJ : carte son par défaut de l'ordi au démarrage, sans écraser la config du DDJ.

## Prochaine version (demandée)
- Ouvrir l'éditeur depuis la bibliothèque (clic droit « Éditer ») sans charger la chanson sur un deck ; retirer du menu clic droit tout ce qui touche la grille (remplacé par « Éditer »). Gros morceau : l'éditeur (EditSession, SectionControl) est construit autour d'un deck.
- Slip : à tester par l'utilisateur (scratch/backspin + slip surtout).
- Couleurs Pad FX1 (attendre ses couleurs).

## Version du 18 déc. (2e partie, en cours)
- Backspin : la rampe de fin n'est demandée qu'une fois (rampeLancee) ; la base la redemandait à chaque tic → vitesse collée.
- Colonne « Analyse » (ancienne colonne Preview) : point plein = analysée (BPM + sections), anneau = pas encore, arc = en cours ; titre grisé + fine barre pendant l'analyse (mondj::AnalyseEtat, branché sur TrackAnalysisScheduler).
- Clic droit bibliothèque : « Edit... » ouvre l'éditeur sur la chanson via la pré-écoute ([PreviewDeck1]) ; sous-menu BPM et « Effacer > BPM et grille » retirés du menu.
- Bouton VINYL de la skin ([Skin],mondj_vinyl_N) vers 2 h (gauche) / 10 h (droite).
- Pad FX1 : couleurs des hot cues décalées de 4 (DDJ et skin #PadFx1-8, PadReg1/4).
- SLIP : journal ajouté ([MonDJ] SLIP ...) pour diagnostiquer (seul SLIP REVERSE marche selon l'utilisateur).
- Écrans des jogs : quand le DDJ-1000 est passé en veille (souvent pendant qu'on prépare une version), les écrans ne s'allument pas au premier démarrage ; au 2e, OK. À faire : réveiller les écrans (programme ecrans_ddj1000.py) avant l'envoi des données.
- Écrans des jogs (idées, 18 déc.) : la pochette et la barre de temps défilante en bas (avec les carrés des cues) s'affichent DÉJÀ dans DDJ-1000BOX. L'utilisateur voudrait remplacer cette barre par une waveform (à vérifier : le DDJ dessine lui-même cette barre ; chercher si un message permet une waveform à cet endroit, ex. capture USB de Virtual DJ / rekordbox). Nos waveforms sont « pleines » (échelle sur le pic max) → à refaire mieux définies, colorées par sections ; marqueurs de cue en flèche (type de cue à tester).

## Vision à long terme : éditeur de structure / short edits (noté le 18 déc., « beaucoup plus tard »)
Ordre voulu : d'abord l'analyse des phrases (aidée par les stems quand ils seront là), puis l'éditeur de short edits, en même temps ou juste après.
- Vue d'ensemble en haut de l'éditeur avec les cases de sections (comme dans le deck) : glisser pour réordonner, supprimer des parties, dupliquer ; réécoute enchaînée sans trou ; structure enregistrée avec la chanson.
- Short edits : A) dans le logiciel (sauts, original intact) et B) export d'un nouveau fichier audio recollé sur les temps.
- Avec les stems dans l'éditeur : edits du genre acapella in / acapella out, drum in, etc. (« ça va être intense comme éditeur »).
- Sur la jog : garder l'ordre d'origine (needle et barre de temps suivent le temps réel du fichier).
- SLIP (19 déc.) : le bouton SLIP marchait (trace MIDI : slip_enabled bascule) ; c'est Mixxx qui ne revient à la position slip qu'à l'extinction du slip. Le mapping fait maintenant un éteint/rallume (40 ms) à la jog lâchée, à la fin du backspin et à la sortie de boucle. Backspin : HIGH de l'égaliseur à 0,25 (high cut) + -3 dB, restaurés après. À confirmer par l'utilisateur.

## Prochaine compilation (demandée le 19 déc.)
- SLIP : compteur de temps du logiciel (écoulé/restant) qui continue en mode slip (position slip exposée par EngineBuffer, NumberPos branché dessus) ; même chose pour le temps sur l'écran de la jog du DDJ (le needle reste sur le son entendu) — à confirmer avec lui pour la jog.
- Menu Affichage : retirer « Afficher la platine de pré-écoute », « Afficher la section de contrôle des vinyles », « Afficher la section des microphones », « Afficher le menu de réglage du thème » (rien ne s'affiche, inutiles ; micros sur le DDJ). Ajouter « 2 decks / 4 decks ». Proposer de retirer aussi « Masquer automatiquement la barre de menus » (il l'a activée par accident ; Alt la fait réapparaître).
- Contrôle des vinyles : retirer du menu Affichage pour l'instant (choix du 19 déc.), MAIS le DVS/timecode est voulu plus tard : l'utilisateur veut peut-être partager DDJ-1000BOX avec d'autres propriétaires de DDJ-1000 pour avoir des retours, et « tous les logiciels DJ ont du timecode ». DDJ-1000 : DVS sur les entrées phono des canaux 3 et 4. À faire plus tard : section DVS dans le skin, réglage des entrées, vérifier les timecodes reconnus par Mixxx (rekordbox ?).
- Partage public (idée) : penser aussi à l'installateur portable, aux réglages par défaut et à la licence (Mixxx est GPL : le code modifié doit être partagé avec le logiciel).
- Éditeur : l'étiquette « N bars » entre les boutons de zoom restait figée (setSpanBars n'émettait pas zoomChanged, et la mise à jour était sautée à l'arrêt). Corrigé dans le code, à inclure dans la prochaine compilation.
- Éditeur : l'étiquette entre les boutons de zoom affiche « ZOOM » (nombre de mesures en info-bulle). Fait dans le code.
- Phrases (décision du 19 déc.) : retirer les phrases de l'analyse et de l'affichage, garder seulement les sections (les phrases varient trop selon les styles : « trop flafla »). Retirer le compteur de phrases et le remplacer par les cases de sections qui serviront à flipper. Précisé : c'est la barre de l'éditeur sous la vue d'ensemble, avec les marques « 8 · PHRASE, 16 · PHRASE… » qui se chevauchent. On la retire avec les phrases, et cet espace servira aux cases de sections pour les flips (éditeur de short edits).
- Éditeur : le dernier mode de snap choisi (Off/Beat/Bar/Phrase) est gardé d'une ouverture à l'autre (QSettings « DDJ-1000BOX/Editeur »). Fait dans le code. NB : si on retire les phrases, retirer aussi le snap « Phrase ».
- Plus tard (idée du 19 déc.) : personnaliser l'installateur et l'image du logiciel : logo DDJ-1000BOX à la place du logo Mixxx (images de l'installateur WiX, icône .ico de l'exe et du raccourci sur le bureau, écran de démarrage, fenêtre « À propos »). Aussi utile pour un partage public (politique de marque de Mixxx : un fork ne doit pas utiliser le nom/logo Mixxx).
- Logo choisi (19 déc.) : mondj/logo/ddj1000box-source.jpg (dessin au trait blanc sur noir du DDJ-1000 dans une boîte, « DDJ-1000 » sur le côté). À utiliser pour l'installateur, l'icône (exe, bureau, barre des tâches), l'écran de démarrage, « À propos », et une petite icône dans un coin des menus (ex. Réglages). Prévoir une version simplifiée pour les petites tailles (16–48 px : boîte + 2 jogs). Attention au partage public : nom et dessin du DDJ-1000 sont à Pioneer DJ.

## Version du 20 déc.
- Compteurs de temps (écoulé/restant) : position slip quand le slip est actif (VisualPlayPosition::getTrackTime). Sur la jog du DDJ : impossible séparément, le DDJ calcule son needle à partir du temps envoyé → inchangé.
- Menu Affichage : retirés pré-écoute, contrôle des vinyles, microphones, réglage du thème, masquage auto de la barre (+ dialogue d'astuce désactivé, barre toujours visible) ; ajouté « 4 Decks » (case à cocher liée à [Skin],mondj_4decks).
- Phrases retirées : plus calculées ni chargées, règle de l'éditeur sans « PHRASE », snap Off/Beat/Bar, plus d'ajout de phrase.
- Éditeur : « ZOOM » + snap gardé (faits le 19).
- Écrans des jogs : 2e réouverture HID à 15 s et renvois jusqu'à 30 s (veille du DDJ) ; waveform à partir du RMS (98e centile, contraste) au lieu des pics ; colorée par sections (fichiers sections/*.json), recolorée si on édite les sections.
- Écrans des jogs (20 déc., déployé) : chanson restructurée (flip, champ « order » du fichier de sections) → la jog montre le temps de la version restructurée (classe Structure : temps, durée, cue, hot cues, grille et waveform réordonnée).
- Fait dans le code pour la prochaine compilation : « Afficher la pochette » retiré du menu Affichage ; filtre « Phrases » retiré des marqueurs de l'éditeur.
- À suivre : jogs au 1er démarrage (attendre 20 s : 2e réouverture à 15 s) ; waveform du haut « plus saccadée » (tout le temps ou après chargement ? piste : calcul de la waveform des écrans / colonne Analyse).
- Version du 20 déc. (2e) : temps restructuré dans le logiciel (SectionControl publie mondj_flip_decalage / mondj_flip_total ; DeckVisuals s'en sert pour time_elapsed / time_remaining / end_of_track) ; clic droit « Restore original order » sur la bande de sections (deck) et dans l'éditeur ; protection des corrections : copie « .json.manuel » avant d'écrire par-dessus des sections éditées, confirmation avant Re-analyze / Reset to analysis, bouton « Restore my sections ». Écrans : journal des sauts du temps de la jog (diagnostic du scratch en section déplacée).
- L'utilisateur a perdu ses corrections sur 2 chansons de test (réanalyse) : irrécupérables (pas de copie à l'époque).
- Version 593 confirmée par l'utilisateur (tout OK) sauf la fenêtre de confirmation illisible (gris pâle sur blanc).
- Version du 20 déc. (3e, en compilation) : fenêtres QMessageBox au look du logiciel (feuille de style globale dans MixxxMainWindow) ; waveform du haut en version restructurée : WaveformWidgetRenderer::updateMondjFlip() (morceaux en échantillons), positions affichées = ordre restructuré, transformSamplePositionInRendererWorld convertit (temps, cues, boucles), renderer RGB va chercher le morceau du fichier (mondjFromDisplaySample), grille parcourue sur toute la piste en flip, bande des noms (WSectionScroll) suit displayPieces(). Seul le renderer RGB (QPainter) est adapté.
- Version suivante : l'éditeur en vue restructurée (bascule Original / Restructured), 1re étape de l'éditeur de short edits.
- Version 594 confirmée (fenêtre de confirmation, waveform du haut restructurée, hot cues, boucles, scratch en section déplacée : OK).
- Décidé (20 déc.) : n'offrir que la waveform RGB sans OpenGL (liste des types retirée des préférences, retour forcé en RGB au démarrage) ; le code des autres types reste pour l'instant.
- Objectif « plus tard » (le pont) : alléger le logiciel au maximum (léger comme une plume, très performant), comme une version portable allégée : retirer les types de waveform inutilisés, OpenGL, fonctions Mixxx non utilisées, etc.
- Version du 20 déc. (4e, en compilation) : waveform RGB sans OpenGL seulement (type et accélération forcés dans WaveformWidgetFactory, choix cachés dans Préférences > Waveforms) ; éditeur : VIEW Original | Restructured (avant le zoom, grisé sans flip, mémorisé QSettings « vue », défaut Restructured) — m_t0/m_span en temps de la vue, toView/toFile/xAtEnd ; en Restructured : grille, downbeat, limites de sections, BPM, Slip, Fixed/Dynamic bloqués avec le message « Switch to Original to edit this » ; fines lignes ambre aux coupes ; section qui joue plus lumineuse ; Play ▶ / ❚❚ ; clic dans la vue = clavier rendu à l'éditeur (Espace play/pause).
- Plan de l'utilisateur (20 déc. soir) : il teste la 597 demain ; si tout est parfait → les effets (Enigma Jet, Phaser, Mobius Triangle, Spiral, Pad FX / backspin comme Virtual DJ ; comparer avec les enregistrements vdj-* et « Test effets 128 BPM.wav ») ; ensuite les stems pour améliorer l'analyse des sections ; puis fin du projet (allègement, installeur, logo).
- Effets, notes de l'utilisateur (20 déc.) : Pad FX — retirer le Beat Crusher (il le déteste, ne fera pas partie du logiciel) ; Reverb s'arrête sec → doit laisser une queue légère au relâchement du pad ; Phaser du Pad FX sonne bien → comparer avec celui des Beat FX et ceux de Virtual DJ. Proposé : je fais moi-même les enregistrements mx-* (ordi de l'utilisateur, Enregistrer le mix de Mixxx) pendant qu'il fait autre chose — en attente de son accord.
- 21 déc. (matin, ordi de l'utilisateur, il était absent) : enregistrements faits.
  * mx-* (25 fichiers) : banc automatique dans le mapping (mondj/banc-effets/banc-mixxx.js, déclencheur KEY LOCK deck 2, Record Mix vers le dossier des effets ; mapping et préférence d'enregistrement remis comme avant). Les originaux horodatés 2026-12-21_06hXXmXXs.wav/.cue restent dans le dossier (copies renommées mx-*), à effacer.
  * VDJ : vdj-13-mobius-saw-ton-seul / -avec-musique, vdj-14-mobius-tri-ton-seul, vdj-pad-reverb, vdj-pad-reverb-relache (le relâchement n'a pas marché à la souris), vdj-pad-phaser-a-partir-de-40s. Fichiers ratés à effacer : vdj-pad-phaser.wav / (1) (98 octets), essai-bruit.wav, vdj-13-mobius-saw-v2.wav, vdj-13-mobius-saw.wav, « (1) », « (2) ». Config audio VDJ remise sur « Pioneer DDJ-1000 » ; un préréglage « config 1 » a été créé par erreur dans la liste. VDJ enregistre par l'entrée IN 11&12 du DDJ (le son passe par les faders matériels du DDJ).
  * Constats : MOBIUS de VDJ = ton de Shepard (montée sans fin) AJOUTÉ à la musique, harmoniques à l'octave (~300/600/1200/2400 Hz), SAW : une octave toutes les 5 s, TRI : toutes les 2,5 s, ~10 dB sous la musique à 50 % → notre MOBIUS (flanger) est à refaire. Pad Reverb chez nous : la queue meurt en ~0,5 s au relâchement (confirmé) ; Pad Reverb de VDJ bien plus forte (+5 dB, +7 dB graves, +5 dB aigus) que la nôtre (+3). Echo / Low Cut Echo / MT Delay : nos queues durent beaucoup plus longtemps que VDJ (VDJ perd ~25-30 dB/s). Enigma Jet : VDJ coupe beaucoup plus (−12 à −22 dB médiums/aigus) que nous (−0 à −6). Spiral : VDJ +3 dB médiums, nous plat. Trans/Flanger : VDJ ~1,5 dB plus bas. Essais à 100 % non valables (notre effet a gelé le silence d'avant la lecture : monter le niveau après le départ de la musique). PITCH et ROLL : réglages différents, non comparables.
- 21 déc., corrections d'effets (go de l'utilisateur, absent) : MOBIUS SAW/TRI = nouveaux modes MonDJ 11/12 (ton de Shepard, calibré -10 dB sous la musique à 50 %) ; Enigma Jet : le sec part beaucoup plus vite (MONDJ_ENIGMA_DRYPOW 5) ; Spiral +3 dB (kSpiralBoost 2.2) ; Pad Reverb plus forte (envoi 0.85, durée 0.55) et queue de 2,5 s au relâchement (envoi coupé, unité rendue après) ; Beat Crusher retiré : son pad (PAD FX1 page 2 et PAD FX2) = VINYL BRAKE (demande de l'utilisateur). Échos : déjà justes (mon banc était à BEAT 1 au lieu de 1/2). Trans/Flanger : écart ~1,5 dB, laissé.
- 21 déc. 10 h : réenregistrés PITCH (paliers 50→75→100→25→0→50 % à 24/30/36/42/48 s) et ROLL à BEAT 1/2 (fenêtres 24-28 et 36-40 s) : mx-10-pitch-paliers, mx-11-slip-roll-demi, mx-12-roll-demi, vdj-10-pitch-paliers (curseur de l'effet Pitch cliqué à l'écran), vdj-12-roll-demi (Loop Roll, Length 1/2, Strength 100 %). Constats : VDJ Loop Roll = boucle parfaite d'1/2 temps (corrélation 1,0) ; chez nous, dans le banc, le ROLL ne s'est PAS enclenché (sortie = son sec), alors que le DSP hors ligne boucle bien → à vérifier au DDJ (bug du banc ou du logiciel ?). PITCH : nous ±12 demi-tons (75 % = +6, 100 % = +12, 25 % = −6) et −1 à −3,5 dB ; VDJ semble ne monter que (~+2 à 25 %, ~+4 à 50 %, ~+7 à 100 %) et −0,8 dB — mesure VDJ peu sûre (clics à la souris). Fichiers ratés NON effacés (outils : pas de suppression possible) → liste à effacer par l'utilisateur.
- 21 déc. après-midi (go de l'utilisateur) :
  * Trans −1,6 dB, Flanger −2,2 dB, Phaser −1 dB (proportionnel au LEVEL ; mesurés hors ligne = VDJ −1,4/−1,5/−0,6).
  * PITCH : bouton « PITCH ± / PITCH + » dans le panneau BEAT FX ([Skin],mondj_pitch_haut, mémorisé). ± = actuel (±12 demi-tons) ; + = monte seulement 0…+7 demi-tons (≈ VDJ). L'écran montre 0…100 % en mode +.
  * ROLL : côté mapping tout est envoyé correctement (mode 9/10, ON, BEAT, LEVEL, routage) et le DSP boucle hors ligne ; cause du silence dans le banc inconnue → test au DDJ demandé.
  * STEMS (plan, rien de codé) : le GTX 1060 (Pascal, sm_61) n'est plus pris en charge par PyTorch CUDA 12.8+ ; possible avec les roues cu126 (jusqu'à PyTorch 2.14) ou, mieux pour un logiciel livré, Demucs (htdemucs) exporté en ONNX + ONNX Runtime DirectML (toute carte DirectX 12, sans CUDA). Séparation faite une fois à l'analyse (processus à part, en arrière-plan), stems gardés en cache (.stem.mp4 que Mixxx 2.6 sait lire → les boutons DRUMS/BASS/OTHER/VOCALS de la skin marchent) ; l'analyse des sections utilise l'énergie voix/batterie (entrée/sortie de la voix, drum in, outro).

## Version du 21 déc. au soir (build 604+) — retours du test de 17 h 52
Diagnostic enregistré dans Mixxx (banc 3, piste Animals 130 BPM) : l'écho Pad 1/2 répète bien à 231 ms,
le roll Pad 1/2 boucle bien à 230,8 ms et revient à la bonne place. Causes trouvées et corrigées :
- **Beat FX qui reste à 120 BPM** : sur MASTER, l'effet MonDJ n'avait pas la grille ; il prenait le BPM du
  mapping, fixé au moment du choix de l'effet (120 si rien ne jouait). Le moteur donne maintenant au
  MASTER le tempo ET la phase du deck qui joue (enginemixer.cpp applyMainEffects) ; le mapping
  rafraîchit aussi le BPM de secours toutes les 500 ms.
- **Temps figé à -0:00 et piste qui flashe rouge** : la position slip restait à l'ancien endroit (fin de
  piste) après un CUE / clic / chargement / hot cue avec SLIP allumé. EngineBuffer::setNewPlaypos
  déplace maintenant la position slip (sauf pendant une boucle ou un roll) ; les sauts du flip la font
  suivre aussi (LoopingControl::mondjTriggerReached) ; garde-fou dans VisualPlayPosition.
- **Echo / MT Delay / Spiral / Reverb (Beat FX) finissaient sec** : queue après OFF dans le DSP
  (MT Delay se renourrit, ~2 s ; arrêt doux après 6 s si gelé à 100 %).
- **Pad Echo** : queue au relâchement (comme la reverb). **Echo Out** : moins mince/métallique.
- **Pad Flanger « comme un trans »** : balayage lent (16 temps), plus doux.
- **Pad Reverb** : retour aux anciens réglages, queue gardée.
- **UNIT 4** : plus de Beat Crusher (case 2 vide). **VINYL BRAKE** : freinage + craquements/souffle
  (effet MonDJ mode 13) qui ralentissent avec le disque.
- **Pitch** : courbe douce, ±5 demi-tons max (mode ±), +5 max (mode +).
- **Mobius** : plus brillant (centre ~1,5 kHz).
- Éditeur : lecture en vue restructurée qui suit le nouvel ordre ; Re-analyze avertit que les
  corrections sont remplacées ; « Restore my sections ▾ » = menu des 3 dernières versions datées ;
  cadres SNAP/Slip/ANALYZE/VIEW moins hauts ; icône pause fine.
- Préférences : choix de la vue d'ensemble et section Stem cachés.

## 21 déc. 20 h — à faire dans la PROCHAINE version (compilée)
- Re-analyze : l'avertissement n'apparaît pas (il n'apparaît que si `edited`) -> toujours avertir
  quand la chanson a des corrections OU un flip (order non vide).
- Phaser du Beat FX : plus d'attaque (comparer à vdj-09-phaser).
- BPM de l'effet affiché dans la skin (et sur l'écran du DDJ si on trouve le format).
- Moteur (TEST D) : slip suit les déplacements à l'arrêt + tempo MASTER. NE PAS reprendre la version
  604 du moteur (LoopingControl/readahead) : elle bloquait le moteur audio (aucune piste ne chargeait).
- UNIT 4 : remplacement à choisir par l'utilisateur.
- Pads : la page 2 de PAD FX1/FX2 = page 1 (le DDJ était sur la page 2 sans que la skin le montre).
- (21 déc. 21 h) Phaser du BEAT FX à retravailler (l'utilisateur trouve aussi celui de Virtual DJ décevant) :
  plus d'attaque, aller chercher les mids et les lows (kPhaserLo 480 Hz trop haut ?).
- Écran BEAT FX du DDJ : le BPM = message `00 0C 00 00 n3 n2 n1 n0 00 00` (BPM x 100 en 4 chiffres hexa,
  un par octet). Envoyé par le mapping toutes les 500 ms quand il change.

## 21 dec. 22 h 50 (v80)
- Skin : colonnes fixes (tempo 72f, pads 312f, jog 156f), pads centres entre fader et jog en miroir
  (ecarts mesures ~43 px des deux cotes) ; boucle centree sous les pads ; CUE au bord des pads.
- Echo Out : un seul appui ; le temps en cours entre dans l'echo, coupe a la fin du temps
  (si < 1/4 de temps restant, le temps suivant au complet) ; relachement ignore.
- 22 h 58 : pad Reverb plus clair pour les vocaux (decay 0.70, bandwidth 0.70, damping 0.60, envoi 0.48) ;
  reverb du spin back garde a 0.19. A FAIRE quand le pad Reverb sera au gout du DJ : porter le meme
  reverb et le flanger du pad dans le Beat FX (nouvelle version compilee).
- 23 h 10 : montee du pad Reverb en S sur 0,25 s jusqu'a 90 %, puis glisse a 100 % sur 1 s (pas de 20 ms).
- 23 h 15 (v81) : selecteurs de temps sur les pads FX (comme Beat FX) : REVERB queue 2/4/8 T (defaut 4,
  fondu sur le dernier temps via le mix de l'unite), FLANGER 1-16 T (defaut 8), PHASER 1/4-4 (defaut 1).
  Skin : seulement les fleches dans les cases REVERB, FLANGER, PHASER.
- 23 h 25 (v81b) : Beat FX REVERB / FLANGER / PHASER = effets de base Mixxx avec les reglages des pads
  (mapping seulement). REVERB : montee en S a ON, queue au OFF = temps du DDJ (1-16 T), fondu sur le
  dernier temps ; unite en Dry+Wet pour le reverb, sec/humide pour flanger/phaser.
  A FAIRE au prochain allegement (version compilee) : retirer les modes MonDJ 4 (reverb), 7 (flanger),
  8 (phaser) de mondjbeatfxdsp, devenus inutilises.

## 22 dec. 17 h 15 (v82)
- Decks 1/3 et 2/4 : l'affichage suit le deck que le DDJ joue (suivreDeck) ; a l'ouverture, essai de
  remise du DDJ sur DECK 1/2 (note 0x72 en sortie, NON CONFIRME). Le DDJ envoie toujours la note du
  canal 3 ou 4 pour DECK, jamais l'etat.
- Journal « REGLAGES » (DIAG_REGLAGES) : flanger / phaser, pad contre BEAT FX. A couper apres comparaison.
- Skin : « T » enleve dans les selecteurs de temps des pads.

## 22 dec. 17 h 45 (v83)
- Beat FX REVERB / FLANGER / PHASER : cause trouvee dans le journal. Mixxx charge l'effet apres la fin du
  script, avec ses valeurs d'usine : nos REGLAGES etaient perdus. reglerBfxCommePad() les renvoie apres
  chargement (60 a 1000 ms, a ON, puis toutes les 500 ms).
- MASTER : le moteur (TEST A) ne donne pas beat_length a l'effet -> temps convertis en secondes par le
  mapping. METTRE MASTER_SANS_TEMPO = false avec une version compilee basee sur TEST D.
- Decks a l'ouverture, comme Virtual DJ : l'affichage prend le deck du DDJ (canaux entendus dans les
  positions envoyees a la connexion ; sinon demande 9F 09 7F). La remise par la note 0x72 ne marche pas : retiree.

## 22 dec. 19 h 15 (v84)
- Effets des pads et du Beat FX (REVERB, FLANGER, PHASER) : VALIDES par le DJ, ne plus y toucher.
- Decks a l'ouverture : le DDJ envoie les positions des 4 decks, impossible de deviner l'actif. Le deck
  affiche est maintenant garde d'une session a l'autre (attributs persistants mondj_cote_g / _d du skin).
  Limite : si le DDJ est eteint entre-temps, l'affichage se corrige au premier geste.
- Journal REGLAGES coupe (DIAG_REGLAGES = false).

## 22 dec. 21 h 35 : CH2 contre MASTER (enregistrement 2026-12-22_21h26m16s.wav, 1 temps, 100 %)
- PITCH : CH2, MASTER et CH2 bis identiques au bit pres. ENIGMA JET : idem (passage parti pile sur le temps).
- PHASER : meme vitesse (2,13 Hz = 1 temps), meme couleur ; seule la phase du LFO change (remise a 0 a
  l'allumage). CH2 differe de CH2 bis autant que de MASTER.
- ENIGMA en vrai : CH2 suit la position du temps, MASTER non (free run) -> balayage decale.
- A FAIRE (version compilee) : donner tempo ET position du temps au MASTER (TEST D), et caler la phase du
  LFO du phaser sur le temps au lieu du moment de l'appui.
- Le DJ entend quand meme une difference au PITCH : verifier si le DDJ ajoute son propre effet sur MASTER.

## 22 dec. 22 h (v85, VERSION COMPILEE a tester)
- Moteur : code de la 604 qui bloquait le chargement RETIRE (fichiers de TEST D). Slip suit les
  deplacements a l'arret ; MASTER recoit tempo + position du temps. [Master],mondj_master_tempo = 1 dit au
  mapping de ne plus convertir (le meme mapping marche avec TEST A).
- Couleurs : deck 3 corail #ff7a5c, deck 4 vert lime #9bdc4a (jog, numeros, tranches, etiquette editeur).
- Editeur : Re-analyze demande toujours confirmation. BUG corrige : Re-analyze effacait les corrections SANS
  garder de copie (forget) ; Reset aussi garde maintenant une copie, meme pour un simple flip.
- Menage : modes MonDJ 4, 7, 8 retires (autres modes identiques au bit pres, 176 essais).
- Phaser : NON modifie (partage avec le pad).

## 22 dec. 22 h 20 : v85 (msi 629) NE CHARGE PAS LES CHANSONS (comme la 604)
- Cause : enginemixer.cpp applyMainEffects parcourait m_activeChannels, dont la place 0 est nullptr quand il
  n'y a pas de deck maitre du tempo -> plantage du moteur audio au premier bloc. Meme code dans 604 et TEST D.
- Corrige dans le code (saute les places vides), PAS ENCORE COMPILE : le DJ a demande d'attendre.
- Avant la prochaine version : faire passer les tests du moteur (build.yml, etape Test desactivee) avec un
  essai « aucun maitre, charger une chanson ». Ne plus livrer un changement du moteur sans ca.
- Version a utiliser en attendant : TEST A (605).

## 22 dec. 22 h 40 (v86, mapping seulement ; PAS pousse : un envoi lance une compilation)
- COLOR FX PITCH = pitch du BEAT FX (+/- 5 demi-tons, meme courbe). COLOR FX FILTER facon Pioneer : 20 kHz ->
  90 Hz a gauche, 20 Hz -> 9 kHz a droite, resonance Q 1,8 des 20 % de la course, 1,2 au bout (objet FILTRE).
  Reglages reappliques apres le chargement tardif de l'effet. Aucun chiffre officiel Pioneer trouve.
- Demandes en attente (version compilee) : zoom +/- de l'editeur comme la molette ; waveform lisse au zoom max.
- PISTE : le projet GitHub DJVega70/vega-dj dit que les Beat FX MATERIELS du DDJ-1000 agissent sur MASTER avec
  un logiciel MIDI. A verifier avec notre connexion rekordbox (couper notre effet sur MASTER et ecouter).

## 22 dec. 22 h 45 (v87, version compilee)
- Panne 604/629 corrigee (place vide du deck maitre). Test automatique MondjMoteurTest : ouvrir le moteur,
  charger et jouer une chanson ; BLOQUE la version si echec. Branche « preuve-panne » = meme code avec la
  panne remise, pour verifier que le test l'attrape (a supprimer ensuite).
- Editeur : boutons et touches +/- = crans de molette autour de la tete de lecture, repetition si on garde
  enfonce ; waveform en courbe lisse au zoom serre (moins d'un point par pixel).
- MASTER sur le DDJ (fil VirtualDJ 227597) : effets du logiciel si tout est USB ; le DDJ prend le controle des
  qu'une source analogique entre dans le master. Chez le DJ : tout sur USB A.
- Idees retenues a proposer : ECHO chaud (repetitions filtrees + saturation), effet sur la voix seulement (stems).

## 23 dec. 18 h (v88, mapping deploye + version compilee)
- BUG du TRANS / ENIGMA JET (depuis le 21 dec. au soir) : en venant de REVERB, FLANGER, PHASER ou PITCH, l'effet
  MonDJ se recharge APRES le script avec ses valeurs d'usine (mode 1) : la roulette disait TRANS, on entendait
  l'ECHO (metallique a 1/16, continue fader ferme). Corrige : mode renvoye a ON et a 60/200/500/1000 ms.
- FLANGER du Beat FX : dosage et resonance montent de 0 a 100 % (50 % = maximum d'avant). Pad inchange.
- TRANS facon Pioneer : doux en bas, net en haut, duree des coupures par LEVEL/DEPTH, bords de 9 ms minimum.
- ENIGMA JET refait : flanger sans fin a trois voix (methode « barberpole », DAFx-15). BEAT = une octave. Valeurs
  negatives = descend (mode 14, [Mondj],jet_down ; pages 52-62 de la skin).
- PITCH refait (mondjpitchdsp.h) : une seule tete de lecture, raccords par ressemblance, attaques protegees.
  Avant : deux tetes a 30 ms = tout en double. Il reste des doublons courts aux extremes (+5 demi-tons).
- TRANS / JET : meme compte de temps pour les channels et MASTER.
- Test bloquant EffetsSains ajoute.
- Idees du projet lewinfox/earshot (MIT) : courbes de LEVEL/DEPTH du flanger et du trans ; aucun code copie.
- Casque : TRANS, FLANGER, PHASER, PITCH s'entendent au CUE sur le vrai DDJ ; ECHO, REVERB, ENIGMA JET non.
- SUITE : les stems (demande du DJ, il en a assez des effets).

## 23 dec. 20 h 30 (v89 : mapping deploye ; moteur PRET mais PAS pousse, le DJ veut ajouter d'autres choses)
- Approuves : FILTER, DUB ECHO, FLANGER, TRANS. Ne plus y toucher.
- PITCH : l'arrondi au demi-ton est button_parameter1 (on ecrivait dans parameter3) ; courbe x^1,5.
- PHASER du Beat FX : 50 % = ancien 100 %, puis resonance ; gain de rattrapage (parametre 6, moteur [Mondj],jet_down = 2).
- ENIGMA JET : force 5,7 -> ~8,4 dB a 100 %, musique qui recule, volume rendu.
- ECHO / LOW CUT ECHO : a ON, part vide et ramasse le premier BEAT apres l'appui (comme le pad ECHO OUT).

## 23 dec. 20 h 50 (v90 : mapping deploye ; moteur v89 toujours PAS pousse)
- PITCH et PHASER approuves. SHIFT + pad FX a temps reglable = valeur suivante, en boucle (sans jouer l'effet).
- Potard COLOR FX : FILTER / PITCH deplacent de nouveau super1 (affichage), parametres detaches de lui.
- Journal « FADER 4 » (il s'est leve puis baisse seul : poussiere probable, le code n'y touche pas).
- Rolls des pads : deja des slip rolls (confirme par le DJ). Il trouve le retour de la musique agressant, surtout
  apres un 1/16 et en enchainant les pads. PROPOSE, pas approuve : retour sur le temps + fondu.

## 23 dec. 21 h (v91 : mapping deploye ; moteur v89 toujours PAS pousse)
- SHIFT + pad FX et potard COLOR FX approuves.
- ROLLS des pads : au relachement, retour au prochain demi-temps (ROLL_GRILLE, ROLL_AVANCE) ; un autre roll pendant
  l'attente prend la suite. A FAIRE si encore sec : fondu ~30 ms au retour (moteur).

## 23 dec. 21 h 45 (v92)
- Rolls approuves. Toujours quantizes au depart, meme QUANTIZE eteint (commandeRoll).
- SPIRAL refait : reverberation en boucle au BEAT (avant : 2 BEAT, -15 dB), hauteur qui glisse, ramasse le beat apres
  l'appui. ECHO chaud : abandonne (il aime l'ECHO actuel). Allegement : version a part.
- Logo : a faire approuver AVANT de l'integrer (installateur, icone, ecran de demarrage).

## 23 dec. 22 h 30 (v93 : code pret, PAS pousse, extraits envoyes au DJ)
- Son geste : il part l'echo juste AVANT le temps voulu, LEVEL/DEPTH a 50 %, et baisse le fader.
- ECHO / LOW CUT ECHO : 50 % = pad ECHO OUT (0,9 / retour 0,68) ; musique toujours entiere ; le moteur retient le
  fader pendant le beat ramasse ([ChannelN],mondj_fader_hold, 2 temps max, securite 2,5 s ; jet_down = 3).
- SPIRAL : 75 % = ancien 25 %. ENIGMA JET : souffle (kJetAir) qui part et revient une fois par BEAT.
- Approuves : PHASER, rolls quantizes, logo + icones. NOM : KILOBOX propose, pas encore choisi.
- Fader 4 du DDJ : fausses valeurs confirmees par le journal (0 -> 5 -> 0 %) ; il va nettoyer au DeoxIT.

## 23 dec. 22 h 45 (v94)
- Approuves sur extraits : ECHO, LOW CUT ECHO, SPIRAL ; ENIGMA JET avec souffle leger, un peu plus bas (kJetAir 0,4).
- Logo integre (mondj/logo/integrer.py [NOM] refait toutes les images) ; image de Noel de Mixxx retiree du demarrage.
- NOM : le DJ cherche le sien ; garder DDJ-1000BOX en attendant.

## 23 dec. 23 h 40 (v95, mapping seulement, PAS POUSSE)
- ECHO / LOW CUT ECHO allume + fader ferme d'un coup : `ramasserAuFader` retient le fader jusqu'a la fin du temps suivant
  et refait partir la boucle a neuf juste avant ce temps. Fader ferme APRES le temps : boucle en cours (1re repetition plus faible).
- Les deux echos partent a BEAT 1 ; les autres effets retrouvent leur BEAT. Journal : « AU FADER ».
- Bancs : banc-echo-fader.js (mapping), banc-echo-fader.cpp (son).
- A FAIRE (pas encore de go) : SPIRAL trop faible a 50 % (-14 dB), muette avant le 1er BEAT, 16/32 temps hors temps (memoire 4 s) ;
  ENIGMA JET negatif : le souffle doit descendre avec le jet, et baisser encore. Extraits d'abord.
- REC (approuve 23 h 41, pour la prochaine version compilee) : barre du haut, toujours visible : bouton REC + compteur + petit vumetre du signal
  enregistre. Pas de mode AUTO. Clic : si du son sort au MASTER, part tout de suite (rouge fixe) ; sinon clignote et attend le son
  (tampon d'avance pour garder l'attaque). Reclic : arrete, ou annule sans fichier. Montrer l'image avant.
- 23 h 50 : son test (deck arrete, un coup de CUE) refait hors ligne : l'ancien Beat FX ECHO rendait -6,7 dB puis -3,4/temps contre -4,4 puis -5,2 pour le
  pad, et -22 dB a 100 % (le son n'entrait plein que le 1er beat apres ON). NOUVEAU echo() : a 50 % identique au pad ECHO (ecart -120 dB), envoi toujours
  plein, garde-fou de boucle. Commite, PAS POUSSE : attend son oreille (extraits 1 et 2) puis son go pour compiler. Banc : banc-echo-pad.cpp.
- 23 h 48 : il n'entend AUCUNE difference entre les 3 parties de l'extrait 1 -> ma simulation ne reproduit pas ce qu'il entend. 100 % trop fort :
  baisse (retour 0,80, dosage 0,75). Mapping TEMPORAIRE v96-essai envoye sur son PC : au demarrage de l'enregistrement du mix (deck 1 charge, arrete),
  il joue seul pad ECHO + CUE puis Beat FX + 2 CUE et arrete l'enregistrement. A REMPLACER ENSUITE par la version du depot.

## 23 dec. 23 h 58 : LA CAUSE (enregistrement sur son PC, essai automatique)
- Pad : retour a 20046 echantillons (1 temps a 132). Beat FX 642 : 43636 = le meme temps a 96000 Hz. Mixxx construit les effets a 96000 Hz
  (engineeffect.cpp, kInitalSampleRate) ; BeatFx gardait cette valeur. TOUS les temps x 2,18 depuis toujours : ECHO, LOW CUT ECHO, MT DELAY,
  SPIRAL (muette a 4 temps), ENIGMA JET (« ne suit pas le temps »), MOBIUS, ROLL. Mes extraits, eux, tournaient a 44100.
- Corrige : setSampleRate() au premier bloc ; test bloquant EchoRevientSurLeTemps. TRANS et vinyle gardent expres l'ancien son (approuves a l'oreille).
  PITCH a le meme defaut (mondjpitchdsp.h) mais il est approuve tel quel : ne pas toucher sans lui en parler.
- Le dosage reel de l'unite du pad est 1 (pas 0,6) : ECHO a 50 % = dosage 1, retour 0,55. Commite, PAS POUSSE.

## 24 dec. 0 h 15 : retouches a approuver sur extraits (v99), RIEN COMPILE (il l'a demande : « compile rien, j'ecoute avant »)
- f036709 a ete pousse a 23 h 58 puis la compilation ANNULEE. Ne pas pousser sans son go.
- ENIGMA JET approuve a 75 % : ce caractere partout, 50 % = l'ancien 75 %. SPIRAL : le son de la boucle tourne (pan + aigu -> grave -> aigu, un tour =
  2 BEAT), plus fort. ECHO / LOW CUT / MT DELAY : changer le BEAT ne glisse plus (son metallique), fondu 20 ms. TRANS et PITCH : intouchables.
- 0 h 13 : ECHO approuve (fondu au changement de BEAT). SPIRAL inversee (grave -> clair, max 1,6 kHz). ENIGMA JET : musique intacte, jet AJOUTE par-dessus ;
  extraits v100, choix A (m_jetMusic 0, m_jetSweep 4,5) ou B (0,4 / 3) a mettre dans le .h. Rien pousse.
- 0 h 19 : ENIGMA JET version B ADOPTEE (« unique, on ne touche plus »). SPIRAL : bonne piste, couper les mids et les attaques ; extraits v101
  A (m_spinOct 3,0 / m_spinCut -9) ou B (2,4 / -18, valeurs du .h). Rien pousse.
- 0 h 23 : SPIRAL A ADOPTEE (« une tornade, vraiment genial », m_spinOct 3,0 / m_spinCut -9). Tous les Beat FX approuves sur extraits -> pousse et compile (v102).
  Ensuite : bouton REC (plan approuve), puis stems.

## 24 dec. 1 h : version 650 (ba218be) essayee sur le DDJ
- APPROUVES, NE PLUS TOUCHER : ECHO (= pad), LOW CUT ECHO, geste au fader, SPIRAL (« vraiment parfait »). Verifie bit a bit apres les retouches ci-dessous.
- Extraits v103 a approuver (rien pousse) : ENIGMA JET continue quand le BEAT change (CycleClock) ; MT DELAY m_mtCut A -6 / B -10 dB ;
  MOBIUS suit enfin BEAT (SAW : 1 octave = 1 BEAT, TRI deux fois plus vite). Le rapport SAW/TRI garde la mesure de Virtual DJ.
- 1 h 22 : MT DELAY B ADOPTE (-10 dB). ENIGMA JET : CycleClock part au temps le plus proche du ON et finit pile sur un multiple du BEAT (ecart 0,001 temps).
  MOBIUS : BEAT 1 = 8 temps par octave (table), TRI deux fois plus vite. Extraits v104, rien pousse.
- 1 h 27 : TOUS LES BEAT FX APPROUVES (MOBIUS, ENIGMA JET compris) : ne plus toucher. REC : image d'abord, puis tout compiler ensemble.

## 24 dec. 1 h 45 : v105, REC + tous les Beat FX approuves, pousse et compile
- WMondjRecButton (<MondjRec>), mondjrecstart.h (attente du premier son, 0,1 s d'avance), [Recording],mondj_seconds, [Recording],vu_meter (signal enregistre).
  Statut RECORD_READY = en attente ; reclic annule sans fichier. Test bloquant RecPartAvecLaMusique.
- Barre du haut : ZOOM, 2 DECKS, REC, LIMIT = 24 px, contour #2f3036, rayon 5.

## 24 dec. 11 h : « gros problemes » (ON/OFF qui flashe, ecran fige, effets hors temps, TRANS qui coupe mal)
- PAS les effets : le DDJ avait DECROCHE du mode rekordbox (il lache apres 2 s sans keepalive) et remettait SES effets par-dessus. Demarrage a froid :
  3,2 a 3,7 s entre « port libere » et l'ouverture du DDJ par Mixxx (logs 10:30 et 10:43) ; a chaud 0,5 s (soirs approuves).
  Signature dans mixxx.log : « OFF tardif du DDJ ignore (3 ms) » et OFF->ON immediat.
- mondj/lanceur/connexion_ddj.py : prechauffe les fichiers de controleurs, libere le port 0,12 s plus tard, ecrit le trou mesure dans connexion_ddj.log.
- A PROPOSER : faire la connexion dans Mixxx (portmidicontroller.cpp), plus aucun trou possible. Pas encore de go.

## 24 dec. 11 h 30 (v107, commite, PAS POUSSE : il ecoute d'abord)
- Lanceur OK sur son PC : relais 0,50 s, 0 rebond / 16 ON. Tous les effets approuves de nouveau.
- ENIGMA JET : 50 % et moins identiques bit a bit ; 75 % +3,6 dB, 100 % +4,7 dB (kJetMore, resonance).
- PHASER du BEAT FX : cale sur le temps (CycleClock), pics sur les temps meme si le BEAT change. Pad PHASER intact (makeup = 0).
- mondjrekordboxlink.h : si le DDJ annonce 0x11 (decroche), Mixxx refait la connexion seul, meme en plein set ; [Mondj],ddj_relie previent le mapping
  (MOTEUR_FX 4). Messages identiques a connexion_ddj.py. Jamais essaye sur le vrai DDJ. Essai propose : debrancher/rebrancher, demarrage a froid.
- 11 h 19 : PHASER et ENIGMA JET approuves, GO : pousse et compile.
- 11 h 56 : version 657 OK ; jogs (ecrans) partent du premier coup (avant : ouvrir 2 fois). EFFETS FERMES, NE PLUS TOUCHER.
  Demande : egaliseur principal (Preferences > Table de mixage) a 16 ou 32 bandes. Plan d'abord.
- 12 h 07 : GO egaliseur 31 bandes (pas de 16), Preferences seulement, APRES le limiteur (son choix), prereglages nommes, volume compense. Image avant de compiler.
- 12 h 35 : egaliseur 31 bandes ecrit (mondjeq31dsp.h, mondjeq31effect, dlgprefmixer), commite, PAS POUSSE : image envoyee, attend son go.
  Apres le limiteur, hors REC, volume = -(sommet de la courbe) - 0,05 dB. Prereglages : %LOCALAPPDATA%\Mixxx\mondj-egaliseur.json.
  PIEGE : l'effet reste HORS de VisibleEffects (sinon EFFET{} du mapping se decale). 31 parametres seulement pour [OutputEffectRack_[Master]_Effect1].
- 12 h 16 : GO compile + Preferences au ton du logiciel : res/mondj/preferences.qss + mondjPalette() (dlgpreferences.cpp). Apercu : mondj/banc-eq/apercu-preferences.py.
- v108 = version 661 (run 51635319865, commit eb68dec) compilee, a installer par lui. Suite proposee : essai des stems (attendre son go).
- 24 dec. 13 h 44 (v109, sans compilation) : aiguille des ecrans des jogs fluide pendant scratch / spin. Le JS des ecrans envoie scratch2 (flag 16 + 3 octets), ecrans_ddj1000.py fait tourner l'aiguille a cette vitesse (position_disque). Lecture normale inchangee. Banc : mondj/ecrans/banc-aiguille.py. Retour arriere : commit precedent. NE PAS POUSSER seul (lance une compilation) : partira avec la prochaine version.
- Egaliseur 31 bandes, Preferences noires et allumage des jogs : APPROUVES, ne plus toucher. Suite : stabilite.
- 24 dec. 14 h 25, MENU PREFERENCES (plan, attendre son go) : enlever Couleurs, Diffusion en direct, Modplug, Effets (« memes effets peu importe le controleur »), Detection de battement (analyse bonne a 99 %). Garder Controle vinyle (DVS du DDJ-1000 plus tard), Materiel sonore, Auto DJ, Interface (langue : distribution aux anglophones ; revoir toutes les bulles d'aide « sans flafla »). Bibliotheque : simplifier, y deplacer « Exporter vers Engine DJ » (menu Bibliotheque), afficher la bibliotheque Engine DJ. Controleurs : regrouper les ports du DDJ, cacher souris etc. A preciser : Formes d'onde, Detection de tonalite, Normalisation.
- 14 h 34 : GO pour preparer (sans compiler). FAIT, commit local NON POUSSE : pages Couleurs/Effets/Battement/Tonalite retirees ; Diffusion et Modplug hors compilation (build.yml) ; Controleurs = une ligne d'etat + case « avance » ; Bibliotheque et Formes d'onde simplifiees ; export Engine deplace dans Preferences > Bibliotheque ; traductions fr (.ts + .qm via pyside6-lrelease). Normalisation gardee. But : « cle en main », pour des gens qui ne connaissent pas les logiciels de DJ.
- A FAIRE ensuite : lire la bibliotheque Engine DJ ; langue / bulles / « Mixxx » dans les textes ; valeurs par defaut d'une installation neuve = celles de l'utilisateur (comparer son mixxx.cfg, avec sa permission) ; mapping du DDJ active d'office ; ou choisir la notation de tonalite (Camelot / classique) ?
- 14 h 49 : KEYFINDER SEULEMENT (Queen Mary tonalite efface ; qm-dsp reste pour les BATTEMENTS, ne pas y toucher). Les chansons dont la tonalite vient de Queen Mary (sous-version « qm-keydetector ») sont refaites a la prochaine analyse ; les tonalites des tags ou saisies a la main restent. Affichage de la tonalite : choix dans Bibliotheque (les deux / Camelot / classique, defaut les deux). Page Tonalite effacee. NON COMPILE, NON POUSSE.
- 14 h 52 : affichage de la tonalite : Camelot par defaut, classique au choix (plus de « les deux »).
- 14 h 54 : GO compiler la version « menus », il teste, puis fait sa longue seance.
- Version 668 (run 51656721439, f5a1627) compilee, 7/7 tests MonDJ. A installer et tester par lui, puis longue seance.
- 15 h 19 : 668 testee et approuvee par lui (jogs, spins, menus, controleurs, bibliotheque, bouton Engine). Skin verrouillee : le logiciel charge toujours MonDJ (LateNight seulement en secours), choix de skin et agrandissement caches dans Interface. AVANT : une installation neuve ou « Retablir les defauts » dans Interface mettait LateNight ! NON COMPILE, NON POUSSE : partira avec les corrections de sa longue seance.
- 15 h 26 : TV 4K = « gros et coupe ». Ajustement automatique au demarrage (src/util/mondjecran.h, main.cpp) : si l'ecran PRINCIPAL vu par Windows est < 79 % d'un 1080p, facteur Qt < 1. Son ecran habituel : 1920 x 1080, inchange. Petit portable 1366 x 768 : impossible de rapetisser (Qt dessine mal sous 100 %) -> a traiter plus tard. Cases Coloration stereo / Details eleves cachees. NON COMPILE, NON POUSSE. Question ouverte : mode CUE Pioneer d'office et choix cache ?
- 15 h 33 : mode CUE Pioneer pour tout le monde, choix cache dans Platines. Verifie : cueDefault() -> cueCDJ() pour Mixxx ET Pioneer ; seuls play_indicator / cue_indicator (lumieres) different. Test bloquant CuePioneerMemesGestes. NON COMPILE, NON POUSSE.
- 15 h 38 : page Interface RETIREE des Preferences. Langue = celle de Windows (reglage deja enregistre conserve). Plein ecran et barre de menu : menu du haut. Depannage de skin : fichier « mondj-skin.txt » (contenu : LateNight) dans AppData\Local\Mixxx, a supprimer ensuite. NON COMPILE, NON POUSSE.
- 15 h 41 : economiseur d'ecran TOUJOURS bloque (ScreensaverManager). Bouton « ? » a droite du CPU pour allumer / eteindre les bulles : APERCU envoye (mondj/banc-eq/apercu-bouton-aide.py), attendre son accord avant de toucher la skin. La skin n'a que 3 bulles (zoom) sur ~350 boutons : il faut les ecrire (fr + en), courtes.
- 15 h 45 : bouton « ? » APPROUVE avec changement : pas de case, gris / blanc comme SYNC, QUANTIZE, VINYL. FAIT : gen2.py, [Skin],mondj_aide (mixxxmainwindow.cpp, garde dans [Controls],Tooltips), 78 bulles fr + en dans UNE liste (mondj/outils-skin/bulles.py -> mondjtooltips.inc, mixxx_fr.ts/.qm, BULLES.md). Attendre ses corrections sur BULLES.md. ATTENTION : la skin du dossier utilisateur passe avant celle du msi -> apres l'installation, y copier skin.xml et style.qss (avec sa permission).
- RESTE POUR L'ANGLAIS : ~80 textes ecrits en francais dans le code (editeur, fenetre LIMIT, menus, page egaliseur, fenetres « ... ») et 7 dans la skin (GRILLE, temps, Verrou, Temps ici, EFFETS...) : avec Windows en anglais ils resteraient en francais.
- 15 h 55 : REGLE : NE JAMAIS COMPILER (pousser) SANS SON GO EXPLICITE, meme s'il parle de compiler dans une phrase.
- 15 h 54 : FAIT : ~100 textes francais du code passes en anglais + traduction fr (mondj/outils-skin/textes.py, src/util/mondjtexte.h, contexte MonDJ ; mots de la skin : contexte MonDJSkin). Menu Aide : « Bulles d'aide » (coche, meme reglage que le « ? ») et « Langue / Language » (Automatique, English, Français ; au prochain demarrage). « Traduire cette application » RETIRE (menait au site de traduction de Mixxx). NON COMPILE, NON POUSSE : ATTENDRE LE MOT « GO ».
- 16 h 00 : « Support de la communaute » RETIRE du menu Aide (la communaute, c'est lui). MANUEL : refaire un PDF maison (fr + en) avec tout ce que le logiciel sait faire, QUAND les stems et le DVS (dictee « TDAV », a confirmer) seront finis ; il remplacera celui de Mixxx dans Aide > Manuel. Base : mondj/BULLES.md. A demander : cacher le manuel de Mixxx d'ici la ? NON COMPILE.
- 16 h 02 : « TDAV » = TIDAL (et le DVS aussi). Manuel de Mixxx RETIRE du menu Aide. PDF maison apres stems + Tidal + DVS ; y mettre ce qui se demarque : comportement des jogs quand on fait des flips, waveforms qui changent en direct, petits details du genre (« pour vendre la marchandise »). NON COMPILE.
- 16 h 05 : GO EXPLICITE pour compiler tout ca ; ensuite il fait son mix. Tidal et le courriel : plus tard, quand il en reparle.
- Version 679 (run 51666884426, 6f00851) compilee, 9/9 tests MonDJ (dont CuePioneerMemesGestes et EcranTv4k). A FAIRE avec sa permission, apres l'installation : copier v110 (skin.xml, style.qss) dans AppData\Local\Mixxx\skins\MonDJ. Ensuite : son mix.
- 16 h 38 : 679 installee, skin v110 copiee sur son PC (secours : outputs/v105-secours). Il teste puis fait son mix.
- 16 h 45 : 679 APPROUVEE par lui (jogs du premier coup, « ? » et bulles partout, effets comme avant, REC sans craquement). Prochaine etape : son mix de 1 a 2 h, puis lire le journal AVEC SA PERMISSION. Ne rien changer d'ici la.
- 24 dec. 17 h 54, SON MIX (1 h, version 679) : bon mix. RIEN CODE, plan envoye, attendre son go. Constats :
  1. LOW ne coupe pas : CAUSE TROUVEE dans mixxx.cfg (copie du 24 dec. 10 h 57) : LoEQFrequencyPrecise 26 Hz et HiEQFrequencyPrecise 20050 (avant : 250 / 2500). A 60 Hz, LOW a zero = -8 dB au lieu de -50. A remettre + verrouiller / cacher les deux curseurs (Table de mixage). Origine du deplacement inconnue.
  2. Jog, mauvaise waveform : ecrans_ddj1000.py `chercher_piste` devine la chanson par sa DUREE. « High off Love » dure exactement comme « Congratulations » (Starjack). ~133 chansons sur 3716. A faire : envoyer l'identite de la piste.
  3. Pads blancs au 1er appui de chaque mode (16 h 55) : `sent` croit la couleur deja envoyee, et padMode ne redessine pas. Hypothese : forcer le renvoi a l'appui du mode + apres la connexion. A confirmer au journal.
  4. Lag waveform 17 h 00, CPU stable : cause inconnue, lire le journal (analyse KeyFinder au chargement ?).
  5. Demandes : voyant MASTER du jog + bouton MASTER dans la skin ; voyant SYNC du jog allume quand les grilles sont alignees au poil (comme VDJ). MASTER : bits deja dans status() (leader). SYNC : bit a trouver, essai sur le DDJ.
- 24 dec. 18 h 10, son go pour coder (PAS compiler, rien copie sur son PC) : v111 dans /mnt/user-data/outputs/v111 (mapping, script ecrans, skin, ecrans_ddj1000.py).
  * Jog : `[ChannelN],mondj_track_id` (C++, DEMANDE UNE COMPILATION) -> flag 64 du message -> recherche par numero. 184 erreurs possibles -> 0 sur sa bibliotheque. Sans compilation : comme avant.
  * Pads : couleurs renvoyees pour de vrai a chaque appui de mode / PAGE (x2, 120 ms), 4 s apres l'ouverture et apres une reconnexion. Page 2 = page 1 partout sauf BEAT JUMP (3) et HOT CUE (2) : BEAT LOOP perd 1/32-1/8 et KEY SHIFT les tons negatifs sur le DDJ (dit a l'utilisateur).
  * MASTER : `[Skin],mondj_master_d`, automatique (mapping) + bouton skin (image envoyee, A APPROUVER) + SHIFT + BEAT SYNC (ne touche plus sync_leader).
  * SYNC du jog : calcul pret (8 ms allume / 12 ms eteint, contre le MASTER ; `mondj_beat_phase` en C++ pour la vraie phase quand SYNC est allume). BIT INCONNU : VOYANT_SYNC = None. Essai : deposer essai-voyants.txt dans le dossier ecrans ; chaque jog montre le numero du signal a la place du BPM (0 = MASTER, 1-17 gauche, 18-34 droite, 4 s chacun, 72 s). Capture usb1.pcap (VDJ) : f3 0x02 + f5 0x80 = MASTER confirmes.
  * LOW / HIGH : il teste et garde les reglages ; ne pas y toucher, verrouillage plus tard avec son go.
  * Lag de 17 h : journal pas encore lu, permission redemandee.
- 24 dec. 18 h 30, avec sa permission : v111 COPIEE sur son PC (mapping, script ecrans, skin.xml, ecrans_ddj1000.py), logiciel ferme ; anciennes versions dans /mnt/user-data/outputs/v111-secours. Bouton MASTER approuve a cet endroit. Essai SYNC PAS lance : deposer essai-voyants.txt quand il est devant le DDJ, logiciel ouvert.
  * Journaux du mix lus : LOW/HIGH remis par lui a 249 / 2503 Hz. Mauvaise chanson sur le jog CONFIRMEE 4 fois sur 41 : 17:24 Apple Juice, 17:27 Let It Go, 17:29 No Lies (son 17 h 31), 17:41 High off Love (jog = I Need Your Love). Corrige par mondj_track_id a la prochaine compilation.
  * Lag de 17 h 00 : RIEN dans les journaux (pas d'analyse, pas de chargement ; jogs reguliers a 20 ms). Rien ne mesure le dessin des waveforms : proposer un petit journal des images en retard a la prochaine compilation.
- 24 dec. 19 h 11 : pads, pages, MASTER (skin + jog) et LOW APPROUVES. Essai des voyants : SYNC = signal 2 = octet 5, bit 0x20 (vu sur le jog gauche). VOYANT_SYNC branche, a essayer par lui. Limite avant compilation : si le bouton SYNC est allume, un decalage fait au jog n'est pas vu (mondj_beat_phase regle ca).
- 24 dec. 19 h 18 : voyant SYNC APPROUVE. Lag des waveforms : on attend. GO POUR COMPILER donne, avec un SPIRAL plus mordant sur la premiere repetition (il s'en sert comme echo out). Extraits v112 envoyes, attendre son choix A (0,45 / 1,5), B (0,8 / 1,2, valeurs du .h) ou C (1,15 / 1,0) = m_biteGain / m_biteFade, puis POUSSER. Verifie : seuls les echantillons de la premiere repetition changent, tous les autres effets identiques bit a bit. Apres : stems.
- 24 dec. 19 h 26 : « le spiral disparait trop vite ». Extraits v113 (m_biteGain / m_biteFade / m_spiralLong / m_biteBeats) : B 0,8/1,2/0/1 ; D 0,8/1,2/0,4/1 (valeurs du .h) ; E 0,8/1,2/0,65/1 ; F 0,9/1,0/0,65/3. Queue a -20 dB (LEVEL 75, 1 temps) : 5 / 9 / 15 / 13 temps. La boucle ne s'allonge que quand la musique se tait ; pendant la musique, identique. Attendre son choix, puis POUSSER (go deja donne pour cette version).
- 24 dec. 19 h 33 : D/E/F refuses (« ca fade trop rapidement quand je ferme le fader et ca laisse un son faible jusqu'a la fin » ; F change trop le son). Mesure : -5, -11, -20 dB en 3 temps. Refait : quand la musique se tait, la tornade TIENT son volume (compare a la musique d'avant) puis descend et finit. Extraits v114 (m_spiralLevel / Hold / Fall) : G 0,6/4/6 ; H 0,8/4/6 (valeurs du .h) ; I 0,8/6/4. Pendant la musique : identique bit a bit, autres effets aussi. Attendre son choix, puis POUSSER.
- 24 dec. 19 h 39 : H ADOPTEE pour essai, go pour compiler : pousse.
- 24 dec. 20 h : version 690 (d6154c4) COMPILEE, run 51695617798, 9/9 tests MonDJ, memes 10 echecs informatifs. A installer et essayer : jogs (vraie chanson), SYNC bouton allume, SPIRAL H. Ensuite : stems.
- 25 dec. 10 h 40, BUG « MT DELAY colle » (690) : effet entendu sur les 4 decks, OFF, nouvelle chanson, ON/OFF et roulette sans effet, les autres effets s'y ajoutent ; redemarrer le LOGICIEL (DDJ allume) a tout regle. Aucun pad utilise. PERMISSION PERMANENTE de LIRE les journaux du logiciel DJ quand il signale un bug (10 h 49).
  * Journaux : MT DELAY ON 10:39:08 / 10:39:41, OFF recu 10:39:52, rien d'anormal ; selecteur CH1 depuis 10:38:07. 720 arrets simules du DSP : 0 colle.
  * CAUSE PAS PROUVEE. Deux pistes : (a) FX internes du DDJ : tout le son passe par une seule paire ASIO 1/2, donc un effet de la console toucherait les 4 decks ; la connexion refaite au demarrage le remettrait a zero ; (b) moteur d'effets du logiciel.
  * Defaut reel trouve : `loaded_effect = 0` ne decharge JAMAIS un effet (slotLoadedEffectRequest ignore 0). Cases 2-4 de l'unite 1 : phaser, flanger, phaser restent charges, mais eteints. Unite 4 case 2 : MonDJ mode 13 ON (vinyle), normal.
  * Test qui tranche si ca revient : REC 10 s pendant que ca colle. Entendu dans le fichier = logiciel ; pas entendu = DDJ (REC est pris avant la console).
  * Propose (attendre go, mapping seulement, sans compiler) : SHIFT + ON/OFF = remise a zero complete (OFF, routage, effet recharge, 4D 00 + reglages renvoyes au DDJ), cases cachees videes par « clear », journal plus precis.
- 25 dec. 11 h 05, son go : mapping v115 copie sur son PC (recharge a chaud, rien ne jouait). SHIFT + BEAT FX ON/OFF = SECOURS (plus d'arret du deck), effets caches de l'unite 1 enleves par « clear », journal ETAT FX / SECOURS / DESACCORD, surveillance voyant OFF + effet ON. Ancienne version : outputs/v111-secours/Mon-DDJ-1000-Vocal-v111.js. Banc : mondj/ecrans/banc-secours-effets.py.
  * MT DELAY (il rouvre CET effet seulement) : trop fort trop vite, silence vers 80-100 %. Mesure : plein a 50 %, silence a 100 %. Se regle SANS COMPILER dans le mapping : parameter3 = M x knob^p quand le mode est 2. Extraits v115 : A 0,5/1,3 ; B 0,7/1,5 ; C 0,9/1,7. Attendre son choix.
- 25 dec. 11 h 12 : MT DELAY B ADOPTE et copie sur son PC (mapping v116, sans compiler) : niveauMoteur() = 0,7 x knob^1,5 pour le mode 2 seulement. Le depot est en avance sur la 690 : le mapping livre dans le msi sera a jour a la prochaine compilation (sa copie du dossier utilisateur passe avant de toute facon).
- 25 dec. 11 h 14 : MT DELAY B et SHIFT + ON/OFF (secours) APPROUVES. Bug « colle » : cause toujours inconnue, surveiller. Prochaine etape proposee : essai des stems (attendre son go et ses chansons).
- 25 dec. 11 h 24, GO POUR LES STEMS. Ordre accepte : essai des stems -> petites choses (LOW/HIGH verrouilles, journal du lag) avec la premiere compilation des stems -> Engine DJ, DVS -> cle en main, manuel.
  * DEJA INSTALLE sur son PC depuis le 1er dec. (rien a telecharger) : outils/venv (Python 3.12, torch 2.14.1+cu126, demucs 4.1.0), outils/ffmpeg, preparer_stems.py. Mesure du 1er dec. : 4 min separees en 68 s (3,5 x la musique) sur la GTX 1060. Fichier .stem.mp4 : ~8,8 Mo par minute.
  * Etape 1 (copiee) : « ESSAI STEMS - glisse tes chansons ici.bat » + outils/essai_stems.py -> dossier « Essai stems » (voix, sans voix, drums, bass, autres en MP3 + resultat.txt avec les temps). Attendre son avis sur la qualite.
  * Etape 2, SON SOUHAIT (memoire) : separation EN DIRECT au chargement, pas toute la bibliotheque (disque limite). 3,5 x permet de separer en avance sur la lecture.
- 25 dec. 12 h 11, STEMS : QUALITE APPROUVEE (« ca se rapproche beaucoup des competiteurs » ; se servira surtout de la voix et de l'instrumental ; bass parfois faible). resultat.txt : 13 min 28 de musique en ~3 min 53 = 3,5 x (4 fenetres en partie en meme temps, donc les temps par chanson sont gonfles), 1,1 Go de memoire de carte. Mesure : des graves de bass vont dans « autres » (Bob Seger : plus de graves dans autres que dans bass 67 % du temps ; Houari 23 %, Eddie Murphy 16 %, Move Your Body 12 %).
  * PLAN PROPOSE (attendre go) : A) separation lancee au chargement, la chanson joue tout de suite, le deck passe aux stems sans coupure une fois prete (~70 s) ; cache limite (5 Go propose), les plus vieux effaces ; pads STEMS + raccourcis INSTRUMENTAL / ACAPELLA. B) stems au fur et a mesure, quelques secondes apres le chargement. Plus tard : version legere (ONNX/DirectML) pour distribuer.
- 25 dec. 12 h 22 : 5 Go OK. Il veut un PANNEAU STEMS dans les Preferences (garder les stems, espace). Image envoyee (mondj/stems/panneau-apercu.html), A APPROUVER : separer au chargement / sur appui d'un pad STEMS / jamais ; garder + espace max + utilise + Vider + dossier ; remettre tous les stems a chaque chargement ; etat de la carte. Go pour CODER l'etape A : pas encore dit clairement, redemande.
- 25 dec. 12 h 23-12 h 26 : option « seulement quand j'appuie sur un pad » RETIREE du panneau (oui / non au chargement). GO POUR CODER L'ETAPE A, SANS COMPILER. Pads STEMS deja la (page SAMPLER) : pad 4 = VOCALS coupe = INSTRUMENTAL, pad 8 = voix seule = ACAPELLA, rien a ajouter.
- 25 dec., ETAPE A CODEE, commit local SEULEMENT (pas pousse, rien copie sur son PC). ATTENDRE SON GO POUR POUSSER.
  * src/mondj/stemmixer.h : melange soustractif dans CachingReader::read (chanson moins ce qui est coupe) ; tout allume = original bit a bit ; rampe 8 ms ; aucun verrou dans le fil audio.
  * src/mondj/stemmanager : regarde les decks aux 250 ms ; decode par SoundSourceProxy (aligne), moteur Python res/stems/mondj_stems.py garde ouvert (demarre 8 s apres le logiciel, priorite basse, stderr dans mondj_stems.log). Python : [MonDJStems],python ou Bureau\Mon logiciel DJ\outils\venv. Limite : 20 min par chanson.
  * stemcache : 1 FLAC 6 canaux par chanson, nom = emplacement + duree. [MonDJStems] on_load, keep, max_gb, folder, speed.
  * [ChannelN],mondj_stems_etat : 0 rien, 1 prepare (pads clignotent), 2 pret. Mapping : clignotement ; FILTER/PITCH ne remettent plus les volumes des stems a 100 %.
  * Preferences > Stems (dlgprefstems). LOW/HIGH : verrouillage RETIRE (voir 13 h 24). Journal « [MonDJ] waveforms en retard » dans mixxx.log (dit si une separation etait en cours).
  * COMPILATION LOCALE POSSIBLE ici (Linux, mondj/essai-local, cmake dans /tmp/b, options QML/KEYFINDER/BROADCAST/ENGINEPRIME OFF, libkeyfinder a part) : 13 tests MonDJ OK + chaine complete (MONDJ_TEST_PYTHON, MONDJ_TEST_CHANSONS) : MP3/AAC/FLAC/mono, 44,1/48 kHz, endroit et envers, couper la « voix = chanson » donne le silence. Logiciel entier ouvert et panneau vu.
  * StemControlTest Volume/Mute (vrais fichiers .stem) echouent ici : gain constant 0,937 ; ces tests ne sont pas dans la selection de GitHub ; pas verifie sur l'ancienne version.
  * A VERIFIER SUR SON PC : lag des waveforms pendant la separation (meme carte graphique), taille reelle des FLAC.
- 25 dec. 13 h 24 : NE PAS verrouiller ni cacher LOW/HIGH. Ses tests de son sont faits sur son cinema maison, loin de son systeme de soiree : il veut les regler en live. Curseurs remis comme dans la 690. Go pour compiler : pas encore dit clairement, redemande.
- 25 dec. 13 h 34, PADS STEMS, REPARTITION APPROUVEE (pas codee, attendre son go) : haut = couper / remettre un stem ; SHIFT + haut = garder ce stem seul (remplace la rangee du bas) ; bas = choisir le ou les stems qui recoivent BEAT FX et PAD FX (le pad clignote ; aucun choisi = toute la chanson ; efface au chargement).
  * Technique : le deck doit sortir deux sons (stems choisis / le reste) jusqu'aux effets : chemin multi-canaux d'EngineBuffer + ChannelMixer (effets par stem, apres le fader : la queue d'echo continue si on coupe la voix). Mesurer le processeur avec KEY LOCK. BEAT FX : selecteur sur le canal du deck, pas MASTER. Voyant dans la skin : image d'abord.
  * Ordre a confirmer : compiler l'etape A d'abord (conseille) ou ajouter les effets avant.
- 25 dec. 13 h 36, SON GO : version poussee (8d3201c, run 51830270058). Et GO pour coder les effets sur les stems pendant ce temps, SANS compiler.
  * CODE, commit local seulement : `[ChannelN_StemK],mondj_fx` ; StemMixer::processSplit (effets / reste) ; EngineBuffer::mondjStartSplit (passe en 4 canaux au premier choix, avec fondu, jusqu'a la prochaine chanson) ; ChannelMixer : unites BEAT FX / PAD FX sur les stems choisis, COLOR FX et EQ sur tout. Rechange Rubber Band preparee pour 4 canaux (plus pour les .stem.mp4 a 8).
  * Mapping : SHIFT + haut = stem seul ; bas = choix pour les effets (toujours en bascule, meme en TRIGGER).
  * Tests : StemsEffetsMelange, StemsEffetsDansLeDeck (SoundTouch et Rubber Band, avec et sans KEY LOCK, saut, coupure).
  * Skin : petit voyant / bouton FX sous chaque potard, PAS APPLIQUE, image envoyee (mondj/propositions/voyant-fx-stems.patch), attendre son OK.
  * PAD FX qui bougent la musique (roll, brake, backspin...) et ECHO OUT (arrete le deck) : toute la chanson, comme avant.
  * Sur son PC, le mapping du dossier utilisateur (v116) passe avant celui du msi : pour voir les pads clignoter avec la version 8d3201c, copier SON mapping (outputs/Mon-DDJ-1000-Vocal.js), avec sa permission. Le mapping des effets ne va qu'avec la compilation suivante.
- 25 dec. 13 h 50 : version 701 (8d3201c) COMPILEE, 12/12 tests MonDJ, memes 10 echecs informatifs. A installer par lui ; mapping a copier avec sa permission (outputs/Mon-DDJ-1000-Vocal.js) pour voir les pads clignoter.
  * Skin, sa demande : potards de volume des stems OTES, remplaces par des pads « FX DRUMS / FX BASS / FX OTHER / FX VOCALS » (orange = choisi). Fait dans gen2.py, commit local, image envoyee, attendre son OK. Volume des stems : reste le potard NOISE = VOCAL du DDJ.
- 25 dec. 14 h : mapping de la 701 (163276 octets) copie sur son PC avec son accord, logiciel ferme. Ancienne version : outputs/v111-secours/Mon-DDJ-1000-Vocal-v116.js.
- 25 dec. 14 h 03, SA DEMANDE : choisir la banque de pads dans le logiciel, sans le DDJ (il travaille parfois loin du controleur). Propose : le titre (HOT CUE...) devient un menu ; widget C++ (sans le mapping, qui ne tourne pas sans DDJ), fleches de pages HOT CUE / BEAT JUMP et TRIGGER aussi a rendre independants. PAD FX1/2, KEYBOARD, KEY SHIFT grises sans DDJ. Image envoyee, ATTENDRE SON GO.
- 25 dec. 14 h 09, SON GO (« la meilleure des idees ») + deux demandes : PAD FX a la souris ; et tout changement a l'ecran se fait AUSSI sur le DDJ (jamais deux pages differentes). CODE, commit local, PAS POUSSE :
  * WMondjPadMenu : le nom de la page est un bouton (liste de 8, comme les 8 modes du DDJ ; KEYBOARD = SECTIONS). Ecrit [Skin],ddj_pads_<deck> ; le mapping (suivreSkin) passe par P.padMode, donc allume le bouton de mode du DDJ. D'apres le mapping d'origine, allumer ce bouton fait changer le DDJ de mode : A VERIFIER SUR LE VRAI DDJ.
  * [Skin],mondj_clic_<deck>_<pad> : clic sur PAD FX1/2 et KEY SHIFT = pad du DDJ (TRIGGER / TOGGLE respectes).
  * DDJ pas branche au demarrage : PortMidiController virtuel « DDJ-1000 » -> le mapping tourne quand meme ([Mondj],sans_ddj = 1). DDJ branche apres l'ouverture : il faut toujours redemarrer.
  * Essaye dans le vrai logiciel ouvert ici, sans DDJ : liste, ECHO tenu / relache, KEY SHIFT, fleches de pages. Banc : mondj/ecrans/banc-pages-souris.js.
  * A LA PROCHAINE COMPILATION, copier aussi sur son PC (dossier utilisateur prioritaire) : Mon-DDJ-1000-Vocal.js, Pioneer-DDJ-1000-scripts-PR17174.js, skins/MonDJ/skin.xml et style.qss. Avec sa permission.
- 25 dec. 14 h 23, STEMS DE LA 701 : pads clignotent 3 min puis s'eteignent, jamais de stems. CAUSE PROUVEE : sous Windows, la lecture en attente sur stdin bloque l'import de numpy/torch ; le logiciel abandonne apres 180 s (« le moteur n'a pas demarre »). Reproduit ici avec un Python Windows sous wine (/tmp/w).
  * Corrige dans res/stems/mondj_stems.py (PeekNamedPipe, ecoute lancee apres les imports), commit local.
  * CORRECTIF SANS COMPILER : mondj/stems/correctif-701 (2 fichiers mondj_correctif.pth/.py a mettre dans outils/venv/Lib/site-packages) : essaye avec le script exact de la 701, pret en 0,7 s. ATTENDRE SON OK POUR COPIER. A supprimer apres la prochaine version.
  * Journal des waveforms : ~48 images/s au lieu de 60 pendant la lecture, dessin ~14 ms par image (budget 16,7), SANS separation en cours. Donc pas les stems. Peut-etre le lag du 24 dec. A etudier, avec son go.
- 25 dec. 14 h 35 : correctif-701 COPIE sur son PC avec son accord (outils/venv/Lib/site-packages/mondj_correctif.py et .pth). A enlever apres la prochaine version.
- 25 dec. 14 h 49, STEMS APPROUVES EN MIX (« tres impressionnant », « des mix clean »). Correctif 701 : moteur pret en 6,4 s, 7 chansons separees en 39 a 59 s (5,3 x la musique).
  * Petits ralentissements des waveforms. Journal : au repos ~55 images/s, trou 23 ms, dessin 13 ms ; pendant une separation ~45, trou 35 ms (jusqu'a 157), dessin 20 ms. 1re separation (Preferences ouvertes) : 11 images/s pendant 45 s. Portable (i7-8750H + GTX 1060).
  * PLAN PROPOSE, attendre son go, sans compiler : (1) moteur plus discret : torch.set_num_threads(1) + OMP/KMP, priorite IDLE, priorite graphique IDLE (D3DKMTSetProcessSchedulingPriorityClass), petites pauses entre les couches (separation ~10-20 s plus longue) ; (2) dessin des waveforms plus leger (13 ms sur 16,7 par image) : profiler ici, meme image au pixel pres.
- 25 dec. 14 h 52, SON GO : les deux ameliorations du lag PUIS la compilation, en prenant le temps (« on ne doit pas revenir en arriere »).
  * Moteur : 2 fils, priorite IDLE, carte graphique IDLE (D3DKMT), pause de 3 ms apres 12 ms de calcul. Resultat identique au bit (essaye). Ligne « priorite de la carte graphique » dans mondj_stems.log.
  * Affichage : waveforms, vu-metres, jogs et bandes de sections en UN envoi par image (avant : ~277 par seconde, un par vu-metre) ; waveform ecrite dans une image (0 pixel different sur 1200 images, echelles 1 / 1,25 / 1,5) ; jogs en cache (ecart max 1/255) ; pads redessines seulement s'ils changent. Mesure ici : ~390 -> ~150 ms de dessin par seconde.
  * APRES INSTALLATION, copier (avec sa permission) : Mon-DDJ-1000-Vocal.js, Pioneer-DDJ-1000-scripts-PR17174.js, skins/MonDJ/skin.xml, style.qss.
