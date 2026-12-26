// node wounded.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds what a wounded man does and neither game has : he crawls, fires from the ground and heals himself.
// Our library has to be joined with the one of Call of Pripyat first (merge.js) : the body is taken from the man who lies there with a rifle, the arms and the legs are made anew.
// The arms pull by turns, the left leg pushes, the right one drags; what touches the floor stays where it is while the body goes SPEED metres a second (wound_crawl_speed in m_stalker.ltx).
// For each of the three poses of the scheme of the wounded : wounded_crawl_in_N, he turns on his belly; wounded_crawl_N, his head goes first; wounded_crawl_out_N, back into the pose.
// The one who fights on fires from his belly with the motions of a man who lies with a rifle, turned to where his head lies in that pose :
// wounded_attack_in_N and wounded_attack_out_N from and to the crawl, wounded_attack_N he aims, wounded_attack_shoot_N, wounded_reload_N.
// The one who heals himself does it with his left hand, whatever is in the right one stays there : wounded_medkit_N and wounded_bandage_N in that pose, cr_medkit_0 and cr_bandage_0
// on one knee. The hand takes something from the belt, holds it before the chest, and presses it to the thigh or winds it round; it ends where it has begun.
const fs=require('fs');const O=require('./omf.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node wounded.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const POSES=['waunded_1_idle_0','wounded_2_idle_0','wounded_3_idle_0'],LIES='loophole_10_attack_idle_0',HANDS=['wounded_3_out',28,40];	// the frames where the left and the right hand are on the floor
const PERIOD=2.4,STROKE=.42,SPEED=STROKE/(PERIOD/2),WAY=48,AIM_WAY=24;	// seconds, metres, frames of the way in and out
const AIMS='loophole_9_attack_idle_0',SHOOTS='loophole_9_attack_shoot_0',RELOADS='loophole_9_reload_0';
// the skeleton
const g=fs.readFileSync(visual);const chunk=(b,s,e,id)=>{for(let p=s;p+8<=e;){const i=b.readUInt32LE(p)&0x7fffffff,z=b.readUInt32LE(p+4);if(i===id)return[p+8,p+8+z];p+=8+z;}};const str=p=>{let q=p;while(g[q])q++;return[g.toString('latin1',p,q).toLowerCase(),q+1];};
const bones=[],parent={},kids={};{let [p]=chunk(g,0,g.length,13);const n=g.readUInt32LE(p);p+=4;for(let i=0;i<n;i++){let a,c;[a,p]=str(p);[c,p]=str(p);p+=60;bones.push(a);parent[a]=c;}}for(const b of bones)(kids[parent[b]]=kids[parent[b]]||[]).push(b);
const L=O.read(lib),index=b=>L.bones.findIndex(n=>n.toLowerCase()===b),motion=n=>L.motions.find(m=>m.name.toLowerCase()===n);
const local=(n,f)=>{const m=motion(n);if(!m)throw Error('no motion '+n);const r={};for(const b of bones)r[b]=F.at(O.track(m.keys[index(b)],m.length),f);return r;};
const world=l=>{const w={};for(const b of bones)w[b]=w[parent[b]]?F.mul(w[parent[b]],l[b]):l[b];return w;};
// vectors and matrices
const sub=(a,b)=>a.map((v,i)=>v-b[i]),add=(a,b)=>a.map((v,i)=>v+b[i]),mulv=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),len=a=>Math.hypot(...a),nrm=a=>mulv(a,1/(len(a)||1)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]];
const only=m=>({...m,c:[0,0,0]}),at=(m,c)=>({...m,c}),inv=m=>{const r={i:[m.i[0],m.j[0],m.k[0]],j:[m.i[1],m.j[1],m.k[1]],k:[m.i[2],m.j[2],m.k[2]],c:[0,0,0]};r.c=mulv(F.dir(r,m.c),-1);return r;};
const rot=(ax,a)=>{const [x,y,z]=nrm(ax),c=Math.cos(a),s=Math.sin(a),t=1-c;return{i:[t*x*x+c,t*x*y+s*z,t*x*z-s*y],j:[t*x*y-s*z,t*y*y+c,t*y*z+s*x],k:[t*x*z+s*y,t*y*z-s*x,t*z*z+c],c:[0,0,0]};};const Y=[0,1,0];
const heading=w=>{const h=sub(w.bip01_head.c,w.bip01_pelvis.c);return Math.atan2(h[0],h[2]);};
const basis=(d,n)=>{const x=nrm(d),z=nrm(n);return{i:x,j:cross(z,x),k:z,c:[0,0,0]};};
// a limb a - b - c : c comes to the target, the bend looks to the pole and stays above the floor
const bend=(w,a,b,c,target,pole)=>{const A=w[a].c,la=len(sub(w[b].c,A)),lb=len(sub(w[c].c,w[b].c)),d=Math.min(len(sub(target,A)),(la+lb)*.995),v=nrm(sub(target,A)),end=add(A,mulv(v,d)),cos=(la*la+d*d-lb*lb)/(2*la*d);
 const B=add(add(A,mulv(v,la*cos)),mulv(nrm(sub(pole,mulv(v,dot(pole,v)))),la*Math.sqrt(Math.max(0,1-cos*cos))));const o1=sub(w[b].c,A),o2=sub(w[c].c,w[b].c),n0=cross(o1,o2),n1=cross(sub(B,A),sub(end,B));
 const R1=F.mul(basis(sub(B,A),n1),inv(basis(o1,n0))),R2=F.mul(basis(sub(end,B),n1),inv(basis(o2,n0)));return{a:at(F.mul(R1,only(w[a])),A),b:at(F.mul(R2,only(w[b])),B),end,R2};};
