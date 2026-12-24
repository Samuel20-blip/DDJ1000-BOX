// Pioneer-DDJ-1000-Screens-script.js
// Envoie l'etat des 4 decks au service des ecrans (ecrans_ddj1000.py) par le
// port loopMIDI "DDJ-1000 Screens". Meme format que ddj1000-linux-mixxx :
// F0 7D 44 31 <deck 0-3> <flags> <position ms 4x7> <duree ms 4x7> <bpm*100 3x7>
// <bpm fichier*100 3x7> <tempo %*100+100000 3x7> <cle 0-24> <decalage+64>
// <cue ms 4x7, 0x0FFFFFFF = aucun> <premier beat ms 3x7> <plage de tempo>
// [si flag 16 : <vitesse du disque x1000 + 1000000, 3x7>] F7

// Toutes les 500 ms, en plus : F0 7D 44 32 <deck> puis 8 x <etat> <position ms 4x7> <couleur RGB 4x7> F7
// (hot cues, pour les dessiner sur l'ecran du jog).

var PioneerDDJ1000Screens = {timer: 0, n: 0};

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
        (engine.getValue(group, "sync_leader") > 0 ? 4 : 0) |
        8 | // bit 8 : position decalee de DECALAGE ms (peut etre negative, avant le debut)
        (engine.getValue(group, "scratch2_enable") > 0 ? 16 : 0); // bit 16 : scratch / spin, la vitesse du disque suit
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
