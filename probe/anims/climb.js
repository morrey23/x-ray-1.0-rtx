// node climb.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds a climb on a thing that is as high as his chest, no library of the three games has one.
// norm_climb_0, 1, 2 for things of HEIGHTS : he squats, leans on the edge with his left hand, jumps, his right foot comes on the top and then the left one, he rises. The weapon stays in his right hand.
// The object carries him : it goes along way() and rise(), the same curves are in smart_cover.cpp. He begins FACE metres before the thing and ends WAY metres farther, both feet come at once to where they stand at the end.
const B=require('./body.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node climb.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const {add,sub,mulv,mix,only,at,inv,rot,smooth}=B,{bones,parent,local,world,limb,follow,push,write}=B.open(lib,visual);
const X=[1,0,0],DEG=Math.PI/180,HEIGHTS=[1.1,1.4,1.7],LENGTH=1.5,FACE=.55,WAY=1.1;
const part=(t,a,b)=>smooth(Math.max(0,Math.min(1,(t-a)/(b-a)))),way=t=>part(t,.2,1),rise=t=>part(t,.3,.85);
const keyed=(keys,t)=>{let i=keys.findIndex(k=>k[0]>=t-1e-6);if(i<0)return keys[keys.length-1][1];if(i<1)return keys[0][1];const a=keys[i-1],b=keys[i],q=smooth((t-a[0])/(b[0]-a[0]));return Array.isArray(a[1])?mix(a[1],b[1],q):a[1]+(b[1]-a[1])*q;};
const climb=H=>{const base=local('norm_torso_2_aim_0',0),wb=world(base),there=[0,H,WAY],foot={l:wb.bip01_l_foot,r:wb.bip01_r_foot},hand=wb.bip01_l_hand,P=wb.bip01_pelvis;
 // where they are over the floor that he starts from
 const PELVIS=[[0,P.c],[.22,add(P.c,[0,-.22,.05])],[.38,add(P.c,[0,.12,.18])],[.65,[P.c[0],H+.5,FACE+.05]],[.85,[P.c[0],H+.55,FACE+.35]],[1.05,[P.c[0],H+.62,WAY-.03]],[LENGTH,add(P.c,there)]];
 const FOOT={r:[[0,foot.r.c],[.3,foot.r.c],[.48,[.16,.55*H,.12]],[.6,[.14,H+.24,FACE-.05]],[.72,add(foot.r.c,there)]],
  l:[[0,foot.l.c],[.36,foot.l.c],[.62,[-.13,.5*H,.15]],[.82,[-.13,H+.24,FACE-.08]],[1,add(foot.l.c,there)]]};
 const HOLDS=[.03,.18,.82,1.25],HAND=[[.18,[-.3,H+.14,FACE-.14]],[.3,[-.27,H+.05,FACE+.1]],[.82,[-.27,H+.05,FACE+.1]]];	// it leaves the weapon, is over the edge, leaves the edge, holds the weapon again
 const lean=t=>keyed([[0,0],[.22,18],[.4,22],[.7,38],[1,24],[LENGTH,0]],t),toe=s=>t=>keyed(s==='r'?[[0,0],[.3,0],[.48,35],[.6,-5],[.72,0]]:[[0,0],[.36,0],[.62,45],[.82,10],[1,0]],t);
 const reach=(w,l,names,m,pole)=>{const [a,b,c]=names,r=limb(w,a,b,c,m.c,pole);w[c]=at(m,r.end);follow(w,l,c);for(const n of names)l[n]=F.mul(inv(w[parent[n]]),w[n]);};
 return[...Array(Math.round(LENGTH*30)+1).keys()].map(f=>{const t=f/30,own=[0,H*rise(t),WAY*way(t)],l={...base},w={...wb};
  w.bip01_pelvis=at(F.mul(rot(X,lean(t)*DEG),only(P)),keyed(PELVIS,t));follow(w,l,'bip01_pelvis');
  for(const s of ['l','r'])reach(w,l,['thigh','calf','foot'].map(n=>`bip01_${s}_${n}`),at(F.mul(rot(X,toe(s)(t)*DEG),only(foot[s])),keyed(FOOT[s],t)),s==='l'?[-.25,.35,1]:[.3,.35,1]);
  const lean_on=Math.min(part(t,HOLDS[0],HOLDS[1]),1-part(t,HOLDS[2],HOLDS[3]));
  if(lean_on>0){const holds=w.bip01_l_hand;reach(w,l,['upperarm','forearm','hand'].map(n=>`bip01_l_${n}`),at(B.turned(holds,F.mul(rot(X,25*DEG),only(hand)),.5*lean_on),mix(holds.c,keyed(HAND,t),lean_on)),[-1,-.2,-.4]);}
  l.bip01_pelvis=at(w.bip01_pelvis,sub(w.bip01_pelvis.c,own));return l;});};
HEIGHTS.forEach((H,i)=>push(`norm_climb_${i}`,climb(H),2));
write(out);
