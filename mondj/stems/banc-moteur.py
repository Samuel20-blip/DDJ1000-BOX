import subprocess,json,os,time,numpy as np
import sys
env=dict(os.environ,MONDJ_STEMS_ESSAI="1")
p=subprocess.Popen(["/tmp/vt/bin/python","-I","-u","-X","utf8","/home/claude/ddj1000-box/res/stems/mondj_stems.py"],stdin=subprocess.PIPE,stdout=subprocess.PIPE,text=True,encoding="utf8",env=env)
def lire(): 
    m=json.loads(p.stdout.readline()); return m
print(lire())
rng=np.random.default_rng(0)
d="/tmp/es/é & 100%"; os.makedirs(d,exist_ok=True)
def job(i,rate,sec):
    n=int(rate*sec)+13; (rng.standard_normal((n,2)).astype(np.float32)*.1).tofile(f"{d}/e{i}.f32")
    p.stdin.write(json.dumps(dict(id=i,entree=f"{d}/e{i}.f32",sortie=f"{d}/s{i}.s16",rate=rate))+"\n");p.stdin.flush(); return n
def fin(i):
    c=0
    while True:
        m=lire()
        if m.get("id")==i and ("ok" in m or "erreur" in m): return m,c
        c+=1
for i,(r,s) in enumerate([(44100,20),(48000,20),(44100,.4)],1):
    n=job(i,r,s); t=time.time(); m,c=fin(i); o=os.path.getsize(f"{d}/s{i}.s16")
    print(i,m,"pct",c,"frames ok",o==n*12,round(time.time()-t,1),"s", np.abs(np.fromfile(f"{d}/s{i}.s16",dtype=np.int16)).max())
job(4,44100,60); time.sleep(3); p.stdin.write('{"annule":4}\n');p.stdin.flush(); t=time.time(); print(fin(4),round(time.time()-t,1))
n=job(5,44100,5); print(fin(5))
p.stdin.write('{"id":6,"entree":"/nul","sortie":"x","rate":44100}\n');p.stdin.flush(); print(fin(6))
t=time.time(); p.stdin.close(); print("ferme",p.wait(10),round(time.time()-t,2))
