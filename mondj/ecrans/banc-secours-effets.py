s=open('/tmp/scr/t_map.js').read()
a=s.split("const pads=")[0]
a=a.replace("console:{log(){}","console:{log(t){logs.push(t)}").replace("let now=1e6","let logs=[],now=1e6")
# moteur simule : clear et loaded_effect comme Mixxx, reponse en fin de script
a=a.replace("setValue(g,n,v){","setValue(g,n,v){if(n==='clear'){if(v>0&&ctl[g+'loaded_effect']){ctl[g+'loaded_effect']=0;ctl[g+'button_parameter1']=0;clears.push(g)}return}if(n==='loaded_effect'&&!(v>0))return;")
a=a.replace("let logs=[]","let clears=[],logs=[]")
a=a.replace("P.init('id',false)","ctl['[Mondj]beatfx_effect']=30;for(const [u,i,e] of [[1,2,7],[1,3,8],[1,4,7]])ctl[`[EffectRack1_EffectUnit${u}_Effect${i}]loaded_effect`]=e;P.init('id',false)")
b=r"""
const U='[EffectRack1_EffectUnit1]',S='[EffectRack1_EffectUnit1_Effect1]';const L=g=>ctl[g+'loaded_effect']||0;const c0=128+16;
ok([2,3,4].every(i=>!L(`[EffectRack1_EffectUnit1_Effect${i}]`)),'effets caches enleves a l ouverture');
ok(L('[EffectRack1_EffectUnit3_Effect1]')>0&&L('[EffectRack1_EffectUnit4_Effect1]')>0,'effets des pads toujours la');
P.beatFxChannel(0,P.beatFxNote.channel,127);P.beatFxSelect(0,P.beatFxNote.select+2,127);avance(1500);
ok(L(S)===30&&ctl[S+'parameter1']===2,'MT DELAY charge');P.beatFxOn(0,0,127);P.beatFxOn(0,0,0);avance(500);ok(ctl[S+'button_parameter1']===1,'ON');
for(let d=1;d<=4;d++)ctl[`[Channel${d}]play`]=1;clears=[];let brake=0;engine.brake=()=>brake++;ctl['[EffectRack1_EffectUnit2]group_[Channel3]_enable']=1;
const vol=JSON.stringify(Object.entries(ctl).filter(([k])=>/\[Channel\d\](play|volume|pregain|rate)/.test(k)));
sent=[];P.releaseFx(0,0,127);P.releaseFx(0,0,0);ok(L(S)===0&&clears.includes(S),'secours : effet enleve');ok(ctl[U+'enabled']===0&&!P.beatFx.on,'   unite eteinte, voyant OFF');
ok(sent.some(m=>m[0]===0x94&&m[1]===0x4D&&m[2]===0),'   OFF envoye au DDJ');avance(1500);
ok(L(S)===30&&ctl[S+'parameter1']===2&&!ctl[S+'button_parameter1'],'   MT DELAY recharge, a OFF');ok(ctl[U+'group_[Channel1]_enable']===1&&!ctl['[EffectRack1_EffectUnit2]group_[Channel3]_enable'],'   deck 1 rebranche, unite 2 debranchee');
ok(brake===0&&vol===JSON.stringify(Object.entries(ctl).filter(([k])=>/\[Channel\d\](play|volume|pregain|rate)/.test(k))),'   la musique continue, volumes intacts');
P.beatFxOn(0,0,127);P.beatFxOn(0,0,0);avance(600);ok(ctl[S+'button_parameter1']===1&&ctl[U+'enabled']===1,'   ON remarche apres');P.beatFxOn(0,0,127);P.beatFxOn(0,0,0);avance(1500);ok(!ctl[S+'button_parameter1'],'OFF');
ctl[S+'button_parameter1']=1;avance(1600);ok(ctl[S+'button_parameter1']===0&&logs.some(l=>/DESACCORD/.test(l)),'surveillance eteint un effet reste ON');
for(let p=0;p<14;p++){P.beatFxSelect(0,P.beatFxNote.select+p,127);avance(300);P.releaseFx(0,0,127);avance(1200);P.beatFxOn(0,0,127);P.beatFxOn(0,0,0);avance(3000);P.beatFxOn(0,0,127);P.beatFxOn(0,0,0);avance(300);P.beatFxSelect(0,P.beatFxNote.select+(p+1)%14,127);avance(1200)}
ok([2,3,4].every(i=>!L(`[EffectRack1_EffectUnit1_Effect${i}]`)),'les 14 effets, secours sur chacun : rien de cache');console.log(logs.filter(l=>/ETAT|SECOURS/.test(l)).slice(0,5).join('\n'));
"""
open('/tmp/scr/t_sec.js','w').write(a+b)
