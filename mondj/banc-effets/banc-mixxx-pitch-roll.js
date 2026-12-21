// ==== BANC D'EFFETS TEMPORAIRE 2 (PITCH et ROLL, BEAT 1/2) : retire apres les essais ====
(function() {
    var P = PioneerDDJ1000;
    var DEMI = P.config.beatValues.indexOf(0.5);
    var ESSAIS = [
        {nom: "mx-10-pitch-paliers", bfx: 9, paliers: [[24, 0.75], [30, 1.0], [36, 0.25], [42, 0.0], [48, 0.5]]},
        {nom: "mx-11-slip-roll-demi", bfx: 10, fenetres: [[24, 28], [36, 40]]},
        {nom: "mx-12-roll-demi", bfx: 11, fenetres: [[24, 28], [36, 40]]},
    ];
    var enCours = false;
    function journal(m) { console.log("BANC-FX " + m); }
    function enregistrer(on) {
        var st = engine.getValue("[Recording]", "status");
        if ((on && st === 0) || (!on && st !== 0)) { engine.setValue("[Recording]", "toggle_recording", 1); }
    }
    function niveau(v) {      // comme le bouton LEVEL/DEPTH du DDJ (MSB puis LSB)
        var n = Math.round(v * 0x3FFF);
        P.beatFxLevel(0, 0x02, n >> 7, 0xB4);
        P.beatFxLevel(0, 0x22, n & 0x7F, 0xB4);
    }
    function lancer(i) {
        if (i >= ESSAIS.length) { journal("fin"); enCours = false; return; }
        var e = ESSAIS[i];
        journal("essai " + i + " " + e.nom + " rekordbox=" + P.rbConnecte);
        engine.setValue("[Channel1]", "play", 0);
        engine.setValue("[Channel1]", "playposition", 0);
        P.setBeatFx(false);
        if (!e.paliers) { P.beatFx.beatIndex = DEMI; }
        P.beatFxChannel(0, 0x10, 127);
        P.beatFxSelect(0, 0x20 + e.bfx, 127);
        niveau(0.5);
        engine.beginTimer(2000, function() {
            enregistrer(true);
            engine.beginTimer(1000, function() {
                if (e.paliers) { P.setBeatFx(true); niveau(0.5); }
                engine.setValue("[Channel1]", "play", 1);
                (e.paliers || []).forEach(function(p) {
                    engine.beginTimer(p[0] * 1000, function() { niveau(p[1]); }, true);
                });
                (e.fenetres || []).forEach(function(f) {
                    engine.beginTimer(f[0] * 1000, function() { P.setBeatFx(true); niveau(0.5); }, true);
                    engine.beginTimer(f[1] * 1000, function() { P.setBeatFx(false); }, true);
                });
                engine.beginTimer(66000, function() {
                    P.setBeatFx(false);
                    niveau(0.5);
                    engine.setValue("[Channel1]", "play", 0);
                    enregistrer(false);
                    engine.beginTimer(3000, function() { lancer(i + 1); }, true);
                }, true);
            }, true);
        }, true);
    }
    engine.makeConnection("[Channel2]", "keylock", function(v) {
        if (v > 0 && !enCours) { enCours = true; journal("depart"); lancer(0); }
    });
})();
