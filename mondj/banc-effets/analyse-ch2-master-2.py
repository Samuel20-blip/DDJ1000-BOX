import numpy as np
from scipy.signal import correlate,stft
sr=44100; x=np.load('/tmp/t/x.npy'); st=[int(s) for s in np.load('/tmp/t/seg.npy')[:,0]]
m=x.mean(1)
# 10e : cherche apres 9e
z=np.flatnonzero(np.abs(m[st[8]+int(11.5*sr):])>1e-3); st.append(st[8]+int(11.5*sr)+z[0]) if len(st)==9 else 0
N=["sec","pitch CH2","pitch MA","pitch CH2b","phaser CH2","phaser MA","phaser CH2b","enigma CH2","enigma MA","enigma CH2b"]
L=int(9.6*sr); S=[x[s:s+L] for s in st]
print([round(s/sr,3) for s in st])
def al(a,b):
    a=a.mean(1);b=b.mean(1); c=correlate(a[:6*sr],b[:6*sr],'full',method='fft'); k=np.argmax(c)-(6*sr-1)
    n=c.max()/np.sqrt((a[:6*sr]**2).sum()*(b[:6*sr]**2).sum()); return k,n
def spec(a):
    f,t,Z=stft(a.T,sr,nperseg=2048,noverlap=1536); return f,t,np.abs(Z)
for g in ([1,2,3],[4,5,6],[7,8,9]):
    for i,j in ((g[0],g[1]),(g[0],g[2]),(g[1],g[2])):
        k,n=al(S[i],S[j]); a=S[i];b=S[j]
        if k>0:a=a[k:]
        elif k<0:b=b[-k:]
        l=min(len(a),len(b));a=a[:l];b=b[:l]
        r=10*np.log10(((a-b)**2).mean()/(a**2).mean())
        f,t,A=spec(a);_,_,B=spec(b)
        ds=20*np.log10((A+1e-4)/(B+1e-4)); w=(A+B)>2e-3
        print(f"{N[i]:12s} vs {N[j]:12s} decal {k:5d} ech corr {n:.4f} residu {r:6.1f} dB  ecart spectral moyen {np.abs(ds[w]).mean():.2f} dB")
bands=[(30,120),(120,300),(300,700),(700,1500),(1500,3500),(3500,8000),(8000,16000)]
print('bandes (dB, contre sec)',bands)
for i in range(10):
    f,t,A=spec(S[i]); f,t,D=spec(S[0]); print(f"{N[i]:12s}",[round(10*np.log10((A[:,(f>=a)&(f<b)]**2).sum()/(D[:,(f>=a)&(f<b)]**2).sum()),1) for a,b in bands],
     'stereo S/M dB',round(10*np.log10(((S[i][:,0]-S[i][:,1])**2).mean()/((S[i].sum(1))**2).mean()),1))
