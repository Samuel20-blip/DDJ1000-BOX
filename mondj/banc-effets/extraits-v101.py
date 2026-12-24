import os
src=open('/tmp/t/py/mk2.py').read().replace('/v99/','/v101/'); exec(src[:src.index("out('1 SPIRAL")])
for nom,oc,cu in(('1 SPIRAL A - mids coupes',3.0,-9),('2 SPIRAL B - mids coupes beaucoup',2.4,-18)):
    os.environ['OC']=str(oc);os.environ['CU']=str(cu)
    out(nom+' - 1 temps LEVEL 50 75 100 puis 2 et 4 temps a 75',[N('%d%%'%(L*100),3,1,L) for L in(.5,.75,1)]+[N('BEAT 2',3,2,.75),N('BEAT 4',3,4,.75,tot=24)])
    x=(one(3,1,.75,d,4,20,20)-one(3,1,0,d,4,20,20))[int(6*bs*sr):];F=abs(np.fft.rfft(x.sum(1)))**2;f=np.fft.rfftfreq(len(x),1/sr);print([round(10*np.log10(F[(f>l)&(f<h)].sum()),1) for l,h in((40,200),(200,500),(500,1200),(1200,3000))])
