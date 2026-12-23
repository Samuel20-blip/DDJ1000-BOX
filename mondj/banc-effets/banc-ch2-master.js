// A coller juste avant la derniere ligne de Mon-DDJ-1000-Vocal.js (dans la fonction). Temporaire.
    // ==== BANC TEMPORAIRE « CH2 contre MASTER » (22 dec.) : a retirer apres l'essai ====
    // Declencheur : deux clics rapides sur KEY LOCK du deck 2, deck 2 charge et arrete.
    // Un seul enregistrement : chaque essai rejoue le meme passage, 10 s, puis 2 s de silence.
    (function() {
        var CH2 = "[Channel2]";
        var ESSAIS = [
            ["sec", null, 0], ["pitch CH2", "PITCH", 2], ["pitch MASTER", "PITCH", "master"],
            ["pitch CH2 bis", "PITCH", 2], ["phaser CH2", "PHASER", 2], ["phaser MASTER", "PHASER", "master"],
            ["phaser CH2 bis", "PHASER", 2], ["enigma CH2", "ENIGMA JET", 2],
            ["enigma MASTER", "ENIGMA JET", "master"], ["enigma CH2 bis", "ENIGMA JET", 2]
        ];
        var CIBLES = [1, 2, 3, 4, "master", "mic", "sampler"];
        var enCours = false, dernierClic = 0;
        function dire(m) { console.log("[MonDJ] BANC " + m); }
        function cible(c) { P.beatFxChannel(0, P.beatFxNote.channel + CIBLES.indexOf(c), 127); }
        function effet(pos) { P.beatFxSelect(0, P.beatFxNote.select + pos, 127); }
        function enregistrer(on) {
            var st = engine.getValue("[Recording]", "status");
            if ((on && st === 0) || (!on && st !== 0)) { engine.setValue("[Recording]", "toggle_recording", 1); }
        }
        function depart() {
            enCours = true;
            var avant = {pos: P.beatFx.position, cible: P.beatFx.target, beat: P.beatFx.beatIndex,
                niv: niveauBfx, pitch: pitchFx.niveau, mix: engine.getParameter(P.beatFxUnit, "mix"),
                lecture: engine.getValue(CH2, "playposition")};
            dire("depart, position " + avant.lecture + ", volume CH2 " + engine.getValue(CH2, "volume"));
            P.setBeatFx(false);
            P.beatFx.beatIndex = 5;                                   // 1 temps
            enregistrer(true);
            var i = 0;
            function suivant() {
                if (i >= ESSAIS.length) {
                    enregistrer(false);
                    P.beatFx.beatIndex = avant.beat;
                    niveauBfx = avant.niv;
                    pitchFx.niveau = avant.pitch;
                    if (avant.cible) { cible(avant.cible); }
                    if (avant.pos !== null) { effet(avant.pos); }
                    P.setBeatFx(false);
                    if (avant.pos === null || P.beatFxPositions[avant.pos] !== "PITCH") {
                        engine.setParameter(P.beatFxUnit, "mix", avant.mix);
                    }
                    engine.setValue(CH2, "playposition", avant.lecture);
                    enCours = false;
                    dire("fin");
                    return;
                }
                var e = ESSAIS[i++];
                P.setBeatFx(false);
                engine.setValue(CH2, "playposition", avant.lecture);
                if (e[1]) {
                    niveauBfx = 1;
                    pitchFx.niveau = 1;
                    cible(e[2]);
                    effet(P.beatFxPositions.indexOf(e[1]));
                }
                engine.beginTimer(1300, function() {
                    if (e[1]) {
                        P.setBeatFx(true);
                        if (estMondj()) {
                            engine.setValue(SLOT_BFX, "parameter3", 1);
                        } else {
                            engine.setParameter(P.beatFxUnit, "mix", 1);
                        }
                    }
                    engine.beginTimer(700, function() {
                        var t = "";
                        for (var p = 1; p <= engine.getValue(SLOT_BFX, "num_parameters"); p++) {
                            t += " p" + p + "=" + engine.getValue(SLOT_BFX, "parameter" + p).toFixed(3);
                        }
                        dire("essai " + e[0] + " | on=" + P.beatFx.on + " cible=" + P.beatFx.target
                            + " unite=" + engine.getValue(P.beatFxUnit, "enabled") + " case="
                            + engine.getValue(SLOT_BFX, "enabled") + " mix="
                            + engine.getParameter(P.beatFxUnit, "mix").toFixed(2) + t);
                        engine.setValue(CH2, "play", 1);
                        engine.beginTimer(10000, function() {
                            engine.setValue(CH2, "play", 0);
                            engine.beginTimer(300, suivant, true);
                        }, true);
                    }, true);
                }, true);
            }
            engine.beginTimer(1000, suivant, true);
        }
        engine.makeConnection(CH2, "keylock", function() {
            var t = Date.now();
            var double = t - dernierClic < 1500;
            dernierClic = t;
            if (!double || enCours) { return; }
            if (engine.getValue(CH2, "track_loaded") <= 0 || engine.getValue(CH2, "play") > 0) {
                dire("refuse : deck 2 vide ou en lecture");
                return;
            }
            depart();
        });
    })();
