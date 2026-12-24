// Pioneer-DDJ-1000-Screens-script.js
// Envoie l'etat des 4 decks au service des ecrans (ecrans_ddj1000.py) par le
// port loopMIDI "DDJ-1000 Screens". Meme format que ddj1000-linux-mixxx :
// F0 7D 44 31 <deck 0-3> <flags> <position ms 4x7> <duree ms 4x7> <bpm*100 3x7>
// <bpm fichier*100 3x7> <tempo %*100+100000 3x7> <cle 0-24> <decalage+64>
// <cue ms 4x7, 0x0FFFFFFF = aucun> <premier beat ms 3x7> <plage de tempo>
// [si flag 16 : <vitesse du disque x1000 + 1000000, 3x7>]
// [si flag 64 : <numero de la chanson dans la bibliotheque, 4x7>] F7
// flag 4 : deck MASTER ; flag 32 : beat grid aligne au poil (voyant SYNC du jog)

// Toutes les 500 ms, en plus : F0 7D 44 32 <deck> puis 8 x <etat> <position ms 4x7> <couleur RGB 4x7> F7
// (hot cues, pour les dessiner sur l'ecran du jog).

var PioneerDDJ1000Screens = {timer: 0, n: 0, essais: 0, existe: {}, maitre: 0, ecarts: {}, cale: {}};

PioneerDDJ1000Screens.init = function() {
    PioneerDDJ1000Screens.timer = engine.beginTimer(20, PioneerDDJ1000Screens.tick);
};

PioneerDDJ1000Screens.shutdown = function() {
    if (PioneerDDJ1000Screens.timer) {
        engine.stopTimer(PioneerDDJ1000Screens.timer);
        PioneerDDJ1000Screens.timer = 0;
    }
};

// la position peut etre negative (avant le debut) : on l'envoie decalee de 10 minutes
PioneerDDJ1000Screens.DECALAGE = 600000;

PioneerDDJ1000Screens.push = function(out, value, bytes) {
    value = Math.max(0, Math.round(value));
    for (var i = bytes - 1; i >= 0; i--) {
        out.push(Math.floor(value / Math.pow(128, i)) % 128);
    }
};

// Un reglage qui n'existe pas encore (skin pas chargee, ancienne version) : on ne le lit pas,
// sinon Mixxx ecrit un avertissement 50 fois par seconde.
PioneerDDJ1000Screens.chercher = function() {
    var s = PioneerDDJ1000Screens;
    var liste = [["[Skin]", "mondj_master_4"]];
    for (var d = 1; d <= 4; d++) {
        liste.push(["[Channel" + d + "]", "mondj_track_id"], ["[Channel" + d + "]", "mondj_beat_phase"]);
    }
    liste.forEach(function(r) {
        var cle = r[0] + r[1];
        if (!s.existe[cle] && engine.makeConnection(r[0], r[1], function() {})) { s.existe[cle] = true; }
    });
};

// GRILLES ALIGNEES : compare chaque deck au MASTER. Meme tempo (ou double / moitie) et temps
// tombant ensemble a moins de 8 ms ; s'eteint au-dela de 12 ms. La mediane des 9 dernieres
// lectures ecarte les lectures prises entre les deux decks par le moteur audio.
PioneerDDJ1000Screens.CALE_ALLUME = 8;
PioneerDDJ1000Screens.CALE_ETEINT = 12;
PioneerDDJ1000Screens.ecartGrilles = function(g1, g2) {   // ms, ou null si pas comparables
    var s = PioneerDDJ1000Screens;
    var cle = s.existe[g1 + "mondj_beat_phase"] && s.existe[g2 + "mondj_beat_phase"] ? "mondj_beat_phase" : "beat_distance";
    var b1 = engine.getValue(g1, "bpm"), b2 = engine.getValue(g2, "bpm");
    if (!(b1 > 0 && b2 > 0)) { return null; }
    var p1 = engine.getValue(g1, cle), p2 = engine.getValue(g2, cle);
    if (Math.abs(b1 * 2 - b2) < 0.05) { p1 = p1 * 2; b1 = b2; } else if (Math.abs(b1 - b2 * 2) < 0.05) { p2 = p2 * 2; }
    else if (Math.abs(b1 - b2) >= 0.05) { return null; }
    var d = p1 - p2;
    return (d - Math.round(d)) * 60000 / b1;
};
PioneerDDJ1000Screens.suivreGrilles = function() {
    var s = PioneerDDJ1000Screens, d;
    s.maitre = 0;
    for (d = 1; d <= 4 && s.existe["[Skin]mondj_master_4"]; d++) {
        if (engine.getValue("[Skin]", "mondj_master_" + d) > 0) { s.maitre = d; }
    }
    var gm = "[Channel" + s.maitre + "]", unCale = false;
    var actif = s.maitre > 0 && engine.getValue(gm, "play") > 0 && !(engine.getValue(gm, "scratch2_enable") > 0);
    for (d = 1; d <= 4; d++) {
        if (d === s.maitre) { continue; }
        var g = "[Channel" + d + "]";
        var e = actif && engine.getValue(g, "play") > 0 && !(engine.getValue(g, "scratch2_enable") > 0) ? s.ecartGrilles(gm, g) : null;
        if (e === null) { s.ecarts[d] = []; s.cale[d] = false; continue; }
        var l = s.ecarts[d];
        l.push(Math.abs(e));
        if (l.length > 9) { l.shift(); }
        if (l.length === 9) {
            var m = l.slice().sort(function(a, b) { return a - b; })[4];
            s.cale[d] = m < (s.cale[d] ? s.CALE_ETEINT : s.CALE_ALLUME);
        }
        unCale = unCale || s.cale[d];
    }
    if (s.maitre) { s.ecarts[s.maitre] = []; s.cale[s.maitre] = unCale; }
};

