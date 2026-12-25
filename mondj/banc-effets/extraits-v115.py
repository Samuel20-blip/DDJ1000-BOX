exec(open('prof.py').read().replace("if __name__=='__main__':","if 0:"));S='0b794244-20_Fingers_-_Lick_It_-_Kevin_D_Remix_Dirty.mp3';db=lambda z:10*np.log10((z**2).mean()+1e-12);O=O.replace('v112','v115');os.makedirs(O,exist_ok=True)
V=[('actuel',0,1),('A',.5,1.3),('B',.7,1.5),('C',.9,1.7)]
def go(x,be,M,p): x.astype('<f4').tofile('i.f32');subprocess.run(['./mtl','i.f32','o.f32',str(be),str(bs),str(M),str(p),'4','20'],check=True);return np.fromfile('o.f32','<f4').reshape(-1,2).copy()
for i,(src,be,nom) in enumerate(((S,1,'BEAT 1'),(P,.5,'BEAT 1-2')),1):
    out=[];t=0;x=cale(src,54,28)
    for n,M,p in V:
        z=go(x,be,M,p);r=db(x[:int(4*bs*sr)])
        print(i,n,'%d:%02d'%divmod(int(t),60),'volume aux knobs 12-100 %:',[int(round(db(z[int(k*bs*sr):int((k+2)*bs*sr)])-db(x[int(k*bs*sr):int((k+2)*bs*sr)]))) for k in range(5,27,2)],'pic %.2f'%abs(z).max())
        e=int(.2*sr);z[:e]*=np.linspace(0,1,e)[:,None];z[-e:]*=np.linspace(1,0,e)[:,None];out+=[z,np.zeros((int(sr),2))];t+=len(z)/sr+1
    X=np.concatenate(out);X*=.95/max(.95,abs(X).max());X.astype('<f4').tofile('x.f32')
    subprocess.run(['ffmpeg','-v','error','-y','-f','f32le','-ar','44100','-ac','2','-i','x.f32','-b:a','256k',O+f'{i} MT DELAY {nom} - actuel puis A puis B puis C.mp3'],check=True)
