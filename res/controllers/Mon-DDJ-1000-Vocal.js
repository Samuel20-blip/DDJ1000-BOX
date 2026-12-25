// Mon-DDJ-1000-Vocal.js  (version 8, sur la base du mapping DDJ-1000 de
// Serhii O. Pashchenko, proposition officielle a Mixxx #17174, GPL)
//
// Ajouts :
//  * COLOR FX : DUB ECHO = Filter Echo, PITCH = hauteur tonale,
//               NOISE = VOCAL (stems : gauche beat seul, droite voix seule),
//               FILTER = filtre. Le nom s'affiche sous le knob dans Mixxx.
//  * Pads : 8 couleurs distinctes en Hot Cue et Pad FX ; Beat Jump colore
//           selon la valeur (1 cyan, 2 vert, 4 bleu, 8 violet, 16 rouge,
//           32 jaune, 64 orange, 128 rose) ; blanc quand on appuie.
//  * SAMPLER -> STEMS : rangee du haut = couper/remettre Drums, Bass, Other, Vocals ;
//                       rangee du bas = isoler ce stem (2e appui = tout remettre).
//  * Connexion "rekordbox" (poignee de main SysEx decodee par RudolfsUiska) :
//    le DDJ laisse alors le logiciel faire les BEAT FX, canal par canal.
//    Si la connexion echoue, les BEAT FX restent ceux du DDJ (sur tout le mix)
//    et Mixxx n'ajoute rien par-dessus.
//  * BEAT FX : combinaisons d'effets Mixxx imitant chaque position Pioneer.
//  * PAD FX : unites 3 et 4 remplies + pad ECHO OUT (unite 2).

