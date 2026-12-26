// node crawl.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds a crawl of a badly wounded man, neither game has one.
// Our library has to be joined with the one of Call of Pripyat first (merge.js) : the body is taken from the man who lies there with a rifle, the arms and the legs are made anew.
// The arms pull by turns, the left leg pushes, the right one drags; what touches the floor stays where it is while the body goes SPEED metres a second (wound_crawl_speed in m_stalker.ltx).
// For each of the three poses of the scheme of the wounded : wounded_crawl_in_N, he turns on his belly; wounded_crawl_N, his head goes first; wounded_crawl_out_N, back into the pose.
// The one who fights on fires from his belly with the motions of a man who lies with a rifle, turned to where his head lies in that pose :
// wounded_attack_in_N and wounded_attack_out_N from and to the crawl, wounded_attack_N he aims, wounded_attack_shoot_N, wounded_reload_N.
const B=require('./body.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node crawl.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const POSES=['waunded_1_idle_0','wounded_2_idle_0','wounded_3_idle_0'],LIES='loophole_10_attack_idle_0',HANDS=['wounded_3_out',28,40];	// the frames where the left and the right hand are on the floor
const PERIOD=2.4,STROKE=.42,SPEED=STROKE/(PERIOD/2),WAY=48,AIM_WAY=24;	// seconds, metres, frames of the way in and out
const AIMS='loophole_9_attack_idle_0',SHOOTS='loophole_9_attack_shoot_0',RELOADS='loophole_9_reload_0';
const {sub,add,mulv,nrm,mix,only,at,inv,rot,Y,smooth,turned}=B,{bones,parent,motion,local,world,limb,follow,low,push,moved,write}=B.open(lib,visual);
const heading=w=>{const h=sub(w.bip01_head.c,w.bip01_pelvis.c);return Math.atan2(h[0],h[2]);};
const TAU=Math.PI*2,N=Math.round(PERIOD*30);
const hand=(f,s)=>{const l=local(HANDS[0],f),w=world(l),v=sub(w['bip01_'+s+'_hand'].c,w['bip01_'+s+'_forearm'].c);return{l,m:only(w['bip01_'+s+'_hand']),yaw:Math.atan2(v[0],v[2])};};
const HAND={l:hand(HANDS[1],'l'),r:hand(HANDS[2],'r')},base=local(LIES,0),wb=world(base),straight=F.mul(rot(Y,-heading(wb)),only(wb.bip01_pelvis));
const step=(p,front)=>{p=((p%1)+1)%1;return p<.5?{z:front-STROKE*p*2,up:0}:{z:front-STROKE+STROKE*smooth(p*2-1),up:Math.sin((p*2-1)*Math.PI)};};	// on the floor it goes back with the speed of the body
const loop=(turn,x,z)=>[...Array(N).keys()].map(f=>{const t=f/N,s=Math.sin(TAU*t),l={...base},w={};w.bip01_pelvis=at(F.mul(rot(Y,.09*s),F.mul(rot([0,0,1],.10*s),straight)),[.02*s,.135+.01*Math.cos(2*TAU*t),0]);follow(w,l,'bip01_pelvis');
 for(const [s1,sg,ph] of [['r',1,0],['l',-1,.5]]){const q=step(t+ph,.98),n=k=>'bip01_'+s1+'_'+k;const r=limb(w,n('upperarm'),n('forearm'),n('hand'),[sg*(.24+.05*q.up),.035+.11*q.up,q.z],[sg,-.10+.35*q.up,-.12]);
  w[n('hand')]=at(F.mul(rot(Y,-sg*.25-HAND[s1].yaw),F.mul(rot([1,0,0],-.5*q.up),HAND[s1].m)),r.end);for(const b of bones)if(b.startsWith('bip01_'+s1+'_finger'))l[b]=HAND[s1].l[b];follow(w,l,n('hand'));}
 const foot=(s1,target,pole)=>{const n=k=>'bip01_'+s1+'_'+k,r=limb(w,n('thigh'),n('calf'),n('foot'),target,pole);w[n('foot')]=at(F.mul(r.R2,only(w[n('foot')])),r.end);follow(w,l,n('foot'));};
 const q=step(t+.45,-.42);foot('l',[-.30-.06*q.up,.07+.05*q.up,q.z],[-1,.25,.3]);foot('r',[.16+.02*s,.08,-.80+.02*Math.cos(TAU*t)],[.6,.5,.1]);
 const M=rot(Y,turn),r={};for(const b of bones){w[b]=F.mul(M,w[b]);w[b].c=add(w[b].c,[x,0,z]);}for(const b of bones)r[b]=w[parent[b]]?F.mul(inv(w[parent[b]]),w[b]):w[b];return r;});
// from one pose to another, nothing goes through the floor
const between=(a,b,count)=>{const floor=Math.min(low(world(a)),low(world(b)));return[...Array(count).keys()].map(f=>{const t=smooth(f/(count-1)),l={};for(const n of bones)l[n]={...turned(a[n],b[n],t),c:add(a[n].c,mulv(sub(b[n].c,a[n].c),t))};l.bip01_pelvis.c[1]+=Math.max(0,floor-low(world(l)));return l;});};
// a motion of the one who lies with a rifle, at its beginning his head looks forward and the pelvis is at the middle
const AIM=world(local(AIMS,0)),straighten=l=>moved(moved(l,0,-AIM.bip01_pelvis.c[0],-AIM.bip01_pelvis.c[2]),-heading(AIM),0,0),lying=name=>[...Array(motion(name).length).keys()].map(f=>straighten(local(name,f)));
// the body lies on the floor and the hands go over it straight from one place to the other
const hands_between=(a,b,count)=>{const wa=world(a),wb=world(b);return between(a,b,count).map((l,f)=>{const t=smooth(f/(count-1));l.bip01_pelvis.c=mix(a.bip01_pelvis.c,b.bip01_pelvis.c,t);const w=world(l);
 for(const s of ['l','r']){const n=k=>'bip01_'+s+'_'+k,arm=['upperarm','forearm','hand'].map(n),side=v=>nrm(sub(v[arm[1]].c,mix(v[arm[0]].c,v[arm[2]].c,.5)));if(f===0||f===count-1)continue;const target=mix(wa[arm[2]].c,wb[arm[2]].c,t);target[1]+=.05*Math.sin(Math.PI*t);
  const r=limb(w,...arm,target,mix(side(wa),side(wb),t));w[arm[2]]=at(turned(wa[arm[2]],wb[arm[2]],t),r.end);for(const k of arm)l[k]=F.mul(inv(w[parent[k]]),w[k]);}return l;});};
POSES.forEach((pose,i)=>{const a=local(pose,0),wa=world(a),turn=heading(wa),x=wa.bip01_pelvis.c[0],z=wa.bip01_pelvis.c[2],move=loop(turn,x,z),b=move[0],way=between(a,b,WAY),there=ls=>ls.map(l=>moved(l,turn,x,z)),aim_way=there(hands_between(loop(0,0,0)[0],lying(AIMS)[0],AIM_WAY));
 push('wounded_crawl_in_'+(i+1),way,2);push('wounded_crawl_'+(i+1),move,0);push('wounded_crawl_out_'+(i+1),[...way].reverse(),2);
 push('wounded_attack_in_'+(i+1),aim_way,2);push('wounded_attack_'+(i+1),there(lying(AIMS)),0);push('wounded_attack_shoot_'+(i+1),there(lying(SHOOTS)),0);push('wounded_reload_'+(i+1),there(lying(RELOADS)),2);push('wounded_attack_out_'+(i+1),[...aim_way].reverse(),2);console.log(pose,'the head lies at',(turn*180/Math.PI).toFixed(0),'degrees');});
console.log('wound_crawl_speed',SPEED.toFixed(2));write(out);
