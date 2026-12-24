import os
src=open('/tmp/t/py/mk2.py').read().replace('/v99/','/v103/'); exec(src[:src.index("out('1 SPIRAL")])
J=lambda l,m,b,L,n=16,**k:N(l,m,b,L,on=4,fin=4+n,tot=4+n,**k)
V=('V',)
out('1 ENIGMA JET - je change le temps pendant - avant puis corrige',[J('4>8 avant',6,4,.5,20,x=(8,10.5)+V),J('4>8 corrige',6,4,.5,20,x=(8,10.5)),J('8>2 avant',6,8,.5,x=(2,9.5)+V),J('8>2 corrige',6,8,.5,x=(2,9.5))])
L=[]
for lab,mt in(('actuel',None),('A',-6),('B',-10)):
    pass
def mt(v): os.environ['MT']=str(v)
o0=one
def one(*p,exe='sj'):
    if p and p[0]=='MT': mt(p[1]); p=p[2:]
    return o0(*p,exe=exe)
T=lambda l,v,b=1:(l,(2,b,.5,d,4,12,20)+(() if v is None else ()))
def outmt(nom,ps):
    X=[];t=0;print(nom)
    for lab,v,b in ps:
        if v is not None: mt(v)
        x=o0(2,b,.5,d,4,12,20,exe='sjv' if v is None else 'sj'); w=x-o0(2,b,0,d,4,12,20); w=w[int(4.5*bs*sr):int(12*bs*sr)]; F=abs(np.fft.rfft(w.sum(1)))**2;f=np.fft.rfftfreq(len(w),1/sr)
        print('  %d:%02d'%(t//60,t%60),lab,'pic %.2f'%abs(x).max(),[round(10*np.log10(F[(f>l)&(f<h)].sum()),1) for l,h in((40,300),(300,1000),(1000,4000),(4000,12000))])
        x=np.concatenate([x,np.zeros((int(.8*sr),2))]);X.append(x);t+=len(x)/sr
    X=np.concatenate(X).astype('<f4');X/=max(1,abs(X).max());X.tofile('/tmp/t/x.f32');subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','/tmp/t/x.f32','-b:a','256k',O+nom+'.mp3'],check=True)
outmt('2 MT DELAY - actuel puis A puis B - 1 temps LEVEL 50',[('actuel',None,1),('A',-6,1),('B',-10,1)])
out('3 MOBIUS SAW - BEAT 1 2 4 8 puis 4 vers 8 pendant',[J('BEAT %s'%b,11,b,.5) for b in(1,2,4,8)]+[J('4>8',11,4,.5,20,x=(8,14))])
out('4 MOBIUS TRI - BEAT 1 2 4 8',[J('BEAT %s'%b,12,b,.5) for b in(1,2,4,8)])
# controle Mobius : duree d'une octave
for be in(1,4):
    w=(o0(11,be,.5,d,4,40,40)-o0(11,be,0,d,4,40,40)).mean(1)[int(8*bs*sr):]
    n=2048;S=np.array([abs(np.fft.rfft(w[i:i+n]*np.hanning(n)))[8:120] for i in range(0,len(w)-n,512)]);S-=S.mean(0);c=[(S[:-k]*S[k:]).sum() for k in range(8,int(6*bs*sr/512))];print('MOBIUS BEAT',be,'se repete aux',round((8+int(np.argmax(c)))*512/sr/bs,2),'temps ; saut max',round(abs(np.diff(w)).max(),4))
