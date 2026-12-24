"""Connexion facon rekordbox au DDJ-1000, faite AVANT l'ouverture de Mixxx.

Mixxx 2.6 ne transmet pas les SysEx recus a nos scripts : il peut en envoyer
(keepalive), mais ne peut pas lire la reponse du DDJ. Ce petit programme fait
donc l'echange complet, envoie les reglages de depart, puis libere le port MIDI
pour que Mixxx le prenne et continue d'envoyer le keepalive.

Usage :
  pythonw connexion_ddj.py mixxx   -> connexion, puis keepalive jusqu'a ce que Mixxx
                                      soit sur le point d'ouvrir le DDJ (lu dans mixxx.log)
  pythonw connexion_ddj.py [sec]   -> connexion, keepalive [sec] secondes (test)
Ecrit connexion_ddj.log et connexion_ddj.etat (CONNECTE / ECHEC) a cote.

Le DDJ garde la connexion environ 2 s sans keepalive : on libere le port
au moment ou Mixxx demarre son scanner de bibliotheque, environ 1 s avant qu'il
ouvre le DDJ et reprenne le keepalive.
"""
import os
import random
import sys
import time

import rtmidi

ICI = os.path.dirname(os.path.abspath(__file__))
JOURNAL = open(os.path.join(ICI, "connexion_ddj.log"), "w", encoding="utf-8")


def log(t):
    JOURNAL.write(time.strftime("%H:%M:%S ") + t + "\n")
    JOURNAL.flush()


PFX = [0xF0, 0x00, 0x40, 0x05, 0x00, 0x00, 0x02, 0x00, 0x00]
SECRET = 0x680131FB
ID_DDJ = [0x87, 0xA0, 0x8E, 0xEA, 0xC0, 0x90, 0x34, 0x76, 0x0B, 0x90]
VENDEUR = list(b"PioneerDJ")
PRODUIT = list(b"rekordbox")


def fnv1a(octets):
    h = 0x811C9DC5
    for o in octets:
        h = ((h ^ o) * 0x01000193) & 0xFFFFFFFF
    return h


def u32(n):
    return [(n >> 24) & 0xFF, (n >> 16) & 0xFF, (n >> 8) & 0xFF, n & 0xFF]


def etaler(octets):
    out = []
    for o in octets:
        out += [o >> 4, o & 0x0F]
    return out


def regrouper(n):
    return [(n[i] << 4) | n[i + 1] for i in range(0, len(n) - 1, 2)]


def tlv(tag, valeur):
    return [tag, len(valeur) + 2] + list(valeur)


def lire_tlv(b):
    corps = b[len(PFX):-1]
    res = {"etape": corps[0], "args": {}}
    i = 2
    while i < corps[1] and i + 1 < len(corps):
        res["args"][corps[i]] = corps[i + 2:i + corps[i + 1]]
        i += corps[i + 1]
    return res


def trouver(ports, nom="DDJ-1000"):
    for i, p in enumerate(ports):
        if nom in p and "Screens" not in p:
            return i
    return None


ETAT = os.path.join(ICI, "connexion_ddj.etat")
LOG_MIXXX = os.path.join(os.environ.get("LOCALAPPDATA", ""), "Mixxx", "mixxx.log")
REPERES = ("Starting library scanner thread", "TrackCollection - Connecting track source",
           "Scanning USB HID devices")


def ecrire_etat(t):
    with open(ETAT, "w", encoding="utf-8") as f:
        f.write(t)


