// node kick.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds a kick forward with whatever is in the hands, no library of the three games has one.
// norm_kick_N for every object slot that has a blow (norm_facer_N_0). He stands as when he aims, his right foot that is behind goes up, straight forward with the sole to the thing, and back;
// the left one stays where it is, the hands keep the weapon. The sole meets the thing at HIT seconds, REACH metres before him : the same numbers are in stalker_thing_actions.cpp and ai_stalker_things.cpp.
const B=require('./body.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node kick.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const {add,sub,mulv,mix,only,at,inv,rot,Y,smooth,turned}=B,{bones,parent,motion,local,world,limb,follow,push,write}=B.open(lib,visual);
const X=[1,0,0],DEG=Math.PI/180,LENGTH=.9;
// [seconds, the right ankle, the pitch of its foot, how far it is turned forward, the pelvis against its own place, its pitch]; the ankle at the ends is where he stands
const KEYS=[[0,null,0,0,[0,0,0],0],[.12,[.15,.36,-.16],25,.7,[-.05,0,.02],0],[.22,[.10,.52,.18],-35,1,[-.07,.02,.05],-4],[.33,[.05,.46,.86],-72,1,[-.07,-.01,.15],-12],[.40,[.05,.45,.86],-72,1,[-.07,-.01,.15],-12],
 [.56,[.12,.42,.20],-30,1,[-.05,.01,.07],-5],[.74,[.18,.22,-.18],5,.5,[-.02,0,.02],0],[LENGTH,null,0,0,[0,0,0],0]];
const HIT=.33,REACH=.95;
const kick=stance=>{const base=local(stance,0),wb=world(base),foot={l:wb.bip01_l_foot,r:wb.bip01_r_foot},pelvis=wb.bip01_pelvis,yaw=Math.atan2(foot.r.k[0],foot.r.k[2]),keys=KEYS.map(k=>[k[0],k[1]||foot.r.c,...k.slice(2)]);
 const leg=(w,l,s,m,pole)=>{const n=k=>`bip01_${s}_${k}`,r=limb(w,n('thigh'),n('calf'),n('foot'),m.c,pole);w[n('foot')]=at(m,r.end);follow(w,l,n('foot'));for(const b of ['thigh','calf','foot'].map(n))l[b]=F.mul(inv(w[parent[b]]),w[b]);};
 return[...Array(Math.round(LENGTH*30)+1).keys()].map(f=>{const t=f/30;let i=keys.findIndex(k=>k[0]>=t-1e-6);if(i<1)i=f?keys.length-1:1;const a=keys[i-1],b=keys[i],q=smooth(Math.max(0,Math.min(1,(t-a[0])/(b[0]-a[0])))),num=k=>a[k]+(b[k]-a[k])*q;
  const l={...base},w={...wb};w.bip01_pelvis=at(F.mul(rot(X,num(5)*DEG),only(pelvis)),add(pelvis.c,mix(a[4],b[4],q)));l.bip01_pelvis=w.bip01_pelvis;follow(w,l,'bip01_pelvis');
  leg(w,l,'l',foot.l,[-.15,.25,1]);leg(w,l,'r',at(F.mul(rot(X,num(2)*DEG),F.mul(rot(Y,-yaw*num(3)),only(foot.r))),mix(a[1],b[1],q)),[.35,.6,1]);return l;});};
for(const slot of [0,1,2,3,4,8,9,10]){const frames=kick(`norm_torso_${slot}_aim_0`);push(`norm_kick_${slot}`,frames,2);
 if(slot===2){const w=world(frames[Math.round(HIT*30)]);console.log('at',HIT,'s the ankle is at',w.bip01_r_foot.c.map(v=>v.toFixed(2)).join(' '),'the toe at',w.bip01_r_toe0.c.map(v=>v.toFixed(2)).join(' '),'the thing has to be',REACH,'m before him');}}
write(out);
