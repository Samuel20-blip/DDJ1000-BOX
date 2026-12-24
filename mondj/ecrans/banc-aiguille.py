# Banc de l'aiguille des jogs : le VRAI script JS (node) et le VRAI programme des ecrans, ancien contre nouveau.
# python3 banc-aiguille.py ancien.py nouveau.py script.js
import sys, json, math, subprocess, logging, random, types, time
def moteur(js, etats):
    prog = """const fs=require('fs');let S;global.engine={getValue:(g,k)=>g=='[Channel1]'?(S[k]||0):0,beginTimer:()=>1,stopTimer(){}};
    global.midi={};eval(fs.readFileSync(process.argv[1],'utf8').replace('var PioneerDDJ1000Screens','global.PioneerDDJ1000Screens'));
    const E=JSON.parse(fs.readFileSync(0));console.log(JSON.stringify(E.map(e=>{S=e;const m=PioneerDDJ1000Screens.deckMessage(0);if(m.slice(1,-1).some(b=>b<0||b>127||b!==Math.floor(b)))throw 'octet';return m})))"""
    return json.loads(subprocess.run(["node", "-e", prog, js], input=json.dumps(etats), capture_output=True, text=True, check=True).stdout)
def classes(py):
    from unittest.mock import MagicMock
    for m in ("hid", "rtmidi", "numpy", "PIL"): sys.modules[m] = MagicMock()
    ns = {"__name__": "banc", "__file__": py}; exec(compile(open(py, encoding="utf-8").read(), py, "exec"), ns); return ns
def scenario(v, joue=lambda t: True, scr=lambda t: False, saut=None, tempo=lambda t: 0.0, dep=60000., dur=300000., fin=2.6, graine=1):
    r = random.Random(graine); pos = pub = dep; ev = []; vrai = []; pm = 7; pp = 0
    for ms in range(int(fin * 1000)):
        t = ms / 1000; pos = max(-5000, min(dur, pos + v(t)))
        if saut and ms == int(saut[0] * 1000): pos = saut[1]
        if ms >= pp: pub = pos; pp += 67 + r.choice((-6, 0, 6))
        if ms >= pm:
            pm += 20 + r.choice((-4, 0, 0, 0, 4, 11)); T = tempo(t)
            ev.append((t, dict(track_loaded=1, play=int(joue(t)), duration=dur / 1000, playposition=pub / dur, file_bpm=100, bpm=100 * (1 + T / 100),
                rate=T / 16, rateRange=.16, rate_dir=1, cue_point=-1, track_samplerate=44100, scratch2_enable=int(scr(t)), scratch2=v(max(0, t - .003)))))
        if ms % 10 == 3: vrai.append((t, pos, v(t)))
    return ev, vrai
def jouer(ns, js, sc):
    ev, vrai = sc; msgs = moteur(js, [e for _, e in ev]); e = ns["Ecrans"].__new__(ns["Ecrans"])
    import threading
    e.decks = {n: ns["Deck"](n) for n in (1, 2, 3, 4)}; e.lock = threading.Lock(); e.last_state = 0; e.renvois = []; e.reouvertures = []
    h = [0.0]; ns["time"] = types.SimpleNamespace(monotonic=lambda: 100 + h[0], time=time.time, sleep=time.sleep); i = 0; out = []
    for t, p, v in vrai:
        while i < len(ev) and ev[i][0] <= t: h[0] = ev[i][0]; e.sur_mixxx((msgs[i], 0)); i += 1
        d = e.decks[1]; d.status(100 + t); out.append((t, d.vpos_envoye if d.loaded else p, p, v))
    return out
def mesure(o, a=.3, b=9):
    w = [(y[1] - x[1], (y[2] - x[2]), y[1] - y[2]) for x, y in zip(o, o[1:]) if a < y[0] < b]
    return "recule %2d  figee %2d  pire a-coup %5.1f deg  ecart max %4.0f deg" % (sum(s * q < 0 and abs(s) > 2 for s, q, _ in w),
        sum(abs(q) > 5 and abs(s) < .25 * abs(q) for s, q, _ in w), max(abs(s - q) for s, q, _ in w) * .2, max(abs(x) for *_, x in w) * .2)
def spin(v0, tau=.4): return lambda t: 1. if t < .5 else 1 + (v0 - 1) * ((t - .5) / .08 if t < .58 else math.exp(-(t - .58) / tau))
on = lambda t: .48 < t < 2.2
SC = {"lecture normale": scenario(lambda t: 1.), "pitch fader": scenario(lambda t: 1 + .08 * math.sin(t * 3), tempo=lambda t: 8 * math.sin(t * 3)),
 "front spin 6x": scenario(spin(6), scr=on), "front spin 10x": scenario(spin(10), scr=on), "front spin 18x": scenario(spin(18), scr=on),
 "back spin 6x": scenario(spin(-6), scr=on), "back spin 10x": scenario(spin(-10), scr=on),
 "scratch": scenario(lambda t: 2.5 * math.sin(t * 14) if on(t) else 1., scr=on), "scratch lent": scenario(lambda t: .3 * math.sin(t * 5) if on(t) else 1., scr=on),
 "disque tenu": scenario(lambda t: 0. if on(t) else 1., scr=on),
 "spin deck arrete": scenario(lambda t: 6 * math.exp(-t / .4), joue=lambda t: False, scr=lambda t: t < 2.2),
 "back spin au debut": scenario(spin(-10), scr=on, dep=1500.), "front spin a la fin": scenario(spin(10), scr=on, dep=297000.)}
if __name__ == "__main__":
    logging.disable(50); A, N = classes(sys.argv[1]), classes(sys.argv[2])
    for nom, sc in SC.items():
        a, n = jouer(A, sys.argv[3], sc), jouer(N, sys.argv[3], sc); print(nom); print("   avant ", mesure(a)); print("   apres ", mesure(n))
        if nom in ("lecture normale", "pitch fader"): assert [x[1] for x in a] == [x[1] for x in n]; print("   identique a l'ancien, image par image")
    for nom, k in (("hot cue en lecture", {}), ("hot cue pendant un scratch", dict(scr=lambda t: True))):
        n = jouer(N, sys.argv[3], scenario(lambda t: 1., saut=(1., 120000.), **k)); print(nom, ": arrive en %d ms" % (1000 * (next(t for t, a, *_ in n if a > 119000) - 1)))
