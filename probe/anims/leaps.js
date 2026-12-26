// node leaps.js <library.omf> <visual of a stalker.ogf> <out.omf> : adds a roll and a jump over a wall that begin and end on the floor of the object, cut from two scenes whose floors go up and down.
// norm_roll_0, from arena_jump_2 : he rolls over his head and his back and ends crouched, as cr_idle_0 has him. His way forward stays in the root, the object goes along it (smart_cover.cpp).
// norm_jump_over_0, from jump_down_0 : he runs up, leans on the wall with his left hand, flies over it and lands on his right foot, the end is the beginning of norm_escape_00. The object carries him, over the floor he is as high as in the flight of the scene.
// The last pose is held for two frames : a motion that has come to its end begins anew.
const B=require('./body.js'),F=require('./fold.js');
const [,,lib,visual,out]=process.argv;if(!out){console.log('node leaps.js <library.omf> <visual.ogf> <out.omf>');process.exit(1);}
const {add,sub,mulv,nrm,mix,at,inv,rot,Y,smooth,turned}=B,M=B.open(lib,visual),{bones,parent,local,world,limb,follow,moved,push,write}=M;
const HELD=2,LEGS=M.L.parts.find(p=>p.name==='legs').bones.map(i=>M.L.bones[i].toLowerCase());
// from the bone to the floor under it when he lies or stands on it
const FLESH={toe0:0,foot:.1,calf:.05,thigh:.1,pelvis:.12,spine:.12,spine1:.12,spine2:.12,neck:.09,head:.1,clavicle:.09,upperarm:.07,forearm:.05,hand:.03};
const flesh=b=>FLESH[b.replace(/^bip01_([lr]_)?/,'')],over=w=>Math.min(...bones.filter(b=>flesh(b)!==undefined).map(b=>w[b].c[1]-flesh(b)));
const part=(x,a,b)=>smooth(Math.max(0,Math.min(1,(x-a)/(b-a)))),lifted=(l,y)=>({...l,bip01_pelvis:at(l.bip01_pelvis,add(l.bip01_pelvis.c,[0,y,0]))});
// the legs of one motion and the rest of another, as the engine plays them together
const stance=(legs,torso)=>f=>{const a=local(legs,f),b=local(torso,f);return Object.fromEntries(bones.map(n=>[n,(LEGS.includes(n)?a:b)[n]]));};
const mixed=(a,b,t)=>Object.fromEntries(bones.map(n=>[n,at(turned(a[n],b[n],t),mix(a[n].c,b[n].c,t))]));
// the ankles come to their places and the feet are turned as they are there, the knees bend as they did
const placed=(l,feet)=>{const w=world(l),r={...l};for(const s of ['l','r']){const [thigh,calf,foot]=['thigh','calf','foot'].map(n=>`bip01_${s}_${n}`),knee=nrm(sub(w[calf].c,mix(w[thigh].c,w[foot].c,.5)));
  const bent=limb(w,thigh,calf,foot,feet[s].c,knee);w[foot]=at(feet[s],bent.end);for(const n of [thigh,calf,foot])r[n]=F.mul(inv(w[parent[n]]),w[n]);}return r;};
const feet=w=>({l:w.bip01_l_foot,r:w.bip01_r_foot});
const held=frames=>[...frames,...Array(HELD).fill(frames[frames.length-1])];

{const FIRST=154,LAST=183,DOWN=172,STANDS=180;	// frames of the scene : he goes over his head, his feet come down, they stand where they stay
 const end=stance('cr_idle_0','cr_torso_2_aim_0')(0),scene=f=>local('arena_jump_2',f),finish=scene(LAST).bip01_pelvis.c,there=sub(finish,end.bip01_pelvis.c);there[1]=0;	// the object at the end
 const lies=f=>-over(world(scene(f))),lift=f=>(lies(f-1)+lies(f)+lies(f+1))/3,goal=feet(world(end));
 const frames=[];for(let f=FIRST;f<=LAST;f++){const t=part(f,DOWN,LAST),own=scene(f);own.bip01_pelvis=at(own.bip01_pelvis,sub(own.bip01_pelvis.c,there));
  let l=lifted(own,lift(f)),w=world(l);const way=l.bip01_pelvis.c;l=mixed(l,end,t);l.bip01_pelvis.c=[mix(way,end.bip01_pelvis.c,t)[0],mix(way,end.bip01_pelvis.c,t)[1],way[2]];
  if(f>=DOWN){const s=part(f,DOWN-1,STANDS),now=feet(w);l=placed(l,Object.fromEntries(['l','r'].map(n=>{const c=mix(now[n].c,goal[n].c,s);return[n,at(turned(now[n],goal[n],s),[c[0],Math.max(c[1],FLESH.foot),c[2]])];})));}
  frames.push(l);}
 push('norm_roll_0',held(frames),2);}

{const FIRST=40,FLIES=58,TURNS=75,LANDS=83,FLOOR=.52,DIP=.8;	// frames of the scene : its floor ends, his legs go over to the run, his foot is on the floor; how deep his knees bend then
 const TOUCH=17.5,STEP=.5,PERIOD=M.motion('norm_escape_00').length,run=stance('norm_escape_00','norm_torso_2_escape_0');	// of the run : its frame when he lands, it begins at half its speed
 const phase=f=>{const i=Math.floor(f);return mixed(run(i%PERIOD),run((i+1)%PERIOD),f-i);},lies=f=>-over(world(local('jump_down_0',f)));
 const frames=[];for(let f=FIRST;f<=LANDS;f++){const own=moved(local('jump_down_0',f),Math.PI/2,0,0),y=own.bip01_pelvis.c[1]+(f<FLIES?(lies(f-1)+lies(f)+lies(f+1))/3:-FLOOR),l=mixed(own,phase(TOUCH),part(f,TURNS,LANDS));l.bip01_pelvis.c=[0,y,0];frames.push(l);}
 for(let p=TOUCH+STEP,n=(PERIOD-TOUCH)/STEP,k=1;k<=n;k++,p+=STEP){const l=phase(p);frames.push(placed(lifted(l,-DIP*(k/n)*Math.pow(1-k/n,2)),feet(world(l))));}
 push('norm_jump_over_0',held(frames),2);}

write(out);