const limb=(w,a,b,c,target,pole)=>{for(let k=0;;k+=.15){const r=bend(w,a,b,c,target,[pole[0],pole[1]+k,pole[2]]);if(r.b.c[1]>=.045||k>4){w[a]=r.a;w[b]=r.b;return r;}}};
const follow=(w,l,b)=>{for(const k of kids[b]||[]){w[k]=F.mul(w[b],l[k]);follow(w,l,k);}};
const smooth=x=>x*x*(3-2*x),TAU=Math.PI*2,N=Math.round(PERIOD*30);
const hand=(f,s)=>{const l=local(HANDS[0],f),w=world(l),v=sub(w['bip01_'+s+'_hand'].c,w['bip01_'+s+'_forearm'].c);return{l,m:only(w['bip01_'+s+'_hand']),yaw:Math.atan2(v[0],v[2])};};
const HAND={l:hand(HANDS[1],'l'),r:hand(HANDS[2],'r')},base=local(LIES,0),wb=world(base),straight=F.mul(rot(Y,-heading(wb)),only(wb.bip01_pelvis));
const step=(p,front)=>{p=((p%1)+1)%1;return p<.5?{z:front-STROKE*p*2,up:0}:{z:front-STROKE+STROKE*smooth(p*2-1),up:Math.sin((p*2-1)*Math.PI)};};	// on the floor it goes back with the speed of the body
const loop=(turn,x,z)=>[...Array(N).keys()].map(f=>{const t=f/N,s=Math.sin(TAU*t),l={...base},w={};w.bip01_pelvis=at(F.mul(rot(Y,.09*s),F.mul(rot([0,0,1],.10*s),straight)),[.02*s,.135+.01*Math.cos(2*TAU*t),0]);follow(w,l,'bip01_pelvis');
 for(const [s1,sg,ph] of [['r',1,0],['l',-1,.5]]){const q=step(t+ph,.98),n=k=>'bip01_'+s1+'_'+k;const r=limb(w,n('upperarm'),n('forearm'),n('hand'),[sg*(.24+.05*q.up),.035+.11*q.up,q.z],[sg,-.10+.35*q.up,-.12]);
  w[n('hand')]=at(F.mul(rot(Y,-sg*.25-HAND[s1].yaw),F.mul(rot([1,0,0],-.5*q.up),HAND[s1].m)),r.end);for(const b of bones)if(b.startsWith('bip01_'+s1+'_finger'))l[b]=HAND[s1].l[b];follow(w,l,n('hand'));}
 const foot=(s1,target,pole)=>{const n=k=>'bip01_'+s1+'_'+k,r=limb(w,n('thigh'),n('calf'),n('foot'),target,pole);w[n('foot')]=at(F.mul(r.R2,only(w[n('foot')])),r.end);follow(w,l,n('foot'));};
 const q=step(t+.45,-.42);foot('l',[-.30-.06*q.up,.07+.05*q.up,q.z],[-1,.25,.3]);foot('r',[.16+.02*s,.08,-.80+.02*Math.cos(TAU*t)],[.6,.5,.1]);
 const M=rot(Y,turn),r={};for(const b of bones){w[b]=F.mul(M,w[b]);w[b].c=add(w[b].c,[x,0,z]);}for(const b of bones)r[b]=w[parent[b]]?F.mul(inv(w[parent[b]]),w[b]):w[b];return r;});
