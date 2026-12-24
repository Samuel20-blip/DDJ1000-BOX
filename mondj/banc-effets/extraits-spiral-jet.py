import subprocess,numpy as np,os,glob
O='/mnt/user-data/outputs/extraits-effets/v99/';os.makedirs(O,exist_ok=True)
sr=44100;bs=60/124
def one(*p,exe='sj'):
    subprocess.run(['/tmp/t/'+exe,'/tmp/t/s.f32',*map(str,p)],check=True,cwd='/tmp/t');x=np.fromfile('/tmp/t/s.f32','<f4').reshape(-1,2).copy();n=int(.4*sr);x[-n:]*=np.linspace(1,0,n)[:,None];return x
def out(nom,ps):
    L=[];t=0;print(nom)
    for lab,p in ps:
        x=one(*[q for q in p if q!='V'],exe='sjv' if 'V' in p else 'sj');pk=abs(x).max();r=lambda a,b:20*np.log10(np.sqrt((x[int(a*bs*sr):int(b*bs*sr)]**2).mean())+1e-9)
        print('  %d:%02d'%(t//60,t%60),lab,'pic %.2f'%pk,'| sec %.1f effet %.1f queue %.1f'%(r(0,p[5-1]),r(p[4],p[5]),r(p[5]+.2,min(p[6],p[5]+4))))
        x=np.concatenate([x,np.zeros((int(.8*sr),2))]);L.append(x);t+=len(x)/sr
    X=np.concatenate(L).astype('<f4');X=X/max(1,abs(X).max());X.tofile('/tmp/t/x.f32')
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','/tmp/t/x.f32','-b:a','256k',O+nom+'.mp3'],check=True)
d=112
v=228
N=lambda l,m,b,L,**k:(l,(m,b,L,k.get('d',d),k.get('on',4),k.get('fin',12),k.get('tot',20))+k.get('x',()))

out('1 SPIRAL nouvelle - 1 temps - LEVEL 25 50 75 100',[N('%d%%'%(L*100),3,1,L) for L in(.25,.5,.75,1)])
out('2 SPIRAL nouvelle - LEVEL 75 - BEAT demi 1 2 4',[N('BEAT %s'%b,3,b,.75,tot=20 if b<4 else 24) for b in(.5,1,2,4)])
J=lambda l,m,b,L,n=16:N(l,m,b,L,on=4,fin=4+n,tot=4+n)
out('3 ENIGMA JET nouveau - 4 temps - LEVEL 15 25 50 75 100',[J('%d%%'%(L*100),6,4,L) for L in(.15,.25,.5,.75,1)])
out('4 ENIGMA JET nouveau - LEVEL 50 - BEAT 1 4 8 -4',[J('BEAT %s'%b,6 if b>0 else 14,abs(b),.5) for b in(1,4,8,-4)])
out('5 ECHO raccourci - avant puis corrige',[N(a+t,1,1,.75,x=(b,14.3)+(('V',) if a=='avant ' else ())) for b,t in((.5,'1 vers 1/2'),(.25,'1 vers 1/4')) for a in('avant ','corrige ')])
# mesure : hauteur du son (centre du spectre) apres le raccourcissement
for ex in('sjv','sj'):
    o=[]
    for b in(.5,.25):
        x=one(1,b*0+1,.75,d,4,12,20,b,14.3,exe=ex).mean(1);z=lambda a,c:(lambda s:(lambda F,f:(F*f).sum()/F.sum())(abs(np.fft.rfft(s*np.hanning(len(s))))**2,np.fft.rfftfreq(len(s),1/sr)))(x[int(a*bs*sr):int(c*bs*sr)])
        o.append((round(z(12.3,14.2)),round(z(14.6,16.5))))
    print(ex,'centre du son (Hz) avant/apres le changement',o)
x=one(3,1,.75,d,4,12,20)
print('SPIRAL, queue : gauche/droite (dB) et centre (Hz) par 1/4 de tour')
for q in range(12):
    a=12.2+q*.5; s=x[int(a*bs*sr):int((a+.5)*bs*sr)]; F=abs(np.fft.rfft(s.sum(1)*np.hanning(len(s))))**2; f=np.fft.rfftfreq(len(s),1/sr); print('%+.0f'%(10*np.log10((s[:,1]**2).sum()/(s[:,0]**2).sum())),round((F*f).sum()/F.sum()),end=' | ')
print()
