"""Prepare des fichiers .stem.mp4 (format NI Stems, lu par Mixxx 2.6) avec Demucs.

Usage : python preparer_stems.py <dossier ou fichiers...> [--modele htdemucs]
Les fichiers sont ecrits dans un sous-dossier "Stems" a cote des originaux.
Ordre des stems (standard NI) : Drums, Bass, Other, Vocals.
"""
import argparse, json, os, shutil, struct, subprocess, sys, tempfile, time
from pathlib import Path

import numpy as np
import torch
from demucs.pretrained import get_model
from demucs.apply import apply_model

SR = 44100
EXTS = {'.mp3', '.wav', '.flac', '.m4a', '.aac', '.ogg', '.aiff', '.aif', '.wma', '.opus'}
ICI = Path(__file__).resolve().parent

def trouver_ffmpeg():
    for p in (ICI / 'ffmpeg').rglob('ffmpeg.exe'):
        return str(p)
    p = shutil.which('ffmpeg')
    if p:
        return p
    sys.exit("FFmpeg introuvable : relance 1-Installer.bat")

FFMPEG = None

def decoder(path):
    cmd = [FFMPEG, '-v', 'error', '-i', str(path), '-map', '0:a:0', '-f', 'f32le',
           '-ac', '2', '-ar', str(SR), '-']
    raw = subprocess.run(cmd, capture_output=True, check=True).stdout
    return torch.from_numpy(np.frombuffer(raw, dtype=np.float32).copy()).view(-1, 2).t()

def ecrire_wav(path, wav):
    data = wav.clamp(-1, 1).t().contiguous().numpy().astype(np.float32).tobytes()
    with open(path, 'wb') as f:
        f.write(b'RIFF' + struct.pack('<I', 36 + len(data)) + b'WAVE')
        f.write(b'fmt ' + struct.pack('<IHHIIHH', 16, 3, 2, SR, SR * 8, 8, 32))
        f.write(b'data' + struct.pack('<I', len(data)))
        f.write(data)

MANIFEST = {
    "mastering_dsp": {
        "compressor": {"enabled": False, "input_gain": 0.5, "output_gain": 0.5, "threshold": 0,
                        "dry_wet": 50, "attack": 0.003, "release": 0.3, "ratio": 3, "hp_cutoff": 300},
        "limiter": {"enabled": False, "threshold": 0, "ceiling": -0.35, "release": 0.05}},
    "stems": [{"name": "Drums", "color": "#009E73"}, {"name": "Bass", "color": "#D55E00"},
              {"name": "Other", "color": "#CC79A7"}, {"name": "Vocals", "color": "#56B4E9"}],
    "version": 1}

def boites(buf, debut, fin):
    i = debut
    while i + 8 <= fin:
        taille, typ = struct.unpack('>I4s', buf[i:i + 8])
        entete = 8
        if taille == 1:
            taille = struct.unpack('>Q', buf[i + 8:i + 16])[0]; entete = 16
        elif taille == 0:
            taille = fin - i
        yield i, taille, typ, entete
        i += taille

CONTENEURS = {b'moov', b'trak', b'mdia', b'minf', b'stbl', b'edts', b'dinf'}

def decaler_offsets(buf, debut, fin, delta):
    """Corrige les offsets absolus (stco/co64) quand moov grossit avant mdat."""
    for o, t, typ, h in boites(buf, debut, fin):
        if typ in CONTENEURS:
            decaler_offsets(buf, o + h, o + t, delta)
        elif typ == b'stco':
            n = struct.unpack('>I', buf[o + 12:o + 16])[0]
            for k in range(n):
                q = o + 16 + 4 * k
                struct.pack_into('>I', buf, q, struct.unpack('>I', buf[q:q + 4])[0] + delta)
        elif typ == b'co64':
            n = struct.unpack('>I', buf[o + 12:o + 16])[0]
            for k in range(n):
                q = o + 16 + 8 * k
                struct.pack_into('>Q', buf, q, struct.unpack('>Q', buf[q:q + 8])[0] + delta)

