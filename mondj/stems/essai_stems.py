"""Essai d'ecoute des stems (25 dec.) : separe les chansons glissees sur « ESSAI STEMS - glisse tes chansons ici.bat »
et ecrit des MP3 a ecouter dans « Essai stems ». Ne touche ni aux originaux, ni au logiciel DJ.
"""
import subprocess, sys, time
from pathlib import Path

import torch
import preparer_stems as ps
from demucs.pretrained import get_model

RACINE = Path(__file__).resolve().parent.parent
SORTIE = RACINE / 'Essai stems'
RESULTAT = SORTIE / 'resultat.txt'


def dire(texte):
    print(texte, flush=True)
    with open(RESULTAT, 'a', encoding='utf-8') as f:
        f.write(time.strftime('%Y-%m-%d %H:%M:%S ') + texte + '\n')


def ecrire_mp3(wav, chemin, gain):
    donnees = (wav * gain).clamp(-1, 1).t().contiguous().numpy().tobytes()
    subprocess.run([ps.FFMPEG, '-v', 'error', '-y', '-f', 'f32le', '-ar', str(ps.SR), '-ac', '2', '-i', '-',
                    '-b:a', '320k', str(chemin)], input=donnees, check=True)


def chrono(modele, morceau, appareil):
    if appareil == 'cuda':
        torch.cuda.synchronize()
    t = time.perf_counter()
    r = ps.separer(modele, morceau, appareil)
    return r, time.perf_counter() - t


def chansons(entrees):
    for e in entrees:
        p = Path(e.strip('"'))
        if p.is_dir():
            yield from (f for f in sorted(p.iterdir()) if f.suffix.lower() in ps.EXTS)
        elif p.suffix.lower() in ps.EXTS:
            yield p
        else:
            print('Pas une chanson, saute :', p.name)


def main():
    SORTIE.mkdir(exist_ok=True)
    liste = list(chansons(sys.argv[1:]))
    if not liste:
        sys.exit('Glisse une ou plusieurs chansons sur le fichier ESSAI STEMS.')
    if len(liste) > 10:
        sys.exit('%d chansons : prends-en 10 au maximum pour cet essai.' % len(liste))
    ps.FFMPEG = ps.trouver_ffmpeg()
    appareil = 'cuda' if torch.cuda.is_available() else 'cpu'
    t = time.perf_counter()
    modele = get_model('htdemucs')
    modele.eval()
    dire('--- modele charge en %.1f s, sur %s' % (time.perf_counter() - t,
         torch.cuda.get_device_name(0) if appareil == 'cuda' else 'le processeur (lent)'))
    for n, f in enumerate(liste, 1):
        try:
            print('\n[%d/%d] %s ...' % (n, len(liste), f.name), flush=True)
            t0 = time.perf_counter()
            wav = ps.decoder(f)
            lecture = time.perf_counter() - t0
            duree = wav.shape[1] / ps.SR
            milieu = int(wav.shape[1] * 0.4)
            _, premier = chrono(modele, wav[:, milieu:milieu + int(7.5 * ps.SR)], appareil)
            stems, separation = chrono(modele, wav, appareil)
            drums, bass, autres, voix = stems
            dossier = SORTIE / f.stem.strip(' .')
            dossier.mkdir(exist_ok=True)
            sorties = [('1 Voix seule', voix), ('2 Sans la voix', drums + bass + autres), ('3 Drums', drums),
                       ('4 Bass', bass), ('5 Autres instruments', autres)]
            pic = max(float(s.abs().max()) for _, s in sorties)
            gain = min(1.0, 0.98 / max(pic, 1e-6))      # le meme partout : on compare les vrais volumes
            for nom, s in sorties:
                ecrire_mp3(s, dossier / (nom + '.mp3'), gain)
            memoire = torch.cuda.max_memory_allocated() / 2**30 if appareil == 'cuda' else 0
            dire('%s | duree %d:%02d | separee en %.0f s (%.1f fois plus vite que la musique) | lecture du fichier %.1f s'
                 ' | 7,5 s de musique en %.2f s | memoire de la carte %.1f Go'
                 % (f.name, duree // 60, duree % 60, separation, duree / separation, lecture, premier, memoire))
        except Exception as e:  # une chanson ratee n'arrete pas les autres
            dire('ERREUR %s : %s: %s' % (f.name, type(e).__name__, e))
            if appareil == 'cuda':
                torch.cuda.empty_cache()
    dire('--- fini')


if __name__ == '__main__':
    main()
