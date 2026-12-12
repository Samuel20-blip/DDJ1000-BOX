"""Banc d'essai : grille a tempo variable, temps forts irreguliers, sections/phrases.
Uniquement numpy/scipy. Entree : flottants 32 bits mono 22050 Hz."""
import json
import sys

import numpy as np
from scipy import ndimage, signal

SR = 22050
HOP = 128
NFFT = 2048
FPS = SR / HOP


# ---------------------------------------------------------------- signaux
def stft_mag(x):
    win = np.hanning(NFFT).astype(np.float32)
    n = 1 + (len(x) - NFFT) // HOP
    out = np.empty((n, NFFT // 2 + 1), np.float32)
    step = 4000
    for a in range(0, n, step):
        b = min(n, a + step)
        idx = (np.arange(a, b) * HOP)[:, None] + np.arange(NFFT)[None, :]
        out[a:b] = np.abs(np.fft.rfft(x[idx] * win, axis=1))
    return out


def bandes_log(mag, n=48, fmin=30.0, fmax=10000.0):
    freqs = np.fft.rfftfreq(NFFT, 1 / SR)
    edges = np.geomspace(fmin, fmax, n + 1)
    B = np.zeros((mag.shape[1], n), np.float32)
    for i in range(n):
        m = (freqs >= edges[i]) & (freqs < edges[i + 1])
        if not m.any():
            m = np.argmin(abs(freqs - (edges[i] + edges[i + 1]) / 2)) == np.arange(len(freqs))
        B[m, i] = 1.0
    return mag @ B, edges


def flux(logb):
    d = np.diff(logb, axis=0, prepend=logb[:1])
    return np.maximum(d, 0).sum(axis=1)


def normalise(v):
    v = v - ndimage.uniform_filter1d(v, int(FPS * 1.5))
    v = np.maximum(v, 0)
    s = np.percentile(v, 99) or 1.0
    return v / s


def chroma(mag):
    freqs = np.fft.rfftfreq(NFFT, 1 / SR)
    ok = (freqs > 80) & (freqs < 4000)
    pc = np.round(12 * np.log2(freqs[ok] / 440.0)).astype(int) % 12
    C = np.zeros((mag.shape[0], 12), np.float32)
    m = mag[:, ok] ** 2
    for k in range(12):
        C[:, k] = m[:, pc == k].sum(axis=1)
    return C


# ---------------------------------------------------------------- tempo
def tempo_local(onset, win_s=8.0, hop_s=0.5, bmin=60, bmax=200):
    """Matrice de saillance (temps x BPM) par autocorrelation, puis chemin de Viterbi."""
    W = int(win_s * FPS)
    H = int(hop_s * FPS)
    bpms = np.arange(bmin, bmax + 0.001, 0.25)
    lags = 60.0 * FPS / bpms
    rows = []
    centres = []
    for a in range(0, max(1, len(onset) - W), H):
        seg = onset[a:a + W] - onset[a:a + W].mean()
        ac = np.correlate(seg, seg, "full")[W - 1:]
        ac /= ac[0] + 1e-9
        # saillance : lag + harmoniques (x2) pour favoriser la vraie periode
        s = np.interp(lags, np.arange(len(ac)), ac)
        s2 = np.interp(lags * 2, np.arange(len(ac)), ac, right=0)
        s4 = np.interp(lags * 4, np.arange(len(ac)), ac, right=0)
        sal = s + 0.6 * s2 + 0.5 * s4
        rows.append(sal)
        centres.append((a + W / 2) / FPS)
    S = np.array(rows)
    # a priori : tempos de danse 85-135 (log-gaussien centre 112)
    prior = np.exp(-0.5 * (np.log2(bpms / 112.0) / 0.55) ** 2)
    S = np.maximum(S, 0) * prior[None, :]
    S = S / (S.max(axis=1, keepdims=True) + 1e-9)
    # Viterbi : rester proche, changer brusquement coute (mais reste possible)
    n, k = S.shape
    lo = np.log(S + 1e-3)
    d = np.abs(np.log2(bpms[:, None] / bpms[None, :]))
    trans = -60.0 * d ** 2
    trans = np.where(d > 0.03, -14.0, trans)
    score = lo[0].copy()
    back = np.zeros((n, k), np.int32)
    for i in range(1, n):
        m = score[None, :] + trans
        back[i] = np.argmax(m, axis=1)
        score = m[np.arange(k), back[i]] + lo[i]
    path = np.zeros(n, int)
    path[-1] = int(np.argmax(score))
    for i in range(n - 1, 0, -1):
        path[i - 1] = back[i, path[i]]
    return np.array(centres), bpms[path]


# ---------------------------------------------------------------- temps
def suivre_temps(onset, t_tempo, bpm_tempo, alpha=180.0):
    """Programmation dynamique (Ellis) avec periode locale."""
    n = len(onset)
    per = 60.0 * FPS / np.interp(np.arange(n) / FPS, t_tempo, bpm_tempo)
    score = onset.astype(np.float64).copy()
    back = -np.ones(n, int)
    for t in range(n):
        p = per[t]
        a = int(t - 1.5 * p)
        b = int(t - 0.66 * p)
        if b <= 0:
            continue
        a = max(a, 0)
        prev = np.arange(a, b)
        pen = -alpha * np.log((t - prev) / p) ** 2
        c = score[prev] + pen
        j = int(np.argmax(c))
        if c[j] > 0:
            score[t] = onset[t] + c[j]
            back[t] = prev[j]
    # fin : meilleur score dans la derniere periode
    tail = int(per[-1])
    t = n - tail + int(np.argmax(score[n - tail:]))
    beats = [t]
    while back[t] >= 0:
        t = back[t]
        beats.append(t)
    return np.array(beats[::-1])


def segments_tempo(t_tempo, bpm_tempo, duree, min_s=8.0):
    runs = []
    for t, v in zip(t_tempo, bpm_tempo):
        if runs and abs(np.log2(v / np.median(runs[-1]["v"]))) < 0.025:
            runs[-1]["v"].append(v)
            runs[-1]["t1"] = t
        else:
            runs.append({"t0": t, "t1": t, "v": [v]})
    # fusionner les morceaux trop courts dans le voisin le plus long
    changed = True
    while changed and len(runs) > 1:
        changed = False
        for i, r in enumerate(runs):
            if r["t1"] - r["t0"] < min_s:
                j = i - 1 if i > 0 and (i == len(runs) - 1 or len(runs[i - 1]["v"]) >= len(runs[i + 1]["v"])) else i + 1
                runs[j]["v"] += [np.median(runs[j]["v"])] * len(r["v"])
                runs[j]["t0"] = min(runs[j]["t0"], r["t0"])
                runs[j]["t1"] = max(runs[j]["t1"], r["t1"])
                runs.pop(i)
                changed = True
                break
    segs = []
    for i, r in enumerate(runs):
        t0 = 0.0 if i == 0 else (runs[i - 1]["t1"] + r["t0"]) / 2
        t1 = duree if i == len(runs) - 1 else (r["t1"] + runs[i + 1]["t0"]) / 2
        segs.append((t0, t1, float(np.median(r["v"]))))
    return segs


def ajuster_grille(env, kick, t0, t1, bpm):
    """Recherche de la periode et de la phase qui collent le mieux aux attaques."""
    a, b = int(t0 * FPS), int(t1 * FPS)
    p0 = 60.0 * FPS / bpm
    best = (-1, p0, 0.0)
    for p in np.linspace(p0 * 0.985, p0 * 1.015, 61):
        k = np.arange(int((b - a) / p) + 1)
        phases = np.arange(0, p, 0.5)
        pos = a + phases[:, None] + k[None, :] * p
        pos = pos[:, :][:, :]
        ok = pos < len(env) - 1
        v = np.where(ok, np.interp(pos, np.arange(len(env)), env), 0).sum(1)
        j = int(np.argmax(v))
        if v[j] > best[0]:
            best = (v[j], p, phases[j])
    _, p, ph = best
    # temps ou contretemps ? le kick tombe sur le temps
    k = np.arange(int((b - a) / p) + 1)
    on = np.interp(a + ph + k * p, np.arange(len(kick)), kick).mean()
    off = np.interp(a + ph + p / 2 + k * p, np.arange(len(kick)), kick).mean()
    if off > 1.3 * on:
        ph += p / 2
    first = a + ph
    # un temps qui tombe tout au debut du fichier (a quelques ms pres) compte aussi
    while first - p > -0.06 * FPS:
        first -= p
    beats = first + np.arange(int((b - first) / p) + 1) * p
    beats = np.maximum(beats, 0.0)
    # residu : ecart median entre chaque temps et l'attaque la plus proche
    r = int(0.06 * FPS)
    res = []
    for x in beats:
        xi = int(x)
        w = env[max(0, xi - r):xi + r + 1]
        if len(w) and w.max() > 0.3:
            res.append(abs(max(0, xi - r) + int(np.argmax(w)) - x))
    return beats, 60.0 * FPS / p, (float(np.median(res)) / FPS * 1000 if res else 0.0)


def score_grille(env, beats):
    return float(np.interp(beats, np.arange(len(env)), env).mean()) if len(beats) else 0.0


def grille(env, kick, t_tempo, bpm_tempo, duree):
    segs = [list(x) for x in segments_tempo(t_tempo, bpm_tempo, duree)]
    # 1) un segment qui colle aussi bien au tempo du voisin est une fausse transition
    #    (ex. 4/3 sur un rythme dembow, intro sans kick)
    changed = True
    while changed and len(segs) > 1:
        changed = False
        for i in range(len(segs)):
            t0, t1, bpm = segs[i]
            own = score_grille(env, ajuster_grille(env, kick, t0, t1, bpm)[0])
            for j in (i - 1, i + 1):
                if 0 <= j < len(segs):
                    alt = score_grille(env, ajuster_grille(env, kick, t0, t1, segs[j][2])[0])
                    same = abs(np.log2(bpm / segs[j][2])) < 0.006
                    if alt >= 0.9 * own or same:
                        lo, hi = min(i, j), max(i, j)
                        # meme tempo : on ne fusionne que si la grille commune tient
                        if same:
                            whole = ajuster_grille(env, kick, segs[lo][0], segs[hi][1], segs[j][2])[0]
                            sep = np.r_[ajuster_grille(env, kick, *segs[lo])[0], ajuster_grille(env, kick, *segs[hi])[0]]
                            if score_grille(env, whole) < 0.97 * score_grille(env, sep):
                                continue
                        segs[lo] = [segs[lo][0], segs[hi][1], segs[j][2]]
                        segs.pop(hi)
                        changed = True
                        break
            if changed:
                break
    # 2b) segment coince entre deux voisins au meme tempo (souvent un break sans
    #     percussions ou le tempo est flou) : il prend le tempo des voisins
    i = 1
    while i < len(segs) - 1:
        a, b = segs[i - 1][2], segs[i + 1][2]
        if abs(np.log2(a / b)) < 0.01 and abs(np.log2(segs[i][2] / a)) > 0.01:
            segs[i - 1] = [segs[i - 1][0], segs[i + 1][1], a]
            segs.pop(i + 1)
            segs.pop(i)
            i = max(1, i - 1)
        else:
            i += 1
    # 3) confusion 4/3 (rythmes en triolets, dembow, half-time) : on teste x3/4 et x4/3
    for sg in segs:
        own = score_grille(env, ajuster_grille(env, kick, *sg)[0])
        for r in (0.75, 4 / 3, 2 / 3, 1.5):
            alt = score_grille(env, ajuster_grille(env, kick, sg[0], sg[1], sg[2] * r)[0])
            if alt > 1.2 * own and 60 <= sg[2] * r <= 190:
                sg[2], own = sg[2] * r, alt
    allb = []
    info = []
    for t0, t1, bpm in segs:
        beats, bpm_f, res = ajuster_grille(env, kick, t0, t1, bpm)
        # 2) les edits DJ sont presque toujours a BPM entier
        ent = round(bpm_f)
        if abs(ent - bpm_f) < 0.6 and abs(ent - bpm_f) > 1e-3:
            b2, bf2, r2 = ajuster_grille(env, kick, t0, t1, ent)
            p = 60.0 * FPS / ent
            first = b2[0]
            b2 = first + np.arange(len(b2)) * p
            if score_grille(env, b2) >= 0.985 * score_grille(env, beats):
                beats, bpm_f, res = b2, float(ent), r2
        if allb:
            last = allb[-1]
            beats = beats[beats > last + 0.6 * (60 * FPS / bpm_f)]
        allb.extend(beats.tolist())
        info.append({"debut": float(beats[0] / FPS) if len(beats) else t0, "bpm": round(float(bpm_f), 2),
                     "temps": int(len(beats)), "residu_ms": round(res, 1)})
    allb = np.array(allb)
    return allb[allb < len(env) - 2], info


def affiner(beats, onset):
    """recale chaque temps sur le pic d'attaque le plus proche (+-25 ms), interpolation parabolique"""
    r = int(0.025 * FPS)
    out = []
    for b in beats:
        a, c = max(1, b - r), min(len(onset) - 2, b + r)
        j = a + int(np.argmax(onset[a:c + 1]))
        y0, y1, y2 = onset[j - 1], onset[j], onset[j + 1]
        den = y0 - 2 * y1 + y2
        off = 0.5 * (y0 - y2) / den if den < 0 else 0.0
        # on ne s'eloigne du temps lisse que si l'attaque est nette
        out.append(j + off if onset[j] > 0.15 else float(b))
    return np.array(out)


# ---------------------------------------------------------------- temps forts
def temps_forts(beats_f, low_on, logb, C, rms_low, snare_on=None, debut=0):
    """Viterbi sur la position dans la mesure (0..3).
    Sauter une position = mesure irreguliere (2, 3 ou 5 temps) : permis mais penalise."""
    nb = len(beats_f)
    bi = np.round(beats_f).astype(int)
    # descripteurs par temps
    seg = np.r_[bi, len(C) - 1]
    chroma_b = np.array([C[seg[i]:max(seg[i] + 1, seg[i + 1])].mean(0) for i in range(nb)])
    chroma_b /= chroma_b.sum(1, keepdims=True) + 1e-9
    bandes_b = np.array([logb[seg[i]:max(seg[i] + 1, seg[i + 1])].mean(0) for i in range(nb)])
    r = int(0.03 * FPS)
    kick = np.array([low_on[max(0, b - r):b + r + 1].max() for b in bi])
    # changement harmonique : distance chroma 2 temps apres vs 2 temps avant
    harm = np.zeros(nb)
    nouv = np.zeros(nb)
    for i in range(2, nb - 2):
        harm[i] = np.abs(chroma_b[i:i + 2].mean(0) - chroma_b[i - 2:i].mean(0)).sum()
        nouv[i] = np.linalg.norm(bandes_b[i:i + 2].mean(0) - bandes_b[i - 2:i].mean(0))

    def z(v):
        return (v - np.median(v)) / (np.std(v) + 1e-9)

    # le temps fort porte aussi le plus de basse en moyenne
    snare = np.array([snare_on[max(0, b - r):b + r + 1].max() for b in bi]) if snare_on is not None else np.zeros(nb)
    d = 1.0 * z(harm) + 0.7 * z(kick) + 0.8 * z(nouv) - 0.5 * z(snare)
    d = np.clip(d, -2.5, 4.0)
    # evenements surs : la basse/le kick revient d'un coup apres un silence de basse
    # (ex. la drop) -> c'est un « 1 » presque a coup sur
    evts = []
    if rms_low is not None:
        lowb = np.array([rms_low[max(0, bi[i] - 2):bi[i] + int(0.25 * FPS)].mean() for i in range(nb)])
        for i in range(2, nb - 2):
            avant = lowb[i - 2:i].mean()
            apres = lowb[i:i + 2].mean()
            # la basse doit RESTER (4 temps) : un coup isole sur le 4e temps
            # (appel avant la mesure suivante) n'est pas un retour de la basse
            tient = lowb[i:i + 4].min() > 3 * (avant + 1e-6)
            if apres > 6 * (avant + 1e-6) and apres > 0.25 * lowb.max() and tient:
                d[i] += 6.0
                evts.append(i)
    # Viterbi
    S = 4
    pen_irr = 12.0
    trans = np.full((S, S), -pen_irr)
    for k in range(S):
        trans[k, (k + 1) % S] = 0.0
    emis = np.zeros((nb, S))
    emis[:, 0] = d
    emis[:, 1:] = -0.33 * d[:, None]
    # le premier temps audible est un « 1 » ; si le premier vrai retour de la basse
    # tombe aussi sur un « 1 » de cette grille (multiple de 4 temps plus loin),
    # l'intro entre les deux est reguliere : on ne la decale pas sur des coups isoles
    if evts and (evts[0] - debut) % 4 == 0:
        for i in range(debut, evts[0] + 1):
            ph = (i - debut) % 4
            emis[i, :] = -1e6
            emis[i, ph] = 0.0
    # les morceaux (et surtout les edits DJ) commencent sur un « 1 » :
    # le premier temps audible est force en debut de mesure
    score = np.full(S, -1e9)
    score[0] = 0.0
    back = np.zeros((nb, S), int)
    for i in range(debut + 1, nb):
        m = score[:, None] + trans
        back[i] = np.argmax(m, axis=0)
        score = m[back[i], np.arange(S)] + emis[i]
    st = np.zeros(nb, int)
    st[-1] = int(np.argmax(score))
    for i in range(nb - 1, debut, -1):
        st[i - 1] = back[i, st[i]]
    for i in range(debut - 1, -1, -1):
        st[i] = (st[i + 1] - 1) % S
    return st, d, evts


# ---------------------------------------------------------------- sections
def sections(bars_f, logb, low_on, hi_rms, rms, C, beats_f, ancres=(0,), forts=()):
    nbar = len(bars_f) - 1
    # presence de basse/kick : energie absolue sous 130 Hz (pas le flux normalise,
    # qui s'emballe dans les passages calmes, ex. voix seule)
    lowE = np.sqrt(((np.expm1(logb[:, hi_rms]) / 100.0) ** 2).sum(1))
    feats = []
    kickp = []
    loud = []
    for i in range(nbar):
        a, b = int(bars_f[i]), int(bars_f[i + 1])
        lb = logb[a:b]
        feats.append(np.r_[lb.mean(0), 0.5 * C[a:b].mean(0) / (C[a:b].mean(0).sum() + 1e-9) * 12])
        kickp.append(np.percentile(lowE[a:b], 90))
        loud.append(rms[a:b].mean())
    F = np.array(feats)
    F = (F - F.mean(0)) / (F.std(0) + 1e-6)
    kickp = np.array(kickp)
    loud = np.array(loud)
    # matrice d'auto-similarite et nouveaute (noyau en damier de 4 mesures)
    D = np.linalg.norm(F[:, None, :] - F[None, :, :], axis=2)
    Ssim = np.exp(-D / (np.median(D) + 1e-9))
    nov = np.zeros(nbar)
    for L in (4, 8):
        g = np.ones((2 * L, 2 * L))
        g[:L, L:] = -1
        g[L:, :L] = -1
        w = signal.windows.gaussian(2 * L, L / 1.5)
        g *= np.outer(w, w)
        pad = np.pad(Ssim, L, mode="edge")
        v = np.array([(pad[i:i + 2 * L, i:i + 2 * L] * g).sum() for i in range(nbar)])
        nov += v / (v.max() + 1e-9)
    # changement brusque d'energie/kick aussi
    e = np.log(loud + 1e-9)
    de = np.abs(np.diff(e, prepend=e[0]))
    dk = np.abs(np.diff(kickp, prepend=kickp[0])) / (kickp.max() + 1e-9)
    nov = nov / 2 + 0.6 * de / (de.max() + 1e-9) + 0.6 * dk
    nov = nov / (np.percentile(nov, 98) + 1e-9)
    # un break de batterie (fill) dans la derniere mesure avant une section fait monter
    # la nouveaute une mesure trop tot : on laisse la mesure suivante en profiter
    nov = np.maximum(nov, 0.9 * np.r_[0, nov[:-1]])
    # entree / sortie du kick : frontiere forte (ex. voix seule puis la chanson part)
    kon = kickp > 0.45 * (np.percentile(kickp, 85) + 1e-9)
    entrees = []
    for i in range(1, nbar - 1):
        avant = kon[max(0, i - 2):i]
        apres = kon[i:i + 2]
        if (apres.all() and not avant.any()) or (not apres.any() and avant.all() and len(avant) == 2):
            nov[i] += 1.0
            if apres.all():
                entrees.append(i)
    # retour de la basse d'une mesure a l'autre (x2.5) : frontiere sure aussi
    forts = list(forts)
    kmax = kickp.max() + 1e-9
    for i in range(1, nbar):
        if kickp[i] > 2.5 * kickp[i - 1] and kickp[i] > 0.3 * kmax and (i + 1 >= nbar or kickp[i + 1] > 0.6 * kickp[i]):
            forts.append(i)
            ancres = sorted(set(list(ancres) + [i]))
    for j in sorted(set(forts)):
        if j < nbar:
            nov[j] += 3.0
    bornes = segmenter(nov, nbar, ancres=ancres, entrees=entrees)
    return bornes, nov, kickp, loud, sorted(set(forts))


def prior_longueur(L):
    if L in (8, 16, 32):
        return 0.0
    if L in (4, 12, 24):
        return -0.15
    if L in (2, 6, 20):
        return -0.45
    return -0.8


def prior_position(j, ancres):
    """Les sections tombent presque toujours sur un multiple de 8 mesures (32 temps)
    compte depuis le debut, ou depuis la derniere mesure irreguliere / changement de tempo."""
    a = max([x for x in ancres if x <= j], default=0)
    k = j - a
    if k % 8 == 0:
        return 0.25
    if k % 4 == 0:
        return -0.1
    if k % 2 == 0:
        return -0.8
    return -1.3


def _segmenter(nov, nbar, lam, ancres, a0):
    best = np.full(nbar + 1, -1e9)
    back = np.zeros(nbar + 1, int)
    best[0] = 0.0
    if a0 > 0:
        # petite intro avant que la chanson parte (ex. voix seule) : la grille des
        # phrases se compte a partir de la
        best[a0] = nov[a0] - lam - 0.3
        back[a0] = 0
    anc = sorted(set([a0] + [x for x in ancres if x > a0]))
    for j in range(a0 + 1, nbar + 1):
        pj = prior_position(j, anc) if j < nbar else 0.0
        for i in range(max(a0, j - 40), j - 1):
            gain = best[i] - lam + (nov[j] if j < nbar else 0.0) + pj
            if gain > best[j]:
                best[j] = gain
                back[j] = i
    bornes = [nbar]
    while bornes[-1] > 0:
        bornes.append(back[bornes[-1]])
    return best[nbar], bornes[::-1]


def segmenter(nov, nbar, lam=0.35, ancres=(0,), entrees=()):
    # une courte intro n'est envisagee que si le kick/la basse entre franchement a ce moment
    cand = [0] + [a for a in entrees if 0 < a <= 4]
    res = [_segmenter(nov, nbar, lam, ancres, a0) for a0 in cand]
    return max(res, key=lambda r: r[0])[1]


def etiqueter(bornes, kickp, loud, hi=None, forts=()):
    nseg = len(bornes) - 1
    db = np.array([20 * np.log10(loud[bornes[i]:bornes[i + 1]].mean() + 1e-9) for i in range(nseg)])
    k = np.array([np.median(kickp[bornes[i]:bornes[i + 1]]) for i in range(nseg)])
    kref = np.percentile(kickp, 85) + 1e-9
    kick = k / kref > 0.45
    top = np.percentile(db, 90)
    med = np.median(db)

    def pente(i):
        s_ = loud[bornes[i]:bornes[i + 1]]
        if len(s_) < 2:
            return 0.0
        d = 20 * np.log10(s_ + 1e-9)
        return float(np.mean(d[-max(1, len(d) // 3):]) - np.mean(d[:max(1, len(d) // 3)]))

    lab = []
    for i in range(nseg):
        # drop : la partie la plus forte du morceau (kick pas obligatoire : certains drops
        # melodiques n'en ont pas), et nettement au-dessus du reste
        if db[i] >= top - 1.5 and (top - np.percentile(db, 10)) > 3.0:
            lab.append("Drop")
        elif (not kick[i] and db[i] < top - 2.0) or db[i] < top - 6.0:
            lab.append("Break")
        else:
            lab.append("Groove")
    # intro : la 1re phrase, toujours ; puis les suivantes tant qu'elles restent calmes
    # (pas de kick) et pas plus fortes que le debut
    if nseg > 1:
        lab[0] = "Intro"
        for i in range(1, nseg - 1):
            if not kick[i] and not kick[0] and db[i] <= db[0] + 5.5 and lab[i] != "Drop":
                lab[i] = "Intro"
            else:
                break
    if nseg > 2 and lab[-1] != "Drop":
        lab[-1] = "Outro"
    # buildup : seulement ce qui MONTE vraiment avant une drop (energie croissante) ;
    # un passage calme et plat avant la drop reste un break
    for i in range(1, nseg):
        if lab[i] == "Drop" and lab[i - 1] != "Drop":
            j, n = i - 1, 0
            while j >= 1 and lab[j] in ("Groove", "Break") and n + (bornes[j + 1] - bornes[j]) <= 8:
                retour = bornes[j] in forts and j == i - 1
                if pente(j) > 2.0 or retour or (kick[j] and lab[j] == "Groove" and j == i - 1 and db[j] < db[i] - 2):
                    lab[j] = "Buildup"
                    n += bornes[j + 1] - bornes[j]
                    j -= 1
                else:
                    break
    rel = (db - db.min()) / (db.max() - db.min() + 1e-9)
    return lab, rel


# ---------------------------------------------------------------- piste
def analyser(path):
    x = np.fromfile(path, np.float32)
    mag = stft_mag(x)
    logb, edges = bandes_log(mag)
    logb = np.log1p(100 * logb)
    onset = normalise(flux(logb))
    centres = np.sqrt(edges[:-1] * edges[1:])
    low = centres < 130
    low_on = normalise(flux(logb[:, low]))
    rms = np.sqrt((mag ** 2).mean(1))
    C = chroma(mag)
    # temps
    t_tempo, bpm_tempo = tempo_local(0.6 * onset + 0.4 * low_on)
    env = 0.6 * onset + 0.4 * low_on
    beats_f, segs_tempo = grille(env, low_on, t_tempo, bpm_tempo, len(x) / SR)
    libre = max(s["residu_ms"] for s in segs_tempo) > 30
    # batteur en chair et en os : plusieurs segments a des tempos voisins (pas une transition)
    bp = [s["bpm"] for s in segs_tempo if s["temps"] >= 8]
    if len(bp) >= 3 and max(bp) / min(bp) < 1.09:
        libre = True
    if libre:
        # tempo joue a la main : grille souple (suivi temps par temps)
        beats_f = affiner(suivre_temps(env, t_tempo, bpm_tempo), env)
    # temps forts
    snare_on = normalise(flux(logb[:, (centres > 1500) & (centres < 6000)]))
    # premier temps audible
    niv = np.interp(beats_f, np.arange(len(rms)), ndimage.maximum_filter1d(rms, int(FPS * 0.1)))
    debut = int(np.argmax(niv > 0.05 * niv.max()))
    lowE_t = np.sqrt(((np.expm1(logb[:, low]) / 100.0) ** 2).sum(1))
    st, d, evts = temps_forts(beats_f, low_on, logb, C, lowE_t, snare_on, debut)
    # confiance locale de la phase : sur 16 temps, phase choisie vs meilleure autre
    pos = np.zeros(len(st), int)
    conf = np.zeros(len(st))
    for i in range(len(st)):
        a, b = max(0, i - 8), min(len(st), i + 8)
        sc = []
        for sh in range(4):
            sc.append(d[a:b][(st[a:b] - sh) % 4 == 0].sum())
        conf[i] = (sc[0] - max(sc[1:])) / (np.std(d) * 2 + 1e-9)
    down = np.where(st == 0)[0]
    # mesures irregulieres : longueur != 4 temps
    irr = []
    for a, b in zip(down[:-1], down[1:]):
        if b - a != 4:
            # ignorer les bords (premiere/derniere mesure) et les cas peu surs
            if a < 4 or b > len(st) - 4:
                continue
            c = float(min(conf[max(0, a - 4)], conf[min(len(st) - 1, b + 4)]))
            irr.append({"t": round(float(beats_f[a] / FPS), 2), "temps": int(b - a), "confiance": round(c, 2)})
    if len(down) and down[0] not in (0, 4) and down[0] < 8:
        pass
    bars_f = beats_f[down]
    bars_f = np.r_[bars_f, len(rms) - 1]
    if down[0] > debut:
        bars_f = np.r_[beats_f[debut], bars_f]
    # ancres : debut, apres chaque mesure irreguliere, a chaque changement de tempo
    ancres = [0]
    for it in irr:
        if it["confiance"] < 1.0:
            continue
        ancres.append(int(np.searchsorted(bars_f, it["t"] * FPS + 1)))
    for sg in segs_tempo[1:]:
        ancres.append(int(np.searchsorted(bars_f, sg["debut"] * FPS - 1)))
    # retour franc de la basse sur un « 1 » : frontiere sure, et la grille des phrases
    # se recompte a partir de la (c'est la que les radio edits cachent leurs coupes)
    forts = []
    for i in evts:
        if st[i] == 0:
            j = int(np.searchsorted(bars_f, beats_f[i] - 1))
            # basse qui entre UNE mesure avant la fin d'une phrase de 8 mesures :
            # mesure d'appel (pre-drop) ; la section commence a la mesure suivante
            prec = max([a for a in ancres if a < j], default=0)
            if (j - prec) % 8 == 7:
                j += 1
            if 0 < j < len(bars_f) - 1:
                forts.append(j)
                ancres.append(j)
    ancres = sorted(set(ancres))
    bornes, nov, kickp, loud, forts2 = sections(bars_f, logb, low_on, low, rms, C, beats_f, ancres, forts)
    lab, rel = etiqueter(bornes, kickp, loud, forts=forts2)
    # 1) petits morceaux isoles (<= 4 mesures) entre deux voisins identiques : absorbes,
    #    sauf si leur fin est un retour franc de la basse (vrai passage d'edit, a garder)
    lab = list(lab)
    phr = list(bornes)  # frontieres de phrases (gardees comme lignes fines)
    changed = True
    while changed:
        changed = False
        for i in range(1, len(lab) - 1):
            L = bornes[i + 1] - bornes[i]
            if L <= 4 and lab[i - 1] == lab[i + 1] != lab[i] and bornes[i + 1] not in forts2:
                lab[i] = lab[i - 1]
                changed = True
    # 2) une case par section : phrases voisines de meme type fusionnees
    b2, l2 = [bornes[0]], []
    for i, l in enumerate(lab):
        if l2 and l == l2[-1]:
            b2[-1] = bornes[i + 1]
        else:
            l2.append(l)
            b2.append(bornes[i + 1])
    bornes, lab = b2, l2
    secs = []
    for i in range(len(bornes) - 1):
        a, b = bornes[i], bornes[i + 1]
        inner = [round(float(bars_f[p] / FPS), 3) for p in phr if a < p < b]
        secs.append({"debut": bars_f[a] / FPS, "fin": bars_f[b] / FPS, "mesures": int(b - a),
                     "label": lab[i], "phrases": inner})
    # BPM instantane par temps (mediane glissante sur 8 temps)
    ib = np.diff(beats_f) / FPS
    bpm_b = 60.0 / ndimage.median_filter(ib, 9)
    # enveloppe pour l'affichage (200 points / min)
    pts = int(len(rms) / FPS * 4)
    env = np.interp(np.linspace(0, len(rms) - 1, pts), np.arange(len(rms)), ndimage.maximum_filter1d(rms, int(FPS / 4)))
    lowe = np.interp(np.linspace(0, len(rms) - 1, pts), np.arange(len(rms)),
                     ndimage.maximum_filter1d(np.exp(logb[:, low]).mean(1), int(FPS / 4)))
    return {
        "duree": len(x) / SR,
        "beats": [round(b / FPS, 4) for b in beats_f],
        "downbeats": [round(beats_f[i] / FPS, 4) for i in down],
        "bpm_temps": [round(float(v), 2) for v in bpm_b],
        "irregulieres": irr,
        "tempo": segs_tempo,
        "tempo_libre": bool(libre),
        "sections": secs,
        "env": [round(float(v), 4) for v in env / (env.max() + 1e-9)],
        "env_low": [round(float(v), 4) for v in lowe / (lowe.max() + 1e-9)],
    }


if __name__ == "__main__":
    r = analyser(sys.argv[1])
    json.dump(r, open(sys.argv[2], "w"))