def prechauffer(envoyer, limite=8.0):
    """(24 dec.) A froid (premier demarrage du jour, nouvelle version), Mixxx met plus de 3 s a
    lire ses fichiers de controleurs AVANT d'ouvrir le DDJ, qui decroche apres 2 s : il remet
    alors ses propres effets par-dessus les notres. On lit ces fichiers ici, connexion gardee,
    pour que Mixxx les trouve deja en memoire (0,5 s)."""
    debut = time.time()
    dk = 0
    n = 0
    dossiers = [os.path.join(os.environ.get("ProgramFiles", r"C:\Program Files"), "Mixxx", "controllers"),
                os.path.join(os.environ.get("LOCALAPPDATA", ""), "Mixxx", "controllers")]
    for d in dossiers:
        try:
            noms = sorted(os.listdir(d))
        except OSError:
            continue
        for nom in noms:
            if time.time() - dk > 0.2:
                envoyer([0x50, 0x01])
                dk = time.time()
            if time.time() - debut > limite:
                log("prechauffage arrete apres %.1f s (%d fichiers)" % (limite, n))
                return
            try:
                with open(os.path.join(d, nom), "rb") as f:
                    f.read()
                n += 1
            except OSError:
                pass
    log("prechauffage : %d fichiers en %.1f s" % (n, time.time() - debut))


def mesurer_trou(libere, limite=15.0):
    """Note combien de temps le DDJ est reste sans nouvelles (il decroche apres 2 s)."""
    while time.time() - libere < limite:
        time.sleep(0.25)
        try:
            with open(LOG_MIXXX, "rb") as f:
                texte = f.read().decode("utf-8", "replace")
        except OSError:
            continue
        for ligne in texte.split("\n"):
            if "faite avant Mixxx" in ligne:
                h, m, sec = ligne[:12].split(":")
                j = time.localtime(libere)
                trou = (int(h) * 3600 + int(m) * 60 + float(sec)
                        - (j.tm_hour * 3600 + j.tm_min * 60 + j.tm_sec + libere % 1)) % 86400
                log("relais pris par Mixxx apres %.2f s %s" % (trou, "(OK)" if trou < 1.8
                    else "(TROP LONG : le DDJ a decroche, fermer et rouvrir le logiciel)"))
                return
    log("relais : pas trouve dans mixxx.log")


def attendre_mixxx(envoyer, depart, limite=25.0):
    """Keepalive jusqu'a ce que le nouveau mixxx.log contienne un repere."""
    pos = 0
    dk = 0
    while time.time() - depart < limite:
        if time.time() - dk > 0.2:
            envoyer([0x50, 0x01])
            dk = time.time()
        try:
            st = os.stat(LOG_MIXXX)
            if st.st_mtime >= depart - 1:
                if st.st_size < pos:
                    pos = 0
                with open(LOG_MIXXX, "rb") as f:
                    f.seek(pos)
                    bloc = f.read()
                    pos += len(bloc)
                texte = bloc.decode("utf-8", "replace")
                for r in REPERES:
                    if r in texte:
                        return r
        except OSError:
            pass
        time.sleep(0.02)
    return None