def ajouter_manifest(path):
    """Ajoute la boite moov/udta/stem (manifeste JSON NI Stems)."""
    buf = bytearray(Path(path).read_bytes())
    payload = json.dumps(MANIFEST).encode()
    ajout = struct.pack('>I4s', 8 + len(payload), b'stem') + payload
    m0, mt, _, mh = next(b for b in boites(buf, 0, len(buf)) if b[2] == b'moov')
    mdat0 = next(b for b in boites(buf, 0, len(buf)) if b[2] == b'mdat')[0]
    if mh != 8:
        raise RuntimeError("moov 64 bits non gere")
    udta = next((b for b in boites(buf, m0 + 8, m0 + mt) if b[2] == b'udta'), None)
    if udta:
        u0, ut, _, _ = udta
        pos = u0 + ut
        struct.pack_into('>I', buf, u0, ut + len(ajout))
    else:
        ajout = struct.pack('>I4s', 8 + len(ajout), b'udta') + ajout
        pos = m0 + mt
    struct.pack_into('>I', buf, m0, mt + len(ajout))
    if m0 < mdat0:
        decaler_offsets(buf, m0 + 8, m0 + mt, len(ajout))
    buf[pos:pos] = ajout
    Path(path).write_bytes(buf)

def separer(model, wav, device):
    ref = wav.mean(0)
    moy, ecart = ref.mean(), ref.std() + 1e-8
    x = ((wav - moy) / ecart)[None].to(device)
    with torch.no_grad():
        sources = apply_model(model, x, device=device, split=True, overlap=0.25, progress=False)[0]
    sources = sources.cpu() * ecart + moy
    noms = model.sources  # htdemucs : drums, bass, other, vocals
    return [sources[noms.index(n)] for n in ('drums', 'bass', 'other', 'vocals')]

def traiter(model, device, src, dest):
    t0 = time.time()
    wav = decoder(src)
    stems = separer(model, wav, device)
    with tempfile.TemporaryDirectory() as tmp:
        fichiers = []
        for i, s in enumerate(stems):
            p = os.path.join(tmp, f's{i}.wav'); ecrire_wav(p, s); fichiers.append(p)
        sortie = os.path.join(tmp, 'out.mp4')
        cmd = [FFMPEG, '-v', 'error', '-y', '-i', str(src)]
        for p in fichiers:
            cmd += ['-i', p]
        cmd += ['-map', '0:a:0'] + sum([['-map', f'{i + 1}:a'] for i in range(4)], [])
        cmd += ['-map_metadata', '0', '-c:a', 'aac', '-b:a', '256k', '-ar', str(SR), '-ac', '2',
                '-disposition:a:0', 'default'] + sum([[f'-disposition:a:{i + 1}', '0'] for i in range(4)], [])
        cmd += ['-f', 'mp4', sortie]
        subprocess.run(cmd, check=True)
        ajouter_manifest(sortie)
        dest.parent.mkdir(parents=True, exist_ok=True)
        shutil.move(sortie, dest)
    return time.time() - t0

def main():
    global FFMPEG
    ap = argparse.ArgumentParser()
    ap.add_argument('entrees', nargs='+')
    ap.add_argument('--modele', default='htdemucs')
    a = ap.parse_args()
    FFMPEG = trouver_ffmpeg()
    fichiers = []
    for e in a.entrees:
        p = Path(e.strip('"'))
        if p.is_dir():
            fichiers += [f for f in sorted(p.rglob('*')) if f.suffix.lower() in EXTS
                         and 'Stems' not in f.parts and not f.name.lower().endswith('.stem.mp4')]
        elif p.suffix.lower() in EXTS:
            fichiers.append(p)
    if not fichiers:
        sys.exit("Aucun fichier audio trouve.")
    device = 'cuda' if torch.cuda.is_available() else 'cpu'
    print(f"Modele {a.modele} sur {'carte graphique ' + torch.cuda.get_device_name(0) if device == 'cuda' else 'processeur (lent)'}")
    model = get_model(a.modele); model.eval()
    ok = deja = err = 0
    for n, f in enumerate(fichiers, 1):
        dest = f.parent / 'Stems' / (f.stem + '.stem.mp4')
        if dest.exists():
            deja += 1; print(f"[{n}/{len(fichiers)}] deja fait : {f.name}"); continue
        print(f"[{n}/{len(fichiers)}] {f.name} ...", end=' ', flush=True)
        try:
            print(f"OK ({traiter(model, device, f, dest):.0f} s)"); ok += 1
        except Exception as ex:
            print(f"ERREUR : {ex}"); err += 1
    print(f"\nTermine : {ok} crees, {deja} deja faits, {err} erreurs.")

if __name__ == '__main__':
    main()
