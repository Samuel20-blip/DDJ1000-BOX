const fs=require('fs'),vm=require('vm');const R='/home/claude/ddj1000-box/res/controllers/';
const st={},K=(g,k)=>g+'|'+k;const logs=[];const conns={};
const DEF={30:{parameter1:1,parameter2:.5,parameter3:.5,parameter4:128,button_parameter1:0},8:{parameter1:8,parameter2:.5,parameter3:.5,parameter4:.25,parameter5:1,parameter7:0},3:{parameter1:1,parameter2:.5,parameter3:1,parameter4:.55,parameter5:0,parameter7:0},2:{parameter1:.5,parameter2:1,parameter3:0,parameter4:0}};
function put(g,k,v){st[K(g,k)]=v;(conns[K(g,k)]||[]).forEach(f=>f(v,g,k));}
const T={};let id=1;
const engine={getValue:(g,k)=>st[K(g,k)]??0,getParameter:(g,k)=>st[K(g,k)]??0,
 setValue(g,k,v){ if(k==='loaded_effect'){setTimeout(()=>{put(g,k,v);Object.entries(DEF[v]||{}).forEach(([a,b])=>put(g,a,b));},25);return;} put(g,k,v);},
 setParameter(g,k,v){this.setValue(g,k,v)},
 makeConnection(g,k,f){(conns[K(g,k)]??=[]).push(f);return{disconnect(){},trigger(){f(st[K(g,k)]??0,g,k)}}},
 makeUnbufferedConnection(...a){return this.makeConnection(...a)},
 beginTimer(ms,f,one){const i=id++;T[i]=one?setTimeout(()=>{delete T[i];f()},ms):setInterval(f,ms);return i},
 stopTimer(i){clearTimeout(T[i]);clearInterval(T[i]);delete T[i]},
 softTakeover(){},softTakeoverIgnoreNextValue(){},isScratching:()=>false,scratchEnable(){},scratchDisable(){},scratchTick(){},spinback(){},brake(){},getSetting:()=>undefined,reset(){},log(){}};
const sent=[];
const ctx={engine,midi:{sendShortMsg:(...a)=>sent.push(a),sendSysexMsg(){}},script:{deckFromGroup:g=>+(/\[Channel(\d)/.exec(g)||[])[1]},console:{log:s=>logs.push(s),warn(){},error:console.error},print(){},setTimeout,Date,Math,controller:{},_:require('util'),ColorMapper:class{getValueForNearestColor(){return 1}getNearestColor(){return 1}}};
ctx.globalThis=ctx;vm.createContext(ctx);
st['[Mondj]|beatfx_effect']=30;st['[Mondj]|jet_down']=+(process.env.JD??1);st['[Master]|mondj_master_tempo']=1;for(const f of process.argv.slice(2)) vm.runInContext(fs.readFileSync(R+f,'utf8').replace(/^(const|let) /mg,'var '),ctx,{filename:f});
st['[Master]|mondj_master_tempo']=1;const P=ctx.PioneerDDJ1000;
put('[Channel1]','bpm',128);put('[Channel1]','play',1);for(const c of [1,2,3,4])put('[Channel'+c+']','track_loaded',0);
put('[Master]','mondj_master_tempo',1);P.init('x',false);
const w=ms=>new Promise(r=>setTimeout(r,ms));
const slot=()=>JSON.stringify([1,2,3,4,5,7].map(i=>st[K('[EffectRack1_EffectUnit1_Effect1]','parameter'+i)]))+' eff='+st[K('[EffectRack1_EffectUnit1_Effect1]','loaded_effect')];


// horloge musicale : 128 BPM ; geste = fermer le fader en 40 ms, "avant" ms avant le temps
(async()=>{ const S='[EffectRack1_EffectUnit1_Effect1]',C='[Channel1]',bt=60000/128;
 const sel=n=>P.beatFxSelect(4,P.beatFxNote.select+P.beatFxPositions.indexOf(n),127);
 P.rbConnecte=true;P.beatFx.target=1;const t0=Date.now();
 const orig=engine.getValue;engine.getValue=(g,k)=>k==='beat_distance'?((Date.now()-t0)/bt)%1:orig(g,k);
 const ev=[];let tt=0;for(const [g,k] of [[S,'button_parameter1'],[C,'mondj_fader_hold']])engine.makeConnection(g,k,v=>ev.push(k.slice(0,5)+'='+v+'@'+(Date.now()-tt)));
 put(C,'volume',1);await w(1100);sel('TRANS');await w(1100);P.beatUp(0,0,127);console.log('TRANS beat',P.beatValue());sel('ECHO');await w(1100);console.log('ECHO beat',P.beatValue());P.setBeatFx(true);await w(1500);
 async function geste(av){const p=(Date.now()-t0)%bt;await w(2*bt-p-av-40);const next=t0+Math.ceil((Date.now()-t0+av*0)/bt)*bt;tt=next;ev.length=0;for(let i=9;i>=0;i--){put(C,'volume',i/10);await w(4);}await w(1500);
  console.log('avant',av,'->',ev.join('  '),'|',logs.filter(l=>/AU FADER/.test(l)).pop());for(let i=1;i<=10;i++){put(C,'volume',i/10);await w(8);}await w(500);console.log('   on',orig(S,'button_parameter1'),'hold',orig(C,'mondj_fader_hold'));}
 for(const a of [200,100,60,20,-60])await geste(a);
 P.beatUp(0,0,127);await geste(100);
 ev.length=0;for(let i=100;i>=0;i--){put(C,'volume',i/100);await w(25);}console.log('fondu lent :',ev.join(' ')||'rien');put(C,'volume',1);await w(400);
 // OFF en plein geste
 ev.length=0;for(let i=9;i>=0;i--){put(C,'volume',i/10);await w(4);}P.setBeatFx(false);await w(1200);console.log('OFF en plein geste : on',orig(S,'button_parameter1'),'hold',orig(C,'mondj_fader_hold'));
 put(C,'volume',1);sel('TRANS');await w(1100);console.log('TRANS beat',P.beatValue());P.setBeatFx(true);await w(1000);ev.length=0;put(C,'volume',0);await w(300);console.log('TRANS fader :',ev.join(' ')||'rien');
 console.log('erreurs',logs.filter(l=>/rror/.test(l)).length);process.exit();})();