const fs=require('fs'),vm=require('vm');const R='/home/claude/ddj1000-box/res/controllers/';
let now=1e6,ctl={},conns={},timers=[],tid=1,sent=[],skinPrete=false,rel=null;
const RealDate=Date;class D extends RealDate{static now(){return now}}
const k=(g,n)=>g+n;
const engine={getValue:(g,n)=>ctl[k(g,n)]??0,setValue(g,n,v){const o=ctl[k(g,n)];ctl[k(g,n)]=v;if(o!==v)(conns[k(g,n)]||[]).forEach(f=>f(v,g,n))},
 getParameter:(g,n)=>ctl[k(g,n)]??0,setParameter(g,n,v){ctl[k(g,n)]=v},
 makeConnection(g,n,f){if(g==='[Skin]'&&!skinPrete)return undefined;(conns[k(g,n)]=conns[k(g,n)]||[]).push(f);return{trigger(){f(engine.getValue(g,n),g,n)},disconnect(){}}},
 makeUnbufferedConnection(g,n,f){return engine.makeConnection(g,n,f)},connectControl(){},
 beginTimer(ms,f,one){timers.push({id:tid,ms,f,one,t:now+ms});return tid++},stopTimer(i){timers=timers.filter(x=>x.id!==i)},
 softTakeover(){},softTakeoverIgnoreNextValue(){},scratchEnable(){},scratchDisable(){},scratchTick(){},isScratching:()=>false,getSetting:()=>undefined,log(){}};
const ctx={engine,midi:{sendShortMsg:(...a)=>sent.push(a),sendSysexMsg(){}},console:{log(){},warn(){},error(){}},script:{deckFromGroup:g=>+(/\[Channel(\d)/.exec(g)||[])[1]},Date:D,Math,JSON,Object,Array,Number,String,parseInt,parseFloat,isNaN,print(){},ColorMapper:class{getValueForNearestColor(){return 1}getNearestColor(){return 1}}};
ctx.controller=ctx.midi;ctx.color={};vm.createContext(ctx);
ctl['[Mondj]jet_down']=4;vm.runInContext(fs.readFileSync(R+'Pioneer-DDJ-1000-scripts-PR17174.js','utf8')+'\n'+fs.readFileSync(R+'Mon-DDJ-1000-Vocal.js','utf8')+'\n;this.P=PioneerDDJ1000;',ctx);
const P=ctx.P;
function avance(ms){const fin=now+ms;while(now<fin){now+=10;for(const t of timers.slice())if(timers.includes(t)&&now>=t.t){if(t.one)timers=timers.filter(x=>x!==t);else t.t+=t.ms;t.f()}}}
const ok=(c,m)=>{console.log(c?'ok ':'ECHEC',m);if(!c)process.exitCode=1};
for(let d=1;d<=4;d++){ctl[`[Channel${d}]track_loaded`]=1;ctl[`[Channel${d}]bpm`]=100;ctl[`[Channel${d}]rate_ratio`]=1;ctl[`[Channel${d}]file_bpm`]=100;}
ctl['[App]num_samplers']=16;ctl['[Mondj]jet_down']=4;ctl['[App]num_decks']=4;ctl['[Master]num_samplers']=16;
P.init('id',false);avance(1000);skinPrete=true;avance(6000);
const pads=(d,m)=>{const s=[P.padStatus(d,false),P.padStatus(d,true)];return sent.filter(a=>s.includes(a[0])&&a[1]>>4===m)};
for(const [n,m] of [['HOT CUE',0],['PAD FX1',P.mode.padFx1],['PAD FX2',P.mode.padFx2],['BEAT JUMP',P.mode.beatJump],['BEAT LOOP',P.mode.beatLoop],['KEY SHIFT',P.mode.keyShift]]){
 sent=[];P.padMode(0,P.modeButtons[m],0x7f,0x90,'[Channel1]');const a=pads(1,m).length;avance(200);const b=pads(1,m).length;
 const par={};pads(1,m).forEach(x=>par[x[1]]=x[2]);const page=p=>[...Array(8).keys()].map(i=>par[m*16+p*8+i]);
 ok(a===32&&b>=64,`${n} : ${a} couleurs tout de suite, ${b} en tout`);
 ok(JSON.stringify(page(0))===JSON.stringify(page(1)),`   pages 1 et 2 du DDJ pareilles : ${page(0)}`)}
// PAGE sur PAD FX
sent=[];P.pageNext(0,P.pageNextNotes[P.mode.padFx1],0x7f,0x90,'[Channel1]');ok(pads(1,P.mode.padFx1).length===32,'PAGE sur PAD FX renvoie les couleurs');
// BEAT JUMP 3 pages, HOT CUE 2 pages
let vu=[];for(let i=0;i<4;i++){P.pageNext(0,P.pageNextNotes[P.mode.beatJump],0x7f,0x90,'[Channel1]');vu.push(ctl['[Skin]ddj_jump_1'])}ok(vu.join()==='1,2,2,2','BEAT JUMP 3 pages : '+vu);
vu=[];for(let i=0;i<3;i++){P.pageNext(0,P.pageNextNotes[0],0x7f,0x90,'[Channel1]');vu.push(ctl['[Skin]ddj_hcpage_1'])}ok(vu.join()==='1,1,1','HOT CUE 2 pages : '+vu);
// reconnexion
sent=[];engine.setValue('[Mondj]','ddj_relie',1);avance(8000);ok(P.decks.every(d=>[0,1,2,3,4,5,6,7].every(m=>pads(d,m).length>=32)),'reconnexion : tous les pads des 4 decks renvoyes');
// MASTER
const M=()=>[1,2,3,4].filter(d=>ctl['[Skin]mondj_master_'+d]>0).join('+')||'0';const play=(d,v)=>engine.setValue(`[Channel${d}]`,'play',v);
ok(M()==='0','aucun master au depart');play(1,1);avance(400);ok(M()==='1','deck 1 joue -> '+M());play(2,1);avance(5000);ok(M()==='1','deck 2 entre, master reste '+M());
play(1,0);avance(1000);ok(M()==='1','arret court');play(1,1);avance(3000);ok(M()==='1','relance');play(1,0);avance(2600);ok(M()==='2','deck 1 arrete -> '+M());
play(1,1);avance(300);engine.setValue('[Skin]','mondj_master_1',1);ok(M()==='1','clic skin deck 1 -> '+M());avance(3000);ok(M()==='1','reste');
engine.setValue('[Skin]','mondj_master_1',0);ok(M()==='1','recliquer ne l eteint pas');engine.setValue('[Skin]','mondj_master_3',1);ok(M()==='1','deck 3 arrete : refuse -> '+M());
P.syncMaster(0,0x5c,0x7f,0x91,'[Channel2]');ok(M()==='2','SHIFT+SYNC deck 2 -> '+M());ok(!ctl['[Channel2]sync_leader'],'sync_leader de Mixxx pas touche');
play(1,0);play(2,0);avance(5000);ok(M()==='2','tout arrete : garde '+M());play(1,1);avance(2600);ok(M()==='1','reprise deck 1 -> '+M());
const e=sent.filter(a=>a.some(x=>x!==Math.floor(x)||x<0||x>255||Number.isNaN(x)));ok(!e.length,'octets valides');
