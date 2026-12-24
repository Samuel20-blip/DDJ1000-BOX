import os
src=open('/tmp/t/py/mk2.py').read().replace('/v99/','/v100/'); exec(src[:src.index("out('1 SPIRAL")])
J=lambda l,m,b,L,n=16:N(l,m,b,L,on=4,fin=4+n,tot=4+n)
out('1 SPIRAL - des basses vers le haut - 1 temps - LEVEL 25 50 75 100',[N('%d%%'%(L*100),3,1,L) for L in(.25,.5,.75,1)])
out('2 SPIRAL - des basses vers le haut - LEVEL 75 - BEAT demi 1 2 4',[N('BEAT %s'%b,3,b,.75,tot=20 if b<4 else 24) for b in(.5,1,2,4)])
for nom,jm,js in(('3 ENIGMA JET A - souffle seulement',0,4.5),('4 ENIGMA JET B - souffle et un peu de musique',.4,3)):
    os.environ['JM']=str(jm);os.environ['JS']=str(js)
    out(nom+' - LEVEL 25 50 75 100 puis 50 en -4',[J('%d%%'%(L*100),6,4,L) for L in(.25,.5,.75,1)]+[J('-4',14,4,.5)])
x=one(3,1,.75,d,4,12,20)
for q in range(8):
    a=12.0+q*.5; s=x[int(a*bs*sr):int((a+.5)*bs*sr)]; F=abs(np.fft.rfft(s.sum(1)*np.hanning(len(s))))**2; f=np.fft.rfftfreq(len(s),1/sr); print('%+.0f'%(10*np.log10((s[:,1]**2).sum()/(s[:,0]**2).sum())),round((F*f).sum()/F.sum()),end=' | ')
