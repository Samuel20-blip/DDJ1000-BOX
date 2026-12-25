"""DDJ-1000BOX : moteur de separation des stems, garde ouvert par le logiciel.

Une ligne JSON par message.
Recu   : {"id": 1, "entree": chemin, "sortie": chemin, "rate": 44100}   {"annule": 1}
Envoye : {"pret": true, "carte": "NVIDIA ..."}   {"id": 1, "pct": 40}   {"id": 1, "ok": true}   {"id": 1, "erreur": "..."}
entree : float32 stereo entrelace.   sortie : int16, 6 canaux (drums, bass, vocals) a -6 dB, meme longueur.
Se ferme tout seul quand le logiciel ferme (fin de l'entree).
"""
import json
import os
import queue
import sys
import threading
import time

# (25 dec.) la separation passe apres le son et l'affichage : peu de fils, et aucun qui tourne a vide
os.environ.setdefault("OMP_NUM_THREADS", "2")
os.environ.setdefault("MKL_NUM_THREADS", "2")
os.environ.setdefault("KMP_BLOCKTIME", "0")
TRAVAIL_MAX = 0.012  # secondes de calcul d'affilee sur la carte graphique
PAUSE = 0.003        # puis on la laisse a l'affichage

SORTIE = sys.stdout
sys.stdout = sys.stderr  # rien d'autre que nos messages ne doit passer dans la sortie


def dire(**m):
    SORTIE.write(json.dumps(m) + "\n")
    SORTIE.flush()


class Annule(BaseException):
    pass


travaux = queue.Queue()
annules = set()


def derriere_l_affichage():
    """Windows : priorite la plus basse, processeur et carte graphique. Sans effet ailleurs."""
    if os.name != "nt":
        return
    import ctypes
    try:
        noyau = ctypes.WinDLL("kernel32")
        noyau.GetCurrentProcess.restype = ctypes.c_void_p
        moi = ctypes.c_void_p(noyau.GetCurrentProcess())
        noyau.SetPriorityClass(moi, 0x40)  # IDLE_PRIORITY_CLASS
        r = ctypes.WinDLL("gdi32").D3DKMTSetProcessSchedulingPriorityClass(moi, 0)  # carte graphique : IDLE
        print("priorite de la carte graphique : %s" % ("basse" if r == 0 else hex(r & 0xFFFFFFFF)), flush=True)
    except (OSError, AttributeError) as e:
        print("priorite :", e, flush=True)


def respirer(modele, torch):
    """Une courte pause apres chaque petite tranche de calcul. Ne change rien au resultat."""
    carte = torch.cuda.is_available()
    dernier = [time.perf_counter()]

    def crochet(_module, _entree, _sortie):
        if carte:
            fini = torch.cuda.Event(blocking=True)  # attend sans occuper le processeur
            fini.record()
            fini.synchronize()
        if time.perf_counter() - dernier[0] >= TRAVAIL_MAX:
            time.sleep(PAUSE)
            dernier[0] = time.perf_counter()

    n = torch.nn
    for module in modele.modules():
        if isinstance(module, (n.Conv1d, n.Conv2d, n.ConvTranspose1d, n.ConvTranspose2d, n.Linear)):
            module.register_forward_hook(crochet)


def lignes_recues():
    """Messages du logiciel, une ligne a la fois ; se termine quand le logiciel ferme."""
    if os.name != "nt":
        for ligne in sys.stdin:
            yield ligne
        return
    # Windows : une lecture en attente sur l'entree bloque tout le programme des qu'une bibliotheque
    # (numpy, torch) regarde cette entree. On regarde donc s'il y a quelque chose avant de lire.
    import ctypes
    import msvcrt
    from ctypes import wintypes
    peek = ctypes.WinDLL("kernel32", use_last_error=True).PeekNamedPipe
    peek.argtypes = [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD, wintypes.LPDWORD, wintypes.LPDWORD, wintypes.LPDWORD]
    peek.restype = wintypes.BOOL
    entree = wintypes.HANDLE(msvcrt.get_osfhandle(0))
    reste = b""
    while True:
        pret = wintypes.DWORD(0)
        if not peek(entree, None, 0, None, ctypes.byref(pret), None):
            if ctypes.get_last_error() not in (1, 6, 87):
                return  # le logiciel a ferme (tuyau rompu)
            for ligne in sys.stdin:  # l'entree n'est pas un tuyau (essai a la main)
                yield ligne
            return
        if not pret.value:
            time.sleep(0.05)
            continue
        reste += os.read(0, pret.value)
        *completes, reste = reste.split(b"\n")
        for ligne in completes:
            yield ligne.decode("utf-8", "replace")


