"""Ecrans des jogs du DDJ-1000 pour Mixxx, version Windows.

Adapte de ddj1000-linux-mixxx (RudolfsUiska, GPL-2.0-or-later), protocole decode
a partir de captures USB de rekordbox. Differences sous Windows :
  * la connexion "rekordbox" (SysEx + keepalive) est faite par le mapping Mixxx,
    car Windows ne laisse qu'un seul programme ouvrir le port MIDI du DDJ ;
  * le pilote Pioneer fait deja l'annonce "audio driver" ;
  * l'etat des decks arrive par le port loopMIDI "DDJ-1000 Screens" ;
  * l'ecran est pilote en HID avec hidapi.
"""
import hashlib
import io
import json
import logging
import sys
import os
import queue
import sqlite3
import subprocess
import threading
import time

import hid
import numpy as np
import rtmidi
from PIL import Image, ImageDraw

ICI = os.path.dirname(os.path.abspath(__file__))
log = logging.getLogger("ecrans")
MIXXX_DB = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Mixxx", "mixxxdb.sqlite")
PORT = "DDJ-1000 Screens"
CACHE = os.path.join(ICI, "cache_waveforms")
VID, PID, USAGE_PAGE = 0x2B73, 0x0020, 0xFFA0
MAGIC = [0x7D, 0x44, 0x31]
DECALAGE = 600000      # ms, voir Pioneer-DDJ-1000-Screens-script.js
TOUR_MS = 1800         # un tour d'aiguille du jog (33 1/3 tours/min)
MAGIC_CUES = [0x7D, 0x44, 0x32]
MAX_JPEG = 32 * 58 - 2
TICK, IDLE_EVERY = 0.01, 10
MAX_EXTRAPOLATION, SNAP_MS, CORRECTION_GAIN, MAX_CORRECTION = 0.25, 100.0, 1 / 800.0, 0.05
# Voyant SYNC du jog (en face de MASTER) : (octet, bit) de la trame d'etat. Trouve le 24 dec. a
# 19 h 08 avec l'essai ci-dessous (signal numero 2) ; None = jamais allume.
VOYANT_SYNC = (5, 0x20)
# ESSAI DES VOYANTS : si le fichier essai-voyants.txt apparait a cote de ce programme, chaque jog
# allume un signal inconnu a la fois, 4 s chacun, et montre son NUMERO a la place du BPM. Le
# numero 0 allume MASTER (deja connu). Le fichier est efface au debut : l'essai ne revient pas.
ESSAI_FICHIER, ESSAI_DUREE = os.path.join(ICI, "essai-voyants.txt"), 4.0
ESSAI = ([(5, 1 << b) for b in (6, 5, 4, 3, 2, 1)] + [(3, 1 << b) for b in (0, 2, 4, 5, 6, 7)] +
         [(4, 1 << b) for b in (1, 2, 3)] + [(2, 1 << b) for b in (0, 5, 6, 7)] +
         [(6, 1 << b) for b in range(8)] + [(10, 1 << b) for b in (4, 5, 6, 7)] +
         [(7, 0xFF), (8, 0xFF), (20, 0xFF)])
ESSAI_PAR_JOG = (len(ESSAI) + 1) // 2      # jog gauche : 1 a 17 ; jog droit : 18 a 34


