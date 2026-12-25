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
exec(open('sp.py').read())
P='57fce2a5-Joe_Stone_Ft._Montell_Jordan_-_The_Party_This_Is_How_We_Do_It_Radio_Edit.mp3';Q='cfd7e3a7-Calvin_Harris_f.Rihanna_-_This_Is_What_You_Came_For.mp3';R='0b794244-20_Fingers_-_Lick_It_-_Kevin_D_Remix_Dirty.mp3'
# 1) rien d'autre ne change
x=cale(P,54,24);y=fader(x,9)
for m in(0,1,2,5,6,7,8,9,10,11,12,13,14):
    a=spi(y,mode=m,exe='spa');b=spi(y,mode=m);assert np.array_equal(a,b),m
a=spi(y,exe='spa');b=spi(y);d=abs(a-b).max(1);w=np.nonzero(d>0)[0]/sr/bs;print('autres effets identiques ; SPIRAL differe de %.3f a %.3f temps'%(w[0],w[-1]))
a=spi(y,exe='spa',ex=(0,0,4,11.5));b=spi(y,g=(.8,1.2),ex=(4,11.5));w=np.nonzero(abs(a-b).max(1)>0)[0]/sr/bs;print('BEAT change en route : differe de %.2f a %.2f'%(w[0],w[-1]))
V=[('actuel',(0,1)),('A',(.45,1.5)),('B',(.8,1.2)),('C',(1.15,1.0))]
at=lambda z:(lambda h:20*np.log10(np.sqrt((h**2).mean())))
def mes(z,t): 
    i=int((t)*bs*sr);s=z[i-200:i+int(.05*sr)].mean(1);return 20*np.log10(np.sqrt((s**2).mean())+1e-9)
for f,s2,fo in((None,None,'1 SPIRAL seule - actuel puis A puis B puis C'),(P,54,'2 SPIRAL par-dessus une chanson - actuel puis A puis B puis C')):
    # sort : R (Lick It) ou P ; reste : Q
    out=[]
    for nom,g in V:
        src=P;x=cale(src,54,24);z=spi(fader(x,9),g=g)
        n=len(z)
        if f: 
            q=cale(Q,75,24)[:n]*.75;q[:len(q)]*=1;z=z[:len(q)]*.85+q
        print(fo[0],nom,'attaque 1re repetition %.1f dB, 2e %.1f, 3e %.1f | pic %.2f'%(mes(z,9),mes(z,10),mes(z,11),abs(z).max()))
        e=int(.3*sr);z[:e]*=np.linspace(0,1,e)[:,None];z[-2*e:]*=np.linspace(1,0,2*e)[:,None];out+=[z,np.zeros((int(1.2*sr),2))]
    X=np.concatenate(out);X*=.95/max(.95,abs(X).max());X.astype('<f4').tofile('x.f32')
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','x.f32','-b:a','256k',O+fo+'.mp3'],check=True);t=0
    for k,(nom,_) in enumerate(V): print('   ',nom,'%d:%02d'%divmod(int(t),60));t+=(len(out[2*k])+len(out[2*k+1]))/sr