(function() {
    var P = PioneerDDJ1000;

    // ---- Reglages ---------------------------------------------------------
    // Preréglages "effet rapide" (Preferences > Effets, liste de droite ; 0 = vide).
    // "Vocal" est ajoute par l'installateur et se place en tete de liste.
    var CHAINE = {vocal: 1, dubEcho: 3, pitch: 11, filtre: 14};
    // Position dans "Effets visibles" (1 = premier de la liste).
    var EFFET = {tremolo: 1, reverb: 2, phaser: 3, flanger: 8, filtre: 10, echo: 13, pitch: 16,
        bitcrusher: 20, autopan: 24};
    var E = EFFET;
    // Chaque position Pioneer -> jusqu'a 3 effets [index, {parametre: valeur}]
    // Parametres : Filtre 1=passe-bas 3=passe-haut ; Echo 2=retour 3=ping-pong 4=envoi
    // BEAT FX : les positions de la roulette jouent l'effet « MonDJ Beat FX » (mesure sur
    // Virtual DJ) ; PITCH = Pitch shift de Mixxx ; MOBIUS = son qui monte sans fin (MonDJ).
    // {mondj: n} = mode n de l'effet MonDJ (voir mondjbeatfxdsp.h).
    var BEAT_FX_COMBO = {
        "LOW CUT ECHO": {mondj: 0},
        "ECHO": {mondj: 1},
        "MT DELAY": {mondj: 2},
        "SPIRAL": {mondj: 3},
        // (21 dec. 23 h 25) REVERB, FLANGER et PHASER : les memes effets que les pads FX
        // (effets de base de Mixxx, memes reglages) ; les modes MonDJ 4, 7 et 8 ne servent plus
        "REVERB": [E.reverb],
        "TRANS": {mondj: 5},
        "ENIGMA JET": {mondj: 6},
        "FLANGER": [E.flanger],
        "PHASER": [E.phaser],
        "PITCH": [[E.pitch, {}]],
        // MOBIUS (mesure sur Virtual DJ le 21 dec.) : un son qui monte sans fin ajoute a la
        // musique ; SAW une octave en 5 s, TRI en 2,5 s
        "MOBIUS SAW": {mondj: 11},
        "MOBIUS TRI": {mondj: 12},
        "SLIP ROLL": {mondj: 9},
        "ROLL": {mondj: 10},
    };
    var EST_ROLL = {"SLIP ROLL": true, "ROLL": true};
    // (le Beat Crusher est retire : son pad devient un VINYL BRAKE, voir plus bas)
    // (21 dec. : la case 2 de l'unite 4 est vide ; le pad VINYL BRAKE y charge le bruit de
    // vinyle de l'effet MonDJ pendant qu'il est tenu. Le pad « toute l'unite 4 » n'a donc
    // plus de Beat Crusher.)
    var PAD_UNITE = {3: [E.echo, E.reverb, E.flanger], 4: [E.phaser, 0, E.tremolo]};
    // Bouton "meta" de chaque effet. Il pilote le parametre principal (envoi de l'echo et
    // de la reverb, mix du flanger, profondeur du tremolo...). A 0, l'effet ne fait rien :
    // c'etait la cause des effets muets en v4. null = ne pas toucher (le filtre est regle a part).
    var META = {};
    META[E.bitcrusher] = 0.6;
    META[E.filtre] = null;
    META[E.pitch] = 0.75;
    // Parametre "temps" (en temps musicaux) que les fleches BEAT < > reglent.
    // Reglages qui rendent chaque effet audible, fixes directement : Mixxx fait suivre
    // les parametres lies au meta en "prise douce", ils restaient donc bloques a 0
    // (echo, reverb, flanger muets en v5 et v6).
    // Valeurs normalisees 0..1.
    var REGLAGES = {};
    REGLAGES[E.echo] = {parameter2: 0.55, parameter3: 0, parameter4: 1};                       // retour, envoi
    // REVERB (Pad FX) : plus forte, comme Virtual DJ (mesure 21 dec. : +5 dB, graves et aigus)
    // (21 dec. soir : la version « plus forte » etait trop agressive, trop d'attaques :
    // retour aux reglages d'avant ; la queue au relachement est gardee)
    // (21 dec. 22 h 30 : « on dirait une usine ; je veux une cathedrale ») : queue plus longue,
    // aigus beaucoup plus amortis et bande plus basse (le metallique vient des aigus)
    REGLAGES[E.reverb] = {parameter1: 0.70, parameter2: 0.70, parameter3: 0.60, parameter4: 0.48}; // duree, bande, amorti, envoi (21 dec. 22 h 58 : la voix entre au complet, queue plus claire)
    // FLANGER (pad) : 21 dec. soir, « sonne comme un trans » -> balayage lent et plus doux
    REGLAGES[E.flanger] = {parameter2: 0.45, parameter3: 0.5, parameter4: 0.4, parameter5: 0.7, parameter7: 0};   // largeur, manuel, regen, mix, (pas Mobius) -- reglages d'avant (plus chauds)
    // PHASER (21 dec. soir : « ne va pas assez chercher dans les mids et les lows ») : balayage
    // sur toute la plage, plus d'etages (encoches plus creuses), un peu de resonance
    REGLAGES[E.phaser] = {parameter2: 0.72, parameter3: 1, parameter4: 0.64, parameter5: 1, parameter7: 1};   // retour, plage, etages, profondeur, stereo
    REGLAGES[E.tremolo] = {parameter1: 1, parameter4: 0.7};                                     // profondeur
    REGLAGES[E.bitcrusher] = {parameter1: 0.35, parameter2: 0.35};
    REGLAGES[E.autopan] = {parameter3: 1};                                      // largeur
    // Valeurs reelles (pas normalisees) fixees au chargement : vitesse du flanger en temps
    var VALEURS = {};
    // (flanger : vitesse par defaut de Mixxx, 8 temps, comme avant)
    var TEMPS = {};
    TEMPS[E.echo] = 1; TEMPS[E.flanger] = 1; TEMPS[E.phaser] = 1; TEMPS[E.autopan] = 1;
    var PAGES_SAUT = [1, 4, 16];    // BEAT JUMP : 1-8, puis 4-32, puis 16-128 temps
    var META_DEFAUT = 1;
    var DIAGNOSTIC = true;          // ecrit la connexion et les BEAT FX dans le journal de Mixxx
    var journal = function(t) { if (DIAGNOSTIC) { console.log("[MonDJ] " + t); } };
    // "externe" : la connexion est faite par outils/connexion_ddj.py juste avant l'ouverture
    // de Mixxx (Mixxx 2.6 ne laisse pas les scripts lire les SysEx du DDJ). Le mapping
    // garde ensuite la connexion vivante (keepalive) et considere le DDJ connecte.
    var CONNEXION_REKORDBOX = "externe";   // true = essayer depuis Mixxx, false = rien
    var VOCAL_STEM = 4;             // ordre NI Stems : 1 Drums, 2 Bass, 3 Other, 4 Vocals
    var ZONE_MORTE = 0.04;
    // -----------------------------------------------------------------------

    var c = P.color;
    var HUIT = [c.red, c.orange, c.yellow, c.green, c.cyan, c.blue, c.purple, c.pink];
    var STEM_COULEUR = [c.green, c.orange, c.pink, c.cyan];
    var COULEURS_SAUT = [[17, 21, 1, 61], [13, 25, 5, 57], [9, 21, 1, 61]];
    var SAUT_COULEUR = {1: c.cyan, 2: c.green, 4: c.blue, 8: c.purple,
        16: c.red, 32: c.yellow, 64: c.orange, 128: c.pink};

    P.colorKnobPos = {1: 0.5, 2: 0.5, 3: 0.5, 4: 0.5};

    var groupe = function(deck) { return "[Channel" + deck + "]"; };
    var rapide = function(deck) { return "[QuickEffectRack1_" + groupe(deck) + "]"; };
    var stemGroupe = function(deck, s) { return "[Channel" + deck + "_Stem" + s + "]"; };
    var aDesStems = function(deck) { return engine.getValue(groupe(deck), "stem_count") >= 2; };

    var vocalActif = {};
    function volumesStems(deck, vocal, autres) {
        var n = engine.getValue(groupe(deck), "stem_count");
        for (var s = 1; s <= n; s++) {
            engine.setValue(stemGroupe(deck, s), "volume", s === VOCAL_STEM ? vocal : autres);
        }
    }

    // ---- SOUND COLOR FX ---------------------------------------------------
    // P.colorFx : 0 aucun, 1 DUB ECHO, 2 PITCH, 3 NOISE (Vocal), 4 FILTER
    function chaineDuMode() {
        switch (P.colorFx) {
        case 1: return CHAINE.dubEcho;
        case 2: return CHAINE.pitch;
        case 3: return CHAINE.vocal;
        default: return CHAINE.filtre;
        }
    }

    function appliquer(deck) {
        var unit = rapide(deck);
        var chaine = chaineDuMode();
        if (chaine < engine.getValue(unit, "num_chain_presets")
                && engine.getValue(unit, "loaded_chain_preset") !== chaine) {
            engine.setValue(unit, "loaded_chain_preset", chaine);
        }
        engine.setValue(unit, "enabled", 1);
        var v = P.colorKnobPos[deck];
        var ecart = Math.abs(v - 0.5);
        var actif = ecart > ZONE_MORTE;
        var intensite = actif ? Math.min(1, (ecart - ZONE_MORTE) / (0.5 - ZONE_MORTE)) : 0;

        if (P.colorFx === 3) {                       // VOCAL
            engine.setParameter(unit, "super1", 0.5);
            engine.setParameter(unit, "mix", 0);
            if (aDesStems(deck)) {
                vocalActif[deck] = true;
                volumesStems(deck, v < 0.5 ? 1 - intensite : 1, v > 0.5 ? 1 - intensite : 1);
            }
            return;
        }
        if (vocalActif[deck]) {                      // on quitte VOCAL : les autres effets ne touchent pas aux volumes
            vocalActif[deck] = false;
            volumesStems(deck, 1, 1);
        }
        if (P.colorFx === 2) {                       // PITCH : courbe douce, sans retour en arriere
            var signe = v < 0.5 ? -1 : 1;
            var slot = "[QuickEffectRack1_[Channel" + deck + "]_Effect1]";
            if (engine.getValue(slot, "loaded_effect") === E.pitch) {
                // (22 dec. 22 h 30) meme pitch que le BEAT FX : +/- PITCH_MAX demi-tons, meme courbe
                montrerPotard(unit, slot, v);
                engine.setValue(slot, "parameter2", 1);      // plage : 1 octave
                engine.setValue(slot, "button_parameter1", 0);   // glissement continu (pas de demi-tons)
                engine.setValue(slot, "parameter1", signe * courbePitch(intensite) * PITCH_MAX / 12);
            } else {
                engine.setParameter(unit, "super1", 0.5 + signe * 0.5 * intensite * intensite);
            }
            engine.setParameter(unit, "mix", actif ? 1 : 0);
        } else if (P.colorFx === 1) {                // DUB ECHO : filtre + echo progressif
            engine.setParameter(unit, "super1", v);
            engine.setParameter(unit, "mix", Math.sqrt(intensite));
        } else {                                     // FILTER
            engine.setParameter(unit, "mix", 1);
            var slotF = "[QuickEffectRack1_[Channel" + deck + "]_Effect1]";
            if (engine.getValue(slotF, "loaded_effect") !== E.filtre) {
                engine.setParameter(unit, "super1", v);
                return;
            }
            // facon Pioneer (22 dec. 22 h 30) : la course s'arrete a 90 Hz a gauche et 9 kHz a
            // droite (avant : 13 Hz et 22 kHz, il ne restait rien) ; la resonance monte des le
            // debut de la course, comme sur les DJM, et se calme tout au bout
            var gauche = actif && v < 0.5, droite = actif && v > 0.5;
            var q = FILTRE.qNeutre + (FILTRE.qMax - FILTRE.qNeutre) * Math.min(1, intensite / 0.2)
                - (FILTRE.qMax - FILTRE.qBout) * Math.max(0, (intensite - 0.7) / 0.3);
            montrerPotard(unit, slotF, v);
            engine.setValue(slotF, "parameter2", q);
            engine.setValue(slotF, "parameter1", gauche
                ? FILTRE.lpDebut * Math.pow(FILTRE.lpFin / FILTRE.lpDebut, intensite) : 22050);
            engine.setValue(slotF, "parameter3", droite
                ? FILTRE.hpDebut * Math.pow(FILTRE.hpFin / FILTRE.hpDebut, intensite) : 13);
        }
    }
    // (23 dec. : « le potard reste colle a droite dans le logiciel ») FILTER et PITCH reglent
    // l'effet directement, et le potard de la skin (super1) ne suivait plus. On le deplace, apres
    // avoir detache les parametres de lui : il ne sert plus qu'a l'affichage, le son ne change pas.
    function montrerPotard(unit, slot, v) {
        [1, 2, 3].forEach(function(n) {
            if (engine.getValue(slot, "parameter" + n + "_link_type") !== 0) {
                engine.setValue(slot, "parameter" + n + "_link_type", 0);
            }
        });
        if (Math.abs(engine.getParameter(unit, "super1") - v) > 0.0005) {
            engine.setParameter(unit, "super1", v);
        }
    }
    // reglages du FILTER du COLOR FX (Hz, et resonance Q : 0,71 = aucune)
    var FILTRE = {lpDebut: 20000, lpFin: 90, hpDebut: 20, hpFin: 9000, qNeutre: 0.7071, qMax: 1.8, qBout: 1.2};
    // Mixxx charge l'effet apres la fin du script, avec ses valeurs d'usine : on repasse apres
    var couleurTimers = [];
    function reappliquerCouleur() {
        couleurTimers.forEach(function(t) { engine.stopTimer(t); });
        couleurTimers = [80, 250, 600].map(function(ms) {
            var id = engine.beginTimer(ms, function() {
                couleurTimers = couleurTimers.filter(function(t) { return t !== id; });
                P.decks.forEach(function(deck) { appliquer(deck); });
            }, true);
            return id;
        });
    }

    P.colorKnob = function(_channel, control, value, status) {
        var pos = P.readHighRes(status, control, value);
        if (pos === undefined) {
            return;
        }
        var deck = (control & 0x1F) - 0x17 + 1;
        P.colorKnobPos[deck] = pos;
        appliquer(deck);
    };

    P.applyColorFx = function() {
        P.decks.forEach(function(deck) { appliquer(deck); });
        reappliquerCouleur();
        P.updateColorFxLeds();
    };

    // ---- Couleurs des pads -----------------------------------------------
    P.hotCueColor = function(deck, number) {
        var status = engine.getValue(groupe(deck), "hotcue_" + number + "_status");
        if (!status) {
            return c.off;
        }
        var couleur = HUIT[(number - 1) % 8];
        if (status === 2 && engine.getValue(groupe(deck), "hotcue_" + number + "_type") === 4) {
            return P.blinkColor(couleur, c.off);
        }
        return couleur;
    };

    // PAD FX1 : les couleurs des hot cues, decalees de 4 places (pad 1 = cyan, 5 = rouge...),
    // pour ne jamais confondre avec les hot cues ; PAD FX2 garde l'ordre des hot cues.
    var HUIT_FX1 = HUIT.slice(4).concat(HUIT.slice(0, 4));
    [P.mode.padFx1, P.mode.padFx2].forEach(function(mode) {
        P.padFx[mode].forEach(function(page) {
            page.forEach(function(entree, pad) {
                entree.color = (mode === P.mode.padFx1 ? HUIT_FX1 : HUIT)[pad];
            });
        });
    });

    P.beatJumpColor = function(deck, pad) {
        if (P.isPressed(deck, P.mode.beatJump, pad)) {
            return c.white;
        }
        // (21 dec. 22 h) couleurs par page et par colonne : les pages 2 et 3 sont des
        // variantes de la page 1 (cyan, vert, bleu, violet)
        var page = Math.max(0, PAGES_SAUT.indexOf(P.deck[deck].jumpScale || 1));
        return COULEURS_SAUT[page][Math.floor(pad / 2)];
    };

    // ---- ROLL / SLIP ROLL par echo, PITCH par LEVEL/DEPTH ------------------------------
    P.rollType = function() { return null; };       // plus de boucle de la base : on passe par l'echo
    var SLOT_BFX = "[EffectRack1_EffectUnit1_Effect1]";
    var capture = 0;
    function positionNom() { return P.beatFxPositions[P.beatFx.position]; }
    function bpmCible() {
        var t = P.beatFx.target;
        if (typeof t === "number" && engine.getValue(groupe(t), "bpm") > 0) {
            return engine.getValue(groupe(t), "bpm");
        }
        for (var d = 1; d <= 4; d++) {
            if (engine.getValue(groupe(d), "play") > 0 && engine.getValue(groupe(d), "bpm") > 0) {
                return engine.getValue(groupe(d), "bpm");
            }
        }
        // aucun deck ne joue : le tempo d'un deck charge plutot qu'un 120 fixe
        for (var e = 1; e <= 4; e++) {
            if (engine.getValue(groupe(e), "bpm") > 0) { return engine.getValue(groupe(e), "bpm"); }
        }
        return 120;
    }
    // Le tempo de secours de l'effet MonDJ suit la musique en continu (21 dec. : l'echo et
    // le roll restaient a 120 BPM quand l'effet etait choisi avant de lancer la piste).
    // (Le moteur donne maintenant aussi le vrai tempo du deck qui joue au MASTER.)
    var bpmEcran = -1;
    engine.beginTimer(500, function() {
        // BPM sur lequel joue le BEAT FX, affiche dans la skin (21 dec. soir)
        var bpmFx = estMondj() ? engine.getValue(SLOT_BFX, "parameter4") : bpmCible();
        if (Math.abs(engine.getValue("[Skin]", "mondj_fx_bpm") - bpmFx) > 0.05) {
            engine.setValue("[Skin]", "mondj_fx_bpm", bpmFx);
        }
        // ecran BEAT FX du DDJ : le message de reglage 00 0C 00 00 2 E E 0 00 00 affichait
        // 120 (0x2EE0 = 12000 = 120,00 BPM) : on y met le vrai BPM
        if (rb.ecranPret) {
            var v100 = Math.max(0, Math.min(0xFFFF, Math.round(bpmFx * 100)));
            if (v100 !== bpmEcran) {
                bpmEcran = v100;
                envoyer([0x00, 0x0C, 0x00, 0x00, (v100 >> 12) & 0xF, (v100 >> 8) & 0xF, (v100 >> 4) & 0xF, v100 & 0xF, 0x00, 0x00]);
            }
        }
        if (P.beatFx.position === null || !estMondj()) { return; }
        var b = Math.max(40, Math.min(250, bpmCible()));
        if (Math.abs(engine.getValue(SLOT_BFX, "parameter4") - b) > 0.05) {
            engine.setValue(SLOT_BFX, "parameter4", b);
        }
    });
    // ---- Effet MonDJ (roulette mesuree sur Virtual DJ) ----
    // Parametres : 1 mode, 2 BEAT (temps), 3 LEVEL/DEPTH, 4 BPM (source sans grille) ;
    // bouton 1 = ON.
    // L'effet tourne en permanence quand il est choisi : eteint, sa memoire continue
    // d'enregistrer (a 100 %, l'echo gele aussitot le dernier temps, comme Virtual DJ).
    var niveauBfx = 0.5;                       // position du knob LEVEL/DEPTH
    function estMondj() {
        var c = BEAT_FX_COMBO[positionNom()];
        return !!(c && c.mondj !== undefined);
    }
    // ENIGMA JET : valeurs BEAT negatives = le son descend, comme Pioneer (-32 ... -1/16, 1/16 ... 32).
    // Seulement si la version compilee connait ce mode ([Mondj],jet_down, a partir du 23 dec.).
    // (la valeur est aussi le numero du moteur d'effets : 2 = gain du PHASER)
    var MOTEUR_FX = engine.getValue("[Mondj]", "jet_down");
    var JET_DESCEND = MOTEUR_FX > 0;
    var jetBas = false;
    function jetNegatif() { return jetBas && positionNom() === "ENIGMA JET"; }
    function modeMondj() { return jetNegatif() ? 14 : BEAT_FX_COMBO[positionNom()].mondj; }
    function indexMondj() { return engine.getValue("[Mondj]", "beatfx_effect"); }
    function mondjOn(on) {
        if (!estMondj()) { return; }
        engine.setValue(SLOT_BFX, "button_parameter1", on ? 1 : 0);   // ON (parametre bouton)
        engine.setValue(SLOT_BFX, "enabled", 1);
        if (P.rbConnecte) {
            engine.setValue(P.beatFxUnit, "mix_mode", 0);      // sec/humide : l'effet gere le sec
            engine.setValue(P.beatFxUnit, "mix", 1);
            engine.setValue(P.beatFxUnit, "enabled", 1);       // tourne meme eteint (memoire)
        }
    }
    // MT DELAY (25 dec. : « trop fort trop vite, et de 80 a 100 % la musique s'eteint ») : l'effet
    // etait plein a 50 % du knob et muet a 100 %. Version B choisie a l'oreille : il monte
    // doucement et garde de l'intensite jusqu'au bout. Les autres effets recoivent le knob tel quel.
    function niveauMoteur() {
        return modeMondj() === 2 ? 0.7 * Math.pow(niveauBfx, 1.5) : niveauBfx;
    }
    function mondjReglages() {
        if (!estMondj()) { return; }
        engine.setValue(SLOT_BFX, "parameter1", modeMondj());
        engine.setValue(SLOT_BFX, "parameter2", P.beatValue());
        engine.setValue(SLOT_BFX, "parameter3", niveauMoteur());
        engine.setValue(SLOT_BFX, "parameter4", Math.max(40, Math.min(250, bpmCible())));
    }
    var bfxOnDeBase = P.setBeatFx;
    P.setBeatFx = function(on) {
        bfxOnDeBase.apply(P, arguments);
        if (P.beatFx.position !== null && estMondj()) {
            mondjReglages();
            mondjOn(on);
            retenirFader(on);
        }
    };
    // ECHO, LOW CUT ECHO, SPIRAL (23 dec. 22 h 19) : il part l'effet juste avant le temps voulu
    // et baisse le fader. Le moteur retient le fader le temps du beat ramasse (2 temps au plus),
    // pour que ce beat entre en entier ; ensuite le vrai fader reprend.
    var retenues = {timer: 0, decks: []};
    function retenirFader(on) {
        if (retenues.timer) { engine.stopTimer(retenues.timer); retenues.timer = 0; }
        if (retenues.relance) {                    // jamais laisser le moteur a OFF par accident
            engine.stopTimer(retenues.relance); retenues.relance = 0;
            if (estMondj()) { engine.setValue(SLOT_BFX, "button_parameter1", P.beatFx.on ? 1 : 0); }
        }
        retenues.decks.forEach(function(d) { engine.setValue(groupe(d), "mondj_fader_hold", 0); });
        retenues.decks = [];
        if (!on || MOTEUR_FX < 3 || !P.rbConnecte
                || ["ECHO", "LOW CUT ECHO", "SPIRAL"].indexOf(positionNom()) === -1) { return; }
        var cible = P.beatFx.target;
        P.decks.forEach(function(d) {
            var g = groupe(d), v = engine.getValue(g, "volume");
            if ((cible === d || cible === "master") && engine.getValue(g, "play") && v > 0) {
                engine.setValue(g, "mondj_fader_hold", v);
                retenues.decks.push(d);
            }
        });
        if (!retenues.decks.length) { return; }
        var ms = Math.min(2, P.beatValue()) * 60000 / Math.max(60, bpmCible());
        retenues.timer = engine.beginTimer(Math.max(20, Math.round(ms)), function() {
            retenues.timer = 0;
            retenirFader(false);
        }, true);
    }
    // (23 dec. 23 h 23) ECHO / LOW CUT ECHO deja allume, il FERME LE FADER d'un coup (son geste) :
    // comme sur le pad ECHO OUT, le temps qui suit entre au complet puis se repete.
    // Le fader est retenu jusqu'a la fin de ce temps. La boucle repart a neuf (OFF puis ON du
    // moteur, 20 ms plus tard, le voyant ne bouge pas) juste avant le temps.
    // Fader ferme juste APRES le temps : ce temps est deja dans l'echo, on le laisse finir.
    var gestes = {};
    function echoFader() { return P.beatFx.on && P.rbConnecte && MOTEUR_FX >= 3
        && ["ECHO", "LOW CUT ECHO"].indexOf(positionNom()) !== -1; }
    function faderBouge(deck, v) {
        var t = Date.now(), e = gestes[deck];
        if (e.attendRemontee) {
            e.bas = Math.min(e.bas, v);
            if (v < e.bas + 0.15) { return; }
            e.attendRemontee = false;                 // le fader est rouvert : pret pour la suite
            e.suite = [];
        }
        // la position d'avant le mouvement reste dans la liste : on garde le dernier point vieux
        // de plus de 300 ms et tout ce qui suit
        while (e.suite.length > 1 && t - e.suite[1].t > 300) { e.suite.shift(); }
        var avant = e.suite.reduce(function(m, x) { return Math.max(m, x.v); }, 0);
        e.suite.push({t: t, v: v});
        if (avant - v < Math.max(0.2, 0.3 * avant)) { return; }   // un fondu lent ne compte pas
        e.attendRemontee = true;
        e.bas = v;
        if (echoFader() && (P.beatFx.target === deck || P.beatFx.target === "master")
                && engine.getValue(groupe(deck), "play")) { ramasserAuFader(deck, avant); }
    }
    function ramasserAuFader(deck, niveau) {
        var g = groupe(deck);
        var unTemps = 60000 / Math.max(60, engine.getValue(g, "bpm") || bpmCible());
        var reste = 1 - (engine.getValue(g, "beat_distance") || 0);
        var beat = Math.max(0.5, Math.min(2, P.beatValue()));
        var avantLeTemps = reste <= 0.5;
        var duree = (avantLeTemps ? reste + beat : reste + Math.max(0, beat - 1)) * unTemps;
        retenirFader(false);
        engine.setValue(g, "mondj_fader_hold", niveau);
        retenues.decks = [deck];
        retenues.timer = engine.beginTimer(Math.max(20, Math.round(duree)), function() {
            retenues.timer = 0;
            retenirFader(false);
        }, true);
        // l'effet vient d'etre allume : sa boucle est deja neuve
        var neuf = avantLeTemps && reste * unTemps >= 28 && Date.now() - (P.dernierOn || 0) > 0.4 * unTemps;
        if (neuf) {
            var relancer = function() {
                retenues.relance = 0;
                if (!echoFader()) { return; }
                engine.setValue(SLOT_BFX, "button_parameter1", 0);
                retenues.relance = engine.beginTimer(20, function() {
                    retenues.relance = 0;
                    if (echoFader()) { engine.setValue(SLOT_BFX, "button_parameter1", 1); }
                }, true);
            };
            var attente = Math.round(reste * unTemps - 45);
            if (attente >= 20) { retenues.relance = engine.beginTimer(attente, relancer, true); } else { relancer(); }
        }
        journal(positionNom() + " AU FADER : deck " + deck + ", " + (avantLeTemps
            ? Math.round(reste * unTemps) + " ms avant le temps" : Math.round((1 - reste) * unTemps) + " ms apres le temps")
            + ", BEAT " + P.beatValue() + ", LEVEL " + Math.round(niveauBfx * 100) + " %, retenu " + Math.round(duree)
            + " ms, boucle " + (neuf ? "neuve" : "en cours"));
    }
    var initGestes = P.init;
    P.init = function() {
        initGestes.apply(P, arguments);
        P.decks.forEach(function(d) {
            gestes[d] = {suite: [{t: Date.now(), v: engine.getValue(groupe(d), "volume")}], attendRemontee: false, bas: 1};
            engine.makeConnection(groupe(d), "volume", function(v) { faderBouge(d, v); });
        });
    };
    // Les deux echos partent a 1 temps, comme le pad ECHO OUT ; les autres effets retrouvent
    // leur BEAT quand on les reprend.
    var beatHorsEcho = -1;
    function beatDesEchos(nom) {
        var echo = nom === "ECHO" || nom === "LOW CUT ECHO";
        if (echo) {
            if (beatHorsEcho < 0) { beatHorsEcho = P.beatFx.beatIndex; }
            P.beatFx.beatIndex = P.config.beatValues.indexOf(1);
        } else if (beatHorsEcho >= 0) {
            P.beatFx.beatIndex = beatHorsEcho;
            beatHorsEcho = -1;
        }
    }
    // PITCH : LEVEL/DEPTH regle la hauteur (gauche plus grave, centre normal, droite plus aigu).
    P.beatFxLevel = function(_channel, control, value, status) {
        var niveau = P.readHighRes(status, control, value);
        if (niveau === undefined) {
            return;
        }
        niveauBfx = niveau;
        if (P.beatFx.position !== null && positionNom() === "PITCH") {
            P.beatFx.levelMoved = true;
            pitchFx.niveau = Math.abs(niveau - 0.5) < 0.02 ? 0.5 : niveau;
            appliquerPitch();
            var page = pagePitch();
            if (page !== pitchFx.page) {        // l'ecran ne change qu'au pas de 5 %
                pitchFx.page = page;
                afficherBeat();
            }
            return;
        }
        if (P.beatFx.position !== null && estMondj()) {
            P.beatFx.levelMoved = true;
            engine.setValue(SLOT_BFX, "parameter3", niveauMoteur());
            return;
        }
        // (la valeur haute resolution est deja lue : on fait ici ce que fait la base)
        P.beatFx.levelMoved = true;
        engine.setParameter(P.beatFxUnit, "mix", mixBfx());
        var vivant = {FLANGER: ["parameter4", "parameter5"], PHASER: ["parameter2", "parameter6"]}[positionNom()];
        var effV = positionNom() === "FLANGER" ? E.flanger : E.phaser;
        if (vivant && engine.getValue(SLOT_BFX, "loaded_effect") === effV) {
            var f = reglagesBfx(effV);
            vivant.forEach(function(k) {
                if (f[k] !== undefined) { engine.setParameter(SLOT_BFX, k, f[k]); }
            });
        }
    };
    // FLANGER du BEAT FX (23 dec. : « trop faible, et graduel de 0 a 100 % ») : le dosage ET la
    // resonance montent avec LEVEL/DEPTH. 50 % = le maximum d'avant ; 100 % = bien plus marque.
    // Le pad FLANGER garde ses reglages (REGLAGES).
    function mixBfx() {
        return positionNom() === "FLANGER" || positionNom() === "PHASER" ? Math.sin(Math.PI / 2 * Math.min(1, 2 * niveauBfx)) : niveauBfx;
    }
    function reglagesBfx(eff) {
        if (eff !== E.flanger && eff !== E.phaser) { return REGLAGES[eff]; }
        var r = {};
        Object.keys(REGLAGES[eff]).forEach(function(k) { r[k] = REGLAGES[eff][k]; });
        var haut = Math.max(0, niveauBfx - 0.5);
        if (eff === E.phaser) {
            // (23 dec. : « plus comme le flanger, encore trop bas a 100 % ») 50 % = le 100 %
            // d'avant ; ensuite la resonance monte. Le gain rend le volume que les creux enlevent
            // (parametre 6, moteur du 23 dec. au soir ; le pad reste sans gain)
            r.parameter2 = 0.72 + 0.46 * haut;
            if (MOTEUR_FX >= 2) { r.parameter6 = Math.min(1, 2 * niveauBfx); }
            return r;
        }
        r.parameter4 = 0.2 + 0.4 * niveauBfx + 0.4 * haut;      // resonance : 0,2 -> 0,4 -> 0,8
        r.parameter5 = 0.7 + 0.6 * haut;                        // melange : 0,7 -> 1
        return r;
    }

    // ---- Reglages choisis dans la skin (clic droit sur les pads) ---------------------
    var TEMPS_ECHO = [0.25, 0.5, 0.75, 1];       // [Skin],mondj_echo (21 dec. soir)
    var FIN_ECHO_OUT = [2, 4, 8];                // [Skin],mondj_echoout : longueur de la queue (temps)
    function choix(cle, liste, defaut) {
        var i = engine.getValue("[Skin]", cle);
        return (i >= 0 && i < liste.length) ? liste[Math.round(i)] : defaut;
    }
    // Mixxx traite toujours le clic droit comme un bouton-poussoir : le pad de la skin
    // met [Skin],<cle>_r a 1 pendant le clic, et on fait avancer le choix ici.
    // (21 dec. soir) petites fleches < > sous les pads dans la skin : [Skin],<cle>_moins / _plus
    var clicsSkin = { mondj_echo: 4, mondj_echoout: 3, mondj_spin: 3, mondj_vinyl_len: 4, mondj_lfo: 4,
                      mondj_reverb: 3, mondj_flanger: 5, mondj_phaser: 5 };
    // (21 dec. 23 h 15) selecteurs de temps des pads, comme des Beat FX ; les valeurs par
    // defaut redonnent le son d'avant (flanger 8 temps, phaser 1 temps)
    var TEMPS_REVERB = [2, 4, 8];                 // queue au relachement (temps)
    var TEMPS_FLANGER = [1, 2, 4, 8, 16];         // un balayage complet (temps)
    var TEMPS_PHASER = [0.25, 0.5, 1, 2, 4];      // periode (temps)
    var clicsBranches = {};
    // Page choisie a la souris : meme chemin que le bouton de mode du DDJ. Allumer ce bouton fait
    // changer le DDJ de mode, donc l'ecran et le controleur montrent toujours la meme page.
    function suivreSkin(deck) {
        if (!P.deck[deck]) { return; }
        var voulu = Math.round(engine.getValue("[Skin]", "ddj_pads_" + deck));
        var mode = voulu === 8 ? P.mode.keyboard : voulu;
        if (!(mode >= 0 && mode < 8) || P.deck[deck].mode === mode) { return; }
        journal("page de pads choisie a l'ecran : deck " + deck + ", mode " + mode);
        var status = P.deckStatus(deck);
        P.padMode(status & 0x0F, P.modeButtons[mode], 127, status, groupe(deck));
        P.padMode(status & 0x0F, P.modeButtons[mode], 0, status, groupe(deck));
    }
    // Clic sur un pad de la skin (PAD FX, KEY SHIFT) : comme si on pesait sur le pad du DDJ
    var clicTenu = {};
    function clicPad(deck, pad, appui) {
        if (!P.deck[deck]) { return; }
        var id = deck + ":" + pad;
        if (appui) { clicTenu[id] = P.deck[deck].mode * 16 + pad; }
        if (clicTenu[id] === undefined) { return; }
        var status = P.padStatus(deck, false);
        P.pad(status & 0x0F, clicTenu[id], appui ? 127 : 0, status);
        if (!appui) { delete clicTenu[id]; }
    }
    var clicsTimer = 0;
    var clicsEssais = 0;
    var pagesRelues = false;
    function brancherClics() {
        clicsEssais++;
        var reste = 0;
        // (21 dec. 22 h) pages des pads dans la skin : fleches < > (HOT CUE, BEAT JUMP) et page
        // de BEAT JUMP gardee d'une ouverture a l'autre
        [1, 2, 3, 4].forEach(function(deck) {
            ["hc", "jump"].forEach(function(quoi) {
                var cle = "ddj_" + quoi + "page_" + deck;
                if (clicsBranches[cle]) { return; }
                var c1 = engine.makeConnection("[Skin]", cle + "_moins", function(v) { if (v > 0) { changerPage(deck, quoi, -1); } });
                var c2 = c1 && engine.makeConnection("[Skin]", cle + "_plus", function(v) { if (v > 0) { changerPage(deck, quoi, 1); } });
                if (c1 && c2) { clicsBranches[cle] = c1; } else { reste++; }
            });
        });
        // (25 dec.) la skin commande comme le DDJ : page de pads choisie dans la liste, clic sur un pad
        [1, 2, 3, 4].forEach(function(deck) {
            if (!clicsBranches["pads" + deck]) {
                var cp = engine.makeConnection("[Skin]", "ddj_pads_" + deck, function() { suivreSkin(deck); });
                if (cp) { clicsBranches["pads" + deck] = cp; } else { reste++; }
            }
            for (var i = 1; i <= 8; i++) {
                (function(pad) {
                    var cle = "mondj_clic_" + deck + "_" + pad;
                    if (clicsBranches[cle]) { return; }
                    var cc = engine.makeConnection("[Skin]", cle, function(v) { clicPad(deck, pad - 1, v > 0); });
                    if (cc) { clicsBranches[cle] = cc; } else { reste++; }
                }(i));
            }
        });
        if (!pagesRelues && clicsBranches["ddj_jumppage_1"]) {
            pagesRelues = true;
            P.decks.forEach(function(deck) {
                if (!P.deck[deck]) { return; }
                var pj = Math.round(engine.getValue("[Skin]", "ddj_jump_" + deck)) || 0;
                if (pj < 0 || pj >= PAGES_SAUT.length) { pj = 0; }
                P.deck[deck].jumpScale = PAGES_SAUT[pj];
                engine.setValue("[Skin]", "ddj_hcpage_" + deck, 0);
                P.renderMode(deck, P.mode.beatJump);
            });
            P.decks.forEach(function(deck) {
                engine.makeConnection(groupe(deck), "pitch_adjust", function() { afficherKeyShift(deck); });
                afficherKeyShift(deck);
            });
            journal("pages des pads relues (BEAT JUMP gardee)");
        }
        Object.keys(clicsSkin).forEach(function(cle) {
            if (clicsBranches[cle]) { return; }
            var fleche = function(sens) {
                return function(v) {
                    if (v <= 0) { return; }
                    var n = P.clamp(Math.round(engine.getValue("[Skin]", cle)) + sens, 0, clicsSkin[cle] - 1);
                    engine.setValue("[Skin]", cle, n);
                    journal("choix skin " + cle + " = " + n);
                };
            };
            var c = engine.makeConnection("[Skin]", cle + "_moins", fleche(-1));
            var c2 = c && engine.makeConnection("[Skin]", cle + "_plus", fleche(1));
            if (c && c2) { clicsBranches[cle] = c; journal("fleches branchees : " + cle); } else { reste++; }
        });
        if ((reste === 0 || clicsEssais > 150) && clicsTimer) { engine.stopTimer(clicsTimer); clicsTimer = 0; }
    }
    // CUE comme sur un lecteur Pioneer : pendant la lecture, CUE ramene au point CUE et arrete,
    // quel que soit le mode CUE choisi dans les preferences de Mixxx.
    var cueArret = {};
    P.cue = function(_channel, _control, value, _status, group) {
        if (value && engine.getValue(group, "play")) {
            cueArret[group] = true;
            engine.setValue(group, "cue_gotoandstop", 1);
            return;
        }
        if (!value && cueArret[group]) {
            delete cueArret[group];
            return;
        }
        engine.setValue(group, "cue_default", value ? 1 : 0);
    };
    var holdDeBase = P.holdUnit;
    P.holdUnit = function(deck, unite, slot) {
        if (queueReverb.timer && unite === queueReverb.unite) {
            finirQueue();                           // on reappuie pendant la queue : on repart net
        }
        // (21 dec. soir : « la reverb colle ») un autre pad de la meme unite est deja tenu :
        // on le rend tout de suite, SANS queue. Avant, la queue retenait l'unite, et la base
        // gardait « reverb allumee sur le deck » comme etat d'origine a remettre : elle restait.
        if (P.heldUnits[unite]) {
            if (monteeReverb.timer) { engine.stopTimer(monteeReverb.timer); monteeReverb.timer = 0; }
            if (monteeReverb.groupe) { engine.setParameter(monteeReverb.groupe, "parameter4", monteeReverb.cible); }
            journal("PAD unite " + unite + " : pad " + queueReverb.tenue[unite] + " remplace par " + slot + " (sans queue)");
            delete queueReverb.tenue[unite];
            rendrePhaser(unite);
            releaseDeBase.call(P, unite);
        }
        journal("PAD unite " + unite + " case " + slot + " : tenue (deck " + deck + ")");
        // PHASER du pad (21 dec. soir) : +0,5 dB pendant qu'il est tenu
        var gp = "[EffectRack1_EffectUnit" + unite + "_Effect" + (slot || 1) + "]";
        if (slot && engine.getValue(gp, "loaded_effect") === E.phaser && !phaserGain[unite]) {
            var gd = groupe(deck), g0 = engine.getValue(gd, "pregain");
            phaserGain[unite] = {groupe: gd, avant: g0, monte: g0 * PHASER_PLUS};
            engine.setValue(gd, "pregain", phaserGain[unite].monte);
        }
        if (unite === 3 && slot === 1) {           // pad ECHO : duree choisie dans la skin
            engine.setValue("[EffectRack1_EffectUnit3_Effect1]", "parameter1", choix("mondj_echo", TEMPS_ECHO, 0.5));
        }
        holdDeBase.apply(P, arguments);
        if (slot) {
            var gt = "[EffectRack1_EffectUnit" + unite + "_Effect" + slot + "]";
            var ft = engine.getValue(gt, "loaded_effect");
            if (ft === E.flanger) {
                engine.setValue(gt, "parameter1", choix("mondj_flanger", TEMPS_FLANGER, 8));
            } else if (ft === E.phaser) {
                engine.setValue(gt, "parameter1", choix("mondj_phaser", TEMPS_PHASER, 1));
            }
        }
        queueReverb.deckTenu[unite] = deck;
        queueReverb.tenue[unite] = slot;           // apres : la base peut relacher l'ancien pad
        // PAD REVERB (21 dec. soir : « attaque trop ») : l'envoi monte doucement en ~1 s
        var gr = "[EffectRack1_EffectUnit" + unite + "_Effect" + (slot || 0) + "]";
        if (slot && engine.getValue(gr, "loaded_effect") === E.reverb) {
            if (monteeReverb.timer) { engine.stopTimer(monteeReverb.timer); }
            var cible = REGLAGES[E.reverb].parameter4;
            var pas = 0;
            monteeReverb = {groupe: gr, cible: cible, timer: 0};
            engine.setParameter(gr, "parameter4", 0);
            // (21 dec. 23 h 10) courbe en S sur 0,25 s jusqu'a 90 % (pas de bosse au sommet),
            // puis glisse lente jusqu'a 100 % sur 1 s pendant que la queue se remplit ; pas de 20 ms
            monteeReverb.timer = engine.beginTimer(20, function() {
                pas += 1;
                var t = pas * 20;
                var v;
                if (t <= 250) {
                    var x = t / 250;
                    v = 0.9 * x * x * (3 - 2 * x);
                } else {
                    var y = Math.min(1, (t - 250) / 1000);
                    v = 0.9 + 0.1 * y * y * (3 - 2 * y);
                }
                engine.setParameter(gr, "parameter4", cible * v);
                if (t >= 1250) { engine.stopTimer(monteeReverb.timer); monteeReverb.timer = 0; }
            });
        }
    };
    var monteeReverb = {timer: 0};
    var PHASER_PLUS = 1;                        // (le +0,5 dB ne changeait rien : retire)
    var phaserGain = {};
    function rendrePhaser(unite) {
        var r = phaserGain[unite];
        if (!r) { return; }
        delete phaserGain[unite];
        // si le TRIM a bouge pendant l'effet, on garde le reglage de l'utilisateur
        if (Math.abs(engine.getValue(r.groupe, "pregain") - r.monte) < 0.001) {
            engine.setValue(r.groupe, "pregain", r.avant);
        }
    }

    // PAD REVERB et PAD ECHO : quand on lache le pad, la reverb (ou l echo) n'est plus nourrie mais sa queue continue
    // de s'eteindre doucement (~2,5 s) au lieu de s'arreter sec ; ensuite l'unite est rendue.
    var QUEUE_REVERB_MS = 2500;
    var queueReverb = {timer: 0, unite: 0, groupe: "", envoi: 0, tenue: {}, deckTenu: {}};
    function finirQueue() {
        if (queueReverb.timer) { engine.stopTimer(queueReverb.timer); }
        queueReverb.timer = 0;
        if (queueReverb.fondu) { engine.stopTimer(queueReverb.fondu); queueReverb.fondu = 0; }
        if (queueReverb.mixAvant !== undefined) {
            engine.setParameter(queueReverb.uniteGr, "mix", queueReverb.mixAvant);
            delete queueReverb.mixAvant;
        }
        engine.setValue(queueReverb.groupe, "parameter4", queueReverb.envoi);
        journal("PAD unite " + queueReverb.unite + " : fin de la queue, unite rendue");
        releaseDeBase.call(P, queueReverb.unite);
    }
    var releaseDeBase = P.releaseUnit;
    P.releaseUnit = function(unite) {
        rendrePhaser(unite);
        var slot = queueReverb.tenue[unite];
        delete queueReverb.tenue[unite];
        var g = "[EffectRack1_EffectUnit" + unite + "_Effect" + slot + "]";
        var effetQueue = engine.getValue(g, "loaded_effect");
        if (slot && P.heldUnits[unite] && (effetQueue === E.reverb || effetQueue === E.echo)) {
            if (queueReverb.timer) { finirQueue(); }
            queueReverb.unite = unite;
            queueReverb.groupe = g;
            queueReverb.envoi = engine.getValue(g, "parameter4");
            if (monteeReverb.groupe === g) {
                if (monteeReverb.timer) { engine.stopTimer(monteeReverb.timer); monteeReverb.timer = 0; }
                engine.setParameter(g, "parameter4", monteeReverb.cible);
                queueReverb.envoi = engine.getValue(g, "parameter4");   // valeur pleine a rendre
            }
            engine.setValue(g, "parameter4", 0);    // plus d'entree : seule la queue reste
            var dureeQueue = QUEUE_REVERB_MS;
            if (effetQueue === E.reverb) {
                // (21 dec. 23 h 15) queue du reverb au choix (2 / 4 / 8 temps) ; elle s'eteint en
                // douceur sur le dernier temps au lieu d'etre coupee
                var dkQ = queueReverb.deckTenu[unite];
                var bpmQ = (dkQ && engine.getValue(groupe(dkQ), "bpm")) || bpmCible() || 120;
                bpmQ = Math.max(60, bpmQ);
                var unTemps = 60000 / bpmQ;
                dureeQueue = Math.round(choix("mondj_reverb", TEMPS_REVERB, 4) * unTemps);
                var ug = "[EffectRack1_EffectUnit" + unite + "]";
                queueReverb.uniteGr = ug;
                queueReverb.mixAvant = engine.getParameter(ug, "mix");
                var debutFondu = Math.max(0, dureeQueue - unTemps);
                queueReverb.fondu = engine.beginTimer(Math.max(20, Math.round(debutFondu)), function() {
                    var pasF = 0, nF = Math.max(1, Math.round(unTemps / 20)), m0 = queueReverb.mixAvant;
                    queueReverb.fondu = engine.beginTimer(20, function() {
                        pasF++;
                        var x = Math.min(1, pasF / nF);
                        engine.setParameter(ug, "mix", m0 * (1 - x * x * (3 - 2 * x)));
                        if (x >= 1) { engine.stopTimer(queueReverb.fondu); queueReverb.fondu = 0; }
                    });
                }, true);
            }
            journal("PAD unite " + unite + " case " + slot + " : lache -> queue " + dureeQueue + " ms");
            queueReverb.timer = engine.beginTimer(dureeQueue + 40, function() {
                queueReverb.timer = 0;
                finirQueue();
            }, true);
            return;
        }
        releaseDeBase.apply(P, arguments);
    };

    // ---- Bouton rond : un clic = LOAD, double clic = INSTANT DOUBLE -----------------
    // Le double copie le deck OPPOSE (1 <-> 2, 3 <-> 4 ; sinon l'autre cote qui joue) :
    // meme chanson, meme endroit, elle continue de jouer sur les deux decks.
    function sourceDouble(deck) {
        var candidats = deck % 2 === 1 ? [deck + 1, deck === 1 ? 4 : 2] : [deck - 1, deck === 2 ? 3 : 1];
        var i;
        for (i = 0; i < candidats.length; i++) {
            if (engine.getValue(groupe(candidats[i]), "play") > 0) { return candidats[i]; }
        }
        for (i = 0; i < candidats.length; i++) {
            if (engine.getValue(groupe(candidats[i]), "track_loaded") > 0) { return candidats[i]; }
        }
        return 0;
    }
    P.browsePress = function(_channel, control, value) {
        if (!value) {
            return;
        }
        var deck = control - P.mixerNote.browseLoad + 1;
        var g = groupe(deck);
        var etat = P.deck[deck];
        var maintenant = Date.now();
        if (engine.getValue("[Library]", "focused_widget") === 2) {
            engine.setValue("[Library]", "GoToItem", 1);
            if (engine.getValue("[Library]", "focused_widget") === 2) {
                engine.setValue("[Library]", "focused_widget", 3);
            }
        } else if (maintenant - (etat.lastLoad || 0) < P.config.doublePressMs) {
            etat.lastLoad = 0;
            var source = sourceDouble(deck);
            if (source) {
                engine.setValue(g, "CloneFromDeck", source);
                journal("INSTANT DOUBLE : deck " + source + " -> deck " + deck);
            }
        } else {
            etat.lastLoad = maintenant;
            engine.setValue(g, "LoadSelectedTrack", 1);
        }
    };

    // ---- BEAT JUMP : pages avec PARAMETER < / > -----------------------------------
    // Page 1 : 1 2 4 8, page 2 : 4 8 16 32, page 3 : 16 32 64 128 (gauche = recul).
    function pageSaut(deck, direction) {
        var etat = P.deck[deck];
        var actuelle = PAGES_SAUT.indexOf(etat.jumpScale);
        if (actuelle < 0) { actuelle = 0; }
        var nouvelle = P.clamp(actuelle + direction, 0, PAGES_SAUT.length - 1);
        etat.jumpScale = PAGES_SAUT[nouvelle];
        etat.mode = P.mode.beatJump;
        engine.setValue("[Skin]", "ddj_jump_" + deck, nouvelle);
        P.updateModeLeds(deck);
        P.renderMode(deck, P.mode.beatJump);          // les LED changent tout de suite
    }
    function avecPagesSaut(deBase, notes, direction) {
        return function(_channel, control, value, _status, group) {
            if (notes.indexOf(control) === P.mode.beatJump) {
                if (value) { pageSaut(P.deckFromGroup(group), direction); }
                return;
            }
            if (notes.indexOf(control) === P.mode.hotCue) {
                if (value) { changerPage(P.deckFromGroup(group), "hc", direction); }
                return;
            }
            deBase.apply(P, arguments);
        };
    }
    // ---- PAGES DES PADS (21 dec. 22 h) -------------------------------------------------
    // HOT CUE : c'est le LOGICIEL qui decide de la page (PAGE < > du DDJ ou fleches de la
    // skin) ; les pads du DDJ sont rallumes selon cette page sur ses deux pages internes,
    // donc le contrôleur et la skin restent synchronises.
    var pageHc = {1: 0, 2: 0, 3: 0, 4: 0};
    function changerPage(deck, quoi, direction) {
        if (quoi === "jump") {
            pageSaut(deck, direction);
            return;
        }
        pageHc[deck] = P.clamp(pageHc[deck] + direction, 0, 1);
        engine.setValue("[Skin]", "ddj_hcpage_" + deck, pageHc[deck]);
        P.renderMode(deck, P.mode.hotCue);
    }
    P.padActions[P.mode.hotCue] = function(deck, page, pad, value, shifted) {
        P.padHotCue(deck, pad + 1 + (pageHc[deck] || 0) * 8, value, shifted);
    };
    P.padColors[P.mode.hotCue] = function(deck, page, pad) {
        return P.hotCueColor(deck, pad + 1 + (pageHc[deck] || 0) * 8);
    };
    // KEY SHIFT : le pad de la tonalite choisie reste allume dans la skin (comme sur le DDJ)
    function afficherKeyShift(deck) {
        var ton = Math.round(engine.getValue(groupe(deck), "pitch_adjust"));
        for (var i = 0; i < 8; i++) {
            engine.setValue("[Skin]", "mondj_ks_" + deck + "_" + (i + 1), P.semitones[0][i] === ton ? 1 : 0);
        }
    }
    P.pagePrev = avecPagesSaut(P.pagePrev, P.pagePrevNotes, -1);
    P.pageNext = avecPagesSaut(P.pageNext, P.pageNextNotes, 1);

    // ---- PAD FX : BRAKE (freinage de vinyle) et SPIN BACK --------------------------
    // Keylock coupe pendant l'effet (sinon le son se deforme), freinage plus lent,
    // spin back plus doux et moins fort. Slip : la piste continue dessous.
    // SPIN BACK (21 dec. soir) : un appui lance un spin back COMPLET de 4 temps (meme si on
    // lache avant) ; ensuite la musique repart a sa place (slip). Le relachement est ignore.
    var SPINBACK_TEMPS = 4;
    var entreeVinyle = false;          // vrai pendant l'appel du pad VINYL BRAKE
    // BRAKE (21 dec. soir) : simple stop. Appui = arret net ; lacher = la musique repart a sa
    // place (slip), comme avant.
    var stopEtat = {};
    function stopPad(deck, value) {
        var g = groupe(deck);
        if (value) {
            if (stopEtat[deck]) { return; }
            stopEtat[deck] = {play: engine.getValue(g, "play"), slip: engine.getValue(g, "slip_enabled")};
            P.deck[deck].rampeLancee = false;
            engine.setValue(g, "slip_enabled", 1);
            engine.setValue(g, "play", 0);
            return;
        }
        var r = stopEtat[deck];
        if (!r) { return; }
        delete stopEtat[deck];
        if (r.play) { engine.setValue(g, "play", 1); }
        if (r.slip) {
            retourSlip(deck, "fin du stop");
        } else {
            engine.setValue(g, "slip_enabled", 0);           // eteindre le slip ramene a sa place
        }
    }
    // SPIN BACK (21 dec. soir) : comme un backspin a la main. Depart moins rapide (on entend les
    // kicks reculer), aigus coupes comme le backspin du jog, volume qui baisse avec de la
    // reverb sur 4 temps, puis la musique RESTE ARRETEE (comme un vrai disque) ; la queue de
    // reverb s'eteint seule.
    // (21 dec. soir) le spin back de Mixxx reaccelerait au milieu : on pilote nous-memes la
    // vitesse du disque (scratch2) toutes les 20 ms, sur une courbe qui ne fait QUE ralentir,
    // comme un disque lance vers l'arriere que le moteur retient.
    var SPIN_VITESSE = -4.0, SPIN_COURBE = 1.15;
    var SPIN_TEMPS = [2, 4, 8];        // reglage sous le pad dans la skin
    function spinBackPad(deck, value) {
        var g = groupe(deck);
        var etat = P.deck[deck];
        if (!value || spinFin[deck]) { return; }        // un appui = un spin back complet
        var bpm = engine.getValue(g, "bpm") || 120;
        var dureeMs = Math.round(choix("mondj_spin", SPIN_TEMPS, SPINBACK_TEMPS) * 60000 / bpm);
        var avant = {gain: engine.getValue(g, "pregain"), keylock: engine.getValue(g, "keylock"),
            aigus: engine.getValue(eqDe(deck), "parameter3")};
        etat.spinPad = true;
        etat.rampeLancee = false;
        engine.setValue(g, "keylock", 0);
        engine.setValue(eqDe(deck), "parameter3", Math.min(avant.aigus, BACKSPIN_AIGUS));
        var avecReverb = !P.heldUnits[3];
        var grv = "[EffectRack1_EffectUnit3_Effect2]";
        if (avecReverb) {
            P.holdUnit(deck, 3, 2);
            // (21 dec. soir : « un peu trop de reverb ») la moitie de la reverb du pad, et
            // seulement pendant la deuxieme moitie du spin back
            if (monteeReverb.timer) { engine.stopTimer(monteeReverb.timer); monteeReverb.timer = 0; }
            engine.setParameter(grv, "parameter4", 0);
        }
        var cibleSpin = 0.19;   // (21 dec.) reverb du spin back inchange, malgre l'envoi plus fort du pad
        var gain0 = avant.gain * BACKSPIN_GAIN, t0 = Date.now();
        engine.setValue(g, "pregain", gain0);
        engine.setValue(g, "scratch2", SPIN_VITESSE);
        engine.setValue(g, "scratch2_enable", 1);
        var fondu = engine.beginTimer(20, function() {
            var x = Math.min(1, (Date.now() - t0) / dureeMs);
            if (avecReverb) { engine.setParameter(grv, "parameter4", cibleSpin * Math.max(0, (x - 0.5) * 2)); }
            engine.setValue(g, "scratch2", SPIN_VITESSE * Math.pow(1 - x, SPIN_COURBE));
            engine.setValue(g, "pregain", gain0 * Math.pow(1 - x, 1.6));
            if (x >= 1) { engine.stopTimer(fondu); fondu = 0; }
        });
        spinFin[deck] = engine.beginTimer(dureeMs, function() {
            spinFin[deck] = 0;
            if (fondu) { engine.stopTimer(fondu); }
            engine.setValue(g, "play", 0);              // le disque reste arrete
            engine.setValue(g, "scratch2", 0);
            engine.setValue(g, "scratch2_enable", 0);
            engine.setValue(g, "pregain", avant.gain);
            engine.setValue(g, "keylock", avant.keylock);
            engine.setValue(eqDe(deck), "parameter3", avant.aigus);
            etat.spinPad = false;
            if (avecReverb && P.heldUnits[3]) { P.releaseUnit(3); }   // queue de reverb
        }, true);
    }
    var spinFin = {};
    P.padTrick = function(deck, spinback, value) {
        var g = groupe(deck);
        var etat = P.deck[deck];
        if (spinback) {
            spinBackPad(deck, value);
            return;
        }
        if (!entreeVinyle) {
            stopPad(deck, value);
            return;
        }
        padTrickBase(deck, spinback, value);
    };
    function padTrickBase(deck, spinback, value) {
        var g = groupe(deck);
        var etat = P.deck[deck];
        if (value) {
            etat.rampeLancee = false;           // (21 dec.) sinon le code du jog croyait a une fin de backspin
            if (!etat.truc) {
                etat.truc = {play: engine.getValue(g, "play"), slip: engine.getValue(g, "slip_enabled"),
                    keylock: engine.getValue(g, "keylock"), gain: engine.getValue(g, "pregain")};
                engine.setValue(g, "slip_enabled", 1);
                engine.setValue(g, "keylock", 0);
            } else if (etat.trucActif !== undefined) {
                lancer(deck, etat.trucActif, false);
            }
            engine.setValue(g, "pregain", spinback ? etat.truc.gain * 0.6 : etat.truc.gain);
            etat.trucActif = spinback;
            freinVinyle(deck, true);
            return;
        }
        if (!etat.truc || etat.trucActif !== spinback) {
            return;
        }
        freinVinyle(deck, false);
        var r = etat.truc;
        if (r.play) { engine.setValue(g, "play", 1); }
        engine.setValue(g, "keylock", r.keylock);
        engine.setValue(g, "pregain", r.gain);
        etat.truc = null;
        etat.trucActif = undefined;
        if (r.slip) {
            retourSlip(deck, "fin du brake / spin back");   // slip deja allume : on revient a sa place
        } else {
            engine.setValue(g, "slip_enabled", 0);           // eteindre le slip ramene a sa place
        }
    }
    // VINYL BRAKE (21 dec. soir) : vitesse pilotee (scratch2) de la vitesse actuelle a 0 en
    // exactement N temps (reglage sous le pad dans la skin : 1, 2, 4 ou 8), puis arret
    // jusqu'au relachement.
    var VINYLE_TEMPS = [1, 2, 4, 8], freinTimer = {};
    function freinVinyle(deck, on) {
        var g = groupe(deck);
        if (freinTimer[deck]) { engine.stopTimer(freinTimer[deck]); freinTimer[deck] = 0; }
        if (!on) {
            engine.setValue(g, "scratch2", 0);
            engine.setValue(g, "scratch2_enable", 0);
            return;
        }
        if (!engine.getValue(g, "play")) { return; }
        var v0 = engine.getValue(g, "rate_ratio") || 1;
        var bpm = engine.getValue(g, "bpm") || 120;
        var dureeMs = choix("mondj_vinyl_len", VINYLE_TEMPS, 4) * 60000 / bpm;
        var t0 = Date.now();
        engine.setValue(g, "scratch2", v0);
        engine.setValue(g, "scratch2_enable", 1);
        freinTimer[deck] = engine.beginTimer(20, function() {
            var x = Math.min(1, (Date.now() - t0) / dureeMs);
            engine.setValue(g, "scratch2", v0 * Math.pow(1 - x, 1.3));
            if (x >= 1) { engine.stopTimer(freinTimer[deck]); freinTimer[deck] = 0; }
        });
    }
    function lancer(deck, spinback, on) {
        if (spinback) {
            engine.spinback(deck, on, 1.8, -10);     // depart rapide qui ralentit (comme a la main)
        } else {
            engine.brake(deck, on, 0.35);           // freinage de vinyle (defaut 1.0 = arret sec)
        }
    }

    // ---- SAMPLER -> STEMS ---------------------------------------------------
    function stemsAudibles(deck) {
        var liste = [];
        for (var s = 1; s <= 4; s++) {
            if (!engine.getValue(stemGroupe(deck, s), "mute")) { liste.push(s); }
        }
        return liste;
    }

    P.padColors[P.mode.sampler] = function(deck, page, pad) {
        var s = (pad % 4) + 1;
        if (!aDesStems(deck)) {      // en preparation : les pads clignotent, et ne font rien
            return engine.getValue(groupe(deck), "mondj_stems_etat") === 1 ? P.blinkColor(STEM_COULEUR[s - 1], c.off) : c.off;
        }
        if (pad < 4) {
            return engine.getValue(stemGroupe(deck, s), "mute") ? c.off : STEM_COULEUR[s - 1];
        }
        // en bas : clignote = ce stem recoit les effets
        return engine.getValue(stemGroupe(deck, s), "mondj_fx") ? P.blinkColor(STEM_COULEUR[s - 1], c.off) : STEM_COULEUR[s - 1];
    };

    // (25 dec.) haut : couper / remettre ; SHIFT + haut : ce stem seul ; bas : ce stem recoit BEAT FX et PAD FX
    P.padActions[P.mode.sampler] = function(deck, page, pad, value, shifted) {
        if (!value || !aDesStems(deck)) {
            return;
        }
        var s = (pad % 4) + 1;
        if (pad >= 4) {
            P.toggle(stemGroupe(deck, s), "mondj_fx");
            console.log("[MonDJ] effets sur les stems, deck " + deck + " : " + (["DRUMS", "BASS", "OTHER", "VOCALS"].filter(function(nom, i) {
                return engine.getValue(stemGroupe(deck, i + 1), "mondj_fx");
            }).join(" + ") || "toute la chanson"));
            return;
        }
        if (!shifted) {
            P.toggle(stemGroupe(deck, s), "mute");
            return;
        }
        var seuls = stemsAudibles(deck);
        var dejaSeul = seuls.length === 1 && seuls[0] === s;
        for (var k = 1; k <= 4; k++) {
            engine.setValue(stemGroupe(deck, k), "mute", dejaSeul || k === s ? 0 : 1);
        }
    };

    // ---- BEAT FX ----------------------------------------------------------
    // (25 dec.) Mixxx ignore « loaded_effect = 0 » : de vieux effets (phaser, flanger) restaient
    // charges, eteints, derriere le BEAT FX. « clear » les enleve pour de vrai.
    function viderCase(g) {
        if (engine.getValue(g, "loaded") > 0 || engine.getValue(g, "loaded_effect") > 0) {
            engine.setValue(g, "enabled", 0);
            engine.setValue(g, "clear", 1);
            engine.setValue(g, "clear", 0);
        }
    }
    function chargerSlots(unite, liste) {
        if (liste && liste.mondj !== undefined) {
            var idx = indexMondj();
            for (var j = 1; j <= 3; j++) {
                var gj = "[EffectRack1_EffectUnit" + unite + "_Effect" + j + "]";
                if (j === 1) {
                    if (idx > 0 && engine.getValue(gj, "loaded_effect") !== idx) {
                        engine.setValue(gj, "loaded_effect", idx);
                    }
                    engine.setValue(gj, "parameter1", liste.mondj);
                    engine.setValue(gj, "enabled", 1);
                } else {
                    viderCase(gj);
                    engine.setValue(gj, "enabled", 0);
                }
            }
            if (!idx) { journal("effet MonDJ introuvable dans la liste des effets"); }
            return;
        }
        for (var i = 1; i <= 3; i++) {
            var g = "[EffectRack1_EffectUnit" + unite + "_Effect" + i + "]";
            var item = liste[i - 1];
            var voulu = item ? (item.length ? item[0] : item) : 0;
            if (unite === 1 && !voulu) { viderCase(g); }
            if (engine.getValue(g, "loaded_effect") !== voulu) {
                engine.setValue(g, "loaded_effect", voulu);
            }
            var meta = voulu in META ? META[voulu] : META_DEFAUT;
            if (voulu && meta !== null) {
                engine.setParameter(g, "meta", meta);
            }
            var reglages = REGLAGES[voulu];
            if (reglages) {
                Object.keys(reglages).forEach(function(k) {
                    engine.setParameter(g, k, reglages[k]);
                });
            }
            if (VALEURS[voulu] && unite !== 1) {    // (unite 1 : le BEAT regle le temps)
                Object.keys(VALEURS[voulu]).forEach(function(k) { engine.setValue(g, k, VALEURS[voulu][k]); });
            }
            if (item && item.length) {
                var params = item[1];
                Object.keys(params).forEach(function(k) { engine.setParameter(g, k, params[k]); });
            }
            engine.setValue(g, "enabled", item ? 1 : 0);
        }
    }

    // MOBIUS : un balayage continu cale sur le tempo. La duree d'un cycle = la valeur BEAT.
    var mob = {timer: 0, phase: 0};
    function tempoActuel() {
        var bpm = 0;
        P.decks.forEach(function(d) {
            var g = groupe(d);
            if (!bpm && engine.getValue(g, "play")) { bpm = engine.getValue(g, "bpm"); }
        });
        return bpm > 40 ? bpm : 120;
    }
    function mobius(on) {
        var nom = positionNom() || "";
        if (mob.timer) { engine.stopTimer(mob.timer); mob.timer = 0; }
        if (!on || nom.indexOf("MOBIUS") !== 0 || estMondj()) { return; }   // MOBIUS MonDJ : rien a piloter
        var dent = nom === "MOBIUS SAW";
        mob.phase = 0;
        mob.timer = engine.beginTimer(25, function() {
            var cycle = Math.max(1, P.beatValue()) * 60 / tempoActuel();      // secondes
            mob.phase = (mob.phase + 0.025 / cycle) % 1;
            var v = dent ? 1 - mob.phase                                      // monte sans fin
                : (mob.phase < 0.5 ? 1 - mob.phase * 2 : (mob.phase - 0.5) * 2);
            engine.setParameter(SLOT_BFX, "parameter3", 0.04 + 0.92 * v);
        });
    }
    function pitchNeutre() {
        // le pitch ne doit jamais rester applique quand on change d'effet ou qu'on coupe
        for (var i = 1; i <= 3; i++) {
            var g = "[EffectRack1_EffectUnit1_Effect" + i + "]";
            if (engine.getValue(g, "loaded_effect") === E.pitch) {
                engine.setValue(g, "parameter1", 0);
                engine.setValue(g, "enabled", 0);
            }
        }
    }
    function chargerBeatFx(position) {
        pitchNeutre();
        beatDesEchos(P.beatFxPositions[position]);
        if (pitchFx.mixAvant !== undefined && P.beatFxPositions[position] !== "PITCH") {
            // PITCH met le mix a 100 % ; les autres effets retrouvent le dosage d'avant
            engine.setParameter(P.beatFxUnit, "mix", pitchFx.mixAvant);
            delete pitchFx.mixAvant;
        }
        var combo = BEAT_FX_COMBO[P.beatFxPositions[position]];
        if (combo) {
            chargerSlots(1, combo);
            if (combo.mondj !== undefined) {
                mondjReglages();
                mondjOn(P.beatFx.on);
            } else {
                if (P.beatFxPositions[position] !== "PITCH") {
                    engine.setParameter(P.beatFxUnit, "mix", mixBfx());   // le knob reprend la main
                }
                // le reverb ne rend que la queue : Dry+Wet (LEVEL/DEPTH dose la queue) ; le
                // flanger et le phaser rendent deja le son entier : sec/humide
                engine.setValue(P.beatFxUnit, "mix_mode", combo[0] === E.reverb ? 1 : 0);
                // l'unite restait allumee par l'effet MonDJ (memoire) : PITCH et MOBIUS ne
                // doivent s'entendre que si le BEAT FX est a ON
                engine.setValue(P.beatFxUnit, "enabled", P.rbConnecte && P.beatFx.on ? 1 : 0);
            }
            appliquerTemps(P.beatValue());
            if (P.beatFxPositions[position] === "PITCH") { appliquerPitch(); }
            afficherBeat();
            planifierReglagesBfx();
        }
    }

    // (22 dec.) REVERB / FLANGER / PHASER du BEAT FX : Mixxx charge l'effet APRES la fin de
    // notre script, avec ses valeurs d'usine ; les reglages envoyes tout de suite etaient donc
    // perdus (flanger : 6,4 ms de largeur au lieu de 0,8). On les renvoie une fois charge.
    // (l'effet du BEAT FX choisi, si c'est un des trois effets de pad ; 0 sinon)
    function effetDePad() {
        var c = BEAT_FX_COMBO[positionNom()];
        var eff = c && c.length ? c[0] : 0;
        return eff === E.reverb || eff === E.flanger || eff === E.phaser ? eff : 0;
    }
    function reglerBfxCommePad() {
        if (estMondj()) {                          // meme precaution : mode, BEAT et niveau
            if (engine.getValue(SLOT_BFX, "loaded_effect") === indexMondj()) {
                mondjReglages();
                engine.setValue(SLOT_BFX, "button_parameter1", P.beatFx.on ? 1 : 0);
            }
            return;
        }
        if (positionNom() === "PITCH") {           // l'effet se charge apres le script : on redit tout
            if (engine.getValue(SLOT_BFX, "loaded_effect") === E.pitch) { appliquerPitch(); }
            return;
        }
        var eff = effetDePad();
        if (!eff) { return; }
        if (engine.getValue(SLOT_BFX, "loaded_effect") !== eff) {
            journal("BEAT FX : effet pas encore charge, on recommence");
            engine.setValue(SLOT_BFX, "loaded_effect", eff);
            return;
        }
        if (engine.getValue(SLOT_BFX, "enabled") <= 0) { engine.setValue(SLOT_BFX, "enabled", 1); }
        var reverbEnCours = eff === E.reverb && (bfxRev.montee || bfxRev.queue);
        if (!reverbEnCours && Math.abs(engine.getParameter(SLOT_BFX, "meta") - 1) > 0.01) {
            engine.setParameter(SLOT_BFX, "meta", 1);
        }
        var r = reglagesBfx(eff);
        Object.keys(r).forEach(function(k) {
            if (reverbEnCours && k === "parameter4") { return; }   // l'envoi suit la montee / la queue
            if (Math.abs(engine.getParameter(SLOT_BFX, k) - r[k]) > 0.002) {
                engine.setParameter(SLOT_BFX, k, r[k]);
            }
        });
        appliquerTemps(P.beatValue());
    }
    var reglagesBfxTimers = [];
    function planifierReglagesBfx() {
        reglagesBfxTimers.forEach(function(t) { engine.stopTimer(t); });
        reglagesBfxTimers = [60, 200, 500, 1000].map(function(ms) {
            var id = engine.beginTimer(ms, function() {
                reglagesBfxTimers = reglagesBfxTimers.filter(function(t) { return t !== id; });
                reglerBfxCommePad();
            }, true);
            return id;
        });
    }
    // Sur MASTER (micro, sampler), le moteur ne donne pas le tempo a l'effet : il lit alors le
    // temps en SECONDES. On convertit, et la conversion suit le BPM. Depuis la version du 22 dec.,
    // le moteur donne le tempo a MASTER ([Master],mondj_master_tempo = 1) : plus rien a convertir
    // pour MASTER quand un deck joue ; micro et sampler gardent la conversion.
    var masterATempo = engine.getValue("[Master]", "mondj_master_tempo") > 0;
    function tempsPourEffet(temps) {
        if (typeof P.beatFx.target === "number") { return temps; }
        if (masterATempo && P.beatFx.target === "master") { return temps; }
        return Math.max(0.25, temps * 60 / Math.max(40, bpmCible()));
    }
    engine.beginTimer(500, function() {
        if (P.beatFx.position !== null && P.beatFx.on && effetDePad()) { reglerBfxCommePad(); }
    });

    // Regle le temps (delai de l'echo, vitesse du flanger, du phaser, de l'autopan) en temps.
    function appliquerTemps(temps) {
        if (estMondj()) {
            engine.setValue(SLOT_BFX, "parameter2", temps);
            engine.setValue(SLOT_BFX, "parameter4", Math.max(40, Math.min(250, bpmCible())));
            return;
        }
        for (var i = 1; i <= 3; i++) {
            var g = "[EffectRack1_EffectUnit1_Effect" + i + "]";
            var eff = engine.getValue(g, "loaded_effect");
            var p = TEMPS[eff];
            if (p) {
                var tempsEff = eff === E.flanger || eff === E.phaser ? tempsPourEffet(temps) : temps;
                if (Math.abs(engine.getValue(g, "parameter" + p) - tempsEff) > 0.005) {
                    engine.setValue(g, "parameter" + p, tempsEff);
                }
            }
            if (eff === E.tremolo) {
                // TRANS : la vitesse du tremolo est en coupures par temps (1/temps)
                engine.setValue(g, "parameter2", Math.max(0.25, Math.min(8, 1 / temps)));
                engine.setValue(g, "parameter4", 0.005);           // onde carree : ca coupe net
                engine.setValue(g, "parameter6", 1);               // cale sur le temps
            }
        }
    }

    // PITCH : le selecteur BEAT choisit la tonalite (-12 ... +12 demi-tons),
    // LEVEL/DEPTH va de "aucun changement" (minimum) a la tonalite choisie (maximum).
    var TONS = [-12, -11, -10, -9, -8, -7, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 5, 6, 7, 8, 9, 10, 11, 12];
    var NB_BEATS_SKIN = 11;                     // pages 0-10 = temps, 11+ = tonalites dans la skin
    var pitchFx = {ton: TONS.indexOf(3), niveau: 0.5};
    function appliquerPitch() {
        if (pitchFx.mixAvant === undefined) {
            pitchFx.mixAvant = engine.getParameter(P.beatFxUnit, "mix");   // rendu en quittant PITCH
        }
        engine.setParameter(P.beatFxUnit, "mix", 1);
        engine.setValue(SLOT_BFX, "parameter2", 1);            // plage : 1 octave
        // glissement continu. (23 dec. : l'arrondi au demi-ton est un BOUTON de l'effet ; on ecrivait
        // dans parameter3, qui n'existe pas : rien ne bougeait avant 31,6 % du knob)
        engine.setValue(SLOT_BFX, "button_parameter1", 0);
        // courbe douce (21 dec., retour : trop sensible) : presque rien autour de la
        // position de depart, la hauteur monte surtout dans le dernier tiers du knob
        if (pitchMontant()) {
            // MODE « MONTE SEULEMENT » : 0 % = hauteur normale, 100 % = +5 demi-tons
            engine.setValue(SLOT_BFX, "parameter1", courbePitch(pitchFx.niveau) * PITCH_HAUT_MAX / 12);
            return;
        }
        // MODE ± : midi = hauteur normale, extremes = +/- 5 demi-tons
        var d = Math.max(-1, Math.min(1, (pitchFx.niveau - 0.5) * 2));
        engine.setValue(SLOT_BFX, "parameter1", (d < 0 ? -1 : 1) * courbePitch(Math.abs(d)) * PITCH_MAX / 12);
    }
    // Deux facons de jouer le PITCH, choisies dans la skin (bouton « PITCH ± / PITCH + » du
    // panneau BEAT FX) : [Skin],mondj_pitch_haut = 0 monte et descend, 1 monte seulement
    var PITCH_HAUT_MAX = 5;     // demi-tons au maximum (mode +)
    var PITCH_MAX = 5;          // demi-tons au maximum de chaque cote (mode ±)
    function courbePitch(x) { return Math.pow(Math.max(0, Math.min(1, x)), 1.5); }
    function pitchMontant() { return engine.getValue("[Skin]", "mondj_pitch_haut") > 0; }
    engine.makeConnection("[Skin]", "mondj_pitch_haut", function() {
        if (P.beatFx.position !== null && positionNom() === "PITCH") {
            appliquerPitch();
            afficherBeat();
        }
    });
    // l'ecran montre le pourcentage (-100 ... +100, centre = 0 ; ou 0 ... 100 en mode montant)
    function pourcentPitch() {
        return pitchMontant() ? Math.round(pitchFx.niveau * 100) : Math.round((pitchFx.niveau - 0.5) * 200);
    }
    function pagePitch() {      // pas de 5 %
        return pitchMontant() ? Math.round(pitchFx.niveau * 20) : Math.round((pitchFx.niveau - 0.5) * 40);
    }
    function afficherBeat() {
        engine.setValue("[Skin]", "ddj_fx_beat",
            positionNom() === "PITCH" ? NB_BEATS_SKIN + 20 + pagePitch() : pageBeat());
        ecranDdj();
    }
    // pages de la skin : 0-10 = temps, 11-51 = PITCH, 52-62 = temps negatifs (ENIGMA JET)
    function pageBeat() { return P.beatFx.beatIndex + (jetNegatif() ? NB_BEATS_SKIN + 41 : 0); }

    // ---- Ecran BEAT FX du DDJ (decode d'apres VirtualDJ) ------------------------------
    // 00 0A 00 28 00 26 + nom de l'effet, 00 0B + valeur BEAT ; texte ASCII range en 7 bits.
    function ranger7(octets, taille) {
        var out = [], acc = 0, n = 0;
        octets.forEach(function(o) {
            acc |= o << n; n += 8;
            while (n >= 7) { out.push(acc & 0x7F); acc >>= 7; n -= 7; }
        });
        if (n) { out.push(acc & 0x7F); }
        while (out.length < taille) { out.push(0); }
        return out;
    }
    function ascii(t) {
        var o = [];
        for (var i = 0; i < t.length; i++) { o.push(t.charCodeAt(i) & 0x7F); }
        return o;
    }
    function texteBeat(v) {
        var fr = {0.0625: "1/16", 0.125: "1/8", 0.25: "1/4", 0.5: "1/2", 0.75: "3/4"};
        return fr[v] || String(v);
    }
    function ecranDdj() {
        if (!P.rbConnecte || !rb.ecranPret) { return; }
        var nom = positionNom() || "";
        var pc = Math.round(pagePitch() * 5);
        var beat = nom === "PITCH" ? (pc > 0 ? "+" + pc : String(pc)) + "%"
            : (jetNegatif() ? "-" : "") + texteBeat(P.beatValue());
        envoyer([0x00, 0x0A, 0x00, 0x28, 0x00, 0x26].concat(ranger7([0x00].concat(ascii(nom)), 38)));
        var b = ascii(beat);
        envoyer([0x00, 0x0B].concat(ranger7(b, Math.max(6, Math.ceil(b.length * 8 / 7) + 2))));
    }

    // BEAT < / > : toujours la valeur Pioneer (1/16 ... 32), affichee dans la skin,
    // appliquee au roll ou au temps de l'effet.
    function pasBeat(direction, note) {
        return function(_channel, _control, value) {
            P.beatFxLed(note, value > 0);
            if (!value) {
                return;
            }
            var fx = P.beatFx;
            if (positionNom() === "PITCH") {
                return;                            // une seule plage (comme Virtual DJ)
            }
            if (JET_DESCEND && positionNom() === "ENIGMA JET"
                    && fx.beatIndex === 0 && direction === (jetBas ? 1 : -1)) {
                jetBas = !jetBas;                  // 1/16 <-> -1/16
                engine.setValue(SLOT_BFX, "parameter1", modeMondj());
            } else {
                fx.beatIndex = P.clamp(fx.beatIndex + (jetNegatif() ? -direction : direction),
                    0, P.config.beatValues.length - 1);
            }
            var temps = P.beatValue();
            appliquerTemps(temps);

            engine.setValue("[Skin]", "ddj_fx_beat", pageBeat());
            ecranDdj();
            journal("BEAT : " + (jetNegatif() ? "-" : "") + temps);
        };
    }
    P.beatDown = pasBeat(-1, P.beatFxNote.beatDown);
    P.beatUp = pasBeat(1, P.beatFxNote.beatUp);

    P.beatFxSelect = function(_channel, control, value) {
        var position = control - P.beatFxNote.select;
        if (!value || position === P.beatFx.position) {
            return;
        }
        var etaitOn = P.beatFx.on;
        P.setBeatFx(false);
        P.beatFx.position = position;
        journal("BEAT FX : " + P.beatFxPositions[position] + " (connecte rekordbox : " + P.rbConnecte + ")");
        if (!P.rollType()) {
            chargerBeatFx(position);
        }
        // comme sur le DDJ : changer d'effet remet le Beat FX a OFF (voyant compris,
        // renvoye un peu plus tard au cas ou le DDJ le rallume lui-meme)
        if (etaitOn) {
            journal("BEAT FX remis a OFF (nouvel effet)");
            engine.beginTimer(150, function() {
                if (!P.beatFx.on) { P.beatFxLed(P.beatFxNote.on, false); }
            }, true);
        }
    };

    // Sans connexion rekordbox, le DDJ applique deja ses effets au mix : Mixxx n'ajoute rien.
    var setBeatFxDeBase = P.setBeatFx;
    P.setBeatFx = function(on) {
        if (!on) { pitchNeutre(); }
        setBeatFxDeBase.call(P, on);
        if (on) { P.dernierOn = Date.now(); }
        mobius(on);
        if (P.rbConnecte) {
            // comme VirtualDJ : le voyant ON/OFF du DDJ suit l'etat (note 0x4D), et le DDJ
            // remet alors son propre etat ON a jour -> plus besoin d'appuyer deux fois
            midi.sendShortMsg(0x94, 0x4D, on ? 0x7F : 0x00);
        }
        if (on && positionNom() === "PITCH") {
            engine.setValue(SLOT_BFX, "enabled", 1);
            appliquerPitch();
        }
        journal("BEAT FX " + (on ? "ON" : "OFF") + " ; connecte : " + P.rbConnecte
            + " ; mix : " + engine.getParameter(P.beatFxUnit, "mix").toFixed(2));
        if (!P.rbConnecte) {
            engine.setValue(P.beatFxUnit, "enabled", 0);
        }
    };

    // En mode rekordbox, le DDJ annonce l'etat de BEAT FX ON (note 0x46).
    P.fxOnStateRb = function(_channel, _control, value, status) {
        var on = (status & 0xF0) === 0x90 && value > 0;
        // Protection : le DDJ repond 46 00 un peu apres chaque 4D 00 (ex. changement
        // d'effet). Si cette reponse tardive arrive juste apres un ON, elle eteignait l'effet.
        if (!on && P.beatFx.on && Date.now() - (P.dernierOn || 0) < 300) {
            journal("ON/OFF : OFF tardif du DDJ ignore (" + (Date.now() - P.dernierOn) + " ms apres ON)");
            midi.sendShortMsg(0x94, 0x4D, 0x7F);
            return;
        }
        if (on !== P.beatFx.on) {
            P.setBeatFx(on);
        }
    };

    // ---- BEAT FX ON/OFF : un seul appui, quel que soit l'etat que le DDJ croit avoir ----
    // Bouton-poussoir : 127 a l'appui puis 0 au relachement (vite). Si le DDJ envoie 0 seul,
    // c'est qu'il bascule lui-meme : ce 0 compte aussi comme un appui.
    var bouton = {appui: 0, poussoir: false};
    P.beatFxOn = function(_channel, _control, value) {
        var t = Date.now();
        if (value > 0) {
            bouton.appui = t;
            P.setBeatFx(!P.beatFx.on);
            return;
        }
        if (t - bouton.appui < 350) {
            bouton.poussoir = true;            // relachement normal
            return;
        }
        if (bouton.poussoir) {
            return;                             // relachement apres un long appui
        }
        journal("ON/OFF : bascule du DDJ (0 seul) traitee comme un appui");
        P.setBeatFx(!P.beatFx.on);
    };

    // ---- PAD FX : ECHO OUT ----------------------------------------------------
    // Dans Mixxx, les effets passent APRES le fader du canal : l'echo continue quand on
    // baisse le fader, et la musique revient a sa place quand on le remonte.
    // Tenir le pad : la piste entre dans l'echo (la musique continue normalement).
    // Relacher : plus rien n'entre, l'echo s'eteint tout seul, puis l'unite se coupe.
    var echoOut = {};
    var relance = {};
    var UNITE_ECHO = "[EffectRack1_EffectUnit2]";
    var SLOT_ECHO = "[EffectRack1_EffectUnit2_Effect2]";
    var SLOT_FILTRE_ECHO = "[EffectRack1_EffectUnit2_Effect3]";   // filtre APRES l'echo
    function padEchoOut(deck, value) {
        var g = groupe(deck);
        if (value) {
            if (echoOut.timer) {
                engine.stopTimer(echoOut.timer);
                echoOut.timer = 0;
            }
            if (echoOut.fondu) {
                engine.stopTimer(echoOut.fondu);
                echoOut.fondu = 0;
            }
            if (relance.deck === deck && !engine.getValue(g, "play")) {
                // la piste a ete arretee par l'ECHO OUT : un nouvel appui la relance au temps
                relance = {};
                // instantane : le quantize est coupe le temps de relancer
                var quantize = engine.getValue(g, "quantize");
                engine.setValue(g, "quantize", 0);
                var autre = P.decks.filter(function(d) {
                    return d !== deck && engine.getValue(groupe(d), "play") && engine.getValue(groupe(d), "volume") > 0;
                });
                if (autre.length) { engine.setValue(g, "beatsync_tempo", 1); }   // tempo seulement, sans saut
                engine.setValue(g, "play", 1);
                engine.beginTimer(150, function() { engine.setValue(g, "quantize", quantize); }, true);
                journal("ECHO OUT : relance du deck " + deck + (autre.length ? " synchronisee" : ""));
                echoOut.ignorerRelache = deck;
                return;
            }
            if (echoOut.deck === deck && echoOut.gain !== undefined) {
                engine.setValue(g, "pregain", echoOut.gain);    // nouvel appui : la musique revient
                if (!engine.getValue(g, "play")) {
                    var q = engine.getValue(g, "quantize");
                    engine.setValue(g, "quantize", 0);
                    engine.setValue(g, "play", 1);
                    engine.beginTimer(150, function() { engine.setValue(g, "quantize", q); }, true);
                }
                // sauvetage : la musique continue, on coupe l'echo et on ignore le relachement
                delete echoOut.gain;
                finEchoOut();
                echoOut.ignorerRelache = deck;
                journal("ECHO OUT : annule, la musique continue");
                return;
            }
            if (echoOut.deck !== deck) {
                finEchoOut();
                // Dry+Wet : seul le son qui part dans l'echo passe par le filtre, la musique reste entiere.
                // (21 dec. soir : l'echo sortait mince et metallique, « comme un beat crusher » :
                // on garde plus de bas-medium et on adoucit les aigus qui se repetent)
                // (21 dec. 22 h) plus de filtre AVANT l'echo (« un echo avec presque rien
                // dedans ») : tout le son entre ; le filtre est APRES l'echo (case 3) et se
                // referme doucement pendant la queue. En Dry+Wet, il ne touche que l'echo.
                chargerSlots(2, [0, [E.echo, {parameter2: 0.55, parameter3: 0}], [E.filtre, {parameter1: 1, parameter3: 0}]]);
                echoOut = {deck: deck, routage: {}, mode: engine.getValue(UNITE_ECHO, "mix_mode"),
                    mix: engine.getParameter(UNITE_ECHO, "mix")};
                P.routingGroups().forEach(function(grp) {
                    var k = "group_" + grp + "_enable";
                    echoOut.routage[k] = engine.getValue(UNITE_ECHO, k);
                    engine.setValue(UNITE_ECHO, k, grp === g ? 1 : 0);
                });
            }
            engine.setValue(SLOT_ECHO, "parameter1", 1);    // (21 dec.) toujours 1 temps complet
            engine.setValue(UNITE_ECHO, "mix_mode", 1);           // Dry+Wet : le son d'origine reste entier
            engine.setParameter(UNITE_ECHO, "mix", 0.7);
            engine.setParameter(SLOT_ECHO, "parameter4", 1);      // tout entre dans l'echo
            engine.setValue(UNITE_ECHO, "enabled", 1);
            // (21 dec. 22 h 45) comme un Pioneer : UN APPUI suffit. Le temps en cours (le mot du
            // vocal) entre en entier dans l'echo ; la musique est coupee a la fin de ce temps (sur
            // la grille) et ce temps se repete dans la queue. Appui dans le dernier quart d'un
            // temps : on capte le temps suivant au complet. Le relachement ne fait plus rien.
            var bpmE = Math.max(60, engine.getValue(g, "bpm") || 120);
            var reste = 1 - (engine.getValue(g, "beat_distance") || 0);
            var tempsCapte = reste >= 0.25 ? reste : reste + 1;
            if (echoOut.armer) { engine.stopTimer(echoOut.armer); }
            echoOut.armer = engine.beginTimer(Math.max(20, Math.round(tempsCapte * 60000 / bpmE)), function() {
                echoOut.armer = 0;
                queueEchoOut(deck);
            }, true);
            echoOut.ignorerRelache = deck;
            return;
        }
        if (echoOut.ignorerRelache === deck) {
            delete echoOut.ignorerRelache;
            return;
        }
        if (echoOut.deck !== deck) {
            return;
        }
        queueEchoOut(deck);
    }
    function queueEchoOut(deck) {
        var g = groupe(deck);
        if (echoOut.deck !== deck) {
            return;
        }
        // sortie plus forte : plus de retour et plus de son d'echo pendant la queue
        engine.setParameter(SLOT_ECHO, "parameter2", 0.68);
        engine.setParameter(UNITE_ECHO, "mix", 0.9);
        var fin = choix("mondj_echoout", FIN_ECHO_OUT, 4);
        if (fin > 0) {
            // Echo Out classique : la musique se coupe, l'echo s'eteint, la piste s'arrete
            // apres "fin" temps et son volume revient pour la suite.
            echoOut.gain = engine.getValue(g, "pregain");
            engine.setValue(g, "pregain", 0);
            // la queue s'assombrit tranquillement : le filtre (apres l'echo) se referme vers
            // les graves sur toute la longueur choisie, et l'echo baisse sur la fin
            var dureeQueue = fin * 60000 / Math.max(60, engine.getValue(g, "bpm") || 120), tq = Date.now();
            echoOut.fondu = engine.beginTimer(30, function() {
                var x = Math.min(1, (Date.now() - tq) / dureeQueue);
                engine.setParameter(SLOT_FILTRE_ECHO, "parameter1", 1 - 0.8 * Math.pow(x, 0.8));
                engine.setParameter(UNITE_ECHO, "mix", 0.9 * (x < 0.7 ? 1 : 1 - (x - 0.7) / 0.3));
                if (x >= 1 && echoOut.fondu) { engine.stopTimer(echoOut.fondu); echoOut.fondu = 0; }
            });
            echoOut.timer = engine.beginTimer(Math.round(dureeQueue),
                function() {
                    echoOut.timer = 0;
                    engine.setValue(g, "play", 0);
                    finEchoOut();
                    relance = {deck: deck};
                }, true);
            return;
        }
        // Fondu de l'entree sur environ un temps, puis la queue de l'echo s'eteint seule.
        var envoi = 1;
        echoOut.fondu = engine.beginTimer(60, function() {
            envoi = Math.max(0, envoi - 0.1);
            engine.setParameter(SLOT_ECHO, "parameter4", envoi);
            if (envoi <= 0 && echoOut.fondu) {
                engine.stopTimer(echoOut.fondu);
                echoOut.fondu = 0;
            }
        });
        echoOut.timer = engine.beginTimer(7000, function() {
            echoOut.timer = 0;
            finEchoOut();
        }, true);
    }
    function finEchoOut() {
        if (echoOut.deck === undefined) {
            return;
        }
        if (echoOut.fondu) { engine.stopTimer(echoOut.fondu); }
        if (echoOut.armer) { engine.stopTimer(echoOut.armer); }
        engine.setParameter(SLOT_FILTRE_ECHO, "parameter1", 1);
        if (echoOut.gain !== undefined) { engine.setValue(groupe(echoOut.deck), "pregain", echoOut.gain); }
        engine.setValue(UNITE_ECHO, "enabled", 0);
        Object.keys(echoOut.routage).forEach(function(k) { engine.setValue(UNITE_ECHO, k, echoOut.routage[k]); });
        engine.setValue(UNITE_ECHO, "mix_mode", echoOut.mode);
        engine.setParameter(UNITE_ECHO, "mix", echoOut.mix);
        echoOut = {};
    }

    // Le Beat Crusher est retire (demande de l'utilisateur) : son pad devient un VINYL BRAKE
    [P.mode.padFx1, P.mode.padFx2].forEach(function(mode) {
        P.padFx[mode].forEach(function(page) {
            page.forEach(function(entree) {
                if (entree.unit === 4 && entree.slot === 2) {
                    delete entree.unit;
                    delete entree.slot;
                    entree.brake = true;
                    entree.vinyle = true;
                }
            });
        });
    });

    // (21 dec. 22 h 30) le pad « toute l'unite 4 » devient FILTER LFO
    [P.mode.padFx1, P.mode.padFx2].forEach(function(mode) {
        P.padFx[mode].forEach(function(page) {
            page.forEach(function(entree) {
                if (entree.unit === 4 && !entree.slot) {
                    delete entree.unit;
                    entree.filtreLfo = true;
                }
            });
        });
    });

    // Le 4e pad "toute l'unite 3" devient ECHO OUT
    [P.mode.padFx1, P.mode.padFx2].forEach(function(mode) {
        P.padFx[mode].forEach(function(page) {
            page.forEach(function(entree) {
                if (entree.unit === 3 && !entree.slot) {
                    entree.echoOut = true;
                    delete entree.unit;
                }
            });
        });
    });
    // (21 dec. soir, journal des pads) Le DDJ peut etre sur la PAGE 2 d'un mode PAD FX (appui
    // double sur le bouton du mode) sans que rien ne l'indique : la skin affichait les noms de
    // la page 1 pendant que la page 2 jouait (ECHO = phaser, REVERB = vinyl brake, FLANGER =
    // tremolo, rolls 1/32, 1, 2, 4). Les deux pages font maintenant la meme chose, celle qui
    // est ecrite a l'ecran.
    [P.mode.padFx1, P.mode.padFx2].forEach(function(mode) {
        P.padFx[mode][1] = P.padFx[mode][0];
    });
    // ROLLS (21 dec. soir) : le dernier pad appuye prend la main tout de suite (1/2 tenu puis
    // 1/4 : le 1/4 part sans trou ; lacher le 1/4 rend le 1/2). On passe par les commandes
    // beatlooproll_<taille>_activate de Mixxx, qui s'empilent. 3/4 et 3/2 n'en ont pas.
    var TAILLES_ROLL = [0.03125, 0.0625, 0.125, 0.25, 0.5, 1, 2, 4, 8, 16, 32];
    var rollDeBase = P.padRoll;
    // (23 dec. 21 h 36) toujours quantizes : si QUANTIZE est eteint, on l'allume juste le temps de
    // lancer la boucle (le moteur la place tout de suite), puis on le remet. Hot cues et le reste
    // suivent encore le bouton.
    function commandeRoll(deck, beats, value) {
        var g = groupe(deck);
        var force = value && !engine.getValue(g, "quantize");
        if (force) { engine.setValue(g, "quantize", 1); }
        try {
            commandeRollBrute(deck, beats, value);
        } finally {
            if (force) { engine.setValue(g, "quantize", 0); }
        }
    }
    function commandeRollBrute(deck, beats, value) {
        if (TAILLES_ROLL.indexOf(beats) === -1) {
            rollDeBase.call(P, deck, beats, value);
        } else {
            engine.setValue(groupe(deck), "beatlooproll_" + beats + "_activate", value ? 1 : 0);
        }
    }
    // RETOUR DOUX DES ROLLS (23 dec. : « agressant quand on laisse ca repartir ») : au
    // relachement du dernier pad, le roll continue jusqu'au prochain demi-temps, puis la musique
    // reprend la ou elle serait rendue (slip). Un autre roll appuye pendant cette attente prend
    // la suite sans trou. La position musicale est comptee depuis l'appui : pendant une boucle,
    // beat_distance tourne en rond.
    var ROLL_GRILLE = 0.5;                        // temps
    var ROLL_AVANCE = 20;                         // ms : on revient juste AVANT, l'attaque reste entiere
    var rolls = {};
    function etatRoll(deck) {
        return rolls[deck] || (rolls[deck] = {tenus: [], attente: null, timer: 0, debut: 0, phase: 0});
    }
    function finirRoll(deck) {                    // rend la musique tout de suite
        var r = etatRoll(deck);
        if (r.timer) { engine.stopTimer(r.timer); r.timer = 0; }
        if (r.attente === null) { return false; }
        var b = r.attente;
        r.attente = null;
        commandeRoll(deck, b, 0);
        return true;
    }
    P.padRoll = function(deck, beats, value) {
        var g = groupe(deck), r = etatRoll(deck);
        var speciale = function(b) { return TAILLES_ROLL.indexOf(b) === -1; };   // 3/4 et 3/2
        if (value) {
            if (r.attente !== null) {
                var ancien = r.attente;
                if (r.timer) { engine.stopTimer(r.timer); r.timer = 0; }
                r.attente = null;
                if (ancien === beats) {           // le meme pad : il continue
                    r.tenus.push(beats);
                    return;
                }
                if (speciale(ancien) || speciale(beats)) {
                    commandeRoll(deck, ancien, 0);     // ces tailles ne s'empilent pas
                    r.debut = 0;
                } else {
                    commandeRoll(deck, beats, 1);      // le nouveau d'abord : pas de trou
                    commandeRoll(deck, ancien, 0);
                    r.tenus.push(beats);
                    return;
                }
            }
            if (!r.tenus.length) {
                r.debut = Date.now();
                r.phase = engine.getValue(g, "beat_distance") || 0;
            }
            r.tenus.push(beats);
            commandeRoll(deck, beats, 1);
            return;
        }
        var i = r.tenus.lastIndexOf(beats);
        if (i === -1) { return; }
        r.tenus.splice(i, 1);
        var bpm = engine.getValue(g, "bpm");
        if (r.tenus.length || !engine.getValue(g, "play") || !(bpm > 0)) {
            commandeRoll(deck, beats, 0);
            return;
        }
        var unTemps = 60000 / bpm;
        var position = r.phase + (Date.now() - r.debut) / unTemps;
        var reste = (ROLL_GRILLE - position % ROLL_GRILLE) * unTemps - ROLL_AVANCE;
        var retard = (position % ROLL_GRILLE) * unTemps;
        r.attente = beats;
        if (reste < 20 || retard < 35) {          // deja sur le temps (ou doigt un peu en retard)
            finirRoll(deck);
            return;
        }
        r.timer = engine.beginTimer(Math.round(reste), function() {
            r.timer = 0;
            finirRoll(deck);
        }, true);
    };
    var padEffectDeBase = P.padEffect;
    P.padEffect = function(deck, entree, value) {
        if (entree.echoOut) {
            padEchoOut(deck, value);
            return;
        }
        if (entree.filtreLfo) {
            padFiltreLfo(deck, value);
            return;
        }
        if (entree.vinyle) {
            padVinyle(deck, value);
        }
        entreeVinyle = !!entree.vinyle;
        try {
            padEffectDeBase.call(P, deck, entree, value);
        } finally {
            entreeVinyle = false;
        }
    };
    // FILTER LFO (21 dec. 22 h 30) : filtre passe-bas qui s'ouvre et se referme en rythme
    // (vitesse sous le pad : 1/2, 1, 2 ou 4 temps par aller-retour), cale sur le temps.
    // Le filtre de Mixxx est charge dans la case 2 de l'unite 4 pendant l'appui.
    var LFO_TEMPS = [0.5, 1, 2, 4];
    var lfo = {deck: 0, timer: 0, unite: null};
    function padFiltreLfo(deck, value) {
        var g = groupe(deck);
        var u = "[EffectRack1_EffectUnit4]";
        if (value) {
            if (lfo.deck) { padFiltreLfo(lfo.deck, 0); }
            if (engine.getValue(SLOT_VINYLE, "loaded_effect") !== E.filtre) {
                engine.setValue(SLOT_VINYLE, "loaded_effect", E.filtre);
            }
            engine.setParameter(SLOT_VINYLE, "parameter1", 1);       // passe-bas ouvert
            engine.setParameter(SLOT_VINYLE, "parameter2", 0.62);    // un peu de resonance
            engine.setParameter(SLOT_VINYLE, "parameter3", 0);       // pas de passe-haut
            lfo.unite = {mix: engine.getParameter(u, "mix"), mode: engine.getValue(u, "mix_mode")};
            engine.setValue(u, "mix_mode", 0);
            engine.setParameter(u, "mix", 1);
            P.holdUnit(deck, 4, 2);
            lfo.deck = deck;
            var bpm = engine.getValue(g, "bpm") || 120;
            var periode = choix("mondj_lfo", LFO_TEMPS, 1) * 60000 / bpm;
            // on part du temps en cours : le filtre est ouvert sur le temps
            var t0 = Date.now() - (engine.getValue(g, "beat_distance") || 0) * 60000 / bpm;
            lfo.timer = engine.beginTimer(20, function() {
                var ph = ((Date.now() - t0) % periode) / periode;
                var ouvert = 0.5 + 0.5 * Math.cos(2 * Math.PI * ph);        // 1 sur le temps
                engine.setParameter(SLOT_VINYLE, "parameter1", 0.3 + 0.7 * ouvert);
            });
            return;
        }
        if (lfo.deck !== deck) { return; }
        if (lfo.timer) { engine.stopTimer(lfo.timer); }
        lfo.timer = 0;
        lfo.deck = 0;
        P.releaseUnit(4);
        engine.setValue(SLOT_VINYLE, "enabled", 0);
        engine.setParameter(SLOT_VINYLE, "parameter1", 1);
        if (lfo.unite) {
            engine.setValue(u, "mix_mode", lfo.unite.mode);
            engine.setParameter(u, "mix", lfo.unite.mix);
            lfo.unite = null;
        }
    }
    // VINYL BRAKE : freinage + bruit de vinyle (craquements, souffle) qui ralentit avec le
    // disque. Le bruit vient de l'effet MonDJ (mode 13) charge dans la case 2 de l'unite 4.
    var MONDJ_VINYLE = 13;
    var SLOT_VINYLE = "[EffectRack1_EffectUnit4_Effect2]";
    var vinyleDeck = 0, vinyleUnite = null;
    function padVinyle(deck, value) {
        if (value) {
            var idx = indexMondj();
            if (!idx) { return; }
            if (engine.getValue(SLOT_VINYLE, "loaded_effect") !== idx) {
                engine.setValue(SLOT_VINYLE, "loaded_effect", idx);
            }
            engine.setValue(SLOT_VINYLE, "parameter1", MONDJ_VINYLE);
            engine.setValue(SLOT_VINYLE, "parameter3", 0.7);
            engine.setValue(SLOT_VINYLE, "button_parameter1", 1);
            // l'effet MonDJ rend lui-meme son + bruit : unite en sec/humide a 100 % pendant
            // l'appui (rendu tel quel au relachement, pour le phaser et le tremolo)
            vinyleUnite = {mix: engine.getParameter("[EffectRack1_EffectUnit4]", "mix"),
                mode: engine.getValue("[EffectRack1_EffectUnit4]", "mix_mode")};
            engine.setValue("[EffectRack1_EffectUnit4]", "mix_mode", 0);
            engine.setParameter("[EffectRack1_EffectUnit4]", "mix", 1);
            P.holdUnit(deck, 4, 2);
            vinyleDeck = deck;
        } else if (vinyleDeck === deck) {
            vinyleDeck = 0;
            P.releaseUnit(4);
            engine.setValue(SLOT_VINYLE, "enabled", 0);
            if (vinyleUnite) {
                engine.setValue("[EffectRack1_EffectUnit4]", "mix_mode", vinyleUnite.mode);
                engine.setParameter("[EffectRack1_EffectUnit4]", "mix", vinyleUnite.mix);
                vinyleUnite = null;
            }
        }
    }

    // ---- Connexion rekordbox (SysEx) --------------------------------------------
    var PFX = [0xF0, 0x00, 0x40, 0x05, 0x00, 0x00, 0x02, 0x00, 0x00];
    var SECRET = 0x680131FB;
    var ID_DDJ = [0x87, 0xA0, 0x8E, 0xEA, 0xC0, 0x90, 0x34, 0x76, 0x0B, 0x90];
    var texte = function(t) { return t.split("").map(function(ch) { return ch.charCodeAt(0); }); };
    var VENDEUR = texte("PioneerDJ"), PRODUIT = texte("rekordbox");
    P.rbConnecte = false;
    var rb = {etape: 0, seedA: null, timer: 0, essais: 0};

    function fnv1a(octets) {
        var h = 0x811C9DC5;
        octets.forEach(function(o) { h = Math.imul(h ^ o, 0x01000193) >>> 0; });
        return h;
    }
    function u32(n) { return [(n >>> 24) & 0xFF, (n >>> 16) & 0xFF, (n >>> 8) & 0xFF, n & 0xFF]; }
    function etaler(octets) {
        var out = [];
        octets.forEach(function(o) { out.push(o >> 4, o & 0x0F); });
        return out;
    }
    function regrouper(n) {
        var out = [];
        for (var i = 0; i + 1 < n.length; i += 2) { out.push((n[i] << 4) | n[i + 1]); }
        return out;
    }
    function tlv(tag, valeur) { return [tag, valeur.length + 2].concat(valeur); }
    function envoyer(corps) {
        var msg = PFX.concat(corps, [0xF7]);
        midi.sendSysexMsg(msg, msg.length);
    }
    function message(etape) {
        var args = [];
        for (var i = 1; i < arguments.length; i++) { args = args.concat(arguments[i]); }
        envoyer(tlv(etape, args));
    }
    function lireTlv(b) {
        var corps = b.slice(PFX.length, b.length - 1);
        var res = {etape: corps[0], args: {}};
        var i = 2;
        while (i < corps[1] && i + 1 < corps.length) {
            res.args[corps[i]] = corps.slice(i + 2, i + corps[i + 1]);
            i += corps[i + 1];
        }
        return res;
    }

    function bonjour() {
        rb.seedA = [];
        for (var i = 0; i < 8; i++) { rb.seedA.push(Math.floor(Math.random() * 256)); }
        rb.etape = 1;
        rb.attente = 0;
        journal("connexion rekordbox : envoi du bonjour (essai " + rb.essais + ")");
        message(0x12, tlv(0x01, VENDEUR), tlv(0x02, PRODUIT), tlv(0x03, etaler(rb.seedA)));
    }

    function tic() {
        envoyer([0x50, 0x01]);                       // keepalive toutes les 200 ms
        if (CONNEXION_REKORDBOX === "externe") {
            if (rb.reglagesAEnvoyer) {
                rb.reglagesAEnvoyer = false;
                envoyer([0x00, 0x0B, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00]);
                envoyer([0x00, 0x0C, 0x00, 0x00, 0x02, 0x0E, 0x0E, 0x00, 0x00, 0x00]);
                var setup = [0x00, 0x0A, 0x00, 0x28, 0x00, 0x26, 0x00, 0x08, 0x15, 0x62, 0x14, 0x28, 0x16];
                for (var z = 0; z < 36; z++) { setup.push(0x00); }
                envoyer(setup);
                envoyer([0x03, 0x01]);
                rb.ecranPret = true;
                bpmEcran = -1;                       // renvoyer le vrai BPM (le reglage remet 120)
                ecranDdj();
            }
            return;
        }
        if (!P.rbConnecte && rb.etape === 0) {
            rb.essais++;
            if (rb.essais <= 10 && rb.essais % 2 === 1) {
                bonjour();
            } else if (rb.essais === 11) {
                journal("connexion rekordbox ECHOUEE apres 5 essais");
            }
        } else if (!P.rbConnecte && rb.etape > 0) {
            rb.attente = (rb.attente || 0) + 1;
            if (rb.attente > 10) {            // pas de reponse en 2 s : on recommence
                journal("connexion : pas de reponse a l'etape " + rb.etape);
                rb.attente = 0;
                rb.etape = 0;
            }
        }
    }

    var nbAppels = 0;
    P.incomingData = function(data, length) {
        nbAppels++;
        if (nbAppels <= 3) {
            journal("incomingData appele : type " + Object.prototype.toString.call(data) + ", length " + length
                + ", byteLength " + (data ? data.byteLength : "?") + ", .length " + (data ? data.length : "?"));
        }
        var b = [];
        var src = data;
        if (data && data.byteLength !== undefined && data.length === undefined) {
            src = new Uint8Array(data);          // ArrayBuffer (Mixxx 2.6)
        }
        var n = (src && src.length !== undefined) ? src.length : (length || 0);
        for (var i = 0; i < n; i++) { b.push(src[i] & 0xFF); }
        if (b.length < PFX.length + 3 || b[0] !== 0xF0) {
            return;
        }
        var hex = b.slice(0, 48).map(function(o) { return (o < 16 ? "0" : "") + o.toString(16); }).join(" ");
        for (var k = 1; k < PFX.length; k++) {
            if (b[k] !== PFX[k]) {
                journal("SysEx inconnu recu : " + hex);
                return;
            }
        }
        var m = lireTlv(b);
        if (m.etape !== 0x11 || rb.recus < 3) {
            journal("SysEx recu, etape 0x" + m.etape.toString(16) + " : " + hex);
        }
        if (m.etape === 0x11) { rb.recus = (rb.recus || 0) + 1; }
        if (m.etape === 0x13 && rb.etape === 1) {
            var seedE = regrouper(m.args[0x03] || []);
            var secret = u32(((seedE[0] << 24) | (seedE[1] << 16) | (seedE[2] << 8) | seedE[3]) ^ SECRET);
            var attendu = u32(fnv1a(rb.seedA.concat(secret)));
            var recu = regrouper(m.args[0x04] || []);
            if (attendu.join() !== recu.join()) {
                journal("connexion : hash du DDJ inattendu (attendu " + attendu + ", recu " + recu + ")");
                rb.etape = 0;                        // reponse inattendue : on reessaiera
                return;
            }
            rb.etape = 2;
            message(0x14, tlv(0x01, VENDEUR), tlv(0x02, PRODUIT),
                tlv(0x04, etaler(u32(fnv1a(seedE.concat(secret))))), tlv(0x05, etaler(ID_DDJ)));
        } else if (m.etape === 0x15 && rb.etape === 2) {
            rb.etape = 3;
            P.rbConnecte = true;
            journal("connexion rekordbox REUSSIE");
            envoyer([0x00, 0x0B, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00]);
            envoyer([0x00, 0x0C, 0x00, 0x00, 0x02, 0x0E, 0x0E, 0x00, 0x00, 0x00]);
            var setup = [0x00, 0x0A, 0x00, 0x28, 0x00, 0x26, 0x00, 0x08, 0x15, 0x62, 0x14, 0x28, 0x16];
            for (var z = 0; z < 36; z++) { setup.push(0x00); }
            envoyer(setup);
            envoyer([0x03, 0x01]);                   // positions des faders et knobs
            P.setBeatFx(P.beatFx.on);
        }
    };

    // Connecte : plus de messages MIDI d'ecran (ils feraient revenir le DDJ en mode MIDI).
    var ECRAN_NOTES = [0x42, 0x43, 0x44, 0x49, 0x4A, 0x59, 0x5A, 0x5B, 0x5D];
    var ECRAN_CC = [0x14, 0x15, 0x16, 0x17, 0x34, 0x35, 0x36, 0x37];
    var sendDeBase = P.send;
    P.send = function(status, data1, data2, force) {
        if (P.rbConnecte) {
            var type = status & 0xF0, canal = status & 0x0F;
            if (canal < 4 && ((type === 0x90 && ECRAN_NOTES.indexOf(data1) >= 0)
                    || (type === 0xB0 && ECRAN_CC.indexOf(data1) >= 0))) {
                return;
            }
        }
        sendDeBase.call(P, status, data1, data2, force);
    };
    var send14DeBase = P.send14;
    P.send14 = function(status, msb, value) {
        if (P.rbConnecte && (status & 0x0F) < 4 && ECRAN_CC.indexOf(msb) >= 0) {
            return;
        }
        send14DeBase.apply(P, arguments);
    };

    // ---- Synchronisation avec la skin MonDJ -------------------------------------
    function skin(cle, valeur) {
        engine.setValue("[Skin]", cle, valeur);
    }
    var modeLedsDeBase = P.updateModeLeds;
    P.updateModeLeds = function(deck) {
        modeLedsDeBase.apply(P, arguments);
        if (P.deck[deck]) { skin("ddj_pads_" + deck, P.deck[deck].mode); }
    };
    var selectDeBase = P.beatFxSelect;
    P.beatFxSelect = function(_c, control, value) {
        selectDeBase.apply(P, arguments);
        if (value) { skin("ddj_fx_pos", control - P.beatFxNote.select); }
    };
    var channelDeBase = P.beatFxChannel;
    P.beatFxChannel = function(_c, control, value) {
        channelDeBase.apply(P, arguments);
        if (value) { skin("ddj_fx_ch", control - P.beatFxNote.channel); }
    };
    var onDeBase = P.setBeatFx;
    P.setBeatFx = function(on) {
        onDeBase.apply(P, arguments);
        skin("ddj_fx_on", on ? 1 : 0);
    };
    var colorDeBase = P.applyColorFx;
    P.applyColorFx = function() {
        colorDeBase.apply(P, arguments);
        skin("ddj_colorfx", P.colorFx || 0);
    };

    // ---- BEAT FX REVERB (21 dec. 23 h 25) : comme le pad -------------------------------
    // A ON : l'envoi monte en S (0,25 s jusqu'a 90 %, puis 100 % en 1 s).
    // A OFF : plus rien n'entre, la queue dure le temps choisi au DDJ (1 a 16 temps) et
    // s'eteint en douceur sur le dernier temps, puis l'unite se coupe.
    var bfxRev = {montee: 0, attente: 0, fondu: 0};
    function estReverbBfx() {
        return positionNom() === "REVERB" && engine.getValue(SLOT_BFX, "loaded_effect") === E.reverb;
    }
    function arreterReverbBfx() {
        ["montee", "attente", "fondu"].forEach(function(k) {
            if (bfxRev[k]) { engine.stopTimer(bfxRev[k]); bfxRev[k] = 0; }
        });
        if (bfxRev.mixAvant !== undefined) {
            engine.setParameter(P.beatFxUnit, "mix", bfxRev.mixAvant);
            delete bfxRev.mixAvant;
        }
        if (bfxRev.queue) {
            delete bfxRev.queue;
            if (!P.beatFx.on) { engine.setValue(P.beatFxUnit, "enabled", 0); }
        }
        if (engine.getValue(SLOT_BFX, "loaded_effect") === E.reverb) {
            engine.setParameter(SLOT_BFX, "parameter4", REGLAGES[E.reverb].parameter4);
        }
    }
    function monterReverbBfx() {
        var cible = REGLAGES[E.reverb].parameter4, pas = 0;
        engine.setParameter(SLOT_BFX, "parameter4", 0);
        bfxRev.montee = engine.beginTimer(20, function() {
            pas += 1;
            var t = pas * 20, v;
            if (t <= 250) {
                var x = t / 250;
                v = 0.9 * x * x * (3 - 2 * x);
            } else {
                var y = Math.min(1, (t - 250) / 1000);
                v = 0.9 + 0.1 * y * y * (3 - 2 * y);
            }
            engine.setParameter(SLOT_BFX, "parameter4", cible * v);
            if (t >= 1250) { engine.stopTimer(bfxRev.montee); bfxRev.montee = 0; }
        });
    }
    var setBfxReverb = P.setBeatFx;
    P.setBeatFx = function(on) {
        var queue = !on && P.beatFx.on && P.rbConnecte && estReverbBfx()
            && engine.getValue(P.beatFxUnit, "enabled") > 0;
        arreterReverbBfx();
        if (!queue) {
            if (on && effetDePad()) { reglerBfxCommePad(); }
            setBfxReverb.apply(P, arguments);
            if (on && P.rbConnecte && estReverbBfx()) { monterReverbBfx(); }
            return;
        }
        // OFF du REVERB : tout ce que fait l'arret normal, sauf couper l'unite
        P.beatFx.on = false;
        P.beatFxLed(P.beatFxNote.on, false);
        midi.sendShortMsg(0x94, 0x4D, 0x00);
        skin("ddj_fx_on", 0);
        engine.setParameter(SLOT_BFX, "parameter4", 0);          // plus rien n'entre
        var unTemps = 60000 / Math.max(60, bpmCible());
        var duree = Math.max(1, Math.min(16, P.beatValue())) * unTemps;
        bfxRev.queue = true;
        bfxRev.mixAvant = engine.getParameter(P.beatFxUnit, "mix");
        journal("BEAT FX REVERB OFF : queue " + Math.round(duree) + " ms");
        bfxRev.attente = engine.beginTimer(Math.max(20, Math.round(duree - unTemps)), function() {
            bfxRev.attente = 0;
            var pasF = 0, nF = Math.max(1, Math.round(unTemps / 20)), m0 = bfxRev.mixAvant;
            bfxRev.fondu = engine.beginTimer(20, function() {
                pasF++;
                var x = Math.min(1, pasF / nF);
                engine.setParameter(P.beatFxUnit, "mix", m0 * (1 - x * x * (3 - 2 * x)));
                if (x >= 1) {
                    engine.stopTimer(bfxRev.fondu); bfxRev.fondu = 0;
                    arreterReverbBfx();
                }
            });
        }, true);
    };

    // ---- Demarrage / arret -------------------------------------------------
    var initDeBase = P.init;
    P.init = function() {
        chargerBeatFx(1);                            // ECHO par defaut
        engine.setValue("[Skin]", "ddj_fx_beat", P.beatFx.beatIndex);
        // (la page de BEAT JUMP gardee est relue quand la skin est prete : voir brancherClics)
        chargerSlots(3, PAD_UNITE[3]);
        chargerSlots(4, PAD_UNITE[4]);
        [3, 4].forEach(function(u) {
            var unit = "[EffectRack1_EffectUnit" + u + "]";
            if (engine.getParameter(unit, "mix") < 0.3) { engine.setParameter(unit, "mix", 0.6); }
        });
        initDeBase.apply(P, arguments);
        clicsTimer = engine.beginTimer(200, brancherClics);
        if (CONNEXION_REKORDBOX) {
            rb.timer = engine.beginTimer(200, tic);
        }
        if (CONNEXION_REKORDBOX === "externe") {
            P.rbConnecte = true;
            journal("connexion rekordbox : faite avant Mixxx, keepalive actif");
            rb.reglagesAEnvoyer = true;          // envoyes au 1er tic (la sortie MIDI s'ouvre apres init)
            P.setBeatFx(P.beatFx.on);
            // (24 dec. 11 h) le DDJ avait decroche et le logiciel vient de le reconnecter tout
            // seul : on lui redit l'ecran, le BEAT FX et les pads, sans toucher au son.
            if (MOTEUR_FX >= 4) {
                engine.makeConnection("[Mondj]", "ddj_relie", function(n) {
                    if (!n) { return; }
                    journal("DDJ reconnecte par le logiciel (" + n + ")");
                    rb.reglagesAEnvoyer = true;
                    engine.beginTimer(400, function() {
                        midi.sendShortMsg(0x94, 0x4D, P.beatFx.on ? 0x7F : 0x00);
                        P.beatFxLed(P.beatFxNote.on, P.beatFx.on);
                        P.decks.forEach(function(d) { P.updateModeLeds(d); });
                        P.renvoyerTousLesPads();
                    }, true);
                });
            }
        }
        P.decks.forEach(function(deck) {
            P.listen(groupe(deck), "stem_count", function() {
                appliquer(deck);
                P.renderMode(deck, P.mode.sampler);
            });
            P.listen(groupe(deck), "mondj_stems_etat", function() {
                P.renderMode(deck, P.mode.sampler);
            });
            for (var s = 1; s <= 4; s++) {
                P.listen(stemGroupe(deck, s), "mondj_fx", function() {
                    P.renderMode(deck, P.mode.sampler);
                });
                P.listen(stemGroupe(deck, s), "mute", function() {
                    P.renderMode(deck, P.mode.sampler);
                });
            }
        });
    };

    // ---- SECTIONS (DDJ-1000BOX) ------------------------------------------
    // SHIFT + HOT CUE (mode KEYBOARD) page 1 : les 8 pads sont les parties de la
    // (decks 1 a 4 : les decks 3 et 4 ont les memes pages que 1 et 2)
    // chanson (cues intelligents), page 2 : le clavier d'origine.
    var SECTION_COULEUR = [c.off, c.blue, c.cyan, c.amber, c.purple, c.white, c.blue];
    var clavierCouleur = P.padColors[P.mode.keyboard];
    var clavierAction = P.padActions[P.mode.keyboard];
    var pageClavier = function(deck) {
        var st = P.deck[deck];
        return st && st.page && st.page[P.mode.keyboard] === 2 ? 2 : 1;
    };
    P.padColors[P.mode.keyboard] = function(deck, page, pad) {
        var type = engine.getValue(groupe(deck), "mondj_section_pad_" + (pad + 1) + "_type");
        if (!type) { return c.off; }
        var couleur = SECTION_COULEUR[type] || c.white;
        if (engine.getValue(groupe(deck), "mondj_section_pad_active") === pad + 1) {
            return P.blinkColor(c.white, couleur);
        }
        return couleur;
    };
    P.padActions[P.mode.keyboard] = function(deck, page, pad, value, shifted) {
        if (value) { engine.setValue(groupe(deck), "mondj_section_pad_" + (pad + 1), 1); }
    };
    var modeLedsSections = P.updateModeLeds;
    P.updateModeLeds = function(deck) {
        modeLedsSections.apply(P, arguments);
        var st = P.deck[deck];
        if (st && st.mode === P.mode.keyboard) {
            skin("ddj_pads_" + deck, 8);          // page SECTIONS de la skin (les 2 pages du DDJ)
        }
    };
    // PAGE < / > (PARAMETER) sur la page SECTIONS : attente du saut avec QUANTIZE
    // (1 -> 4 -> 16 -> 32 temps). Ailleurs : comportement normal.
    function surSections(deck) {
        var st = P.deck[deck];
        return st && st.mode === P.mode.keyboard;
    }
    ["pagePrev", "pageNext"].forEach(function(nom, i) {
        var original = P[nom];
        var sens = i === 0 ? -1 : 1;
        P[nom] = function(channel, control, value, status, group) {
            var deck = P.deckFromGroup(group);
            var notes = sens < 0 ? P.pagePrevNotes : P.pageNextNotes;
            if (value && notes.indexOf(control) === P.mode.keyboard && surSections(deck)) {
                var g = groupe(deck);
                var q = Math.max(0, Math.min(3, engine.getValue(g, "mondj_section_q") + sens));
                engine.setValue(g, "mondj_section_q", q);
                journal("sections : saut apres " + [1, 4, 16, 32][q] + " temps (deck " + deck + ")");
                return;
            }
            return original(channel, control, value, status, group);
        };
    });
    // 4 BEAT LOOP du DDJ : la taille de boucle affichee dans le logiciel devient 4
    var boucle4 = P.beatLoop4;
    P.beatLoop4 = function(channel, control, value, status, group) {
        if (value && !engine.getValue(group, "loop_enabled")) {
            engine.setValue(group, "beatloop_size", 4);
        }
        return boucle4(channel, control, value, status, group);
    };

    var initSections = P.init;
    P.init = function() {
        initSections.apply(P, arguments);
        [1, 2].forEach(function(deck) {   // sections : decks 1 et 2
            var redessiner = function() { P.renderMode(deck, P.mode.keyboard); };
            P.listen(groupe(deck), "mondj_section_pad_active", redessiner);
            for (var i = 1; i <= 8; i++) {
                P.listen(groupe(deck), "mondj_section_pad_" + i + "_type", redessiner);
            }
        });
    };

    var shutdownDeBase = P.shutdown;
    P.shutdown = function() {
        if (rb.timer) { engine.stopTimer(rb.timer); rb.timer = 0; }
        if (echoOut.timer) { engine.stopTimer(echoOut.timer); }
        finEchoOut();
        P.decks.forEach(function(deck) {
            if (aDesStems(deck)) {
                volumesStems(deck, 1, 1);
                for (var s = 1; s <= 4; s++) { engine.setValue(stemGroupe(deck, s), "mute", 0); }
            }
        });
        shutdownDeBase.apply(P, arguments);
    };

    // ---- Jog : correction du tempo plus sensible ; SHIFT + bord = Slip de la grille ------
    // Bord de la jog (correction du tempo) : 2,5 fois plus sensible qu'a l'origine (200).
    // Le dessus (scratch) ne change pas.
    P.config.bendPerRevolution = 500;

    // Bord de la jog juste apres un scratch ou un backspin : quand on lache le dessus, le
    // plateau « roule » encore et la musique le suit (backspin), puis Mixxx revient
    // doucement a la vitesse normale ; tant que le plateau roule seul, le bord ne corrige
    // PAS le tempo (sinon la chanson ralentit et descend de ton).
    // Seule exception : la main tourne le bord dans le SENS CONTRAIRE du plateau, de facon
    // nette (plusieurs messages de suite) -> on termine le scratch et le bord corrige le
    // tempo comme d'habitude. (L'ancien critere « le plateau accelere » se trompait :
    // la vitesse mesuree oscille au debut d'un backspin, ce qui coupait le backspin.)
    var CONTRAIRE_MIN = 4;          // messages de suite dans le sens contraire
    var CONTRAIRE_FENETRE_MS = 80;
    var LANCER_AVANT_MIN = 1.3;     // au lacher VERS L'AVANT, plus vite que ca = la musique suit le plateau
    var LANCER_MIN = 1.0;           // au lacher VERS L'ARRIERE, plus vite que la lecture normale = backspin
    var BACKSPIN_MAX_MS = 4000;     // securite : retour a la vitesse normale apres 4 s de backspin  // ... sans pause plus longue que ca entre eux
    // Dessus de la jog tenu immobile : le capteur envoie parfois des crans isoles de +1/-1
    // qui changent de sens aussitot (bruit) -> l'aiguille du logiciel sautillait. On ignore un
    // cran de 1 qui inverse le sens moins de 40 ms apres le precedent ; un vrai scratch,
    // meme tres lent, envoie des crans dans le meme sens et passe toujours.
    var jogScratchDeBase = P.jogScratch;
    P.jogScratch = function(channel, control, value, status, group) {
        var etat = P.deck[P.deckFromGroup(group)];
        var ticks = P.jogDelta(value);
        var maintenant = Date.now();
        if (etat && ticks !== 0) {
            var sens = ticks > 0 ? 1 : -1;
            var bruit = Math.abs(ticks) === 1 && etat.bruitSens && sens !== etat.bruitSens &&
                maintenant - etat.bruitT < 40;
            etat.bruitSens = sens;
            etat.bruitT = maintenant;
            if (bruit) { return; }
        }
        return jogScratchDeBase.apply(P, arguments);
    };

    // Fin de backspin : Mixxx remonte la musique en douceur (rampe, comme le moteur d'une
    // platine). Securite : jamais plus de BACKSPIN_MAX_MS a suivre le plateau.
    // Volume du backspin : -3 dB pendant que la musique suit le plateau lance vers l'arriere,
    // puis retour exact au gain d'avant. Si le TRIM a bouge entre-temps, on garde le TRIM.
    var BACKSPIN_GAIN = 0.7;        // ~ -3 dB
    var BACKSPIN_AIGUS = 0.25;      // HIGH de l'egaliseur pendant le backspin (1 = neutre) : high cut
    var eqDe = function(deck) { return "[EqualizerRack1_[Channel" + deck + "]_Effect1]"; };
    var attenuerBackspin = function(deck) {
        var etat = P.deck[deck];
        var g = "[Channel" + deck + "]";
        if (!etat || etat.gainAvant !== undefined) { return; }
        etat.gainAvant = engine.getValue(g, "pregain");
        etat.gainBaisse = etat.gainAvant * BACKSPIN_GAIN;
        engine.setValue(g, "pregain", etat.gainBaisse);
        etat.aigusAvant = engine.getValue(eqDe(deck), "parameter3");
        etat.aigusBaisse = Math.min(etat.aigusAvant, BACKSPIN_AIGUS);
        engine.setValue(eqDe(deck), "parameter3", etat.aigusBaisse);
    };
    var restaurerBackspin = function(deck) {
        var etat = P.deck[deck];
        var g = "[Channel" + deck + "]";
        if (!etat || etat.gainAvant === undefined) { return; }
        // si le TRIM ou le HIGH ont bouge pendant le backspin, on garde le reglage de l'utilisateur
        if (Math.abs(engine.getValue(g, "pregain") - etat.gainBaisse) < 0.001) {
            engine.setValue(g, "pregain", etat.gainAvant);
        }
        if (Math.abs(engine.getValue(eqDe(deck), "parameter3") - etat.aigusBaisse) < 0.001) {
            engine.setValue(eqDe(deck), "parameter3", etat.aigusAvant);
        }
        etat.gainAvant = undefined;
    };

    var watchFreeSpinDeBase = P.watchFreeSpin;
    P.watchFreeSpin = function(deck, now) {
        var etat = P.deck[deck];
        if (etat && (etat.truc || etat.spinPad)) {   // brake / spin back de pad en cours : on n'y touche pas
            etat.rampeLancee = false;
            return;
        }
        // plateau lance VERS L'AVANT : la musique le suit jusqu'a ce qu'il revienne a la
        // vitesse normale, puis lecture normale
        if (etat && etat.freeSpin && etat.avantLance && !etat.touched && P.spinSpeed(etat, now) <= 1.0) {
            etat.freeSpin = false;
            etat.avantLance = false;
            engine.scratchDisable(deck, false);
            etat.settling = true;
            etat.settledAt = now;
            etat.settlingDepuis = now;
            retourSlip(deck, "fin du lancer avant");
            console.log("[MonDJ] jog deck " + deck + " : lancer avant termine -> lecture normale");
            return;
        }
        if (etat && etat.freeSpin && etat.freeSpinDepuis && now - etat.freeSpinDepuis > BACKSPIN_MAX_MS) {
            etat.freeSpin = false;
            etat.settling = true;
            etat.settledAt = now;
            engine.scratchDisable(deck, true);
            etat.rampeLancee = true;
            restaurerBackspin(deck);
            console.log("[MonDJ] jog deck " + deck + " : backspin trop long -> retour a la vitesse normale");
            return;
        }
        // Remontee en cours (scratchDisable avec rampe deja demande) : on laisse Mixxx la
        // terminer. Le code de base redemandait la rampe a chaque tic (~100 fois / s), ce qui
        // remettait a zero le compteur de Mixxx : la vitesse restait collee sous la normale.
        if (etat && etat.rampeLancee) {
            if (etat.touched || !engine.isScratching(deck) || etat.freeSpin) {
                etat.rampeLancee = false;
                if (!etat.touched && !engine.isScratching(deck)) { retourSlip(deck, "fin du backspin"); }
            } else {
                if (etat.settling && now - etat.settledAt > 150) { etat.settling = false; }
                return;
            }
        }
        var avant = etat && engine.isScratching(deck) && !etat.touched;
        var r = watchFreeSpinDeBase.apply(P, arguments);
        if (etat && !etat.freeSpin) { restaurerBackspin(deck); }
        if (avant && etat && !etat.freeSpin && engine.isScratching(deck) && !etat.touched) {
            etat.rampeLancee = true;        // la base vient de demander la rampe : une seule fois
        }
        return r;
    };

    var jogRingDeBase = P.jogRing;
    var sansTicks = 0;
    P.jogRing = function(channel, control, value, status, group) {
        var deck = P.deckFromGroup(group);
        var etat = P.deck[deck];
        var maintenant = Date.now();
        var ticks = P.jogDelta(value);
        var roule = !etat.touched && !etat.loopAdjust && (engine.isScratching(deck) || etat.settling);
        if (roule && ticks !== 0) {
            // sens du plateau qui roule seul (note au debut du roulement)
            if (etat.freeSpin) {
                var somme = 0;
                (etat.spinTicks || []).forEach(function(t) { somme += t[1]; });
                if (somme !== 0 && !etat.contraireN) { etat.sensRoul = somme > 0 ? 1 : -1; }
            }
            var contraire = etat.sensRoul && (ticks > 0 ? 1 : -1) !== etat.sensRoul;
            if (!etat.freeSpin && !etat.sensRoul) {
                // dessus lache a l'arret (rien ne roule) : ces messages viennent de la main
                etat.contraireN = CONTRAIRE_MIN - 1;
                contraire = true;
                etat.contraireDernier = maintenant;
            }
            if (contraire) {
                if (!etat.contraireN || maintenant - etat.contraireDernier > CONTRAIRE_FENETRE_MS) {
                    etat.contraireN = 0;
                }
                etat.contraireN++;
                etat.contraireDernier = maintenant;
            } else {
                etat.contraireN = 0;
            }
            // apres un backspin (plateau deja lent, etat « settling ») : un plateau qui roule
            // seul ne fait que ralentir ; s'il garde sa vitesse ou accelere, c'est la main.
            var mainMemeSens = false;
            if (etat.settling && !etat.freeSpin && !contraire) {
                etat.ringTicks = (etat.ringTicks || []).filter(function(t) { return maintenant - t[0] <= 300; });
                etat.ringTicks.push([maintenant, ticks]);
                var recent = 0, avant = 0;
                etat.ringTicks.forEach(function(t) {
                    if (maintenant - t[0] <= 150) { recent += Math.abs(t[1]); } else { avant += Math.abs(t[1]); }
                });
                // deux fenetres pleines de 150 ms : la plus recente doit contenir au moins
                // autant de mouvement que la precedente (+10 %) pour que ce soit la main
                var pleine = etat.ringTicks[0][0] <= maintenant - 270;
                if (pleine && avant > 0 && recent >= avant * 1.1 + 2) { mainMemeSens = true; }
            }
            if (etat.contraireN >= CONTRAIRE_MIN || mainMemeSens) {          // c'est la main : on corrige
                etat.ringTicks = [];
                etat.contraireN = 0;
                etat.sensRoul = 0;
                etat.freeSpin = false;
                etat.settling = false;
                if (engine.isScratching(deck)) { engine.scratchDisable(deck, false); }
                console.log("[MonDJ] jog deck " + deck + " : la main corrige (" +
                    (mainMemeSens ? "meme sens, le plateau ne ralentit plus" : "sens contraire") + ")");
            }
        }
        if (!etat.freeSpin) { restaurerBackspin(deck); }
        if (!roule) { etat.contraireN = 0; etat.sensRoul = 0; etat.ringTicks = []; etat.settlingDepuis = 0; }
        else if (etat.settling && !etat.settlingDepuis) { etat.settlingDepuis = maintenant; }
        return jogRingDeBase.apply(P, arguments);
    };
    // on note le moment ou le plateau commence a rouler seul (pour la vitesse minimale)
    var jogTouchDeBase = P.jogTouch;
    P.jogTouch = function(channel, control, value, status, group) {
        var r = jogTouchDeBase.apply(P, arguments);
        var etat = P.deck[P.deckFromGroup(group)];
        if (!value) {
            // sens du plateau au moment ou la main le lache (meme s'il roule lentement)
            var somme = 0;
            var lache = Date.now();
            (etat.spinTicks || []).forEach(function(t) { if (lache - t[0] <= 100) { somme += t[1]; } });
            etat.sensRoul = somme > 0 ? 1 : (somme < 0 ? -1 : 0);
            etat.contraireN = 0;
            etat.ringTicks = [];
            etat.settlingDepuis = 0;
            var deckJ = P.deckFromGroup(group);
            var vitesseLacher = P.spinSpeed(etat, lache);
            // (21 dec. soir) lance VERS L'AVANT plus vite que la normale : on suit aussi le
            // plateau, comme un vrai vinyle
            var avantLance = etat.freeSpin && etat.sensRoul > 0 && vitesseLacher >= LANCER_AVANT_MIN;
            etat.avantLance = avantLance;
            if (etat.freeSpin && !avantLance && (vitesseLacher < LANCER_MIN || etat.sensRoul >= 0)) {
                // petit scratch / scratch start : la musique repart tout de suite a la vitesse
                // normale (comme Virtual DJ) ; le plateau ne la suit que s'il est lance fort.
                etat.freeSpin = false;
                engine.scratchDisable(deckJ, false);
                retourSlip(deckJ, "jog lachee");
                // le plateau peut encore rouler un peu : ignore tant qu'il ralentit (voir jogRing)
                etat.settling = true;
                etat.settledAt = lache;
                etat.settlingDepuis = lache;
                console.log("[MonDJ] jog deck " + deckJ + " : lache (vitesse " + vitesseLacher.toFixed(2) + ") -> lecture normale");
            } else if (etat.freeSpin) {
                etat.freeSpinDepuis = lache;
                if (!avantLance) { attenuerBackspin(deckJ); }
                console.log("[MonDJ] jog deck " + deckJ + " : lance (vitesse " + vitesseLacher.toFixed(2) + ") -> la musique suit le plateau");
            }
        }
        if (value) { etat.sensRoul = 0; etat.contraireN = 0; etat.avantLance = false; restaurerBackspin(P.deckFromGroup(group)); }
        return r;
    };

    // SHIFT + bord de la jog : fait glisser toute la grille (Slip) ; les hot cues et les
    // sections suivent si la case « Hot cues suivent » est cochee dans l'editeur.
    // Vitesse progressive : en tournant lentement, 1/8 de temps par tour (reglage fin) ;
    // en tournant vite, jusqu'a 2 temps par tour (un demi-temps = un quart de tour rapide).
    // SHIFT + dessus de la jog garde la recherche dans la piste.
    var SLIP_FENETRE_MS = 60;
    var slipTicks = {};
    var slipReste = {};
    var slipTimer = {};
    var slipJournal = {};
    var envoyerSlip = function(deck) {
        slipTimer[deck] = 0;
        var ticks = slipTicks[deck] || 0;
        slipTicks[deck] = 0;
        var tours = ticks / P.config.jogTicksPerRevolution;
        var vitesse = Math.abs(tours) / (SLIP_FENETRE_MS / 1000);          // tours par seconde
        var f = Math.max(0, Math.min(1, (vitesse - 0.15) / 1.2));
        var tempsParTour = 0.125 + (2 - 0.125) * f * f;
        var bpm = engine.getValue(groupe(deck), "file_bpm") || 120;
        var ms = (slipReste[deck] || 0) + tours * tempsParTour * 60000 / bpm;
        var envoye = Math.round(ms * 2) / 2;                                // pas de 0,5 ms
        slipReste[deck] = ms - envoye;
        if (envoye === 0) { return; }
        var t = Date.now();
        if (!slipJournal[deck] || t - slipJournal[deck] > 1500) {
            console.log("[MonDJ] SHIFT + bord de la jog : glissement de la grille (deck " + deck + ")");
        }
        slipJournal[deck] = t;
        engine.setValue(groupe(deck), "mondj_grid_slip", envoye);
        engine.setValue(groupe(deck), "mondj_grid_slip", 0);
    };
    var jogShiftRingDeBase = P.jogShiftRing;
    P.jogShiftRing = function(channel, control, value, status, group) {
        // Toujours notre Slip : l'ancien mode GRID ADJUST/SLIDE du DDJ restait parfois actif
        // et passait par Mixxx, qui refuse de bouger la grille d'une piste verrouillee
        // (toutes les grilles importees de Virtual DJ le sont). Notre Slip la deverrouille
        // le temps du deplacement, puis la reverrouille.
        var deck = P.deckFromGroup(group);
        slipTicks[deck] = (slipTicks[deck] || 0) + P.jogDelta(value);
        if (!slipTimer[deck]) {
            slipTimer[deck] = engine.beginTimer(SLIP_FENETRE_MS, function() { envoyerSlip(deck); }, true);
        }
    };

    // ---- PADS : retour visuel dans le logiciel + PAD MODE (TRIGGER / TOGGLE) -------------
    // [Skin],ddj_pad_<deck>_<n> = 1 tant que le pad du DDJ est tenu (ou allume en TOGGLE) :
    // la case du pad s'illumine dans la skin, quel que soit le mode des pads.
    // [Skin],mondj_pad_mode_<deck> : 0 = TRIGGER (actif tant qu'on tient le pad),
    // 1 = TOGGLE (un appui allume, un 2e appui eteint) pour PAD FX 1, PAD FX 2 et STEMS.
    var padDeBase = P.pad;
    var verrous = {};          // verrous[deck][mode][pad] = page, en TOGGLE
    var stemsAvant = {};       // etat des mutes avant un appui en TRIGGER (stems)
    function modeToggle(deck) { return engine.getValue("[Skin]", "mondj_pad_mode_" + deck) > 0; }
    function eclairer(deck, pad, on) {
        if (deck <= 4) { engine.setValue("[Skin]", "ddj_pad_" + deck + "_" + (pad + 1), on ? 1 : 0); }
    }
    function eteindreVerrous(deck, garderMode) {
        var v = verrous[deck] || {};
        Object.keys(v).forEach(function(m) {
            m = Number(m);
            if (m === garderMode) { return; }
            Object.keys(v[m]).forEach(function(pad) {
                var page = v[m][pad];
                P.padActions[m](deck, page, Number(pad), 0, false);
                if (P.deck[deck].pressed[m]) { P.deck[deck].pressed[m][pad] = false; }
            });
            v[m] = {};
        });
    }
    P.pad = function(channel, control, value, status) {
        var deck = (((status & 0x0F) - (P.midiStatus.pads & 0x0F)) >> 1) + 1;
        var mode = control >> 4;
        var page = control & 0x08 ? 2 : 1;
        var pad = control & 0x07;
        var effet = mode === P.mode.padFx1 || mode === P.mode.padFx2;
        if (modeToggle(deck) && effet) {
            verrous[deck] = verrous[deck] || {};
            var v = verrous[deck][mode] = verrous[deck][mode] || {};
            if (!value) { return; }                       // en TOGGLE, lacher ne fait rien
            if (v[pad] !== undefined) {
                delete v[pad];
                padDeBase.call(P, channel, control, 0, status);
                eclairer(deck, pad, false);
            } else {
                v[pad] = page;
                padDeBase.call(P, channel, control, 127, status);
                eclairer(deck, pad, true);
            }
            return;
        }
        var r = padDeBase.apply(P, arguments);
        eclairer(deck, pad, value > 0);
        return r;
    };
    // les cases illuminees suivent la page de pads affichee (effets restes allumes en TOGGLE)
    function eclairerPage(deck) {
        if (deck > 4 || !P.deck[deck]) { return; }
        var v = (verrous[deck] || {})[P.deck[deck].mode] || {};
        for (var k = 0; k < 8; k++) { eclairer(deck, k, v[k] !== undefined); }
    }
    var modeLedsPads = P.updateModeLeds;
    P.updateModeLeds = function(deck) {
        var r = modeLedsPads.apply(P, arguments);
        eclairerPage(deck);
        return r;
    };
    // passer de TOGGLE a TRIGGER eteint les effets restes allumes
    var initPads = P.init;
    P.init = function() {
        initPads.apply(P, arguments);
        [1, 2, 3, 4].forEach(function(deck) {
            engine.makeConnection("[Skin]", "mondj_pad_mode_" + deck, function(val) {
                if (!val) {
                    eteindreVerrous(deck, -1);
                    eclairerPage(deck);
                    P.renderMode(deck, P.deck[deck].mode);
                }
            });
        });
    };
    // STEMS en TRIGGER : le pad agit tant qu'on le tient, puis on remet les stems comme avant
    var stemsDeBase = P.padActions[P.mode.sampler];
    P.padActions[P.mode.sampler] = function(deck, page, pad, value, shifted) {
        if (modeToggle(deck) || pad >= 4) {          // le choix pour les effets reste toujours allume
            return stemsDeBase(deck, page, pad, value, shifted);
        }
        if (value) {
            if (!stemsAvant[deck]) {
                stemsAvant[deck] = [];
                for (var s = 1; s <= 4; s++) { stemsAvant[deck].push(engine.getValue(stemGroupe(deck, s), "mute")); }
            }
            stemsAvant[deck].tenus = (stemsAvant[deck].tenus || 0) + 1;
            return stemsDeBase(deck, page, pad, value, shifted);
        }
        if (stemsAvant[deck]) {
            stemsAvant[deck].tenus -= 1;
            if (stemsAvant[deck].tenus <= 0) {
                for (var k = 1; k <= 4; k++) { engine.setValue(stemGroupe(deck, k), "mute", stemsAvant[deck][k - 1]); }
                stemsAvant[deck] = null;
            }
        }
    };

    // ---- DECK 1/3, 2/4 du DDJ : la skin montre le deck choisi de chaque cote ---------------
    // [Skin],mondj_cote_g = 0 (deck 1) ou 1 (deck 3) ; [Skin],mondj_cote_d = 0 (deck 2) ou 1 (deck 4)
    var deckSelectDeBase = P.deckSelect;
    var deckAppui = {};
    // (22 dec.) Le DDJ ne dit pas quel deck est choisi (il envoie toujours la note du deck 3 ou
    // 4) : l'affichage suit donc le deck que le DDJ joue vraiment, des le premier geste.
    function suivreDeck(deck) {
        if (!(deck >= 1 && deck <= 4)) { return; }
        var cle = deck % 2 ? "mondj_cote_g" : "mondj_cote_d";
        var voulu = deck > 2 ? 1 : 0;
        if ((engine.getValue("[Skin]", cle) > 0 ? 1 : 0) === voulu) { return; }
        // la jog peut encore tourner sur l'ancien deck juste apres un appui sur DECK
        if (deckAppui[cle] && Date.now() - deckAppui[cle] < 400) { return; }
        engine.setValue("[Skin]", cle, voulu);
        console.log("[MonDJ] affichage corrige : le DDJ joue le deck " + deck);
    }
    P.deckSelect = function(channel, control, value, status) {
        console.log("[MonDJ] bouton DECK recu : status 0x" + status.toString(16) + ", valeur " + value);
        // Le bouton DECK du DDJ envoie 127 a l'appui et 0 au relachement : seul l'appui compte.
        // Si le message vient du deck deja affiche de ce cote, on bascule (1 <-> 3, 2 <-> 4) ;
        // s'il vient de l'autre deck, on affiche celui-la.
        if (value) {
            var deck = (status & 0x0F) + 1;
            var cle = deck % 2 ? "mondj_cote_g" : "mondj_cote_d";
            var maintenant = Date.now();
            if (!deckAppui[cle] || maintenant - deckAppui[cle] > 150) {
                deckAppui[cle] = maintenant;
                var affiche = engine.getValue("[Skin]", cle) > 0 ? (deck % 2 ? 3 : 4) : (deck % 2 ? 1 : 2);
                var nouveau = deck === affiche ? (deck > 2 ? deck - 2 : deck + 2) : deck;
                engine.setValue("[Skin]", cle, nouveau > 2 ? 1 : 0);
                console.log("[MonDJ] DECK du DDJ : canal " + deck + " -> deck " + nouveau + " affiche");
            }
        }
        return deckSelectDeBase.apply(P, arguments);
    };

    // ---- Bouton VINYL de la skin (vers 2 h / 10 h autour de la jog) ---------------------
    // Affiche le mode vinyle de chaque deck ; un clic dans le logiciel le change aussi.
    var setVinylDeBase = P.setVinyl;
    P.setVinyl = function(deck, on) {
        var r = setVinylDeBase.apply(P, arguments);
        if (deck >= 1 && deck <= 4 && engine.getValue("[Skin]", "mondj_vinyl_" + deck) !== (on ? 1 : 0)) {
            engine.setValue("[Skin]", "mondj_vinyl_" + deck, on ? 1 : 0);
        }
        return r;
    };
    var initVinyl = P.init;
    P.init = function() {
        initVinyl.apply(P, arguments);
        [1, 2, 3, 4].forEach(function(deck) {
            if (!P.deck[deck]) { return; }
            engine.setValue("[Skin]", "mondj_vinyl_" + deck, P.deck[deck].vinyl ? 1 : 0);
            engine.makeConnection("[Skin]", "mondj_vinyl_" + deck, function(v) {
                var on = v > 0;
                if (P.deck[deck] && P.deck[deck].vinyl !== on) {
                    setVinylDeBase.call(P, deck, on);   // depuis le clic dans le logiciel
                    console.log("[MonDJ] VINYL deck " + deck + " : " + (on ? "on" : "off") + " (logiciel)");
                }
            });
        });
    };

    // ---- SLIP comme dans Virtual DJ / rekordbox ---------------------------------------
    // Dans Mixxx, la musique ne revient a sa position « slip » que quand on ETEINT le slip.
    // Avec SLIP allume, on fait donc un court eteint / rallume a la fin de chaque manoeuvre
    // (lacher de la jog, fin du backspin, sortie de boucle) : la musique reprend la ou elle
    // serait rendue, et le slip reste allume pour la suite.
    var retourSlipTimer = {};
    var retourSlip = function(deck, pourquoi) {
        var g = "[Channel" + deck + "]";
        if (engine.getValue(g, "slip_enabled") <= 0 || retourSlipTimer[deck]) { return; }
        engine.setValue(g, "slip_enabled", 0);
        retourSlipTimer[deck] = engine.beginTimer(40, function() {
            retourSlipTimer[deck] = 0;
            engine.setValue(g, "slip_enabled", 1);
        }, true);
        console.log("[MonDJ] SLIP deck " + deck + " : retour a la position slip (" + pourquoi + ")");
    };
    var initSlip = P.init;
    P.init = function() {
        initSlip.apply(P, arguments);
        [1, 2, 3, 4].forEach(function(deck) {
            if (!P.deck[deck]) { return; }
            var g = "[Channel" + deck + "]";
            var boucle = engine.getValue(g, "loop_enabled") > 0;
            engine.makeConnection(g, "loop_enabled", function(v) {
                var avant = boucle;
                boucle = v > 0;
                if (avant && !boucle) { retourSlip(deck, "sortie de boucle"); }
            });
        });
    };

    // ---- SLIP : journal pour comprendre pourquoi il ne s'applique pas -------------------
    var slipDeBase = P.slip;
    P.slip = function(channel, control, value, status, group) {
        console.log("[MonDJ] SLIP " + group + " : bouton " + value + ", avant = " + engine.getValue(group, "slip_enabled"));
        var r = slipDeBase.apply(P, arguments);
        console.log("[MonDJ] SLIP " + group + " : apres = " + engine.getValue(group, "slip_enabled"));
        return r;
    };

    // ---- SHIFT + pad FX : temps suivant (23 dec.) ---------------------------------------
    // Pads dont le temps se choisit dans la skin : SHIFT + pad passe a la valeur suivante, en
    // boucle, sans jouer l'effet. Les autres pads (rolls...) jouent comme avant avec SHIFT.
    function cleTempsPad(entree) {
        if (entree.echoOut) { return "mondj_echoout"; }
        if (entree.filtreLfo) { return "mondj_lfo"; }
        if (entree.vinyle) { return "mondj_vinyl_len"; }
        if (entree.spinback) { return "mondj_spin"; }
        if (entree.unit === 3) { return ["", "mondj_echo", "mondj_reverb", "mondj_flanger"][entree.slot || 0]; }
        if (entree.unit === 4 && entree.slot === 1) { return "mondj_phaser"; }
        return "";
    }
    var padTemps = P.pad, tempsTenus = {};
    P.pad = function(_channel, control, value, status) {
        var rang = (status & 0x0F) - (P.midiStatus.pads & 0x0F);       // deux canaux par deck
        var deck = (rang >> 1) + 1, mode = control >> 4, pad = control & 0x07;
        if (mode === P.mode.padFx1 || mode === P.mode.padFx2) {
            var id = deck + ":" + mode + ":" + pad;
            if (!value && tempsTenus[id]) {          // fin d'un SHIFT + pad : rien ne jouait
                delete tempsTenus[id];
                return;
            }
            var cle = value && (rang & 1) ? cleTempsPad(P.padFx[mode][control & 0x08 ? 1 : 0][pad]) : "";
            if (cle) {
                tempsTenus[id] = true;
                var n = (Math.round(engine.getValue("[Skin]", cle)) + 1) % clicsSkin[cle];
                engine.setValue("[Skin]", cle, n);
                journal("SHIFT + pad : " + cle + " = " + n);
                return;
            }
        }
        return padTemps.apply(P, arguments);
    };

    // Pendant l'attente d'un roll, PLAY, CUE, la jog ou un autre mode de pads rendent d'abord la
    // musique ; PLAY et CUE passent 25 ms plus tard, sinon le retour du slip effacerait leur saut.
    ["play", "cue"].forEach(function(nom) {
        var base = P[nom];
        P[nom] = function(_channel, _control, value, _status, group) {
            var moi = this, args = arguments;
            var r = rolls[P.deckFromGroup(group)];
            if (r && (r.attente !== null || r.suite)) {
                finirRoll(P.deckFromGroup(group));
                r.suite = (r.suite || 0) + 1;
                engine.beginTimer(25, function() { r.suite--; base.apply(moi, args); }, true);
                return;
            }
            return base.apply(this, args);
        };
    });
    ["jogTouch", "padMode"].forEach(function(nom) {
        var base = P[nom];
        if (typeof base !== "function") { return; }
        P[nom] = function(_channel, _control, value, _status, group) {
            if (value) { finirRoll(P.deckFromGroup(group)); }
            return base.apply(this, arguments);
        };
    });

    // ---- Journal du fader 4 (23 dec. : il s'est leve puis baisse tout seul) --------------
    var initFader4 = P.init;
    P.init = function() {
        initFader4.apply(P, arguments);
        var note = engine.getParameter("[Channel4]", "volume");
        engine.makeConnection("[Channel4]", "volume", function() {
            var v = engine.getParameter("[Channel4]", "volume");
            if (Math.abs(v - note) >= 0.05) {
                journal("FADER 4 : " + Math.round(note * 100) + " % -> " + Math.round(v * 100) + " %");
                note = v;
            }
        });
    };

    // ---- Boucle 1/2X et 2X (IN / OUT pendant une boucle) --------------------------------
    // Mixxx ne divise / double que les boucles « en temps » (bouton 4 BEAT, taille standard).
    // Une boucle faite a la main avec IN puis OUT n'a souvent pas une taille standard : on
    // deplace alors nous-memes la fin de la boucle (longueur / 2 ou x 2).
    var boucleTaille = function(base, facteur) {
        return function(channel, control, value, status, group) {
            var deck = P.deckFromGroup(group);
            var debut = engine.getValue(group, "loop_start_position");
            var fin = engine.getValue(group, "loop_end_position");
            var actif = engine.getValue(group, "loop_enabled") > 0;
            if (!value || P.deck[deck].loopAdjust || !actif || debut < 0 || fin <= debut) {
                return base.apply(P, arguments);
            }
            var bpm = engine.getValue(group, "file_bpm");
            var sps = P.samplesPerSecond(group);
            var temps = bpm > 0 && sps > 0 ? (fin - debut) / (sps * 60 / bpm) : 0;
            var taille = engine.getValue(group, "beatloop_size");
            if (temps > 0 && taille > 0 && Math.abs(temps - taille) / taille < 0.02) {
                return base.apply(P, arguments);       // boucle « en temps » : Mixxx s'en charge
            }
            var longueur = (fin - debut) * facteur;
            var nouvelleFin = debut + 2 * Math.max(1, Math.round(longueur / 2));
            engine.setValue(group, "loop_end_position", nouvelleFin);
            console.log("[MonDJ] boucle manuelle deck " + deck + " : longueur x" + facteur);
        };
    };
    P.loopHalve = boucleTaille(P.loopHalve, 0.5);
    P.loopDouble = boucleTaille(P.loopDouble, 2);

    // ---- Demarrage : unites d'effets 2, 3 et 4 debranchees de tous les decks --------
    // Elles ne servent que pendant qu'on tient un pad (Pad FX, ECHO OUT) : holdUnit et
    // ECHO OUT les branchent puis remettent le routage note. Un routage reste colle
    // (ex. ancien test sur le deck 1) serait sinon sauvegarde et remis a chaque fois.
    var initRoutage = P.init;
    P.init = function() {
        initRoutage.apply(P, arguments);
        [2, 3, 4].forEach(function(u) {
            var unite = "[EffectRack1_EffectUnit" + u + "]";
            var debranches = [];
            P.routingGroups().forEach(function(grp) {
                var cle = "group_" + grp + "_enable";
                if (engine.getValue(unite, cle) > 0) {
                    engine.setValue(unite, cle, 0);
                    debranches.push(grp);
                }
            });
            if (debranches.length) {
                journal("unite d'effets " + u + " debranchee de : " + debranches.join(", "));
            }
        });
    };

    // ---- TEST (diagnostic) : quel code le DDJ envoie pour chaque geste de jog ----------
    // Une ligne dans le journal au debut de chaque geste (pas a chaque message).
    var DIAG_JOG = false;   // mettre a true pour un nouveau test
    var diagDernier = {};
    ["jogTouch", "jogScratch", "jogBend", "jogRing", "jogShiftTop", "jogShiftRing", "jogSearchFast"]
        .forEach(function(nom) {
            var original = P[nom];
            if (typeof original !== "function") { return; }
            P[nom] = function(channel, control, value, status, group) {
                if (DIAG_JOG) {
                    var cle = nom + group;
                    var t = Date.now();
                    if (!diagDernier[cle] || t - diagDernier[cle] > 700) {
                        console.log("[MonDJ][TEST jog] " + nom + " " + group + " status 0x" +
                            status.toString(16).toUpperCase() + " code 0x" + control.toString(16).toUpperCase() +
                            " valeur " + value);
                    }
                    diagDernier[cle] = t;
                }
                return original.apply(P, arguments);
            };
        });

    // ---- (25 dec.) SECOURS : SHIFT + BEAT FX ON/OFF -------------------------------------------
    // Le MT DELAY est reste colle le 25 dec. (cause pas prouvee) et il fallait redemarrer. Ce
    // geste remet tous les effets a neuf sans arreter la musique (avant : il arretait le deck) :
    // OFF, pads d'effet relaches, unites debranchees, effet du BEAT FX enleve puis recharge
    // (sa memoire repart vide), et le DDJ recoit OFF et ses reglages, comme a l'ouverture.
    var secours = {timer: 0};
    P.secoursEffets = function() {
        journal("SECOURS : remise a neuf des effets. Avant : " + etatEffets());
        P.setBeatFx(false);
        arreterReverbBfx();
        finEchoOut();
        if (queueReverb.timer) { finirQueue(); }
        Object.keys(P.heldUnits).forEach(function(u) {
            rendrePhaser(u);
            delete queueReverb.tenue[u];
            releaseDeBase.call(P, u);
        });
        [1, 2, 3, 4].forEach(function(u) {
            var unite = "[EffectRack1_EffectUnit" + u + "]";
            engine.setValue(unite, "enabled", 0);
            P.routingGroups().forEach(function(grp) { engine.setValue(unite, "group_" + grp + "_enable", 0); });
        });
        for (var i = 1; i <= 4; i++) { viderCase("[EffectRack1_EffectUnit1_Effect" + i + "]"); }
        if (P.rbConnecte) {
            midi.sendShortMsg(0x94, 0x4D, 0x00);
            rb.reglagesAEnvoyer = true;            // renvoyes au prochain tic, comme a la reconnexion
        }
        if (secours.timer) { engine.stopTimer(secours.timer); }
        secours.timer = engine.beginTimer(300, function() {
            secours.timer = 0;
            P.beatFxLed(P.beatFxNote.on, P.beatFx.on);
            if (P.beatFx.target !== null) { P.routeBeatFx(P.beatFx.target); }
            chargerBeatFx(P.beatFx.position === null ? 1 : P.beatFx.position);
            engine.beginTimer(700, function() { journal("SECOURS : fini. Maintenant : " + etatEffets()); }, true);
        }, true);
    };
    P.releaseFx = function(_channel, _control, value) {
        P.beatFxLed(P.beatFxNote.release, value > 0);
        if (value) { P.secoursEffets(); }
    };

    // ---- (25 dec.) JOURNAL DES EFFETS ---------------------------------------------------------
    // Ce qui est vraiment allume et branche dans le moteur, 0,4 s apres chaque changement.
    function etatEffets() {
        var t = "cible=" + P.beatFx.target + " BEAT=" + P.beatValue() + " LEVEL=" + Math.round(niveauBfx * 100)
            + " voyant=" + (P.beatFx.on ? "ON" : "OFF");
        for (var u = 1; u <= 4; u++) {
            var unite = "[EffectRack1_EffectUnit" + u + "]";
            var vers = P.routingGroups().filter(function(grp) {
                return engine.getValue(unite, "group_" + grp + "_enable") > 0;
            });
            var allumes = [];
            for (var i = 1; i <= 4; i++) {
                var g = "[EffectRack1_EffectUnit" + u + "_Effect" + i + "]";
                if (engine.getValue(g, "loaded_effect") > 0 && (u === 1 || engine.getValue(g, "enabled") > 0)) {
                    allumes.push(i + ":" + engine.getValue(g, "loaded_effect")
                        + (engine.getValue(g, "enabled") > 0 ? "" : "(eteint)")
                        + (engine.getValue(g, "loaded_effect") === indexMondj()
                            ? "[mode " + engine.getValue(g, "parameter1") + " on " + engine.getValue(g, "button_parameter1") + "]" : ""));
                }
            }
            if (u === 1 || (engine.getValue(unite, "enabled") > 0 && vers.length)) {
                t += " | unite " + u + (engine.getValue(unite, "enabled") > 0 ? "" : " eteinte") + " vers "
                    + (vers.join(",") || "rien") + " : " + (allumes.join(" ") || "vide");
            }
        }
        return t;
    }
    var journalFx = {timer: 0, desaccord: 0};
    var setBfxJournal = P.setBeatFx;
    P.setBeatFx = function() {
        setBfxJournal.apply(P, arguments);
        if (journalFx.timer) { engine.stopTimer(journalFx.timer); }
        journalFx.timer = engine.beginTimer(400, function() {
            journalFx.timer = 0;
            journal("ETAT FX : " + etatEffets());
        }, true);
    };
    var initJournalFx = P.init;
    P.init = function() {
        initJournalFx.apply(P, arguments);
        viderCase("[EffectRack1_EffectUnit1_Effect4]");
        // surveillance : voyant a OFF mais effet encore allume dans le moteur -> on l'eteint
        engine.beginTimer(500, function() {
            var colle = !P.beatFx.on && P.beatFx.position !== null && estMondj()
                && engine.getValue(SLOT_BFX, "loaded_effect") === indexMondj()
                && engine.getValue(SLOT_BFX, "button_parameter1") > 0;
            journalFx.desaccord = colle ? journalFx.desaccord + 1 : 0;
            if (journalFx.desaccord === 2) {
                journal("DESACCORD : voyant OFF mais effet ON, eteint de force. " + etatEffets());
                engine.setValue(SLOT_BFX, "button_parameter1", 0);
                journalFx.desaccord = 0;
            }
        });
    };

    // ---- (24 dec. 18 h) PADS BLANCS au premier appui d'un mode -------------------------------
    // P.send saute les couleurs qu'il croit deja sur le DDJ ; or le DDJ les oublie (connexion,
    // changement de mode) et montre des pads blancs. On les renvoie donc pour de vrai a chaque
    // appui sur un bouton de mode ou sur PAGE, une fois tout de suite et une fois quand le DDJ a
    // fini de changer de mode.
    function forcerPads(deck, mode) {
        [false, true].forEach(function(shift) {
            for (var i = 0; i < 16; i++) { delete P.sent[P.padStatus(deck, shift) + ":" + (mode * 16 + i)]; }
        });
        P.renderMode(deck, mode);
    }
    function forcerPadsDeuxFois(deck, mode) {
        forcerPads(deck, mode);
        engine.beginTimer(120, function() {
            if (P.deck[deck].mode === mode) { forcerPads(deck, mode); }
        }, true);
    }
    P.renvoyerTousLesPads = function() {
        P.decks.forEach(function(deck) {
            for (var mode = 0; mode < 8; mode++) {
                [false, true].forEach(function(shift) {
                    for (var i = 0; i < 16; i++) { delete P.sent[P.padStatus(deck, shift) + ":" + (mode * 16 + i)]; }
                });
            }
        });
        P.queueAllPads();
    };
    var padModeBlancs = P.padMode;
    P.padMode = function(_channel, control, value, _status, group) {
        padModeBlancs.apply(P, arguments);
        var mode = P.modeButtons.indexOf(control);
        if (value && mode >= 0) { forcerPadsDeuxFois(P.deckFromGroup(group), mode); }
    };
    [["pagePrev", "pagePrevNotes"], ["pageNext", "pageNextNotes"]].forEach(function(n) {
        var pageBlancs = P[n[0]];
        P[n[0]] = function(_channel, control, value, _status, group) {
            pageBlancs.apply(P, arguments);
            var mode = P[n[1]].indexOf(control);
            if (value && mode >= 0) { forcerPadsDeuxFois(P.deckFromGroup(group), mode); }
        };
    });
    var initBlancs = P.init;
    P.init = function() {
        initBlancs.apply(P, arguments);
        engine.beginTimer(4000, function() { P.renvoyerTousLesPads(); }, true);
    };
    // Des pages seulement pour BEAT JUMP (3) et HOT CUE (2). Ailleurs, la page 2 du DDJ fait la
    // meme chose que la page 1, celle qui est ecrite a l'ecran (PAD FX : deja fait plus haut).
    P.beatLoopBeats[1] = P.beatLoopBeats[0];
    P.semitones[1] = P.semitones[0];

    // ---- (24 dec. 18 h) MASTER : le deck de reference ----------------------------------------
    // Choisi tout seul (le deck qui joue ; s'il s'arrete 2 s pendant qu'un autre joue, l'autre
    // le devient), ou par le bouton MASTER de la skin / SHIFT + BEAT SYNC. C'est un repere : il
    // ne touche ni au son ni au tempo. [Skin],mondj_master_<deck> allume le bouton de la skin et,
    // par le script des ecrans, le voyant MASTER du jog.
    var maitre = {deck: 0, arret: 0, depuis: {}, branche: false};
    function deckJoue(d) {
        return engine.getValue(groupe(d), "track_loaded") > 0 && engine.getValue(groupe(d), "play") > 0;
    }
    function montrerMaitre() {
        P.decks.forEach(function(d) {
            var v = d === maitre.deck ? 1 : 0;
            if (engine.getValue("[Skin]", "mondj_master_" + d) !== v) { engine.setValue("[Skin]", "mondj_master_" + d, v); }
        });
    }
    function poserMaitre(deck, pourquoi) {
        maitre.arret = 0;
        if (deck !== maitre.deck) {
            maitre.deck = deck;
            journal("MASTER : deck " + deck + " (" + pourquoi + ")");
        }
        montrerMaitre();
    }
    function choisirMaitre(deck, pourquoi) {
        // un deck arrete ne peut pas etre la reference pendant qu'un autre joue
        if (deckJoue(deck) || !P.decks.some(deckJoue)) { poserMaitre(deck, pourquoi); } else { montrerMaitre(); }
    }
    function suivreMaitre(maintenant) {
        var plusAncien = 0;
        P.decks.forEach(function(d) {
            if (!deckJoue(d)) { delete maitre.depuis[d]; return; }
            maitre.depuis[d] = maitre.depuis[d] || maintenant;
            if (!plusAncien || maitre.depuis[d] < maitre.depuis[plusAncien]) { plusAncien = d; }
        });
        if (maitre.deck && maitre.depuis[maitre.deck]) {
            maitre.arret = 0;
        } else if (plusAncien) {
            maitre.arret = maitre.arret || maintenant;
            if (!maitre.deck || maintenant - maitre.arret >= 2000) { poserMaitre(plusAncien, "automatique"); }
        }
        P.decks.forEach(function(d) { P.deckLed(d, P.deckNote.syncLeader, d === maitre.deck); });
    }
    P.syncMaster = function(_channel, _control, value, _status, group) {
        if (value && maitre.branche) { choisirMaitre(P.deckFromGroup(group), "DDJ"); }
    };
    var initMaitre = P.init;
    P.init = function() {
        initMaitre.apply(P, arguments);
        var essais = 0;
        engine.beginTimer(200, function() {
            if (!maitre.branche) {
                // la skin arrive apres le mapping ; une ancienne skin n'a pas de bouton MASTER
                if (essais > 300 || essais++ % 5) { return; }
                var c = engine.makeConnection("[Skin]", "mondj_master_4", function(v) { clicMaitre(4, v); });
                if (!c) { return; }
                [1, 2, 3].forEach(function(d) {
                    engine.makeConnection("[Skin]", "mondj_master_" + d, function(v) { clicMaitre(d, v); });
                });
                maitre.branche = true;
                montrerMaitre();
            }
            suivreMaitre(Date.now());
        });
    };
    function clicMaitre(deck, v) {
        if (v > 0 && deck !== maitre.deck) {
            choisirMaitre(deck, "skin");
        } else if (!(v > 0) && deck === maitre.deck) {
            montrerMaitre();              // recliquer le MASTER ne l'eteint pas
        }
    }

    // ---- (22 dec.) AFFICHAGE : suit le deck que le DDJ joue vraiment (voir suivreDeck) ------
    // Seulement les commandes qui changent avec le bouton DECK ; pas les tranches du mixeur
    // (CUE casque, crossfader), ni les etats que le DDJ envoie de lui-meme (tempo, vinyle, SHIFT).
    ["play", "cue", "sync", "syncMaster", "loopIn", "loopOut", "loopHalve", "loopDouble", "beatLoop4",
        "loopActive", "padMode", "quantize", "slip", "slipReverse", "reverse", "masterTempo", "memory",
        "cueCallBack", "cueCallForward", "searchBack", "searchForward", "jumpToStart", "jogTouch",
        "jogScratch", "jogBend", "jogRing"].forEach(function(nom) {
        var base = P[nom];
        if (typeof base !== "function") { return; }
        P[nom] = function(_channel, _control, value, _status, group) {
            if (value) { suivreDeck(P.deckFromGroup(group)); }
            return base.apply(P, arguments);
        };
    });
    var padSuivi = P.pad;
    P.pad = function(_channel, _control, value, status) {
        // pads : canaux 8 a 15, deux par deck (normal, SHIFT)
        if (value) { suivreDeck(Math.floor(((status & 0x0F) - 7) / 2) + 1); }
        return padSuivi.apply(P, arguments);
    };
    var loadSuivi = P.browsePress;
    P.browsePress = function(_channel, control, value) {
        if (value) { suivreDeck(control - P.mixerNote.browseLoad + 1); }
        return loadSuivi.apply(P, arguments);
    };
    // A L'OUVERTURE : le DDJ envoie les positions de ses QUATRE decks, sans dire lequel est
    // actif. Le deck affiche est donc garde d'une session a l'autre (attributs persistants du
    // skin mondj_cote_g / _d) : le DDJ garde le sien tant qu'il reste allume. S'il a ete eteint
    // entre-temps, suivreDeck corrige au premier geste.
    var initDecks = P.init;
    P.init = function() {
        initDecks.apply(P, arguments);
        engine.beginTimer(1500, function() {
            console.log("[MonDJ] OUVERTURE : decks affiches "
                + (engine.getValue("[Skin]", "mondj_cote_g") > 0 ? 3 : 1) + " et "
                + (engine.getValue("[Skin]", "mondj_cote_d") > 0 ? 4 : 2));
        }, true);
    };

    // ---- (22 dec.) JOURNAL DES REGLAGES : FLANGER / PHASER, pad contre BEAT FX ---------------
    // Ecrit tous les reglages de l'effet et de son unite des qu'il joue, puis a chaque
    // changement. Ne modifie rien. A mettre a false quand la comparaison est finie.
    var DIAG_REGLAGES = false;
    var diagReglages = {};
    function lireReglages(unite) {
        var u = "[EffectRack1_EffectUnit" + unite + "]";
        var r2 = function(v) { return Math.round(v * 1000) / 1000; };
        var decks = P.routingGroups().filter(function(gr) {
            return engine.getValue(u, "group_" + gr + "_enable") > 0;
        });
        var t = "mix=" + Math.round(engine.getParameter(u, "mix") * 10) / 10 + " mode=" + engine.getValue(u, "mix_mode")
            + " super1=" + r2(engine.getValue(u, "super1")) + " vers=" + decks.join(",");
        var trouve = "";
        for (var i = 1; i <= 3; i++) {
            var g = "[EffectRack1_EffectUnit" + unite + "_Effect" + i + "]";
            var eff = engine.getValue(g, "loaded_effect");
            if (!eff || engine.getValue(g, "enabled") <= 0) { continue; }
            var nom = eff === E.flanger ? "FLANGER" : eff === E.phaser ? "PHASER" : eff === E.reverb ? "REVERB" : "";
            if (nom) { trouve = nom; }
            t += " | case" + i + " " + (nom || "effet " + eff) + " meta=" + r2(engine.getValue(g, "meta"));
            var n = engine.getValue(g, "num_parameters");
            for (var p = 1; p <= n; p++) {
                if (eff === E.reverb && p === 4) { continue; }     // l'envoi bouge sans arret
                t += " p" + p + "=" + r2(engine.getValue(g, "parameter" + p));
            }
            var nb = engine.getValue(g, "num_button_parameters");
            for (var b = 1; b <= nb; b++) { t += " b" + b + "=" + engine.getValue(g, "button_parameter" + b); }
        }
        return trouve ? trouve + " " + t : "";
    }
    if (DIAG_REGLAGES) {
        var initReglages = P.init;
        P.init = function() {
            initReglages.apply(P, arguments);
            engine.beginTimer(200, function() {
                [1, 3, 4].forEach(function(unite) {
                    var joue = unite === 1 ? P.beatFx.on : !!P.heldUnits[unite];
                    var t = joue ? lireReglages(unite) : "";
                    if (t === (diagReglages[unite] || "")) { return; }
                    diagReglages[unite] = t;
                    if (t) {
                        console.log("[MonDJ] REGLAGES " + (unite === 1 ? "BEAT FX " : "PAD ") + t
                            + (unite === 1 ? " | temps DDJ=" + P.beatValue() + " cible=" + P.beatFx.target : "")
                            + " | bpm=" + bpmCible());
                    }
                });
            });
        };
    }
})();
