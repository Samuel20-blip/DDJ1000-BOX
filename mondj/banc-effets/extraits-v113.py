import subprocess,numpy as np,os
from scipy import signal
sr=44100;bs=60/124;U='/mnt/user-data/uploads/';O='/mnt/user-data/outputs/extraits-effets/v112/';os.makedirs(O,exist_ok=True)
def lire(p,ss,n): return np.frombuffer(subprocess.run(['ffmpeg','-v','error','-ss',str(ss),'-t',str(n),'-i',U+p,'-ac','2','-ar','44100','-f','f32le','-'],capture_output=True).stdout,'<f4').reshape(-1,2).copy()
def cale(p,ss,beats):
    x=lire(p,ss,beats*bs+4);b,a=signal.butter(2,150,fs=sr);e=abs(signal.lfilter(b,a,x.mean(1)));e=np.maximum(0,np.diff(signal.lfilter([.005],[1,-.995],e)))
    n=int(round(bs*sr));best=0;pl=np.zeros(n)
    for k in range(int(beats)): 
        i=int(k*bs*sr);pl+=e[i:i+n]
    pl=np.convolve(np.r_[pl,pl[:300]],np.ones(300)/300,'valid')[:n];d=int(pl.argmax());m=int(beats*bs*sr)
    x=x[d:d+m];return x*(.16/np.sqrt((x**2).mean()))
def spi(x,mode=3,be=1,L=.75,on=7.97,off=99,g=None,exe='sp',ex=()):
    x.astype('<f4').tofile('i.f32');subprocess.run(['./'+exe,'i.f32','o.f32',*map(str,(mode,be,L,on,off,bs)),*map(str,(g or ())),*map(str,ex)],check=True);return np.fromfile('o.f32','<f4').reshape(-1,2).copy()
def fader(x,t0,ms=60):
    n=len(x);t=np.arange(n)/sr;g=np.clip(1-(t-t0*bs)/(ms/1000),0,1);return x*g[:,None]
exec(open('sp.py').read());O=O.replace('v112','v113');os.makedirs(O,exist_ok=True)
P='57fce2a5-Joe_Stone_Ft._Montell_Jordan_-_The_Party_This_Is_How_We_Do_It_Radio_Edit.mp3';Q='cfd7e3a7-Calvin_Harris_f.Rihanna_-_This_Is_What_You_Came_For.mp3'
T=36;x=cale(P,54,T);y=fader(x,9)
V=[('B',(.8,1.2),0,1),('D',(.8,1.2),.4,1),('E',(.8,1.2),.65,1),('F',(.9,1.0),.65,3)]
f=lambda z,g,l,n,**k:spi(z,g=g,ex=(1,1e9,l,n),**k)
for m in(0,1,2,5,6,7,8,9,10,11,12,13,14): assert np.array_equal(spi(y,mode=m,exe='spa'),spi(y,mode=m)),m
a=f(x,(0,1),0,1);b=f(x,(0,1),.65,1);print('autres effets identiques ; musique sans fader ferme, ecart max %.2e'%abs(a-b).max(), '| pic',abs(a).max())
def duree(z,db):
    e=[10*np.log10((z[int(t*bs*sr):int((t+2)*bs*sr)]**2).mean()+1e-12) for t in range(9,T-2)]
    return next((i for i,v in enumerate(e) if v<e[0]-db),'>%d'%len(e))
for L in(.5,.75,1): print('LEVEL',L,[(n,'-20 dB en',duree(f(y,g,l,k,L=L),20),'temps') for n,g,l,k in V])
print('BEAT 1/2 et 2 :',[[(n,duree(f(y,g,l,k,be=b),20)) for n,g,l,k in V] for b in(.5,2)])
yo=x*1;r=f(yo,(.8,1.2),.65,1,off=9.1);print('OFF au lieu du fader : pic',abs(r).max())
for s2,fo in((0,'1 SPIRAL plus longue seule - B puis D puis E puis F'),(1,'2 SPIRAL plus longue par-dessus une chanson - B puis D puis E puis F')):
    out=[];t=0
    for n,g,l,k in V:
        z=f(y,g,l,k)
        if s2: q=cale(Q,75,T)[:len(z)]*.75;z=z[:len(q)]*.85+q
        z=z[int(4*bs*sr):];e=int(.3*sr);z[:e]*=np.linspace(0,1,e)[:,None];z[-3*e:]*=np.linspace(1,0,3*e)[:,None]
        print(fo[0],n,'%d:%02d'%divmod(int(t),60),'pic %.2f'%abs(z).max());out+=[z,np.zeros((int(1.2*sr),2))];t+=len(z)/sr+1.2
    X=np.concatenate(out);X*=.95/max(.95,abs(X).max());X.astype('<f4').tofile('x.f32')
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','x.f32','-b:a','256k',O+fo+'.mp3'],check=True)
