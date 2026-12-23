import sys,numpy as np
from scipy.io import wavfile
from scipy.signal import stft,correlate,butter,sosfilt
sr,x=wavfile.read(sys.argv[1]); print(sr,x.dtype,x.shape,len(x)/sr)
x=x.astype(np.float64)/ (np.iinfo(x.dtype).max if x.dtype.kind=='i' else 1)
m=x.mean(1)
e=np.sqrt(np.convolve(m**2,np.ones(441)/441,'same'))
on=e>1e-4
# segments : silences > 1,2 s
idx=np.flatnonzero(on); seg=[]; s=idx[0]; p=idx[0]
for i in idx[np.r_[True,np.diff(idx)>sr*1.2]]: pass
br=np.flatnonzero(np.diff(idx)>sr*1.0)
st=np.r_[idx[0],idx[br+1]]; en=np.r_[idx[br],idx[-1]]
noms=["sec","pitch CH2","pitch MA","pitch CH2b","phaser CH2","phaser MA","phaser CH2b","enigma CH2","enigma MA","enigma CH2b"]
for a,b in zip(st,en): print(round(a/sr,3),round((b-a)/sr,2),'rms dB',round(20*np.log10(np.sqrt((x[a:b]**2).mean())),2),'pic',round(abs(x[a:b]).max(),3))
np.save('/tmp/t/seg.npy',np.c_[st,en]); np.save('/tmp/t/x.npy',x)
