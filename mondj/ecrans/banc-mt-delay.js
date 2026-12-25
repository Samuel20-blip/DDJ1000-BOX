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

const U='[EffectRack1_EffectUnit1]',S='[EffectRack1_EffectUnit1_Effect1]';const L=g=>ctl[g+'loaded_effect']||0;const c0=128+16;

P.readHighRes=(a,b,v)=>v;const noms=P.beatFxPositions;
P.beatFxChannel(0,P.beatFxNote.channel,127);let bon=true;
for(let p=0;p<14;p++){P.beatFxSelect(0,P.beatFxNote.select+p,127);avance(1500);if((ctl[S+'loaded_effect'])!==30)continue;
 const v=[];for(const n of [0,.25,.5,.75,.9,1]){P.beatFxLevel(0,0,n,0xB0);v.push(+ctl[S+'parameter3'].toFixed(3))}
 avance(1500);const t=ctl[S+'parameter3'];const att=noms[p]==='MT DELAY'?[0,.087,.247,.455,.598,.7]:[0,.25,.5,.75,.9,1];
 ok(JSON.stringify(v.map(x=>x.toFixed(2)))===JSON.stringify(att.map(x=>x.toFixed(2)))&&Math.abs(t-att[5])<.001,noms[p]+' '+v)}
