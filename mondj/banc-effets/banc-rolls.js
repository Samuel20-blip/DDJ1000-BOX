const fs=require('fs'),vm=require('vm');const R='/home/claude/ddj1000-box/res/controllers/';
const st={},K=(g,k)=>g+'|'+k;const logs=[];const conns={};
const DEF={16:{parameter1:0,parameter2:1,button_parameter1:1},30:{parameter1:1,parameter2:.5,parameter3:.5,parameter4:128,button_parameter1:0},8:{parameter1:8,parameter2:.5,parameter3:.5,parameter4:.25,parameter5:1,parameter7:0},3:{parameter1:1,parameter2:.5,parameter3:1,parameter4:.55,parameter5:0,parameter7:0},2:{parameter1:.5,parameter2:1,parameter3:0,parameter4:0}};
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



(async()=>{ await w(1500); const G='[Channel1]';let ev=[];let T0=0;const now=()=>Date.now()-T0;
 const sv=engine.setValue;engine.setValue=function(g,k,v){if(g===G&&/roll/.test(k))ev.push(k.replace('beatlooproll_','').replace('_activate','')+(v?' ON ':' off ')+'@'+((Date.now()-T0)*128/60000).toFixed(2));if(g===G&&/cue_/.test(k))ev.push(k+' @'+((Date.now()-T0)*128/60000).toFixed(2));return sv.call(engine,g,k,v)};
 put(G,'bpm',128);put(G,'play',1);put(G,'beat_distance',0);
 const B=60000/128,run=async(nom,f)=>{ev=[];T0=Date.now();await f();await w(500);console.log(nom.padEnd(34),ev.join('  '));};
 await run('1/2 lache a 2,2 temps',async()=>{P.padRoll(1,.5,127);await w(2.2*B);P.padRoll(1,.5,0);});
 await run('1/16 lache a 0,97 temps',async()=>{P.padRoll(1,.0625,127);await w(.97*B);P.padRoll(1,.0625,0);});
 await run('1/16 lache a 1,04 temps',async()=>{P.padRoll(1,.0625,127);await w(1.03*B);P.padRoll(1,.0625,0);});
 await run('enchaines avec petits trous',async()=>{for(const b of [.5,.25,.125,.0625]){P.padRoll(1,b,127);await w(.9*B);P.padRoll(1,b,0);await w(.06*B);}});
 await run('chevauches',async()=>{P.padRoll(1,.5,127);await w(B);P.padRoll(1,.25,127);await w(50);P.padRoll(1,.5,0);await w(.7*B);P.padRoll(1,.25,0);});
 await run('meme pad retape',async()=>{P.padRoll(1,.25,127);await w(.6*B);P.padRoll(1,.25,0);await w(40);P.padRoll(1,.25,127);await w(.3*B);P.padRoll(1,.25,0);});
 await run('1/4 puis 3/4',async()=>{P.padRoll(1,.25,127);await w(.6*B);P.padRoll(1,.25,0);await w(40);P.padRoll(1,.75,127);await w(B);P.padRoll(1,.75,0);});
 await run('CUE pendant l attente',async()=>{P.padRoll(1,.5,127);await w(1.6*B);P.padRoll(1,.5,0);await w(20);P.cue(0,0,127,0,G);await w(60);P.cue(0,0,0,0,G);});
 console.log('restes',JSON.stringify(logs.filter(l=>/rror/.test(l))));process.exit();})();
