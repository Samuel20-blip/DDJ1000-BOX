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
P='57fce2a5-Joe_Stone_Ft._Montell_Jordan_-_The_Party_This_Is_How_We_Do_It_Radio_Edit.mp3'
y=fader(cale(P,54,36),9)
def prof(z,a=6,b=30): return [round(10*np.log10((z[int(t*bs*sr):int((t+1)*bs*sr)]**2).mean()+1e-12)) for t in range(a,b)]
if __name__=='__main__':
    r=prof(y)[2]
    for n,l in(('B',0),('D',.4),('E',.65)): print(n,[v-r for v in prof(spi(y,g=(.8,1.2),ex=(1,1e9,l,1)))])
exec(open('prof.py').read().replace("if __name__=='__main__':","if 0:"));O=O.replace('v112','v114');os.makedirs(O,exist_ok=True)
Q='cfd7e3a7-Calvin_Harris_f.Rihanna_-_This_Is_What_You_Came_For.mp3';S='0b794244-20_Fingers_-_Lick_It_-_Kevin_D_Remix_Dirty.mp3'
x=cale(P,54,36);BI=(.8,1.2);V=[('G',(.6,4,6)),('H',(.8,4,6)),('I',(.8,6,4))]
sB=lambda z,**k:spi(z,g=BI,ex=(1,1e9,0,1,0,0,1e9),**k)
import re
def f(z,v,be=1,**k): return spi(z,g=BI,be=be,ex=(be,1e9,.8,1)+v,**k)
for m in(0,1,2,5,6,7,8,9,10,11,12,13,14): assert np.array_equal(spi(y,mode=m,exe='spa'),spi(y,mode=m)),m
a=spi(x,exe='spa');b=spi(x,g=(0,1),ex=(1,1e9,.8,1,.8,4,6));print('autres effets identiques ; pendant la musique, ecart max %.1e'%abs(a-b).max())
s=cale(S,60,36);a=spi(s,exe='spa');b=spi(s,g=(0,1),ex=(1,1e9,.8,1,.8,4,6));print('   autre chanson, ecart max %.1e'%abs(a-b).max())
r=prof(y)[2]
for nm,src in(('Party',P),('Lick It',S),('Harris',Q)):
    z0=fader(cale(src,54,36),9);r0=prof(z0)[2]
    for n,v in V: print(nm,n,[max(-60,q-r0) for q in prof(f(z0,v),8,22)])
for be in(.5,2,4): print('BEAT',be,[max(-60,q-r) for q in prof(f(fader(cale(P,54,36),8+max(1,be)),(.8,4,6),be=be),8,32)])
zz=y.copy();i=int(16*bs*sr);zz[i:]=x[i:len(y)];w=f(zz,(.8,4,6));print('fader rouvert au temps 16 :',[q-r for q in prof(w,8,24)],'pic %.2f contre %.2f'%(abs(w[i:]).max(),abs(spi(zz,exe="spa")[i:]).max()))
w=f(x,(.8,4,6),off=9.05);o=w-x[:len(w)];print('OFF :',[max(-60,q-r) for q in prof(o,8,24)])
VV=[('B',None)]+V
for s2,fo in((0,'1 SPIRAL qui tient - B puis G puis H puis I'),(1,'2 SPIRAL qui tient par-dessus une chanson - B puis G puis H puis I')):
    out=[];t=0
    for n,v in VV:
        z=sB(y) if v is None else f(y,v)
        if v is None: print('  B',[max(-60,q-r) for q in prof(z,8,16)])
        if s2: q=cale(Q,75,36)[:len(z)]*.75;z=z[:len(q)]*.85+q
        z=z[int(4*bs*sr):int(26*bs*sr)];e=int(.3*sr);z[:e]*=np.linspace(0,1,e)[:,None];z[-3*e:]*=np.linspace(1,0,3*e)[:,None]
        print(fo[0],n,'%d:%02d'%divmod(int(t),60),'pic %.2f'%abs(z).max());out+=[z,np.zeros((int(1.2*sr),2))];t+=len(z)/sr+1.2
    X=np.concatenate(out);X*=.95/max(.95,abs(X).max());X.astype('<f4').tofile('x.f32')
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','x.f32','-b:a','256k',O+fo+'.mp3'],check=True)
