const fs=require('fs'),vm=require('vm');const R='/home/claude/ddj1000-box/res/controllers/';
let clears=[],logs=[],now=1e6,ctl={},conns={},timers=[],tid=1,sent=[],skinPrete=false,rel=null;
const RealDate=Date;class D extends RealDate{static now(){return now}}
const k=(g,n)=>g+n;
const engine={getValue:(g,n)=>ctl[k(g,n)]??0,setValue(g,n,v){if(n==='clear'){if(v>0&&ctl[g+'loaded_effect']){ctl[g+'loaded_effect']=0;ctl[g+'button_parameter1']=0;clears.push(g)}return}if(n==='loaded_effect'&&!(v>0))return;const o=ctl[k(g,n)];ctl[k(g,n)]=v;if(o!==v)(conns[k(g,n)]||[]).forEach(f=>f(v,g,n))},
 getParameter:(g,n)=>ctl[k(g,n)]??0,setParameter(g,n,v){ctl[k(g,n)]=v},
 makeConnection(g,n,f){if(g==='[Skin]'&&!skinPrete)return undefined;(conns[k(g,n)]=conns[k(g,n)]||[]).push(f);return{trigger(){f(engine.getValue(g,n),g,n)},disconnect(){}}},
 makeUnbufferedConnection(g,n,f){return engine.makeConnection(g,n,f)},connectControl(){},
 beginTimer(ms,f,one){timers.push({id:tid,ms,f,one,t:now+ms});return tid++},stopTimer(i){timers=timers.filter(x=>x.id!==i)},
 softTakeover(){},softTakeoverIgnoreNextValue(){},scratchEnable(){},scratchDisable(){},scratchTick(){},isScratching:()=>false,getSetting:()=>undefined,log(){}};
const ctx={engine,midi:{sendShortMsg:(...a)=>sent.push(a),sendSysexMsg(){}},console:{log(t){logs.push(t)},warn(){},error(){}},script:{deckFromGroup:g=>+(/\[Channel(\d)/.exec(g)||[])[1]},Date:D,Math,JSON,Object,Array,Number,String,parseInt,parseFloat,isNaN,print(){},ColorMapper:class{getValueForNearestColor(){return 1}getNearestColor(){return 1}}};
ctx.controller=ctx.midi;ctx.color={};vm.createContext(ctx);
ctl['[Mondj]jet_down']=4;vm.runInContext(fs.readFileSync(R+'Pioneer-DDJ-1000-scripts-PR17174.js','utf8')+'\n'+fs.readFileSync(R+'Mon-DDJ-1000-Vocal.js','utf8')+'\n;this.P=PioneerDDJ1000;',ctx);
const P=ctx.P;
function avance(ms){const fin=now+ms;while(now<fin){now+=10;for(const t of timers.slice())if(timers.includes(t)&&now>=t.t){if(t.one)timers=timers.filter(x=>x!==t);else t.t+=t.ms;t.f()}}}
const ok=(c,m)=>{console.log(c?'ok ':'ECHEC',m);if(!c)process.exitCode=1};
for(let d=1;d<=4;d++){ctl[`[Channel${d}]track_loaded`]=1;ctl[`[Channel${d}]bpm`]=100;ctl[`[Channel${d}]rate_ratio`]=1;ctl[`[Channel${d}]file_bpm`]=100;}
ctl['[App]num_samplers']=16;ctl['[Mondj]jet_down']=4;ctl['[App]num_decks']=4;ctl['[Master]num_samplers']=16;
ctl['[Mondj]beatfx_effect']=30;for(const [u,i,e] of [[1,2,7],[1,3,8],[1,4,7]])ctl[`[EffectRack1_EffectUnit${u}_Effect${i}]loaded_effect`]=e;P.init('id',false);avance(1000);skinPrete=true;avance(6000);

const M=P.mode.sampler,G='[Channel1]',st=s=>`[Channel1_Stem${s}]`;
P.deck[1].mode=M; sent=[]; P.renderMode(1,M);
const pads=()=>[0,1,2,3,4,5,6,7].map(p=>P.padColors[M](1,1,p)); const mute=()=>[1,2,3,4].map(s=>ctl[st(s)+'mute']||0).join('');
ctl['[Skin]mondj_pad_mode_1']=1;
ok(pads().every(x=>x===P.color.off),'sans stems : pads eteints');
engine.setValue(G,'mondj_stems_etat',1);let vus=new Set();for(let i=0;i<60;i++){avance(50);const m=sent.filter(x=>x[0]===(P.padStatus(1,false))&&x[1]===M*16);if(m.length)vus.add(m.at(-1)[2])}
ok(vus.size===2,'en preparation : clignote ('+[...vus]+')');
P.padActions[M](1,1,3,127);P.padActions[M](1,1,3,0);ok(mute()==='0000','appui trop tot : rien');
engine.setValue(G,'mondj_stems_etat',2);engine.setValue(G,'stem_count',4);sent=[];avance(3000);
const n=sent.filter(x=>x[0]===P.padStatus(1,false)&&x[1]===M*16).length;ok(n<=1&&pads().every(x=>x!==P.color.off),'prets : allumes, ne clignotent plus ('+n+')');
P.padActions[M](1,1,3,127);P.padActions[M](1,1,3,0);ok(mute()==='0001','pad 4 = INSTRUMENTAL');P.padActions[M](1,1,3,127);ok(mute()==='0000','   et retour');
const ap=(p,sh)=>{P.padActions[M](1,1,p,127,sh);P.padActions[M](1,1,p,0,sh)},fx=()=>[1,2,3,4].map(s=>ctl[st(s)+'mondj_fx']||0).join('');
ap(3,true);ok(mute()==='1110','SHIFT + pad 4 = ACAPELLA');ap(3,true);ok(mute()==='0000','   et retour');
ap(7);ok(fx()==='0001'&&mute()==='0000','pad 8 : la voix recoit les effets');
sent=[];avance(3000);const cl=n=>new Set(sent.filter(x=>x[0]===P.padStatus(1,false)&&x[1]===M*16+n).map(x=>x[2])).size;ok(cl(7)===2&&cl(6)<=1&&cl(3)<=1,'   le pad 8 clignote, pas les autres');
ap(4);ok(fx()==='1001','plusieurs stems choisis');ap(4);ap(7);ok(fx()==='0000','   tout enleve');
ctl['[Skin]mondj_pad_mode_1']=0;P.padActions[M](1,1,3,127,true);ok(mute()==='1110','TRIGGER : SHIFT + pad 4 tenu');P.padActions[M](1,1,3,0,false);ok(mute()==='0000','   relache (SHIFT deja lache)');
ap(7);ok(fx()==='0001','TRIGGER : le choix des effets reste allume');
