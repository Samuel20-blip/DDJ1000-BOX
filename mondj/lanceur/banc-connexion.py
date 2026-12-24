# faux DDJ + faux Mixxx : verifie l'enchainement complet
import sys,types,os,time,threading,tempfile,importlib.util
T=tempfile.mkdtemp();os.environ['LOCALAPPDATA']=T;os.environ['ProgramFiles']=T+'/pf'
for d in(T+'/Mixxx/controllers',T+'/pf/Mixxx/controllers'):os.makedirs(d)
for i in range(146):open(T+'/pf/Mixxx/controllers/m%d.xml'%i,'w').write('x'*200000)
P=[0xF0,0,0x40,5,0,0,2,0,0];Q=[];K=[];C=[];M=None
def fnv(b):
    h=0x811C9DC5
    for o in b:h=((h^o)*0x01000193)&0xffffffff
    return h
u=lambda n:[(n>>24)&255,(n>>16)&255,(n>>8)&255,n&255];et=lambda b:[x for o in b for x in(o>>4,o&15)]
class I:
    def ignore_types(s,**k):pass
    def get_ports(s):return['DDJ-1000 1','DDJ-1000 Screens 2']
    def open_port(s,i):pass
    def close_port(s):C.append(time.time())
    def get_message(s):return(Q.pop(0),0) if Q else None
class O(I):
    def send_message(s,m):
        b=m[9:-1]
        if b[0]==0x50:K.append(time.time())
        elif b[0]==0x12:
            i=2;a={}
            while i<b[1]:a[b[i]]=b[i+2:i+b[i+1]];i+=b[i+1]
            n=a[3];O.A=[(n[i]<<4)|n[i+1] for i in range(0,16,2)];O.E=[1,2,3,4,5,6,7,8];s2=u(0x01020304^0x680131FB);v=et(O.E);w=et(u(fnv(O.A+s2)))
            c=[3,len(v)+2]+v+[4,len(w)+2]+w;Q.append(P+[0x13,len(c)+2]+c+[0xF7])
        elif b[0]==0x14:Q.append(P+[0x15,2]+[0xF7])
r=types.ModuleType('rtmidi');r.MidiIn=I;r.MidiOut=O;sys.modules['rtmidi']=r
import shutil;shutil.copy('/mnt/user-data/outputs/v106/connexion_ddj.py',T+'/c.py')
s=importlib.util.spec_from_file_location('c',T+'/c.py');m=importlib.util.module_from_spec(s);s.loader.exec_module(m)
def mix():
    while not os.path.exists(T+'/connexion_ddj.etat'):time.sleep(.01)
    time.sleep(1.0);L=T+'/Mixxx/mixxx.log';h=lambda:time.strftime('%H:%M:%S.')+'%03d'%(time.time()%1*1000)
    open(L,'w').write(h()+' Info [Main] Starting library scanner thread\n');t=time.time();time.sleep(.46);mix.o=(t,time.time());time.sleep(.2);open(L,'a').write(h()+' Debug [MonDJ] connexion rekordbox : faite avant Mixxx\n')
threading.Thread(target=mix).start();sys.argv=['c','mixxx'];print('code',m.main());print(open(T+'/connexion_ddj.log').read())
print('plus long silence avant liberation %.2f s'%max(b-a for a,b in zip(K,K[1:])),'; port libere %.2f s apres le repere, %.2f s avant ouverture par Mixxx'%(C[-1]-mix.o[0],mix.o[1]-C[-1]))
