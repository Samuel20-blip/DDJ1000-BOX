from outil import *
import numpy as np
REF=None
def charge(n): return cale(lire(n))
def rms(x): return 20*np.log10(np.sqrt((x**2).mean())+1e-12)
def bandes(x):
    y=x.mean(1); F=np.abs(np.fft.rfft(y))**2; f=np.fft.rfftfreq(len(y),1/SR); o=[]
    for lo,hi in [(30,160),(160,640),(640,2500),(2500,10000),(10000,18000)]:
        m=(f>=lo)&(f<hi); o.append(10*np.log10(F[m].sum()+1e-12))
    return np.array(o)
def queue(x,t0):
    # niveau 0,5 s / 1 s / 2 s apres un arret de la musique (t0)
    return [rms(x[int((t0+a)*SR):int((t0+a+0.25)*SR)]) for a in (0.25,0.75,1.5,3.0)]
v0=charge('vdj-00-sans-effet.wav'); m0=charge('mx-00-sans-effet.wav')
# gain moyen de chaque logiciel sur le drop sans effet
gv=rms(v0[int(30*SR):int(50*SR)]); gm=rms(m0[int(30*SR):int(50*SR)])
print(f"niveau sans effet (drop) : VDJ {gv:.1f} dB, nous {gm:.1f} dB")
paires=[('01-low-cut-echo','01-low-cut-echo'),('01b-low-cut-echo-100','01b-low-cut-echo-100'),('02-echo','02-echo'),('02b-echo-100','02b-echo-100'),
 ('03-mt-delay','03-mt-delay'),('03b-mt-delay-100','03b-mt-delay-100'),('04-spiral','04-spiral'),('04b-spiral-100','04b-spiral-100'),
 ('05-reverb','05-reverb'),('06-trans','06-trans'),('07-enigma-jet','07-enigma-jet'),('08-flanger','08-flanger'),('09-phaser','09-phaser'),
 ('10-pitch','10-pitch'),('11-slip-roll','11-slip-roll'),('12-roll','12-roll')]
for a,b in paires:
    v=charge(f'vdj-{a}.wav'); m=charge(f'mx-{b}.wav')
    dv=rms(v[int(30*SR):int(50*SR)])-gv; dm=rms(m[int(30*SR):int(50*SR)])-gm
    bv=bandes(v[int(30*SR):int(50*SR)])-bandes(v0[int(30*SR):int(50*SR)]); bm=bandes(m[int(30*SR):int(50*SR)])-bandes(m0[int(30*SR):int(50*SR)])
    qv=np.array(queue(v,7.5))-gv; qm=np.array(queue(m,7.5))-gm
    print(f"{a:22s} volume VDJ {dv:+5.1f} nous {dm:+5.1f} | bandes VDJ {' '.join(f'{x:+4.0f}' for x in bv)} | nous {' '.join(f'{x:+4.0f}' for x in bm)} | queue VDJ {' '.join(f'{x:4.0f}' for x in qv)} nous {' '.join(f'{x:4.0f}' for x in qm)}")