def trame_essai(trame, deck, ecoule):
    """Trame d'etat modifiee pour l'essai ; None quand l'essai est fini."""
    pas = int(ecoule // ESSAI_DUREE)
    if pas > ESSAI_PAR_JOG:
        return None
    f = bytearray(trame)
    numero = 0 if pas == 0 else pas + (0 if deck in (1, 3) else ESSAI_PAR_JOG)
    f[3], f[5] = 0x08, 0x01
    if numero == 0:
        f[3], f[5] = 0x0A, 0x81
    elif numero <= len(ESSAI):
        octet, bits = ESSAI[numero - 1]
        f[octet] |= bits
    f[9], f[58] = 0xB4, 0x01
    f[21], f[22] = numero, 0
    f[38], f[39] = numero, 0
    return bytes(f)


CUE_SLOTS = bytes.fromhex("0a00") + bytes.fromhex("9e2f270100") * 10
KEY_CODES = [0x00, 0x01, 0x03, 0x05, 0x07, 0x09, 0x0B, 0x0D, 0x0F, 0x11, 0x13, 0x15, 0x17,
             0x08, 0x0A, 0x0C, 0x0E, 0x10, 0x12, 0x14, 0x16, 0x18, 0x02, 0x04, 0x06]


def trouver_ffmpeg():
    racine = os.path.join(ICI, "..", "outils", "ffmpeg")
    for dossier, _, fichiers in os.walk(racine):
        if "ffmpeg.exe" in fichiers:
            return os.path.join(dossier, "ffmpeg.exe")
    return "ffmpeg"


FFMPEG = trouver_ffmpeg()


def time_field(ms):
    ms = int(ms)
    if ms < 0:
        # avant le debut : meme angle d'aiguille (un tour = TOUR_MS), pour qu'elle recule
        ms %= TOUR_MS
    ms = max(0, ms)
    return bytes([min(ms // 60000, 255), (ms // 1000) % 60]) + (ms % 1000).to_bytes(2, "little")


# Couleurs des hot cues sur l'ecran du jog : meme palette que les pads du DDJ
# (code 1..64 selon la teinte), relevee dans une capture de Virtual DJ.
_TEINTES = [(240, 1), (210, 9), (180, 17), (120, 21), (90, 25), (60, 29), (45, 33),
            (30, 37), (0, 41), (340, 45), (320, 53), (300, 57), (270, 61)]


def code_couleur(rgb):
    import colorsys
    r, g, b = ((rgb >> 16) & 255) / 255, ((rgb >> 8) & 255) / 255, (rgb & 255) / 255
    if rgb <= 0:
        return 41
    h, _l, s = colorsys.rgb_to_hls(r, g, b)
    if s < 0.15:
        return 1
    teinte = h * 360
    return min(_TEINTES, key=lambda t: min(abs(t[0] - teinte), 360 - abs(t[0] - teinte)))[1]


def liste_cues(duree_ms, cues):
    """Message 0x30 : duree de la piste puis 8 emplacements (un par pad) :
    [01][couleur][min][s][ms 16 bits] ; emplacement vide = zeros. Le DDJ y dessine
    ses petits carres numerotes."""
    data = bytearray(time_field(duree_ms))
    places = {num: (ms, rgb) for num, ms, rgb in cues}
    for num in range(1, 9):
        if num in places:
            ms, rgb = places[num]
            data += bytes([1, code_couleur(rgb)]) + time_field(ms)
        else:
            data += bytes(6)
    return bytes(data) + bytes(116 - len(data))


def chunked(deck, cmd, payload):
    total = max(1, -(-len(payload) // 58))
    payload += bytes(total * 58 - len(payload))
    return [bytes([deck << 4, cmd]) + (i + 1).to_bytes(2, "little") + total.to_bytes(2, "little")
            + payload[i * 58:(i + 1) * 58] for i in range(total)]


# ---- waveform ---------------------------------------------------------------
COLONNES, HAUTEUR, RATE = 600, 40, 11025
POIDS = np.array([1.0, 1.7, 3.2])


def rgb565(r, g, b):
    r, g, b = (int(max(0, min(1, c)) * m + 0.5) for c, m in ((r, 31), (g, 63), (b, 31)))
    return ((r << 11) | (g << 5) | b).to_bytes(2, "little")


def construire_waveform(path):
    raw = subprocess.run([FFMPEG, "-v", "error", "-nostdin", "-i", path, "-ac", "1", "-ar", str(RATE),
                          "-f", "s16le", "-"], stdout=subprocess.PIPE, stderr=subprocess.DEVNULL, stdin=subprocess.DEVNULL,
                         check=True, timeout=120,
                         creationflags=getattr(subprocess, "CREATE_NO_WINDOW", 0)).stdout
    s = np.frombuffer(raw, dtype=np.int16).astype(np.float32) / 32768.0
    bords = np.linspace(0, len(s), COLONNES + 1).astype(int)
    pics, rms, bandes = np.zeros(COLONNES), np.zeros(COLONNES), np.zeros((COLONNES, 3))
    for i in range(COLONNES):
        c = s[bords[i]:bords[i + 1]]
        if len(c) < 16:
            continue
        pics[i] = np.max(np.abs(c))
        rms[i] = np.sqrt(np.mean(c * c))
        spec = np.abs(np.fft.rfft(c * np.hanning(len(c))))
        f = np.fft.rfftfreq(len(c), 1 / RATE)
        bandes[i] = [np.sqrt(np.sum(spec[(f >= lo) & (f < hi)] ** 2))
                     for lo, hi in ((20, 250), (250, 2500), (2500, RATE / 2))]
    # Hauteurs mieux definies (comme Virtual DJ) : on part de l'energie moyenne (RMS) et
    # non des pics, on la compare aux passages les plus forts de la chanson (98e centile),
    # et on accentue le contraste : les breaks redescendent, les drops ressortent.
    ref = max(np.percentile(rms[rms > 0], 98) if np.any(rms > 0) else 0, 1e-6)
    out = bytearray([0x80])
    for i in range(COLONNES):
        mix = bandes[i] * POIDS
        top = np.max(mix)
        r, g, b = (mix / top) if top > 0 else (0, 0, 0)
        niveau = min(1.0, rms[i] / ref)
        ext = int(round(HAUTEUR * min(1.0, niveau ** 1.3 * 1.05)))
        # interieur : la part des basses (le « corps » du son)
        basses = bandes[i][0] / max(np.sum(bandes[i]), 1e-9)
        intr = min(ext, int(round(ext * (0.35 + 0.5 * basses))))
        out += rgb565(r * 0.6, g * 0.6, b * 0.6) + rgb565(r, g, b) + bytes([ext, intr, 0])
    return bytes(out)


# ---- couleurs des sections (memes couleurs que dans le logiciel) --------------
SECTIONS_DIR = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Mixxx", "sections")
COULEURS_SECTIONS = {
    "Intro": 0x3b82f6, "Outro": 0x3b82f6, "Groove": 0x22c3b5, "Buildup": 0xe8a317,
    "Pre-Chorus": 0xe8a317, "Drop": 0x8b6cf6, "Verse": 0x2fa866, "Chorus": 0xe0457b,
    "Post-Chorus": 0xc04fd0, "Bridge": 0xa98ee8, "Instrumental": 0x2bb3c8,
    "Breakdown": 0x8c9a6a, "Trim": 0x55585f, "Break": 0x8a8f98,
}


def fichier_sections(location):
    return os.path.join(SECTIONS_DIR, hashlib.sha1(location.encode("utf-8")).hexdigest() + ".json")


def lire_sections(location):
    """[(debut s, fin s, couleur rgb)] des sections de la piste, ou [] si pas analysee."""
    try:
        with open(fichier_sections(location), "r", encoding="utf-8") as f:
            d = json.load(f)
    except (OSError, ValueError):
        return []
    out = []
    for x in d.get("sections", []):
        try:
            out.append((float(x["debut"]), float(x["fin"]), COULEURS_SECTIONS.get(x.get("label"), 0x8a8f98)))
        except (KeyError, TypeError, ValueError):
            continue
    return out


def avec_sections(data, sections, duree_ms):
    """Colore chaque colonne de la waveform selon sa section (exterieur plus sombre)."""
    if not data or not sections or duree_ms <= 0:
        return data
    out = bytearray(data)
    duree = duree_ms / 1000.0
    for c in range(COLONNES):
        t = (c + 0.5) / COLONNES * duree
        for debut, fin, rgb in sections:
            if debut <= t < fin:
                r, g, b = ((rgb >> 16) & 255) / 255, ((rgb >> 8) & 255) / 255, (rgb & 255) / 255
                i = 1 + c * 7
                out[i:i + 4] = rgb565(r * 0.55, g * 0.55, b * 0.55) + rgb565(r, g, b)
                break
    return bytes(out)


def avec_hot_cues(data, cues, duree):
    """Dessine chaque hot cue comme une barre pleine hauteur, de la couleur du pad."""
    if not data or not cues or duree <= 0:
        return data
    out = bytearray(data)
    for _num, ms, rgb in cues:
        col = int(ms / duree * COLONNES)
        r, g, b = ((rgb >> 16) & 255) / 255, ((rgb >> 8) & 255) / 255, (rgb & 255) / 255
        if rgb <= 0:
            r, g, b = 1.0, 0.3, 0.3
        for c in range(col - 2, col + 4):
            if 0 <= c < COLONNES:
                i = 1 + c * 7
                out[i:i + 7] = rgb565(r, g, b) + rgb565(r, g, b) + bytes([HAUTEUR, HAUTEUR, 0])
    return bytes(out)


class Structure:
    """Chanson restructuree (flip) : ordre de lecture des sections different de l'ordre du
    fichier. Convertit le temps du fichier (ms) en temps de la version restructuree, pour que
    la jog montre une chanson continue : needle, temps, duree, cues et waveform."""

    def __init__(self, sections, ordre, duree_ms):
        self.duree_fichier = duree_ms
        secs = [(int(a * 1000), int(b * 1000)) for a, b in sections]
        debut = secs[0][0] if secs else 0
        fin = secs[-1][1] if secs else duree_ms
        self.avant = debut                       # avant la 1re section : inchange
        self.apres = max(0, duree_ms - fin)      # apres la derniere : a la fin
        self.fin_sections = fin
        self.segments = []                       # (debut fichier, fin fichier, debut virtuel)
        t = self.avant
        for i in ordre:
            if 0 <= i < len(secs):
                a, b = secs[i]
                self.segments.append((a, b, t))
                t += b - a
        self.duree = t + self.apres

    def vers_virtuel(self, ms):
        if ms < self.avant:
            return ms
        if ms >= self.fin_sections:
            return self.duree - self.apres + (ms - self.fin_sections)
        for a, b, v in self.segments:
            if a <= ms < b:
                return v + (ms - a)
        return ms  # section absente de l'ordre (rare) : on laisse tel quel

    def vers_fichier(self, vms):
        if vms < self.avant:
            return vms
        for a, b, v in self.segments:
            if v <= vms < v + (b - a):
                return a + (vms - v)
        return self.fin_sections + (vms - (self.duree - self.apres))

    def waveform(self, data):
        """Remet les colonnes de la waveform dans l'ordre de la version restructuree."""
        if not data or self.duree <= 0 or self.duree_fichier <= 0:
            return data
        out = bytearray(data[:1])
        for c in range(COLONNES):
            vms = (c + 0.5) / COLONNES * self.duree
            src = int(self.vers_fichier(vms) / self.duree_fichier * COLONNES)
            src = max(0, min(COLONNES - 1, src))
            out += data[1 + src * 7:1 + (src + 1) * 7]
        return bytes(out)


def lire_structure(location, duree_ms):
    """Structure si la chanson a un ordre de flip, sinon None."""
    try:
        with open(fichier_sections(location), "r", encoding="utf-8") as f:
            d = json.load(f)
        ordre = [int(i) for i in d.get("order", [])]
        sections = [(float(x["debut"]), float(x["fin"])) for x in d.get("sections", [])]
    except (OSError, ValueError, KeyError, TypeError):
        return None
    if not ordre or not sections or ordre == list(range(len(sections))) or duree_ms <= 0:
        return None
    return Structure(sections, ordre, duree_ms)


def waveform_cache(path):
    try:
        st = os.stat(path)
    except OSError:
        return None
    cle = hashlib.sha1(("%s|%d|%d|v2" % (path, st.st_size, int(st.st_mtime))).encode()).hexdigest()
    fichier = os.path.join(CACHE, cle + ".bin")
    if os.path.isfile(fichier):
        return open(fichier, "rb").read()
    data = construire_waveform(path)
    os.makedirs(CACHE, exist_ok=True)
    with open(fichier + ".tmp", "wb") as f:
        f.write(data)
    os.replace(fichier + ".tmp", fichier)
    return data


# ---- decks ------------------------------------------------------------------
class Deck:
    def __init__(self, n):
        self.number, self.loaded, self.playing, self.leader = n, False, False, False
        self.position = self.duration = 0
        self.bpm = self.file_bpm = self.pitch = 0.0
        self.key = self.shift = self.phase = 0
        self.cue = -1
        self.chanson = 0         # numero de la chanson dans la bibliotheque (0 = inconnu)
        self.cale = False        # beat grid aligne avec le MASTER (voyant SYNC)
        self.plage = 1           # 0 = ±6 %, 1 = ±10 %, 2 = ±16 %, 3 = WIDE
        self.hotcues = ()
        self.structure = None    # chanson restructuree (flip) : temps de la version restructuree
        self.cues_changes = False
        self.clock, self.clock_running, self.last_shown, self.track = None, False, None, None
        self.grille_envoyee = False
        # scratch : on suit directement les positions de Mixxx (avec leur vitesse mesuree)
        # scratch / spin (24 dec.) : vitesse du disque (1 = normale) envoyee par Mixxx, sinon None
        self.disque = None
        self.vue = self.t_vue = self.pub = self.t_pub = self.t_disque = 0.0

    def cle_piste(self):
        # deux chansons differentes peuvent avoir exactement la meme duree
        return (self.duration, self.chanson) if self.loaded else None

    def speed(self):
        return 1 + self.pitch / 100

    def observe(self, now, disque=None):
        """Nouvelle position recue de Mixxx (toutes les ~20 ms)."""
        pos = float(self.position)
        if disque is not None:
            if self.disque is None:         # le scratch commence : on part de ce que l'aiguille montre
                self.vue = self.current_position(now) if getattr(self, "t_obs", None) is not None else pos
                self.t_vue, self.pub, self.t_pub = now, pos, now
            else:
                self.current_position(now)  # avance jusqu'ici a l'ancienne vitesse
            if pos != self.pub:
                self.pub, self.t_pub = pos, now
            self.disque, self.t_disque = disque, now
            self.vit, self.t_obs = disque * 1000.0, now
            self.dernier_msg = now
            return
        if self.disque is not None:         # fin du scratch : retour au calcul habituel, sans a-coup
            self.pos_obs, self.off, self.off_t = self.current_position(now), 0.0, now
            self.disque, self.hist, self.t_obs = None, [], now
            self.vit = 1000.0 * self.speed() if self.playing else 0.0
        # vitesse REELLE mesuree sur ~60 ms (tempo, sync, scratch, frein... tout compris)
        hist = getattr(self, "hist", [])
        if hist and abs(pos - hist[-1][1]) > 400:
            hist = []                       # saut (hot cue, chargement...) : on repart de zero
            self.vit = 0.0
        self.hist = [h for h in hist if now - h[0] < 0.3] + [(now, pos)]
        vieux = [h for h in self.hist if now - h[0] >= 0.05]
        if vieux:
            t0, p0 = vieux[-1]
            mesure = (pos - p0) / (now - t0)
            ancien = getattr(self, "vit", 0.0)
            attendu = 1000.0 * self.speed()
            if self.playing and abs(mesure - attendu) < 150:
                # lecture normale : la vitesse est exactement celle du tempo envoye par Mixxx
                # (pas de retard quand on bouge le pitch fader -> plus de saccade)
                self.vit = attendu
            else:
                # lissage, sauf changement franc (scratch, frein, depart) ou la mesure passe tout de suite
                self.vit = mesure if abs(mesure - ancien) > 300 else ancien + 0.35 * (mesure - ancien)
        elif self.playing:
            self.vit = 1000.0 * self.speed()
        elif not hasattr(self, "vit"):
            self.vit = 0.0
        # ce que l'aiguille montrait a l'instant : l'ecart est resorbe en douceur (100 ms)
        if getattr(self, "t_obs", None) is not None and self.loaded:
            ecart = self.current_position(now) - pos
            self.off = ecart if 3 < abs(ecart) < 150 else (0.0 if abs(ecart) >= 150 else ecart)
        else:
            self.off = 0.0
        self.t_obs, self.pos_obs, self.off_t = now, pos, now
        # mesure de regularite des messages (journal toutes les 10 s)
        if self.playing:
            if getattr(self, "dernier_msg", None) is not None:
                self.stat = getattr(self, "stat", [0, 0.0, 0.0])
                e = now - self.dernier_msg
                self.stat[0] += 1; self.stat[1] += e; self.stat[2] = max(self.stat[2], e)
                if not hasattr(self, "stat_debut"):
                    self.stat_debut = now
                elif now - self.stat_debut > 10:
                    st = self.stat
                    log.info("deck %d : %d messages en 10 s, moyenne %.1f ms, pire %.0f ms",
                             self.number, st[0], 1000 * st[1] / max(1, st[0]), 1000 * st[2])
                    self.stat, self.stat_debut = [0, 0.0, 0.0], now
        self.dernier_msg = now

    def position_disque(self, now):
        """Pendant un scratch ou un spin : l'aiguille tourne a la vitesse reelle du disque et se
        recale en douceur sur la position de Mixxx (publiee 15 fois par seconde seulement)."""
        dt = min(max(now - self.t_vue, 0.0), 0.05)
        self.t_vue = now
        v = self.disque * 1000.0
        # plus de message, ou la chanson n'avance plus (debut ou fin de piste) : on s'arrete
        if now - self.t_disque > 0.1 or (abs(v) > 100 and now - self.t_pub > 0.2):
            v = 0.0
        pas = v * dt
        self.vue += pas
        ecart = self.pub + v * min(now - self.t_pub, 0.1) - self.vue
        if abs(ecart) > max(250.0, 0.15 * abs(v)):
            self.vue += ecart               # vrai saut (hot cue, boucle) : tout de suite
        else:
            limite = max(0.5 * abs(pas), 150.0 * dt)    # ne fait jamais repartir l'aiguille a l'envers
            self.vue += max(-limite, min(limite, ecart * min(1.0, 6.0 * dt)))
        self.vue = max(-60000.0, min(self.vue, float(self.duration)))
        return self.vue

    def current_position(self, now):
        if self.disque is not None:
            return self.position_disque(now)
        if getattr(self, "t_obs", None) is None:
            return max(-60000, min(self.position, self.duration))
        dt = min(max(now - self.t_obs, 0.0), 0.06)
        base = self.pos_obs + self.vit * dt
        reste = max(0.0, 1.0 - (now - self.off_t) / 0.15)
        return max(-60000, min(base + self.off * reste, self.duration))

    def status(self, now):
        f = bytearray(64)
        # octet 4 : plage de tempo affichee par le DDJ (0x11 ±6, 0x21 ±10, 0x31 ±16, 0x41 WIDE)
        f[0], f[1], f[4] = self.number << 4, 0x21, ((self.plage + 1) << 4) | 0x01
        pos = self.current_position(now)
        at_cue = self.cue >= 0 and abs(pos - self.cue) < 50
        f[2] = 0x18 if self.playing or not self.loaded or at_cue else 0x1A
        f[3] = 0x0A if self.leader else 0x08
        f[5] = 0x81 if self.leader else 0x01
        if self.cale and VOYANT_SYNC:
            f[VOYANT_SYNC[0]] |= VOYANT_SYNC[1]
        f[27], f[61], f[60] = 0x80, 0x0D, 0x80
        if not self.loaded:
            f[9] = 0x10
            return bytes(f)
        f[9], f[58] = 0xB4, 0x01
        st = self.structure
        vpos = st.vers_virtuel(pos) if st else pos
        # diagnostic : saut du temps affiche sur la jog (> 1 s) alors qu'on n'a pas charge de piste
        ancien = getattr(self, "vpos_envoye", None)
        if ancien is not None and abs(vpos - ancien) > 1000 and self.loaded:
            log.info("deck %d : saut du temps jog %d -> %d ms (fichier %d ms, structure %s, lecture %s)",
                     self.number, ancien, vpos, pos, "oui" if st else "non", "oui" if self.playing else "non")
        self.vpos_envoye = vpos
        f[11:15] = time_field(vpos)
        f[15:19] = time_field(st.duree if st else self.duration)
        bpm = round(self.bpm * 10)
        f[21], f[22] = min(bpm // 10, 255), (bpm % 10) << 4
        f[38], f[39] = f[21], f[22]
        f[23:25] = max(-32768, min(32767, round(self.pitch * 100))).to_bytes(2, "little", signed=True)
        if self.cue >= 0:
            cue = st.vers_virtuel(self.cue) if st else self.cue
            f[29:33] = time_field(cue)
            f[53:57] = time_field(cue)
        if 0 < self.key < len(KEY_CODES):
            f[60] = 0x80 | KEY_CODES[self.key]
            f[61] = 0x0D + max(-12, min(12, self.shift))
        return bytes(f)


# ---- service ------------------------------------------------------------------
class Ecrans:
    def __init__(self):
        self.decks = {n: Deck(n) for n in (1, 2, 3, 4)}
        self.lock = threading.Lock()
        self.dev = None
        self.last_state = 0
        self.renvois = []        # instants ou tout est renvoye aux ecrans (demarrage de Mixxx)
        self.reouvertures = []   # instants ou la connexion HID des ecrans est rouverte
        self.essai = None        # heure de debut de l'essai des voyants
        self.covers = {}
        self.waves = {}
        self.sections_vues = {}  # deck -> (piste, date du fichier de sections) : recolorer si on les edite
        self.ondes = {}          # derniere waveform envoyee par deck (sans les hot cues)
        self.jobs = queue.Queue()
        self.labels = {}
        threading.Thread(target=self.worker, daemon=True).start()

    # HID
    def connecter(self):
        for d in hid.enumerate(VID, PID):
            if d.get("usage_page") == USAGE_PAGE or d.get("interface_number") == 3:
                dev = hid.device()
                dev.open_path(d["path"])
                self.dev = dev
                log.info("ecrans du DDJ-1000 trouves (HID)")
                for deck in self.decks.values():
                    deck.track = "force"
                return True
        return False

    def ecrire(self, rapports):
        for r in rapports:
            if self.dev.write(b"\x00" + r) < 0:
                raise OSError("ecriture HID refusee")

    # Mixxx
    def sur_cues(self, msg):
        v = msg[4:-1]
        deck = self.decks.get(v[0] + 1)
        if deck is None or len(v) < 1 + 8 * 9:
            return
        cues = []
        for i in range(8):
            e = v[1 + i * 9:1 + (i + 1) * 9]
            ms = (e[1] << 21) | (e[2] << 14) | (e[3] << 7) | e[4]
            rgb = (e[5] << 21) | (e[6] << 14) | (e[7] << 7) | e[8]
            if e[0]:
                cues.append((i + 1, ms, rgb))
        cues = tuple(cues)
        with self.lock:
            if cues != deck.hotcues:
                deck.hotcues = cues
                deck.cues_changes = True
                log.info("deck %d : %d hot cue(s) %s", deck.number, len(cues), [(n, ms) for n, ms, _ in cues])

    def sur_mixxx(self, event, _data=None):
        msg = event[0]
        if len(msg) > 5 and msg[0] == 0xF0 and list(msg[1:4]) == MAGIC_CUES:
            self.sur_cues(msg)
            return
        if len(msg) < 33 or msg[0] != 0xF0 or list(msg[1:4]) != MAGIC:
            return
        v = msg[4:-1]

        def num(i, n):
            x = 0
            for b in v[i:i + n]:
                x = (x << 7) | b
            return x

        deck = self.decks.get(v[0] + 1)
        if deck is None:
            return
        with self.lock:
            deck.loaded, deck.playing, deck.leader = bool(v[1] & 1), bool(v[1] & 2), bool(v[1] & 4)
            # bit 8 : position decalee de 10 min (elle peut etre negative, avant le debut)
            deck.position = num(2, 4) - (DECALAGE if v[1] & 8 else 0)
            deck.duration = num(6, 4)
            deck.bpm, deck.file_bpm = num(10, 3) / 100, num(13, 3) / 100
            deck.pitch = (num(16, 3) - 100000) / 100
            deck.key, deck.shift = v[19], v[20] - 64
            cue = num(21, 4)
            deck.cue = -1 if cue == 0x0FFFFFFF else cue
            deck.phase = num(25, 3)
            if len(v) > 28:
                deck.plage = max(0, min(3, v[28]))
            disque = (num(29, 3) - 1000000) / 1000 if v[1] & 16 and len(v) >= 32 else None
            deck.cale = bool(v[1] & 32)
            suite = 32 if v[1] & 16 else 29
            deck.chanson = num(suite, 4) if v[1] & 64 and len(v) >= suite + 4 else 0
            deck.observe(time.monotonic(), disque)
        if time.time() - self.last_state > 2:
            log.info("etat des decks recu de Mixxx")
            # Mixxx (re)demarre : on renvoie tout aux ecrans 0,5 s, 3 s et 8 s plus tard,
            # au cas ou les ecrans du DDJ n'etaient pas encore prets a ce moment-la.
            # Le lanceur connecte le DDJ (mode rekordbox) APRES l'ouverture de nos ecrans :
            # on rouvre alors la connexion HID des ecrans (sinon ils restaient parfois noirs).
            # Si le DDJ s'etait mis en veille (ex. pendant une longue attente), ses ecrans ne
            # se reveillent pas toujours au premier envoi : on rouvre la connexion une 2e fois
            # a 15 s et on renvoie tout jusqu'a 30 s.
            t = time.time()
            self.renvois = [t + 0.5, t + 3, t + 8, t + 15, t + 30]
            self.reouvertures = [t + 0.5, t + 15]
        self.last_state = time.time()

    @staticmethod
    def mtime_sections(location):
        try:
            return os.stat(fichier_sections(location)).st_mtime
        except OSError:
            return 0

    def verifier_sections(self):
        """Sections editees (ou analysees) pendant que la piste est chargee : on recolore."""
        with self.lock:
            vues = list(self.sections_vues.items())
        for n, (path, mtime) in vues:
            d = self.decks.get(n)
            if d is None or not d.loaded:
                continue
            nouveau = self.mtime_sections(path)
            if nouveau != mtime:
                with self.lock:
                    self.sections_vues[n] = (path, nouveau)
                self.jobs.put((n, d.track, path))
                log.info("deck %d : sections modifiees, waveform recoloree", n)

    def chercher_piste(self, deck):
        try:
            db = sqlite3.connect("file:%s?mode=ro" % MIXXX_DB.replace("\\", "/"), uri=True, timeout=2)
            if deck.chanson:
                # (24 dec.) Mixxx dit exactement quelle chanson joue. La duree est comparee
                # largement : pendant un chargement, le numero peut etre celui d'avant.
                exacte = db.execute(
                    "SELECT t.location, l.bpm, l.coverart_location, l.duration * 1000 FROM library l "
                    "JOIN track_locations t ON l.location = t.id WHERE l.id = ?", (deck.chanson,)).fetchone()
                if exacte and abs((exacte[3] or 0) - deck.duration) < 1000:
                    db.close()
                    return exacte[:3]
                log.info("deck %d : chanson %d pas encore confirmee, recherche par duree", deck.number, deck.chanson)
            rows = db.execute(
                "SELECT t.location, l.bpm, l.coverart_location, abs(l.duration * 1000 - ?) FROM library l "
                "JOIN track_locations t ON l.location = t.id "
                "WHERE l.mixxx_deleted = 0 AND abs(l.duration * 1000 - ?) < 30",
                (deck.duration, deck.duration)).fetchall()
            db.close()
        except sqlite3.Error as e:
            log.warning("bibliotheque Mixxx illisible : %s", e)
            return None
        if not rows:
            return None
        def ecart_bpm(bpm):
            if not bpm or deck.file_bpm <= 0:
                return 50
            return min(abs(bpm * k - deck.file_bpm) for k in (0.5, 1, 2))
        # d'abord la duree la plus proche, puis le BPM (en tolerant double / moitie)
        rows.sort(key=lambda r: (round(r[3]), ecart_bpm(r[1])))
        return rows[0][:3]

    @staticmethod
    def jpeg80(image):
        image = image.convert("RGB")
        w, h = image.size
        c = min(w, h)
        image = image.crop(((w - c) // 2, (h - c) // 2, (w + c) // 2, (h + c) // 2)).resize((80, 80), Image.LANCZOS)
        for q in range(85, 15, -5):
            buf = io.BytesIO()
            image.save(buf, "JPEG", quality=q, subsampling=2, progressive=False)
            if len(buf.getvalue()) <= MAX_JPEG:
                return buf.getvalue()
        return None

    def pochette(self, piste):
        if piste is None:
            return None
        path, _, cover_loc = piste
        if path in self.covers:
            return self.covers[path]
        image = None
        try:
            import mutagen
            f = mutagen.File(path)
            data = None
            if f is not None and f.tags is not None:
                if hasattr(f.tags, "getall"):
                    pics = f.tags.getall("APIC")
                    data = pics[0].data if pics else None
                elif "covr" in f.tags:
                    data = bytes(f.tags["covr"][0])
            if data is None and hasattr(f, "pictures") and f.pictures:
                data = f.pictures[0].data
            if data:
                image = Image.open(io.BytesIO(data))
        except Exception as e:
            log.debug("pas de pochette dans %s : %s", path, e)
        if image is None:
            dossier = os.path.dirname(path)
            for nom in ([cover_loc] if cover_loc else []) + ["cover.jpg", "folder.jpg", "front.jpg", "cover.png"]:
                p = os.path.join(dossier, nom)
                if nom and os.path.isfile(p):
                    try:
                        image = Image.open(p)
                        break
                    except Exception:
                        pass
        jpeg = self.jpeg80(image) if image is not None else None
        self.covers[path] = jpeg
        return jpeg

    def etiquette(self, numero):
        cote = "A" if numero in (1, 3) else "B"
        if cote not in self.labels:
            img = Image.new("RGB", (80, 80), (20, 20, 28))
            d = ImageDraw.Draw(img)
            d.ellipse((8, 8, 72, 72), outline=(0, 170, 255), width=3)
            d.text((34, 20), cote, fill=(255, 255, 255))
            self.labels[cote] = self.jpeg80(img)
        return self.labels[cote]

    def grille(self, deck):
        if deck.file_bpm <= 0:
            return (0).to_bytes(2, "little")
        beat = 60000 / deck.file_bpm
        t, n, out = deck.phase, 0, bytearray()
        duree = deck.structure.duree if deck.structure else deck.duration
        while t < duree and n < 4000:
            out += bytes([n % 4 + 1]) + int(t).to_bytes(3, "little")
            t += beat
            n += 1
        return n.to_bytes(2, "little") + bytes(out)

    def worker(self):
        while True:
            numero, cle, path = self.jobs.get()
            try:
                data = waveform_cache(path)
                # cle = (duree de la piste en ms, numero de la chanson), voir Deck.cle_piste
                duree = cle[0] if isinstance(cle, tuple) else 0
                data = avec_sections(data, lire_sections(path), duree)
                structure = lire_structure(path, duree)
                if structure:
                    data = structure.waveform(data)
                d = self.decks.get(numero)
                if d is not None and d.track == cle:
                    if bool(d.structure) != bool(structure):
                        log.info("deck %d : version restructuree %s", numero, "active" if structure else "desactivee")
                    d.structure = structure
                    d.cues_changes = True
            except Exception as e:
                log.warning("waveform de %s impossible : %s", path, e)
                continue
            if data:
                with self.lock:
                    self.waves[numero] = (cle, data)
                    self.sections_vues[numero] = (path, self.mtime_sections(path))

    def envoyer_piste(self, deck):
        n = deck.number
        if deck.structure:
            log.info("deck %d : version restructuree remise a zero (envoi de la piste)", n)
        deck.structure = None    # recalculee avec la waveform (voir worker)
        with self.lock:
            self.ondes.pop(n, None)
        if not deck.loaded:
            self.ecrire(chunked(n, 0x30, bytes(116)))
            self.ecrire(chunked(n, 0x2F, bytes(58)))
            self.ecrire(chunked(n, 0x2B, bytes(58)))
            return
        longueur = time_field(deck.duration)
        piste = self.chercher_piste(deck)
        jpeg = self.pochette(piste) or self.etiquette(n)
        self.ecrire(chunked(n, 0x30, liste_cues(deck.duration, deck.hotcues)))
        self.ecrire(chunked(n, 0x2D, longueur + CUE_SLOTS))
        self.ecrire(chunked(n, 0x2F, self.grille(deck)))
        self.ecrire(chunked(n, 0x2C, bytes(73 * 58)))
        if piste:
            self.jobs.put((n, deck.track, piste[0]))
        self.ecrire(chunked(n, 0x2B, len(jpeg).to_bytes(2, "little") + jpeg))
        log.info("deck %d : %s", n, piste[0] if piste else "piste introuvable dans la bibliotheque")

    def ouvrir_port(self):
        entree = rtmidi.MidiIn()
        entree.ignore_types(sysex=False, timing=True, active_sense=True)
        for i, nom in enumerate(entree.get_ports()):
            if PORT.lower() in nom.lower():
                entree.open_port(i)
                entree.set_callback(self.sur_mixxx)
                log.info("port loopMIDI ouvert : %s", nom)
                return entree
        return None

    def run(self):
        entree = None
        while entree is None:
            entree = self.ouvrir_port()
            if entree is None:
                log.warning("port loopMIDI '%s' introuvable ; cree-le dans loopMIDI", PORT)
                time.sleep(5)
        tick, prochain = 0, time.monotonic()
        debut = reouvert = time.time()
        while True:
            # Protection : si Mixxx n'envoie plus rien depuis 8 s (port loopMIDI coince au
            # demarrage), on referme et rouvre le port ; les ecrans sont alors renvoyes.
            maintenant = time.time()
            if maintenant - max(self.last_state, debut) > 8 and maintenant - reouvert > 8:
                reouvert = maintenant
                log.warning("aucun etat de Mixxx depuis 8 s : reouverture du port loopMIDI")
                try:
                    if entree is not None:
                        entree.close_port()
                except Exception:
                    pass
                nouveau = self.ouvrir_port()
                if nouveau is not None:
                    entree = nouveau
            if self.renvois and time.time() >= self.renvois[0]:
                self.renvois.pop(0)
                if self.reouvertures and time.time() >= self.reouvertures[0] and self.dev is not None:
                    self.reouvertures.pop(0)
                    try:
                        self.dev.close()
                    except Exception:
                        pass
                    self.dev = None
                    log.info("connexion HID des ecrans rouverte (DDJ connecte)")
                with self.lock:
                    for d in self.decks.values():
                        d.track = "force"
                        d.cues_changes = True
                log.info("renvoi complet aux ecrans (demarrage de Mixxx)")
            if self.dev is None:
                if not self.connecter():
                    time.sleep(2)
                    continue
            try:
                if time.time() - self.last_state > 2:
                    with self.lock:
                        for d in self.decks.values():
                            d.loaded = False
                tick += 1
                with self.lock:
                    decks = list(self.decks.values())
                    mono = time.monotonic()
                    # a l'arret : on envoie aussi tout de suite quand le tempo / BPM bouge (pitch
                    # fader), sinon l'affichage du tempo sur le jog avancait par saccades (100 ms)
                    frames = []
                    for d in decks:
                        tempo = (round(d.pitch, 2), round(d.bpm, 2))
                        bouge = tempo != getattr(d, "tempo_envoye", None)
                        if d.playing or d.disque is not None or abs(getattr(d, "vit", 0.0)) > 1 or bouge or tick % IDLE_EVERY == 0:
                            d.tempo_envoye = tempo
                            frames.append(d.status(mono))
                    # une piste = sa duree et son numero ; l'analyse du BPM ne doit pas la faire "changer"
                    changes = [d for d in decks if d.track != d.cle_piste()
                               or (d.loaded and d.file_bpm > 0 and not d.grille_envoyee)]
                    for d in changes:
                        d.grille_envoyee = d.loaded and d.file_bpm > 0
                        d.track = d.cle_piste()
                for d in changes:
                    self.envoyer_piste(d)
                if tick % 100 == 0:
                    self.verifier_sections()
                with self.lock:
                    prets = [(n, data) for n, (cle, data) in self.waves.items() if self.decks[n].track == cle]
                    self.waves.clear()
                    for n, data in prets:
                        self.ondes[n] = data
                        self.decks[n].cues_changes = True
                    a_redessiner = []
                    for d in decks:
                        if d.cues_changes and d.loaded:
                            d.cues_changes = False
                            st = d.structure
                            cues = tuple((num, int(st.vers_virtuel(ms)), rgb) for num, ms, rgb in d.hotcues) if st else d.hotcues
                            a_redessiner.append((d.number, liste_cues(st.duree if st else d.duration, cues)))
                for n, data in prets:
                    self.ecrire(chunked(n, 0x2C, data))
                    log.info("deck %d : waveform envoyee", n)
                for n, data in a_redessiner:
                    self.ecrire(chunked(n, 0x30, data))
                    log.info("deck %d : %d hot cue(s) envoyee(s) a l'ecran", n, len(self.decks[n].hotcues))
                if tick % 100 == 0 and self.essai is None and os.path.exists(ESSAI_FICHIER):
                    os.remove(ESSAI_FICHIER)
                    self.essai = mono
                    log.info("essai des voyants : debut")
                if self.essai is not None:
                    essais = [trame_essai(f, f[0] >> 4, mono - self.essai) for f in frames]
                    if None in essais:
                        self.essai = None
                        log.info("essai des voyants : fin")
                    else:
                        frames = essais
                for f in frames:
                    self.ecrire([f])
                prochain += TICK
                attente = prochain - time.monotonic()
                if attente > 0:
                    time.sleep(attente)
                else:
                    prochain = time.monotonic()
            except (OSError, ValueError, IOError) as e:
                log.warning("connexion HID perdue : %s", e)
                try:
                    self.dev.close()
                except Exception:
                    pass
                self.dev = None
                time.sleep(2)
                prochain = time.monotonic()


def garder_anciens_journaux(chemin, combien=5):
    # ecrans.log -> ecrans.log.1 -> ... : on garde les 5 derniers lancements
    for i in range(combien - 1, 0, -1):
        a, b = "%s.%d" % (chemin, i), "%s.%d" % (chemin, i + 1)
        if os.path.exists(a):
            try:
                os.replace(a, b)
            except OSError:
                pass
    if os.path.exists(chemin):
        try:
            os.replace(chemin, chemin + ".1")
        except OSError:
            pass


if __name__ == "__main__":
    garder_anciens_journaux(os.path.join(ICI, "ecrans.log"))
    logging.basicConfig(level=logging.INFO, format="%(asctime)s %(message)s",
                        handlers=([logging.StreamHandler()] if sys.stderr else []) +
                                 [logging.FileHandler(os.path.join(ICI, "ecrans.log"), mode="w", encoding="utf-8")])
    Ecrans().run()
