// node particles.js <gamedata> [preview.png] : the sprites of blood and the library particles_blood.xr, that CPSLibrary loads after the one of the game. All of it is made here, nothing is taken from the game
const fs=require('fs'),path=require('path');const I=require('./image.js'),{PIECES,pictures,draw,turned}=require('./pieces.js');const {lerp,clamp,step,mix,noise,fbm}=I;

//////////////////////////////////////////////////////////////////////////
// The sprites
const THICK=[62,3,3],BLOOD=[112,9,7],THIN=[158,24,16];
// of a field of thickness : thin blood lets the light through, thick is dark, and it is wet
function wet(S,at,alpha=1){const h=(x,y)=>at[clamp(y,0,S-1)*S+clamp(x,0,S-1)];return I.picture(S,S,(x,y)=>{const t=h(x,y),nx=(h(x-1,y)-h(x+1,y))*3,ny=(h(x,y-1)-h(x,y+1))*3,l=Math.hypot(nx,ny,1),shine=Math.pow(Math.max(0,(-nx*.45-ny*.7+.55)/l),24)*150*step(.25,.6,t);
  const c=t<.45?mix(THIN,BLOOD,t/.45):mix(BLOOD,THICK,clamp((t-.45)/.8));return[...c.map(v=>v+shine),255*alpha*step(.05,.34,t)];});}
const blob=(at,S,x,y,r,k=1)=>{const R=r*1.6;for(let j=Math.max(0,Math.floor(y-R));j<=Math.min(S-1,y+R);j++)for(let i=Math.max(0,Math.floor(x-R));i<=Math.min(S-1,x+R);i++){const d=Math.hypot(i-x,j-y)/R;if(d<1)at[j*S+i]=Math.max(at[j*S+i],0)+k*(1-d*d)**2;}};
const field=S=>new Float32Array(S*S);
function cloud(S,k){return I.picture(S,S,(x,y)=>{const u=x/S*2-1,v=y/S*2-1,wx=fbm(u*1.6,v*1.6,k*7,4,11)*.55,wy=fbm(u*1.6+9,v*1.6,k*7,4,12)*.55,r=Math.hypot(u+wx,v+wy),n=fbm(u*3.2+wx*2,v*3.2,k*5+2,5,13);
  const a=clamp(1-step(.12,.92,r+n*.35))*(1-step(.8,1,Math.hypot(u,v)));return[...mix(THICK,THIN,clamp(.35+n*.9+(1-a)*.35)),255*.78*a**1.35];});}
// thrown to all sides : threads that break up into drops
function burst(S,k){const at=field(S),r=I.random(k*77+5),m=S/2;for(let i=0;i<9;i++)blob(at,S,m+(r()-.5)*S*.16,m+(r()-.5)*S*.16,S*(.03+r()*.06),.5);
 for(let i=0;i<64;i++){const a=r()*6.283,L=S*(.1+.3*r()**1.5),w=S*(.004+.011*r()),bend=(r()-.5)*.5,n=Math.ceil(L/1.5),gap=.45+r()*.4;for(let q=0;q<n;q++){const t=q/n;if(t>gap&&noise(q*.22,i,3,k)<.12)continue;const g=a+bend*t*t;blob(at,S,m+Math.cos(g)*L*t,m+Math.sin(g)*L*t,w*(1-.55*t)+.5,.34);}
  const g=a+bend;blob(at,S,m+Math.cos(g)*L,m+Math.sin(g)*L,w*(.9+r()*1.3)+.6,.75);if(r()<.5)blob(at,S,m+Math.cos(g)*L*(1.05+r()*.14),m+Math.sin(g)*L*(1.05+r()*.14),w*.7+.5,.7);}return wet(S,at);}