const slerp=(a,b,t)=>{let d=dot(a,b);if(d<0){b=mulv(b,-1);d=-d;}if(d>.9995)return F.norm(add(a,mulv(sub(b,a),t)));const o=Math.acos(d);return add(mulv(a,Math.sin((1-t)*o)/Math.sin(o)),mulv(b,Math.sin(t*o)/Math.sin(o)));};
const low=w=>Math.min(...bones.map(b=>w[b].c[1]));
const push=(name,frames,flags)=>{if(motion(name))throw Error('it is there already '+name);const keys=L.bones.map(n=>{const b=n.toLowerCase();if(!bones.includes(b))throw Error('no bone '+n);let last=null;const R=[],T=[];for(const l of frames){let q=F.norm(F.quat(l[b]));if(last&&dot(q,last)<0)q=mulv(q,-1);last=q;R.push(q);T.push(l[b].c);}if(parent[b]&&T.every(t=>len(sub(t,T[0]))<.002))T.fill(T[0]);return O.pack(R,T);});
 L.defs.push({name,flags,part:65535,motion:L.motions.length,speed:1,power:1,accrue:4,falloff:4,marks:[]});L.motions.push({name,length:frames.length,keys});};
// from one pose to another, nothing goes through the floor
const between=(a,b,count)=>{const floor=Math.min(low(world(a)),low(world(b)));return[...Array(count).keys()].map(f=>{const t=smooth(f/(count-1)),l={};for(const n of bones)l[n]={...F.rotation(slerp(F.norm(F.quat(a[n])),F.norm(F.quat(b[n])),t)),c:add(a[n].c,mulv(sub(b[n].c,a[n].c),t))};l.bip01_pelvis.c[1]+=Math.max(0,floor-low(world(l)));return l;});};
// all of him at once
const moved=(l,turn,x,z)=>{const m=F.mul(rot(Y,turn),l.bip01_pelvis);return{...l,bip01_pelvis:{...m,c:add(m.c,[x,0,z])}};};
// a motion of the one who lies with a rifle, at its beginning his head looks forward and the pelvis is at the middle
const AIM=world(local(AIMS,0)),straighten=l=>moved(moved(l,0,-AIM.bip01_pelvis.c[0],-AIM.bip01_pelvis.c[2]),-heading(AIM),0,0),lying=name=>[...Array(motion(name).length).keys()].map(f=>straighten(local(name,f)));
// the body lies on the floor and the hands go over it straight from one place to the other
const hands_between=(a,b,count)=>{const wa=world(a),wb=world(b),mix=(p,q,t)=>add(mulv(p,1-t),mulv(q,t));return between(a,b,count).map((l,f)=>{const t=smooth(f/(count-1));l.bip01_pelvis.c=mix(a.bip01_pelvis.c,b.bip01_pelvis.c,t);const w=world(l);
 for(const s of ['l','r']){const n=k=>'bip01_'+s+'_'+k,arm=['upperarm','forearm','hand'].map(n),side=v=>nrm(sub(v[arm[1]].c,mix(v[arm[0]].c,v[arm[2]].c,.5)));if(f===0||f===count-1)continue;const target=mix(wa[arm[2]].c,wb[arm[2]].c,t);target[1]+=.05*Math.sin(Math.PI*t);
  const r=limb(w,...arm,target,mix(side(wa),side(wb),t));w[arm[2]]=at(F.rotation(slerp(F.norm(F.quat(only(wa[arm[2]]))),F.norm(F.quat(only(wb[arm[2]]))),t)),r.end);for(const k of arm)l[k]=F.mul(inv(w[parent[k]]),w[k]);}return l;});};
// the left hand goes from place to place, [seconds, point] each; nothing else moves
const KNEELS='cr_torso_2_check_corps_0',mix=(p,q,t)=>add(mulv(p,1-t),mulv(q,t));
const hand_way=(l0,keys)=>{const w0=world(l0),arm=['bip01_l_upperarm','bip01_l_forearm','bip01_l_hand'],start=w0[arm[2]].c,pole=nrm(sub(w0[arm[1]].c,mix(w0[arm[0]].c,start,.5))),path=[[0,start],...keys,[keys[keys.length-1][0]+.6,start]];
 return[...Array(Math.round(path[path.length-1][0]*30)+1).keys()].map(f=>{const s=f/30,k=Math.min(path.findIndex(p=>p[0]>=s-1e-6)<0?path.length-1:Math.max(1,path.findIndex(p=>p[0]>=s-1e-6)),path.length-1),[t0,p0]=path[k-1],[t1,p1]=path[k];
  const w=Object.fromEntries(bones.map(b=>[b,{...w0[b]}])),r=limb(w,...arm,mix(p0,p1,smooth(Math.min(1,(s-t0)/(t1-t0)))),pole),l={...l0};w[arm[2]]=at(F.mul(r.R2,only(w0[arm[2]])),r.end);for(const b of arm)l[b]=F.mul(inv(w[parent[b]]),w[b]);return l;});};