def ecouter():
    for ligne in lignes_recues():
        try:
            m = json.loads(ligne)
        except ValueError:
            continue
        if "annule" in m:
            annules.add(m["annule"])
        else:
            travaux.put(m)
    os._exit(0)


def main():
    try:
        import numpy as np
        import torch
        from demucs.apply import apply_model
        from demucs.pretrained import get_model
        import julius
    except Exception as e:
        dire(pret=False, erreur="%s: %s" % (type(e).__name__, e))
        return
    essai = os.environ.get("MONDJ_STEMS_ESSAI")  # banc d'essai seulement : modele au hasard, sur le processeur
    appareil = "cuda" if torch.cuda.is_available() else "cpu"
    if appareil == "cpu" and not essai:
        dire(pret=False, erreur="carte")
        return
    try:
        if essai:
            torch.manual_seed(1)
            from demucs.htdemucs import HTDemucs
            modele = HTDemucs(["drums", "bass", "other", "vocals"], channels=8, t_layers=1, segment=7.8, bottom_channels=0)
        else:
            modele = get_model("htdemucs")
        modele.eval()
        torch.set_num_threads(2)
        respirer(modele, torch)
    except Exception as e:
        dire(pret=False, erreur="%s: %s" % (type(e).__name__, e))
        return
    derriere_l_affichage()
    threading.Thread(target=ecouter, daemon=True).start()
    dire(pret=True, carte=torch.cuda.get_device_name(0) if appareil == "cuda" else "CPU")

    while True:
        m = travaux.get()
        ident = m["id"]
        try:
            brut = np.fromfile(m["entree"], dtype=np.float32).reshape(-1, 2)
            frames = brut.shape[0]
            wav = torch.from_numpy(brut.T.copy())
            del brut
            rate = int(m["rate"])
            if rate != 44100:
                wav = julius.resample_frac(wav, rate, 44100)
            total = max(1, wav.shape[-1])

            def suivi(d):
                if ident in annules:
                    raise Annule()
                if d.get("state") == "end":
                    dire(id=ident, pct=min(99, int(100 * d.get("segment_offset", 0) / total)))

            ref = wav.mean(0)
            moyenne, ecart = ref.mean(), ref.std() + 1e-8
            # la chanson reste en memoire vive ; seuls les morceaux de 8 s vont sur la carte
            with torch.no_grad():
                s = apply_model(modele, ((wav - moyenne) / ecart)[None], device=appareil, split=True, overlap=0.25,
                                callback=suivi)[0]
            noms = list(modele.sources)
            s = s[[noms.index(n) for n in ("drums", "bass", "vocals")]] * ecart
            if essai == "copie":  # banc d'essai : la voix est la chanson entiere (la couper doit donner le silence)
                s = torch.zeros_like(s)
                s[2] = wav
            s = s.reshape(6, -1)
            if rate != 44100:
                s = julius.resample_frac(s, 44100, rate)
            sortie = np.zeros((frames, 6), dtype=np.int16)
            n = min(frames, s.shape[-1])
            sortie[:n] = (s[:, :n] * 16384.0).round().clamp(-32768, 32767).t().numpy().astype(np.int16)
            sortie.tofile(m["sortie"])
            del s, wav, sortie
            dire(id=ident, ok=True)
        except Annule:
            dire(id=ident, erreur="annule")
        except Exception as e:
            dire(id=ident, erreur="%s: %s" % (type(e).__name__, e))
            if appareil == "cuda":
                torch.cuda.empty_cache()
        annules.discard(ident)


if __name__ == "__main__":
    main()
