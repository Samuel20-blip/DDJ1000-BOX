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

(async()=>{ const S='[EffectRack1_EffectUnit1_Effect1]',U='[EffectRack1_EffectUnit1]';
 const sel=n=>P.beatFxSelect(4,P.beatFxNote.select+P.beatFxPositions.indexOf(n),127);
 const g=k=>+(+st[K(S,k)]).toFixed(3); P.rbConnecte=true; P.beatFx.target=1; await w(1200);
 for(const n of ['FLANGER','TRANS','REVERB','ENIGMA JET','PHASER','ECHO','PITCH','TRANS']){sel(n);await w(60);P.setBeatFx(true);await w(1200);console.log(n.padEnd(11),'effet',st[K(S,'loaded_effect')],'mode/p1',g('parameter1'),'p2',g('parameter2'),'on',g('button_parameter1'));P.setBeatFx(false);await w(30);}
 let lv=0;const ro=P.readHighRes;P.readHighRes=()=>lv;
 for(const n of ['FLANGER','PHASER']){lv=.5;P.beatFxLevel(0,0,0,0);sel(n);await w(1200);P.setBeatFx(true);for(lv of [0,.1,.25,.5,.75,1]){P.beatFxLevel(0,0,0,0);await w(650);console.log(n,lv,'dosage',(+st[K(U,'mix')]).toFixed(2),'p4',g('parameter4'),'p5',g('parameter5'));}}
 console.log('pad flanger p4 p5',st['[EffectRack1_EffectUnit3_Effect3]|parameter4'],st['[EffectRack1_EffectUnit3_Effect3]|parameter5']);
 sel('ENIGMA JET');await w(1200);P.beatFx.beatIndex=2;const o=[];for(const d of [-1,-1,-1,-1,-1,1,1,1,1]){(d<0?P.beatDown:P.beatUp)(0,0,127);o.push(logs.filter(l=>/BEAT : /.test(l)).pop().split('BEAT : ')[1]+'(mode '+g('parameter1')+', page '+st['[Skin]|ddj_fx_beat']+')');}
 console.log(o.join('  ')); console.log('erreurs',logs.filter(l=>/rror/.test(l)).length);process.exit();})();