PioneerDDJ1000Screens.deckMessage = function(deck) {
    var group = "[Channel" + (deck + 1) + "]";
    var push = PioneerDDJ1000Screens.push;
    var loaded = engine.getValue(group, "track_loaded") > 0;
    var duration = engine.getValue(group, "duration");
    var position = engine.getValue(group, "playposition") * duration;
    var fileBpm = engine.getValue(group, "file_bpm");
    var tempo = engine.getValue(group, "rate") * engine.getValue(group, "rateRange") *
        (engine.getValue(group, "rate_dir") || 1) * 100;
    var cuePoint = engine.getValue(group, "cue_point");
    var sampleRate = engine.getValue(group, "track_samplerate");
    var cueMs = cuePoint >= 0 && sampleRate > 0 ? cuePoint / sampleRate / 2 * 1000 : 0x0FFFFFFF;
    var firstBeat = 0;
    if (fileBpm > 0) {
        var beat = 60 / fileBpm;
        var previous = position - engine.getValue(group, "beat_distance") * beat;
        firstBeat = ((previous % beat) + beat) % beat;
    }
    var flags = (loaded ? 1 : 0) | (engine.getValue(group, "play") > 0 ? 2 : 0) |
        (deck + 1 === PioneerDDJ1000Screens.maitre ? 4 : 0) |
        (PioneerDDJ1000Screens.cale[deck + 1] ? 32 : 0) |
        8 | // bit 8 : position decalee de DECALAGE ms (peut etre negative, avant le debut)
        (engine.getValue(group, "scratch2_enable") > 0 ? 16 : 0); // bit 16 : scratch / spin, la vitesse du disque suit
    var chanson = loaded && PioneerDDJ1000Screens.existe[group + "mondj_track_id"] ? engine.getValue(group, "mondj_track_id") : 0;
    if (chanson > 0) { flags |= 64; }
    var out = [0xF0, 0x7D, 0x44, 0x31, deck, flags];
    push(out, position * 1000 + PioneerDDJ1000Screens.DECALAGE, 4);
    push(out, duration * 1000, 4);
    push(out, engine.getValue(group, "bpm") * 100, 3);
    push(out, fileBpm * 100, 3);
    push(out, tempo * 100 + 100000, 3);
    out.push(Math.max(0, Math.min(24, Math.round(engine.getValue(group, "key")))));
    out.push(Math.max(0, Math.min(127, Math.round(engine.getValue(group, "pitch")) + 64)));
    push(out, cueMs, 4);
    push(out, firstBeat * 1000, 3);
    // plage du fader de tempo (SHIFT + MASTER TEMPO) : 0 = ±6 %, 1 = ±10 %, 2 = ±16 %, 3 = WIDE
    var range = engine.getValue(group, "rateRange");
    out.push(range > 0.5 ? 3 : range > 0.13 ? 2 : range > 0.08 ? 1 : 0);
    if (flags & 16) {
        var vitesse = engine.getValue(group, "scratch2") || 0;
        push(out, Math.min(2000000, vitesse * 1000 + 1000000), 3);
    }
    if (flags & 64) { push(out, chanson, 4); }
    out.push(0xF7);
    return out;
};

PioneerDDJ1000Screens.hotcueMessage = function(deck) {
    var group = "[Channel" + (deck + 1) + "]";
    var push = PioneerDDJ1000Screens.push;
    var sampleRate = engine.getValue(group, "track_samplerate");
    var out = [0xF0, 0x7D, 0x44, 0x32, deck];
    for (var i = 1; i <= 8; i++) {
        var status = engine.getValue(group, "hotcue_" + i + "_status");
        var pos = engine.getValue(group, "hotcue_" + i + "_position");
        var ms = status > 0 && pos >= 0 && sampleRate > 0 ? pos / sampleRate / 2 * 1000 : 0;
        out.push(status > 0 ? 1 : 0);
        push(out, ms, 4);
        push(out, Math.max(0, engine.getValue(group, "hotcue_" + i + "_color")), 4);
    }
    out.push(0xF7);
    return out;
};

PioneerDDJ1000Screens.tick = function() {
    if (PioneerDDJ1000Screens.essais < 3000 && PioneerDDJ1000Screens.essais++ % 50 === 0) {   // 1 fois par seconde, 1 minute
        PioneerDDJ1000Screens.chercher();
    }
    PioneerDDJ1000Screens.suivreGrilles();
    for (var deck = 0; deck < 4; deck++) {
        var m = PioneerDDJ1000Screens.deckMessage(deck);
        midi.sendSysexMsg(m, m.length);
    }
    PioneerDDJ1000Screens.n = (PioneerDDJ1000Screens.n + 1) % 25;
    if (PioneerDDJ1000Screens.n === 0) {
        for (var d = 0; d < 4; d++) {
            var h = PioneerDDJ1000Screens.hotcueMessage(d);
            midi.sendSysexMsg(h, h.length);
        }
    }
};
