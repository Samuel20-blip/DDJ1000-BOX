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



(async()=>{ const Q='[QuickEffectRack1_[Channel1]',U=Q+']',S=Q+'_Effect1]';await w(1200);P.rbConnecte=true;
 for(const k of ['mondj_echo','mondj_echoout','mondj_spin','mondj_vinyl_len','mondj_lfo','mondj_reverb','mondj_flanger','mondj_phaser'])st['[Skin]|'+k]=1;
 const calls=[];const pe=P.padEffect;P.padEffect=function(d,e,v){calls.push(v);return pe.apply(P,arguments)};
 const base=P.midiStatus.pads; const hit=(mode,pad,v,sh,dk=1)=>P.pad(0,mode*16+pad,v,(base&0xF0)|((base&15)+(dk-1)*2+(sh?1:0)));
 for(const m of [P.mode.padFx1,P.mode.padFx2])for(let pad=0;pad<8;pad++){const n0=calls.length,l=[];for(let k=0;k<6;k++){const L=logs.length;hit(m,pad,127,1);hit(m,pad,0,k%2);const j=logs.slice(L).filter(x=>/SHIFT/.test(x))[0];l.push(j?j.split(': ')[1]:'joue');}console.log('mode',m,'pad',pad+1,[...new Set(l)].length>1?l[0].split(' =')[0]+' : '+l.map(x=>x.split('= ')[1]).join(' '):l[0],'| effets joues',calls.length-n0);}
 const n1=calls.length;hit(P.mode.padFx1,1,127,0);hit(P.mode.padFx1,1,0,1);console.log('appui normal, lache avec SHIFT ->',calls.slice(n1));
 for(const [fx,e] of [[2,16],[4,10]]){P.colorFx=fx;st[S.replace(/^/,'')+'|loaded_effect']=e;for(const n of [1,2,3])st[S+'|parameter'+n+'_link_type']=1;const o=[];for(const v of [1,.8,.5,.2,0]){P.colorKnobPos[1]=v;P.applyColorFx();o.push(v+'->'+st[U+'|super1']);}console.log(fx===2?'PITCH':'FILTER','potard',o.join(' '),'liens',[1,2,3].map(n=>st[S+'|parameter'+n+'_link_type']).join());}
 put('[Channel4]','volume',.9);put('[Channel4]','volume',.02);console.log(logs.filter(l=>/FADER/.test(l)));process.exit();})();
