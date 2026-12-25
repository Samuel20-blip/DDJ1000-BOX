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

const m=P.mode,sk=(k,v)=>engine.setValue('[Skin]',k,v),st=P.deckStatus(1);avance(2000);
sent=[];sk('ddj_pads_1',2);ok(P.deck[1].mode===m.beatJump&&ctl['[Skin]ddj_pads_1']===2,'souris BEAT JUMP : le mapping suit');
const allumes=()=>P.modeButtons.map((n,i)=>[n,i]).filter(([n])=>{const x=sent.filter(z=>z[0]===st&&z[1]===n);return x.length&&x.at(-1)[2]>0}).map(x=>x[1]);
ok(allumes().join()===''+m.beatJump,'   le bouton BEAT JUMP du DDJ est allume (il change de mode)');avance(300);ok(sent.some(z=>z[0]===P.padStatus(1,false)&&(z[1]>>4)===m.beatJump&&z[2]>0),'   couleurs de la page envoyees');
sk('ddj_pads_1',8);ok(P.deck[1].mode===m.keyboard&&ctl['[Skin]ddj_pads_1']===8,'SECTIONS');
P.padMode(0,P.modeButtons[m.padFx1],127,st,'[Channel1]');ok(ctl['[Skin]ddj_pads_1']===m.padFx1&&P.deck[1].mode===m.padFx1,'bouton du DDJ : l ecran suit');avance(500);ok(P.deck[1].mode===m.padFx1,'   et ca reste');
sk('ddj_pads_3',3);ok(P.deck[3].mode===m.sampler&&P.deck[1].mode===m.padFx1,'deck 3 seul');
const appels=[],vrai=P.padActions[m.padFx1];P.padActions[m.padFx1]=(...a)=>{appels.push(a.slice(0,4).join(':'));return vrai(...a)};
sk('mondj_clic_1_1',1);ok(ctl['[Skin]ddj_pad_1_1']===1,'clic ECHO tenu : allume');sk('mondj_clic_1_1',0);ok(appels.join()==='1:1:0:127,1:1:0:0'&&ctl['[Skin]ddj_pad_1_1']===0,'   relache : arrete ('+appels+')');
ctl['[Skin]mondj_pad_mode_1']=1;sk('mondj_clic_1_2',1);sk('mondj_clic_1_2',0);ok(ctl['[Skin]ddj_pad_1_2']===1,'TOGGLE : un clic allume');sk('mondj_clic_1_2',1);sk('mondj_clic_1_2',0);ok(ctl['[Skin]ddj_pad_1_2']===0,'   un 2e clic eteint');
ctl['[Skin]mondj_pad_mode_1']=0;sk('ddj_pads_1',7);ctl['[Channel1]pitch_adjust']=0;sk('mondj_clic_1_2',1);sk('mondj_clic_1_2',0);ok(ctl['[Channel1]pitch_adjust']!==0,'KEY SHIFT a la souris : '+ctl['[Channel1]pitch_adjust']);
