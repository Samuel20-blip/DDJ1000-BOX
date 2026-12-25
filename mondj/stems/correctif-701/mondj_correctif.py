"""Correctif de la version 701 (25 dec.) : le moteur des stems restait bloque au demarrage sous Windows.
Une lecture en attente sur l'entree bloque le chargement de numpy et torch. On remplace sys.stdin par une
lecture qui n'attend jamais, seulement pour mondj_stems.py. Inutile (et sans effet) dans les versions suivantes :
ces deux fichiers mondj_correctif peuvent alors etre supprimes."""
import os
import sys


def _lignes():
    import ctypes
    import msvcrt
    import time
    from ctypes import wintypes
    peek = ctypes.WinDLL("kernel32", use_last_error=True).PeekNamedPipe
    peek.argtypes = [wintypes.HANDLE, wintypes.LPVOID, wintypes.DWORD, wintypes.LPDWORD, wintypes.LPDWORD, wintypes.LPDWORD]
    peek.restype = wintypes.BOOL
    entree = wintypes.HANDLE(msvcrt.get_osfhandle(0))
    reste = b""
    while True:
        pret = wintypes.DWORD(0)
        if not peek(entree, None, 0, None, ctypes.byref(pret), None):
            return
        if not pret.value:
            time.sleep(0.05)
            continue
        reste += os.read(0, pret.value)
        *completes, reste = reste.split(b"\n")
        for ligne in completes:
            yield ligne.decode("utf-8", "replace")


class _Entree:
    def __iter__(self):
        return _lignes()


if os.name == "nt" and any(a.replace("\\", "/").endswith("/mondj_stems.py") for a in getattr(sys, "orig_argv", [])):
    sys.stdin = _Entree()
