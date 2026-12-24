const fs=require('fs');const S={};let absents=new Set();let lus=new Set();
global.engine={getValue:(g,k)=>{if(absents.has(k))lus.add(k);return S[g+k]||0},makeConnection:(g,k)=>absents.has(k)?undefined:{},beginTimer:()=>1,stopTimer(){}};
let msgs=[];global.midi={sendSysexMsg:m=>msgs.push(m)};
eval(fs.readFileSync('/home/claude/ddj1000-box/res/controllers/Pioneer-DDJ-1000-Screens-script.js','utf8').replace('var PioneerDDJ1000Screens','global.PioneerDDJ1000Screens'));
const X=global.PioneerDDJ1000Screens;const ok=(c,m)=>{console.log(c?'ok ':'ECHEC',m);if(!c)process.exitCode=1};
const fl=d=>{const m=msgs.filter(m=>m[3]===0x31&&m[4]===d-1).pop();return m[5]};
function dk(d,o){for(const k in o)S[`[Channel${d}]`+k]=o[k]}
let t=0;function run(ms,ecart,b2=100,saute=0){for(let i=0;i<ms/20;i++){t+=20;const p=t/600;dk(1,{mondj_beat_phase:p%1,beat_distance:p%1});
 const r=saute&&Math.random()<saute?15:0;const q=((t+ecart+r)*b2/60000);dk(2,{mondj_beat_phase:((q%1)+1)%1,beat_distance:((q%1)+1)%1});msgs=[];X.tick()}}
for(const d of [1,2])dk(d,{track_loaded:1,play:1,duration:200,bpm:100,file_bpm:100,track_samplerate:44100,cue_point:-1,rateRange:.1,rate_dir:1,mondj_track_id:1000*d+3});
absents=new Set(['mondj_master_4','mondj_track_id','mondj_beat_phase']);run(2000,0);ok(!lus.size&&(fl(2)&(4|32|64))===0,'ancienne version : rien de neuf, aucun reglage absent lu '+[...lus]);
absents.clear();S['[Skin]mondj_master_1']=1;run(1500,0);ok((fl(1)&4)&&!(fl(2)&4),'MASTER deck 1');ok((fl(1)&32)&&(fl(2)&32),'aligne : SYNC allume');
run(500,5);ok(fl(2)&32,'5 ms : allume');run(500,10);ok(fl(2)&32,'10 ms apres allumage : reste');run(500,14);ok(!(fl(2)&32),'14 ms : eteint');run(500,10);ok(!(fl(2)&32),'10 ms : reste eteint');run(500,-6);ok(fl(2)&32,'-6 ms : allume');
run(3000,0,100,.2);ok(fl(2)&32,'20 % de lectures decalees : stable');run(1000,300);ok(!(fl(2)&32),'contre-temps : eteint');
dk(2,{bpm:200});run(1000,0,200);ok(fl(2)&32,'double tempo aligne');dk(2,{bpm:50});run(1000,0,50);ok(fl(2)&32,'moitie tempo aligne');dk(2,{bpm:101});run(1000,0,100);ok(!(fl(2)&32),'BPM different : eteint');
dk(2,{bpm:100});run(1000,0);dk(2,{play:0});run(100,0);ok(!(fl(1)&32),'deck arrete : eteint');
dk(2,{play:1,scratch2_enable:1,scratch2:1.5});run(500,0);ok(!(fl(2)&32),'scratch : eteint');const out=[];msgs.forEach(m=>out.push(m));ok(out.every(m=>m.slice(1,-1).every(b=>b>=0&&b<128&&b===Math.floor(b))),'octets valides');
fs.writeFileSync('/tmp/scr/m.json',JSON.stringify(out));
