import numpy as np, wave, sys
SR=44100; BEAT=60/128; BAR=4*BEAT
D="/mnt/user-data/uploads/Desktop/Mon logiciel DJ/Effets - enregistrements/"
def lire(p):
    w=wave.open(p); x=np.frombuffer(w.readframes(w.getnframes()),dtype='<i2').reshape(-1,2).astype(np.float32)/32768; return x
REF=lire("/home/claude/effets/Test effets 128 BPM.wav")
def aligner(x):
    m=x.mean(1); r=REF.mean(1)
    a=np.abs(m[:int(12*SR)]); b=np.abs(r[:int(7.5*SR)]); k=256
    ea=np.convolve(a,np.ones(k)/k,'same')[::32]; eb=np.convolve(b,np.ones(k)/k,'same')[::32]
    c=np.correlate(ea-ea.mean(), eb-eb.mean(), 'valid'); o=int(np.argmax(c))*32
    best=(-1e9,o)
    for d in range(-64,65):
        s=o+d
        if s<0: continue
        seg=m[s:s+int(7.5*SR)]
        if len(seg)<int(7.5*SR): continue
        v=float(np.dot(seg,r[:int(7.5*SR)]))
        if v>best[0]: best=(v,s)
    return x[best[1]:]
def vdj(n): return aligner(lire(D+n))
def nous(n): return lire("/home/claude/fxtest/"+n)
def peaks(sig,t0,t1,n=8,floor=-45,mind=0.03):
    s=np.abs(sig[int(t0*SR):int(t1*SR)]); ref=s.max(); out=[]; taken=[]
    for j in np.argsort(-s)[:40000]:
        if s[j]<ref*10**(floor/20): break
        if any(abs(j-k)<int(mind*SR) for k in taken): continue
        taken.append(j); out.append((j/SR, 20*np.log10(s[j]/ref)))
        if len(out)>=n: break
    return sorted(out)
def fmtp(p): return " ".join(f"{t:.3f}:{d:+.1f}" for t,d in p)
def bands(y,ref,t0,t1):
    a=y[int(t0*SR):int(t1*SR)].mean(1); b=ref[int(t0*SR):int(t1*SR)].mean(1); L=min(len(a),len(b)); a=a[:L]; b=b[:L]
    A=np.abs(np.fft.rfft(a))**2; B=np.abs(np.fft.rfft(b))**2; f=np.fft.rfftfreq(L,1/SR); o=[]
    for lo,hi in [(30,160),(160,640),(640,2500),(2500,10000)]:
        m=(f>=lo)&(f<hi); o.append(10*np.log10(A[m].sum()/max(1e-12,B[m].sum())))
    return " ".join(f"{v:+.1f}" for v in o)
def env_db(y,t0,dur,step=0.25):
    out=[]
    for i in range(int(dur/step)):
        a=int((t0+i*step)*SR); b=a+int(step*SR); seg=y[a:b].mean(1)
        out.append(10*np.log10((seg**2).mean()+1e-14))
    return np.array(out)
