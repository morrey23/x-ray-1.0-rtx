// node drag.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds a man who drags a wounded comrade by the straps at his shoulders, and the one who is dragged. None of the three games has it.
// The one who drags stands at the head of the other one, looks as he does over his feet, and goes backwards : bent, short steps, the way behind him over his left shoulder once in a while.
// norm_drag_in_S, norm_drag_S, norm_drag_out_S : S 0 both hands hold, the weapon is on his back; 1 the left one holds, a pistol in the right one looks over the wounded; 2 the same with a rifle at his side.
// The wounded lies on his back, his shoulders are lifted, his heels are on the floor : wounded_drag_in_N, wounded_drag_N, wounded_drag_out_N from and to the pose N of the scheme, he holds his wound;
// wounded_drag_aim_N_S, wounded_drag_shoot_N_S, wounded_drag_reload_N_S he fires over his feet with a pistol (1) or with a longer weapon (2).
// The engine corrects all of it in every frame, see dragged_body.cpp : the hands come to the straps of that very man, the body to the height of the floor and to the way it is dragged.
const B=require('./body.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node drag.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const {sub,add,mulv,dot,nrm,cross,mix,only,at,inv,rot,Y,smooth,turned}=B,{bones,parent,L,motion,local,world,limb,follow,low,push,moved,write}=B.open(lib,visual);
const X=[1,0,0],Z=[0,0,1],DEG=Math.PI/180,TAU=Math.PI*2,FPS=30;
const TORSO=['bip01_spine','bip01_spine1','bip01_spine2','bip01_neck','bip01_head'],POSES=['waunded_1_idle_0','wounded_2_idle_0','wounded_3_idle_0'];
const n=(s,k)=>`bip01_${s}_${k}`,turn=(ax,deg,m)=>F.mul(rot(ax,deg*DEG),m);
// a bone of the back that looks to +Z and stands upright : along it, to the left, forward
const UPRIGHT={i:[0,1,0],j:[-1,0,0],k:[0,0,1],c:[0,0,0]};
// how rot turns about X : an upright one goes back when the angle is less than 0
const pitch=(m,deg)=>turn(X,deg,m);if(F.dir(rot(X,.1),[0,1,0])[2]<0)throw Error('the other way round');
const RELAXED=local('norm_torso_0_aim_0',0),RIFLE=local('norm_torso_2_aim_0',0),PISTOL=local('norm_torso_1_aim_0',0),SIDE=local('cr_torso_2_check_corps_0',0);
const fingers=(l,s,from)=>{for(const b of bones)if(b.startsWith(`bip01_${s}_finger`))l[b]=from[b];};
// the back : the pelvis at a place and the angle of every bone, 0 upright, less than 0 back; the arms and the legs go along as they are
const back=(l,place,angles,sway=0,yaws=[0,0,0,0,0,0])=>{l={...l};const w={},set=(b,k)=>turn(Z,sway,turn(Y,yaws[k],pitch(UPRIGHT,angles[k])));w.bip01_pelvis=at(set('',0),place);l.bip01_pelvis=w.bip01_pelvis;
 TORSO.forEach((b,k)=>{const p=w[parent[b]];w[b]=at(set(b,k+1),F.mul(p,l[b]).c);l[b]=F.mul(inv(p),w[b]);});return{l,w:world(l)};};
// a limb reaches a place, the locals follow it
const reach=(w,l,names,m,pole)=>{const r=limb(w,...names,m.c,pole);w[names[2]]=at(m,r.end);follow(w,l,names[2]);for(const b of names)l[b]=F.mul(inv(w[parent[b]]),w[b]);};
const arm=(w,l,s,m,pole)=>reach(w,l,['upperarm','forearm','hand'].map(k=>n(s,k)),m,pole),leg=(w,l,s,m,pole)=>reach(w,l,['thigh','calf','foot'].map(k=>n(s,k)),m,pole);
// a hand : where its fingers look and where its palm does
const hand=(along,palm,c)=>{const i=nrm(along),k=nrm(sub(palm,mulv(i,dot(palm,i))));return{i,j:cross(k,i),k,c};};
const foot=(sole,toe,c)=>{const i=nrm(sole),k=nrm(sub(toe,mulv(i,dot(toe,i))));return{i,j:cross(k,i),k,c};};	// both feet : down, to the right, forward

//////////////////////////////////////////////////////////////////////////
// the one who is dragged. The pelvis is over the object, his feet look to +Z
//////////////////////////////////////////////////////////////////////////
const LYING=[0,.13,0],LIES=[-76,-64,-50,-40,-22,-8],PERIOD=4;	// degrees : from the pelvis to the head
const lie=(t,arms)=>{const q=Math.sin(TAU*t),{l,w}=back(RELAXED,LYING,LIES.map((a,k)=>a+(k>3?3*Math.sin(TAU*t+1):.7*q)),1.5*q);
 for(const [s,sg] of [['l',-1],['r',1]])leg(w,l,s,foot([sg*.25,-.1,1],[sg*.45,1,.1],[sg*(.13+.012*q),.075,s==='l'?.80:.85]),[sg*.35,1,0]);
 arms(w,l,t);return l;};
const chest=w=>{const c=k=>w['bip01_'+k].c,up=nrm(sub(c('spine2'),c('pelvis')));return{up,front:nrm(sub(w.bip01_spine1.k,mulv(up,dot(w.bip01_spine1.k,up)))),c};};
// the left hand presses the belly, the right one lies over it
const holds=(w,l,t)=>{const {up,front,c}=chest(w),belly=mix(c('pelvis'),c('spine2'),.38),breath=.006*Math.sin(TAU*t*2);
 for(const [s,sg,high,over] of [['l',-1,0,.165],['r',1,.09,.18]]){fingers(l,s,RELAXED);arm(w,l,s,hand(add([-sg*.95,0,0],mulv(up,.25)),mulv(front,-1),add(add(belly,mulv(up,high)),add(mulv(front,over+breath),[sg*.13,0,0]))),[sg*.7,-.6,-.5]);}};
// the hands and the weapon as they are when he stands, moved to his shoulders and lifted a little; he aims along Z
const aims=(from,lift)=>{const f=world(from),c=mix(f.bip01_l_upperarm.c,f.bip01_r_upperarm.c,.5);return(w,l,t,kick=0)=>{const s0=mix(w.bip01_l_upperarm.c,w.bip01_r_upperarm.c,.5),breath=.004*Math.sin(TAU*t*2);
 for(const [s,sg] of [['r',1],['l',-1]]){fingers(l,s,from);const h=f[n(s,'hand')],q=turn(X,-2.5*kick,only(h));arm(w,l,s,at(q,add(s0,add(sub(h.c,c),[0,lift+breath+.012*kick,-.03*kick]))),[sg*.8,-.5,-.2]);}};};
const AIMS={1:aims(PISTOL,-.02),2:aims(RIFLE,.03)};
// the hands do what they do when he stands, against his chest
const reloads=name=>(w,l,f)=>{const m=local(name,f);for(const s of ['l','r'])for(const b of bones)if(b.startsWith(`bip01_${s}_`)&&!/thigh|calf|foot|toe/.test(b))l[b]=m[b];follow(w,l,'bip01_neck');};
const frames=(seconds,f)=>[...Array(Math.round(seconds*FPS)).keys()].map(f);
const DRAGGED={'':frames(PERIOD,f=>lie(f/FPS/PERIOD,holds))};
for(const s of [1,2]){DRAGGED['aim_'+s]=frames(PERIOD,f=>lie(f/FPS/PERIOD,AIMS[s]));DRAGGED['shoot_'+s]=frames(.2,f=>lie(0,(w,l,t)=>AIMS[s](w,l,t,[0,1,.8,.5,.25,.1][f])));
 const name=`norm_torso_${s}_reload_0`;DRAGGED['reload_'+s]=[...Array(motion(name).length).keys()].map(f=>lie(0,(w,l)=>reloads(name)(w,l,f)));}
const heading=w=>{const h=sub(w.bip01_head.c,w.bip01_pelvis.c);return Math.atan2(h[0],h[2]);};
// nothing goes through the floor on the way from one pose to another
const between=(a,b,count)=>{const floor=Math.min(low(world(a)),low(world(b)));return[...Array(count).keys()].map(f=>{const t=smooth(f/(count-1)),l={};for(const k of bones)l[k]={...turned(a[k],b[k],t),c:add(a[k].c,mulv(sub(b[k].c,a[k].c),t))};l.bip01_pelvis.c[1]+=Math.max(0,floor-low(world(l)));return l;});};

//////////////////////////////////////////////////////////////////////////
// the one who drags. The straps are GRIP before him, HEIGHT over the floor
//////////////////////////////////////////////////////////////////////////
const GRIP=.70,HEIGHT=.52,STEP=.8,STANCE=.6,STROKE=.46,CYCLES=5,WAY=.7;	// metres, seconds of two steps, the part of them that a foot stands, how far it goes back under him, seconds of the way in and out
const STANDS=[22,42,62,60,28,8],PELVIS=.74;
const walk=(S,f)=>{const t=f/FPS,p=t/STEP,q=TAU*p,glance=smooth(Math.max(0,Math.min(1,1-Math.abs(t-2.6)/.7,1)));	// he looks where he goes
 const own=S===0?RELAXED:S===1?PISTOL:SIDE,{l,w}=back(own,[.03*Math.sin(q),PELVIS+.018*Math.cos(2*q),0],STANDS.map((a,k)=>a-(k>3?12*glance:0)),2*Math.sin(q),[0,0,-6,-10,-40,-80].map((a,k)=>a*glance+(k?0:3*Math.sin(q))));
 for(const [s,sg,ph] of [['l',-1,0],['r',1,.5]]){const u=((p+ph)%1+1)%1,stands=u<STANCE,v=stands?u/STANCE:(u-STANCE)/(1-STANCE),z=stands?STROKE*(v-.5):STROKE*(.5-smooth(v)),up=stands?0:.09*Math.sin(Math.PI*v),toe=stands?(v>.8?-14*(v-.8)/.2:0):-14+(14+20)*smooth(Math.min(1,v*1.4))-20*smooth(Math.max(0,(v-.7)/.3));
  leg(w,l,s,at(turn(X,toe,turn(Y,sg*14,foot([0,-1,0],[0,0,1],[0,0,0]))),[sg*.14,.14+up,z-.06]),[sg*.3,.2,1]);}
 const pull=.012*Math.sin(2*q),strap=(s,sg)=>{fingers(l,s,RIFLE);arm(w,l,s,hand([-sg*.15,-.55,.8],[-sg*.1,-.8,-.55],[sg*.115,HEIGHT+pull,GRIP]),[sg*.9,-.1,-.4]);};
 strap('l',-1);if(S===0)strap('r',1);
 if(S===1){const h=world(PISTOL)[n('r','hand')];fingers(l,'r',PISTOL);arm(w,l,'r',at(h,add(w.bip01_r_upperarm.c,[-.02,.06,.44])),[.7,-.7,0]);}
 if(S===2){const s=world(SIDE),h=s[n('r','hand')];fingers(l,'r',SIDE);arm(w,l,'r',at(turn(Y,-24,turn(X,8,h)),add(w.bip01_r_upperarm.c,[.17,-.28,.05])),[.8,-.1,-.8]);}
 return l;};
// when a foot stands, the engine puts it on the floor then
const SECONDS=STEP*CYCLES,marks=[['Left foot',0],['Right foot',.5]].map(([name,ph])=>{const at=[];for(let k=-1;k<=CYCLES;k++){const a=Math.max(0,(k-ph)*STEP),z=Math.min(SECONDS,(k-ph+STANCE)*STEP);if(z>a)at.push([a,z]);}return{name,at,eol:'\r\n'};});
for(const S of [0,1,2]){const loop=frames(SECONDS,f=>walk(S,f)),stands=[RELAXED,PISTOL,RIFLE][S],way=between(stands,loop[0],Math.round(WAY*FPS)+1);push('norm_drag_in_'+S,way,2);push('norm_drag_'+S,loop,16);L.defs[L.defs.length-1].marks=marks;push('norm_drag_out_'+S,[...way].reverse(),2);
 const w=world(loop[0]);console.log('norm_drag_'+S,'the left hand',w.bip01_l_hand.c.map(v=>v.toFixed(2)).join(' '),'shoulder',w.bip01_l_upperarm.c.map(v=>v.toFixed(2)).join(' '));}
console.log('the feet carry him',(STROKE/(STEP*STANCE)).toFixed(2),'metres a second');
POSES.forEach((pose,i)=>{const a=local(pose,0),wa=world(a),head=heading(wa),x=wa.bip01_pelvis.c[0],z=wa.bip01_pelvis.c[2],there=ls=>ls.map(l=>moved(l,head+Math.PI,x,z)),N=i+1,drag=there(DRAGGED['']),way=between(a,drag[0],Math.round(1.2*FPS)+1);
 push('wounded_drag_in_'+N,way,2);push('wounded_drag_'+N,drag,0);push('wounded_drag_out_'+N,[...way].reverse(),2);
 for(const s of [1,2]){push(`wounded_drag_aim_${N}_${s}`,there(DRAGGED['aim_'+s]),0);push(`wounded_drag_shoot_${N}_${s}`,there(DRAGGED['shoot_'+s]),0);push(`wounded_drag_reload_${N}_${s}`,there(DRAGGED['reload_'+s]),2);}
 if(!i){const w=world(DRAGGED[''][0]);console.log('the neck of the wounded',w.bip01_neck.c.map(v=>v.toFixed(2)).join(' '),'shoulders',w.bip01_l_upperarm.c.map(v=>v.toFixed(2)).join(' '),'lowest',low(w).toFixed(2));}});
write(out);