const medkit=(l,[belt,chest,wound,out])=>hand_way(l,[[.6,belt],[.9,add(belt,mulv(out,-.03))],[1.5,chest],[1.8,add(chest,[0,.02,.03])],[2.1,chest],[2.6,add(wound,mulv(out,.06))],[2.8,wound],[3.4,wound],[3.6,add(wound,mulv(out,.03))],[3.8,wound]]);
const bandage=(l,[belt,,wound,out,along])=>{const side=nrm(cross(along,out)),turns=[];for(let k=0;k<=18;k++){const a=k/18*TAU*3;turns.push([1.5+k*.12,add(wound,add(add(mulv(out,.07*Math.cos(a)),mulv(side,.07*Math.sin(a))),mulv(along,.05*(k/18-.5))))]);}return hand_way(l,[[.6,belt],[.9,add(belt,mulv(out,-.03))],...turns]);};
// the belt, before the chest, the wound, where its skin looks, and along the limb. The one who lies on his left side reaches only his belly, the one who lies on his chest holds it over his side
const places=l=>{const w=world(l),c=n=>w['bip01_'+n].c,right=nrm(sub(c('r_upperarm'),c('l_upperarm'))),front=nrm(cross(right,nrm(sub(c('neck'),c('pelvis'))))),left=nrm(sub(c('l_thigh'),c('r_thigh'))),mid=mix(c('l_thigh'),c('l_calf'),.55),thigh=nrm(sub(c('l_calf'),c('l_thigh')));
 const up=nrm(sub([0,1,0],mulv(thigh,thigh[1]))),back=mix(c('pelvis'),c('neck'),.6);if(left[1]>-.3)return[add(c('pelvis'),add(mulv(left,.19),[0,.05,0])),front[1]<-.6?add(mix(c('pelvis'),c('l_upperarm'),.5),[0,.14,0]):add(back,mulv(front,.24)),add(mid,mulv(up,.12)),up,thigh];
 const belly=mix(c('pelvis'),c('neck'),.3),belt=add(mix(c('pelvis'),c('neck'),.5),mulv(front,.2));return[belt,add(belt,mulv(front,.06)),add(belly,mulv(front,.17)),front,nrm(sub(c('neck'),c('pelvis')))];};
POSES.forEach((pose,i)=>{const a=local(pose,0),wa=world(a),turn=heading(wa),x=wa.bip01_pelvis.c[0],z=wa.bip01_pelvis.c[2],move=loop(turn,x,z),b=move[0],way=between(a,b,WAY),there=ls=>ls.map(l=>moved(l,turn,x,z)),aim_way=there(hands_between(loop(0,0,0)[0],lying(AIMS)[0],AIM_WAY));
 push('wounded_crawl_in_'+(i+1),way,2);push('wounded_crawl_'+(i+1),move,0);push('wounded_crawl_out_'+(i+1),[...way].reverse(),2);
 push('wounded_attack_in_'+(i+1),aim_way,2);push('wounded_attack_'+(i+1),there(lying(AIMS)),0);push('wounded_attack_shoot_'+(i+1),there(lying(SHOOTS)),0);push('wounded_reload_'+(i+1),there(lying(RELOADS)),2);push('wounded_attack_out_'+(i+1),[...aim_way].reverse(),2);
 push('wounded_medkit_'+(i+1),medkit(a,places(a)),2);push('wounded_bandage_'+(i+1),bandage(a,places(a)),2);console.log(pose,'the head lies at',(turn*180/Math.PI).toFixed(0),'degrees');});
{const l=local(KNEELS,0);push('cr_medkit_0',medkit(l,places(l)),2);push('cr_bandage_0',bandage(l,places(l)),2);}
console.log('bytes',O.write(L,out),'motions',L.motions.length,'| wound_crawl_speed',SPEED.toFixed(2));
const B=O.read(out);L.motions.forEach((m,i)=>{if(!m.keys.every((k,j)=>k.equals(B.motions[i].keys[j])))throw Error('read back '+m.name);});console.log('read back, the same');