// flies upwards in the picture, with a tail ; the later kinds are torn into several
function spray(S,k){const at=field(S),r=I.random(k*31+9),parts=1+(k>>2);for(let p=0;p<parts;p++){const x=S*(.5+(p?(r()-.5)*.5:0)),top=S*(.2+(p?r()*.45:0)),R=S*(p?.02+.035*r():.05+.03*r()),L=S*(p?.12+.22*r():.38+.32*r()),bend=(r()-.5)*S*.12;for(let q=0;q<60;q++){const t=q/60;if(t>.55&&noise(q*.35,p,k,21)<-.05)continue;blob(at,S,x+bend*t*t,top+L*t,R*(1-t)**1.35+.7,.17);}blob(at,S,x,top,R,.8);}return wet(S,at);}
// frames side by side, n in a row
// a fly from above, on every picture its wings are somewhere else. It is three times as large as a real one, that would be one dot on the screen
function fly(S,k){const open=[.35,.75,1.15,.55][k],oval=(u,v,x,y,a,b,turn)=>{const c=Math.cos(turn),s=Math.sin(turn),p=(u-x)*c+(v-y)*s,q=(v-y)*c-(u-x)*s;return 1-step(.75,1,Math.hypot(p/a,q/b));};
 return I.picture(S,S,(x,y)=>{const u=(x+.5)/S*2-1,v=(y+.5)/S*2-1,body=Math.max(oval(u,v,0,.18,.2,.42,0),oval(u,v,0,-.3,.2,.2,0),oval(u,v,0,-.55,.17,.13,0)),wings=Math.max(oval(u,v,.38,.22,.16,.5,open),oval(u,v,-.38,.22,.16,.5,-open));
  return[...mix([120,120,126],[13,13,15],body),255*Math.max(body,wings*.4)];});}
const sheet=(n,S,frame)=>{const W=n*S,p={w:W,h:W,px:new Float32Array(W*W*4)};for(let k=0;k<n*n;k++){const f=frame(k);for(let y=0;y<S;y++)p.px.set(f.px.subarray(y*S*4,(y+1)*S*4),(((k/n|0)*S+y)*W+(k%n)*S)*4);}return p;};
// a frame of the pieces that CBodyPiece throws : drawn larger and made smaller, so its edge is smooth
function piece(S,k){const names=Object.keys(PIECES).filter(n=>n!=='drop_1'),r=I.random(k*13+3),b=draw(PIECES[names[k%names.length]]().done(),look,S*2,turned(r()*6.28,r()*2-1),.86);return I.picture(S,S,(x,y)=>{const s=[0,0,0,0];for(const [i,j] of [[0,0],[1,0],[0,1],[1,1]]){const p=((y*2+j)*S*2+x*2+i)*4,a=b.px[p+3];for(let d=0;d<3;d++)s[d]+=b.px[p+d]*a;s[3]+=a;}return s[3]?[s[0]/s[3],s[1]/s[3],s[2]/s[3],s[3]/4]:[90,10,8,0];});}
let look;

//////////////////////////////////////////////////////////////////////////
// The library : PSLibrary.cpp, ParticleEffectDef.cpp, ParticleGroup.cpp, particle_actions_collection_io.cpp
const chunk=(id,...parts)=>{const b=Buffer.concat(parts),h=Buffer.alloc(8);h.writeUInt32LE(id);h.writeUInt32LE(b.length,4);return Buffer.concat([h,b]);},u32=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((v,i)=>b.writeUInt32LE(v>>>0,i*4));return b;},f32=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((v,i)=>b.writeFloatLE(v,i*4));return b;},text=s=>Buffer.from(s+'\0','latin1');
const O=[0,0,0],domain=(type,p,q,r=0,s=0)=>Buffer.concat([u32(type),f32(...p,...q,...O,...O,r,s,r*r,s*s)]);
const point=(...p)=>domain(0,p,O),between=(a,b)=>domain(1,a,b.map((v,i)=>v-a[i])),ball=(r,s=0)=>domain(5,O,O,r,s);	// s is what it is hollow to
const action=(type,flags,...d)=>Buffer.concat([u32(type,flags,type),...d]);
const DO={source:({from,speed,turn=6.283,size,color=[[1,1,1],[1,1,1]],alpha=1,rate,young=0,takes=1})=>action(21,0xa0000000,from,speed,between([0,0,0],[turn,0,0]),between([size[0],size[0],size[0]],[size[1],size[1],size[1]]),between(...color),f32(alpha,rate,0,young,0,0,0,takes)),	// one number for all sides of the size, takes : how much of the speed of the whole
 die:age=>action(10,0,f32(age),u32(0)),fall:g=>action(8,0,f32(0,-g,0)),brake:k=>action(27,0,f32(0,0,0,k)),fade:(color,alpha,k)=>action(23,0,f32(...color,alpha,k)),orbit:(pull,near,far)=>action(14,0,f32(0,0,0,pull,near,far)),jerk:d=>action(15,0,d),pace:(from,to)=>action(22,0,f32(from,to)),grow:(size,k)=>action(24,0,f32(size,size,size,k,k,k)),move:()=>action(12,0)};
