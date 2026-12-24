src=open('/tmp/t/py/mk2.py').read().replace('/v99/','/v107/'); exec(src[:src.index("out('1 SPIRAL")])
J=lambda l,m,b,L,n=16,**k:N(l,m,b,L,on=4,fin=4+n,tot=4+n,**k)
out('1 ENIGMA JET - 4 temps - LEVEL 25 50 75 100',[J('%d%%'%(L*100),6,4,L) for L in(.25,.5,.75,1)])
for ex in('sjv','sj'):
    z=one(6,4,0,d,4,20,20,exe=ex);v=[]
    for L in(.25,.5,.75,1): w=(one(6,4,L,d,4,20,20,exe=ex)-z)[int(5*bs*sr):int(19*bs*sr)]; v.append(round(10*np.log10((w**2).mean()/(z[int(5*bs*sr):int(19*bs*sr)]**2).mean()),1))
    print(ex,'jet par rapport a la musique (dB) 25 50 75 100 :',v)
X=[];t=0
for lab,a in(('avant',['0','4.3','30','4','0','2','12.6','1','20.2']),('corrige',['1','4.3','30','4','0','2','12.6','1','20.2'])):
    subprocess.run(['/tmp/t/ph','/tmp/t/p.f32']+a,check=True,cwd='/tmp/t');x=np.fromfile('/tmp/t/p.f32','<f4').reshape(-1,2);print(lab,'debut %.0f s'%t,'pic %.2f'%abs(x).max(),open('/tmp/t/phase.txt').read());x=np.concatenate([x,np.zeros((int(.8*sr),2))]);X.append(x);t+=len(x)/sr
X=np.concatenate(X).astype('<f4');X/=max(1,abs(X).max());X.tofile('/tmp/t/x.f32');subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','/tmp/t/x.f32','-b:a','256k',O+'2 PHASER - 4 puis 2 puis 1 temps - avant puis corrige.mp3'],check=True)