def main():
    mode_mixxx = len(sys.argv) > 1 and sys.argv[1] == "mixxx"
    maintien = 0.0 if mode_mixxx else (float(sys.argv[1]) if len(sys.argv) > 1 else 0.0)
    try:
        os.remove(ETAT)
    except OSError:
        pass
    mi, mo = rtmidi.MidiIn(), rtmidi.MidiOut()
    mi.ignore_types(sysex=False, timing=True, active_sense=True)
    ii, io = trouver(mi.get_ports()), trouver(mo.get_ports())
    if ii is None or io is None:
        log("DDJ-1000 introuvable dans les ports MIDI : %s" % mi.get_ports())
        if mode_mixxx:
            ecrire_etat("ECHEC")
        return 2
    try:
        mi.open_port(ii)
        mo.open_port(io)
    except Exception as e:
        log("impossible d'ouvrir le port du DDJ (Mixxx est-il deja ouvert ?) : %s" % e)
        if mode_mixxx:
            ecrire_etat("ECHEC")
        return 3

    def envoyer(corps):
        mo.send_message(PFX + list(corps) + [0xF7])

    def message(etape, *args):
        a = []
        for x in args:
            a += x
        envoyer(tlv(etape, a))

    connecte = False
    for essai in range(1, 6):
        seed_a = [random.randrange(256) for _ in range(8)]
        log("bonjour, essai %d" % essai)
        message(0x12, tlv(0x01, VENDEUR), tlv(0x02, PRODUIT), tlv(0x03, etaler(seed_a)))
        etape = 1
        fin = time.time() + 2.0
        dernier_ka = 0
        while time.time() < fin and not connecte:
            if time.time() - dernier_ka > 0.2:
                envoyer([0x50, 0x01])
                dernier_ka = time.time()
            m = mi.get_message()
            if not m:
                time.sleep(0.002)
                continue
            b = m[0]
            if len(b) < len(PFX) + 3 or b[:len(PFX)] != PFX:
                continue
            r = lire_tlv(b)
            if r["etape"] == 0x13 and etape == 1:
                seed_e = regrouper(r["args"].get(0x03, []))
                secret = u32(((seed_e[0] << 24) | (seed_e[1] << 16) | (seed_e[2] << 8) | seed_e[3]) ^ SECRET)
                attendu = u32(fnv1a(seed_a + secret))
                recu = regrouper(r["args"].get(0x04, []))
                if attendu != recu:
                    log("hash inattendu : attendu %s recu %s" % (attendu, recu))
                    break
                etape = 2
                message(0x14, tlv(0x01, VENDEUR), tlv(0x02, PRODUIT),
                        tlv(0x04, etaler(u32(fnv1a(seed_e + secret)))), tlv(0x05, etaler(ID_DDJ)))
                log("etape 0x13 ok, reponse 0x14 envoyee")
            elif r["etape"] == 0x15 and etape == 2:
                connecte = True
                envoyer([0x00, 0x0B, 0x31, 0x00, 0x00, 0x00, 0x00, 0x00])
                envoyer([0x00, 0x0C, 0x00, 0x00, 0x02, 0x0E, 0x0E, 0x00, 0x00, 0x00])
                envoyer([0x00, 0x0A, 0x00, 0x28, 0x00, 0x26, 0x00, 0x08, 0x15, 0x62, 0x14, 0x28, 0x16] + [0] * 36)
                envoyer([0x03, 0x01])
                log("CONNECTE (etape 0x15 recue)")
            elif r["etape"] != 0x11:
                log("recu etape 0x%02x" % r["etape"])
        if connecte:
            break
    if connecte and maintien < 0:          # mode test : combien de temps sans keepalive ?
        def observer(sec):
            n11 = 0
            fin = time.time() + sec
            dk = 0
            while time.time() < fin:
                if time.time() - dk > 0.2:
                    envoyer([0x50, 0x01]); dk = time.time()
                m = mi.get_message()
                if m and m[0][:len(PFX)] == PFX and lire_tlv(m[0])["etape"] == 0x11:
                    n11 += 1
                time.sleep(0.002)
            return n11
        log("connecte, avec keepalive 3 s : %d annonces 0x11" % observer(3))
        for trou in (0.5, 1.0, 1.5, 2.0, 3.0):
            mi.close_port(); mo.close_port()
            time.sleep(trou)
            mi.open_port(ii); mo.open_port(io)
            n = observer(3)
            log("apres %.1f s sans keepalive : %d annonces 0x11 %s" % (trou, n, "(DECONNECTE)" if n else "(toujours connecte)"))
            if n:
                break
    if mode_mixxx:
        if connecte:
            prechauffer(envoyer)
        ecrire_etat("CONNECTE" if connecte else "ECHEC")
        if connecte:
            r = attendre_mixxx(envoyer, time.time())
            if r:                              # Mixxx ouvre le DDJ au plus tot 0,46 s apres le repere
                time.sleep(0.12)
                envoyer([0x50, 0x01])
            log("Mixxx demarre (repere : %s), port libere pour lui" % r if r
                else "Mixxx n'a pas demarre a temps, port libere")
    if connecte and maintien > 0:
        fin = time.time() + maintien
        while time.time() < fin:
            envoyer([0x50, 0x01])
            time.sleep(0.2)
    mi.close_port()
    mo.close_port()
    libere = time.time()
    log("port libere")
    if mode_mixxx and connecte:
        mesurer_trou(libere)
    return 0 if connecte else 1


if __name__ == "__main__":
    try:
        sys.exit(main())
    except Exception as e:
        log("ERREUR : %r" % e)
        sys.exit(4)