const FRAMED=1<<10,RANDOM=1<<12,LIMIT=1<<14,ALIGNED=1<<15,STRIKES=1<<16,GONE=1<<17,STRETCHED=1<<18;
function effect(name,max,texture,frames,time,flags,actions,stretch=0){return Buffer.concat([chunk(1,Buffer.from([1,0])),chunk(2,text(name)),chunk(3,u32(max)),chunk(4,u32(actions.length),...actions),chunk(5,u32(1|(time?LIMIT:0)|(frames>1?FRAMED|RANDOM:0)|flags)),chunk(7,text('particles\\blend'),text(texture)),
 ...(frames>1?[chunk(6,f32(1/frames,1/frames,0,0),u32(frames,frames*frames),f32(0))]:[]),chunk(8,f32(time)),...(flags&STRIKES?[chunk(0x21,f32(1,0,0))]:[]),...(flags&STRETCHED?[chunk(0x22,f32(0,stretch,0))]:[]),...(flags&ALIGNED?[chunk(0x25,f32(0,0,0))]:[])]);}
const group=(name,limit,effects)=>Buffer.concat([chunk(1,Buffer.from([3,0])),chunk(2,text(name)),chunk(3,u32(0)),chunk(7,u32(effects.length),...effects.map(e=>Buffer.concat([text(e),text(''),text(''),text(''),f32(0,0),u32(4)]))),chunk(5,f32(limit))]);
const NOW=.07;	// of the source : two steps of the particles
const once=n=>n/.066;
const EFFECTS=[
 // a man is torn : a flash of threads, a cloud that hangs and sinks, drops that stretch with their speed
 effect('blood\\burst_threads',5,'pfx\\pfx_blood_burst',2,NOW,0,[DO.source({from:ball(.25),speed:ball(1.2),size:[.5,.9],rate:once(5)}),DO.die(.3),DO.grow(2.1,5),DO.brake(3),DO.fade([.75,.75,.75],0,3.4),DO.move()]),
 effect('blood\\burst_cloud',9,'pfx\\pfx_blood_cloud',2,NOW,0,[DO.source({from:ball(.4),speed:ball(2.6,.6),size:[.45,.95],color:[[.75,.75,.75],[1,1,1]],alpha:.85,rate:once(9)}),DO.die(1.5),DO.grow(2,1.5),DO.brake(2.6),DO.fall(.7),DO.fade([.7,.7,.7],0,1.9),DO.move()]),
 effect('blood\\burst_haze',4,'pfx\\pfx_blood_cloud',2,NOW,0,[DO.source({from:ball(.5),speed:ball(.9),size:[1.2,1.9],color:[[.8,.8,.8],[1,1,1]],alpha:.34,rate:once(4)}),DO.die(3.2),DO.grow(3.2,.7),DO.brake(1.5),DO.fall(.18),DO.fade([.8,.8,.8],0,.9),DO.move()]),
 effect('blood\\burst_drops',44,'pfx\\pfx_blood_spray',4,NOW,ALIGNED|STRETCHED|STRIKES|GONE,[DO.source({from:ball(.35),speed:ball(8,2),turn:0,size:[.05,.15],color:[[.7,.7,.7],[1,1,1]],rate:once(44)}),DO.die(1.6),DO.fall(9.8),DO.brake(.35),DO.move()],.012),
 // a hit in the head : the same, small, along the shot
 effect('blood\\head_threads',2,'pfx\\pfx_blood_burst',2,NOW,0,[DO.source({from:ball(.04),speed:ball(.5),size:[.16,.26],rate:once(2)}),DO.die(.22),DO.grow(.7,6),DO.fade([.8,.8,.8],0,4.5),DO.move()]),
 effect('blood\\head_cloud',4,'pfx\\pfx_blood_cloud',2,NOW,0,[DO.source({from:ball(.06),speed:ball(.9),size:[.14,.3],alpha:.8,rate:once(4)}),DO.die(.8),DO.grow(.7,2.4),DO.brake(3),DO.fall(.5),DO.fade([.75,.75,.75],0,3.2),DO.move()]),
 effect('blood\\head_drops',16,'pfx\\pfx_blood_spray',4,NOW,ALIGNED|STRETCHED|STRIKES|GONE,[DO.source({from:ball(.06),speed:ball(3.6,1),turn:0,size:[.025,.07],color:[[.75,.75,.75],[1,1,1]],rate:once(16)}),DO.die(1.1),DO.fall(9.8),DO.move()],.01),
 // round one who lies dead, as long as CEntityAlive::UpdateFlies wants it
 effect("blood\\flies_swarm",26,"pfx\\pfx_flies",2,0,0,[DO.source({from:ball(.4),speed:ball(.8),size:[.035,.055],rate:7}),DO.die(5),DO.orbit(3,.15,4),DO.jerk(ball(26)),DO.pace(.25,1.7),DO.move()]),
];
const GROUPS=[group('blood\\burst',3.6,['threads','cloud','haze','drops'].map(n=>'blood\\burst_'+n)),group('blood\\head',1.4,['threads','cloud','drops'].map(n=>'blood\\head_'+n)),group('blood\\flies',0,['blood\\flies_swarm'])];

