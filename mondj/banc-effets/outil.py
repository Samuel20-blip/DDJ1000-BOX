import numpy as np, wave, sys
SR=44100
D="/mnt/user-data/uploads/Desktop/Mon logiciel DJ/Effets - enregistrements/"
def lire(p):
    w=wave.open(D+p); return np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,2).astype(np.float32)/32768
def start(x):
    m=np.abs(x).mean(1); return int(np.argmax(m>0.01))
def cale(x): return x[start(x):]
def env(x,step=1.0):
    return [20*np.log10(np.sqrt((x[int(i*step*SR):int((i+1)*step*SR)]**2).mean())+1e-9) for i in range(int(len(x)/SR/step))]
def diff(a,b,step=1.0):
    L=min(len(a),len(b)); st=int(step*SR); out=[]
    for i in range(0,L-st,st):
        eb=np.sqrt((b[i:i+st]**2).mean())+1e-9; d=a[i:i+st].mean(1)-b[i:i+st].mean(1); ed=np.sqrt((d**2).mean())+1e-9
        out.append(20*np.log10(ed/max(eb,1e-4)))
    return out
