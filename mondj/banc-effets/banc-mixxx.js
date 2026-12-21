// A coller a la fin de Mon-DDJ-1000-Vocal.js (temporaire). Declencheur : KEY LOCK du deck 2.
// Options > Preferences > Enregistrement : mettre le dossier des effets avant.
// ==== BANC D'EFFETS TEMPORAIRE (enregistrements mx-*) : retire apres les essais ====
// Declencheur : KEY LOCK du deck 2 (clic a l'ecran). Chaque essai : retour au debut du
// deck 1, enregistrement (Options > Enregistrer le mix), effet, lecture de toute la piste.
(function() {
    var P = PioneerDDJ1000;
    var SLOT = "[EffectRack1_EffectUnit1_Effect1]";
    var PADS1 = P.padFx[P.mode.padFx1][0];
    var PADS2 = P.padFx[P.mode.padFx1][1];
    // bfx = position de la roulette ; niv = LEVEL/DEPTH ; mondj = effet MonDJ (parametre 3)
    // pad = entree Pad FX tenue de 0 s jusqu'a « relache » ; fenetres = [debut, fin] en s
    var ESSAIS = [
        {nom: "mx-00-sans-effet"},
        {nom: "mx-01-low-cut-echo", bfx: 0, niv: 0.5, mondj: true},
        {nom: "mx-01b-low-cut-echo-100", bfx: 0, niv: 1, mondj: true},
        {nom: "mx-02-echo", bfx: 1, niv: 0.5, mondj: true},
        {nom: "mx-02b-echo-100", bfx: 1, niv: 1, mondj: true},
        {nom: "mx-03-mt-delay", bfx: 2, niv: 0.5, mondj: true},
        {nom: "mx-03b-mt-delay-100", bfx: 2, niv: 1, mondj: true},
        {nom: "mx-04-spiral", bfx: 3, niv: 0.5, mondj: true},
        {nom: "mx-04b-spiral-100", bfx: 3, niv: 1, mondj: true},
        {nom: "mx-05-reverb", bfx: 4, niv: 0.5, mondj: true},
        {nom: "mx-06-trans", bfx: 5, niv: 0.5, mondj: true},
        {nom: "mx-07-enigma-jet", bfx: 6, niv: 0.5, mondj: true},
        {nom: "mx-08-flanger", bfx: 7, niv: 0.5, mondj: true},
        {nom: "mx-09-phaser", bfx: 8, niv: 0.5, mondj: true},
        {nom: "mx-10-pitch", bfx: 9, niv: 0.75},
        {nom: "mx-11-slip-roll", bfx: 10, niv: 0.5, mondj: true, fenetres: [[24, 28], [36, 40]]},
        {nom: "mx-12-roll", bfx: 11, niv: 0.5, mondj: true, fenetres: [[24, 28], [36, 40]]},
        {nom: "mx-13-mobius-saw", bfx: 12, niv: 0.5},
        {nom: "mx-14-mobius-tri", bfx: 13, niv: 0.5},
        {nom: "mx-pad-echo", pad: PADS1[0], relache: 40},
        {nom: "mx-pad-reverb", pad: PADS1[1], relache: 40},
        {nom: "mx-pad-flanger", pad: PADS1[2], relache: 40},
        {nom: "mx-pad-echo-out", pad: PADS1[3], relache: 40},
        {nom: "mx-pad-phaser", pad: PADS2[0], relache: 40},
        {nom: "mx-pad-tremolo", pad: PADS2[2], relache: 40},
    ];
    var enCours = false;
    var DUREE = 66000;
    function journal(m) { console.log("BANC-FX " + m); }
    function enregistrer(on) {
        var st = engine.getValue("[Recording]", "status");
        if ((on && st === 0) || (!on && st !== 0)) {
            engine.setValue("[Recording]", "toggle_recording", 1);
        }
    }
    function niveau(e) {
        if (e.mondj) {
            engine.setValue(SLOT, "parameter3", e.niv);
        } else if (e.bfx !== 9) {
            engine.setParameter(P.beatFxUnit, "mix", e.niv);
        }
    }
    function bfxOn(e, on) {
        P.setBeatFx(on);
        if (on) { niveau(e); }
    }
    function lancer(i) {
        if (i >= ESSAIS.length) {
            journal("fin");
            enCours = false;
            return;
        }
        var e = ESSAIS[i];
        journal("essai " + i + " " + e.nom + " rekordbox=" + P.rbConnecte);
        engine.setValue("[Channel1]", "play", 0);
        engine.setValue("[Channel1]", "playposition", 0);
        P.setBeatFx(false);
        if (e.bfx !== undefined) {
            P.beatFxChannel(0, 0x10, 127);          // CH1
            P.beatFxSelect(0, 0x20 + e.bfx, 127);
        }
        engine.beginTimer(2000, function() {
            enregistrer(true);
            engine.beginTimer(1000, function() {
                if (e.bfx !== undefined && !e.fenetres) { bfxOn(e, true); }
                if (e.pad) { P.padEffect(1, e.pad, 127); }
                engine.setValue("[Channel1]", "play", 1);
                if (e.pad) {
                    engine.beginTimer(e.relache * 1000, function() { P.padEffect(1, e.pad, 0); }, true);
                }
                (e.fenetres || []).forEach(function(f) {
                    engine.beginTimer(f[0] * 1000, function() { bfxOn(e, true); }, true);
                    engine.beginTimer(f[1] * 1000, function() { bfxOn(e, false); }, true);
                });
                engine.beginTimer(DUREE, function() {
                    if (e.bfx !== undefined) { P.setBeatFx(false); }
                    engine.setValue("[Channel1]", "play", 0);
                    enregistrer(false);
                    engine.beginTimer(3000, function() { lancer(i + 1); }, true);
                }, true);
            }, true);
        }, true);
    }
    engine.makeConnection("[Channel2]", "keylock", function(v) {
        if (v > 0 && !enCours) {
            enCours = true;
            journal("depart");
            lancer(0);
        }
    });
})();