const [,,out,view]=process.argv;if(!out){console.log('node particles.js <gamedata> [preview.png]');process.exit(1);}
look=pictures();const dir=path.join(out,'textures/pfx');fs.mkdirSync(dir,{recursive:true});
const SHEETS={pfx_blood_cloud:sheet(2,256,k=>cloud(256,k)),pfx_blood_burst:sheet(2,256,k=>burst(256,k)),pfx_blood_spray:sheet(4,128,k=>spray(128,k)),pfx_bloodsplash2:sheet(4,128,k=>piece(128,k)),pfx_flies:sheet(2,64,k=>fly(64,k))};	// the last one takes the place of the photographs of the game, whatever draws with them
for(const n in SHEETS)I.dds(path.join(dir,n+'.dds'),SHEETS[n],'DXT5',true);
fs.writeFileSync(path.join(out,'particles_blood.xr'),Buffer.concat([chunk(1,Buffer.from([1,0])),chunk(3,...EFFECTS.map((e,i)=>chunk(i,e))),chunk(4,...GROUPS.map((g,i)=>chunk(i,g)))]));
if(view){const n=Object.keys(SHEETS),p={w:512*n.length,h:512,px:new Float32Array(512*n.length*512*4)};n.forEach((k,i)=>{for(let y=0;y<512;y++)p.px.set(SHEETS[k].px.subarray(y*2048,(y+1)*2048),(y*p.w+i*512)*4);});I.png(view,p);}
console.log(EFFECTS.length,'effects,',GROUPS.length,'groups');
