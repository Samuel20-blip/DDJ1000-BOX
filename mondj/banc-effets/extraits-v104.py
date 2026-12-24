src=open('/tmp/t/py/mk2.py').read().replace('/v99/','/v104/'); exec(src[:src.index("out('1 SPIRAL")])
J=lambda l,m,b,L,n=16,**k:N(l,m,b,L,on=4,fin=4+n,tot=4+n,**k)
out('1 ENIGMA JET - cale sur le beat - 4 temps puis 4 vers 8 puis 8 vers 2 puis 1 vers 4',[J('4 fixe',6,4,.5),J('4>8',6,4,.5,20,x=(8,10.5)),J('8>2',6,8,.5,x=(2,9.5)),J('1>4',6,1,.5,x=(4,9.3))])
out('2 MOBIUS SAW - moins vite - BEAT demi 1 2 4',[J('BEAT %s'%b,11,b,.5,24) for b in(.5,1,2,4)])
out('3 MOBIUS TRI - moins vite - BEAT demi 1 2 4',[J('BEAT %s'%b,12,b,.5,24) for b in(.5,1,2,4)])
for m,be in((11,1),(12,1),(11,.5)):
    w=(one(m,be,.5,d,4,44,44)-one(m,be,0,d,4,44,44)).mean(1)[int(6*bs*sr):]
    n=2048;S=np.array([abs(np.fft.rfft(w[i:i+n]*np.hanning(n)))[8:120] for i in range(0,len(w)-n,512)]);S-=S.mean(0);c=[(S[:-k]*S[k:]).mean() for k in range(60,int(14*bs*sr/512))];print('mode',m,'BEAT',be,'se repete aux',round((60+int(np.argmax(c)))*512/sr/bs,2),'temps ; saut max',round(abs(np.diff(w)).max(),4))
