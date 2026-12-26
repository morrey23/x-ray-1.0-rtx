// node pieces.js <gamedata> [preview.png] : what a blast tears from a body, for CBodyPiece : models gore\*.ogf and their picture gore\gore_pieces. All of it is grown out of noise, nothing is taken from the game
const fs=require('fs'),path=require('path');const I=require('./image.js');const {lerp,clamp,step,mix,noise,fbm,ridge}=I;
const add=(a,b,k=1)=>[a[0]+b[0]*k,a[1]+b[1]*k,a[2]+b[2]*k],sub=(a,b)=>add(a,b,-1),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],dot=(a,b)=>a[0]*b[0]+a[1]*b[1]+a[2]*b[2],unit=a=>{const l=Math.hypot(...a)||1;return a.map(v=>v/l);};

//////////////////////////////////////////////////////////////////////////
// The picture : four fields, each with its colour, height and gloss
const SIZE=512,GAP=6;
const FIELD={meat:[0,0,256,256],bone:[256,0,256,192],drop:[256,192,256,64],skin:[0,256,256,256],gut:[256,256,256,256]};
const LOOK={
 meat(u,v){	// strands with fat between them, torn across here and there
  const bend=fbm(u*3,v*3,1.5,3,7)*.35,along=u*2.2+bend,over=v*15+bend*9;const strand=ridge(along,over,3,3,11),knot=fbm(u*6,v*6,9,4,21),clot=step(.05,.4,fbm(u*4+7,v*4,2,3,31));
  const fat=step(.32,.62,ridge(u*4+bend,v*5,14,2,41)+knot*.25)*.75;let c=mix([82,12,10],[140,34,27],clamp(.5+strand*.8+knot*.3));c=mix(c,[196,150,118],fat*.45);c=mix(c,[42,5,6],clot*.85);
  return{c,h:clamp(.45+strand*.32+knot*.3+fat*.15-clot*.1),g:lerp(.56,.62,clot)-fat*.08};},
 bone(u,v){const grain=ridge(u*3,v*34,5,3,51),spot=fbm(u*6,v*6,3,4,61),blood=step(-.12,.3,fbm(u*3+3,v*3,8,4,71)+Math.max(0,Math.abs(u-.5)*2-.62)*1.3),hole=step(.42,.7,noise(u*30,v*26,4,81));
  let c=mix([196,178,142],[226,212,182],clamp(.5+spot+grain*.3));c=mix(c,[126,28,20],blood*.8);c=mix(c,[70,24,18],hole*.45);return{c,h:clamp(.6+grain*.14+spot*.2-hole*.3),g:lerp(.38,.58,blood)};},
 skin(u,v){	// with blood from its torn edge inwards
  const pore=noise(u*70,v*70,1,91)*.5+noise(u*38,v*38,2,92)*.5,fold=ridge(u*7,v*7,4,3,101),r=Math.hypot(u-.5,v-.5)*2,blood=step(.45,.95,r+fbm(u*4,v*4,5,4,111)*.7),dirt=clamp(fbm(u*3,v*3,6,4,121)+.4);
  let c=mix([150,112,88],[104,78,62],dirt);c=mix(c,[118,58,48],clamp(fold*.5));c=mix(c,[88,12,10],blood*.92);return{c,h:clamp(.5+pore*.12+fold*.2),g:lerp(.34,.6,blood)};},
 gut(u,v){const ring=.5+.5*Math.cos((v*22+fbm(u*3,v*5,1,3,131)*1.6)*2*Math.PI),vein=step(.55,.72,ridge(u*3,v*9,7,2,141)),spot=fbm(u*5,v*12,3,4,151),blood=step(.02,.36,fbm(u*3,v*6,12,4,161));
  let c=mix([166,96,84],[196,136,116],clamp(.5+ring*.3+spot*.6));c=mix(c,[104,24,34],vein*.55);c=mix(c,[92,12,12],blood*.85);return{c,h:clamp(.35+ring*.35+spot*.2+vein*.1),g:.6};},
 drop(u,v){const s=fbm(u*8,v*3,2,3,171);return{c:mix([86,6,6],[120,12,10],clamp(.5+s)),h:.5+s*.1,g:.66};}};
function pictures(dir){const field=(x,y)=>{for(const k in FIELD){const [a,b,w,h]=FIELD[k];if(x>=a&&x<a+w&&y>=b&&y<b+h)return[k,(x-a-GAP+.5)/(w-2*GAP),(y-b-GAP+.5)/(h-2*GAP)];}};
 const at=[];for(let y=0;y<SIZE;y++)for(let x=0;x<SIZE;x++){const [k,u,v]=field(x,y);at.push(LOOK[k](u,v));}const height=(x,y)=>at[clamp(y,0,SIZE-1)*SIZE+clamp(x,0,SIZE-1)].h;
 const slope=(x,y)=>unit([(height(x-1,y)-height(x+1,y))*3.4,(height(x,y-1)-height(x,y+1))*3.4,1]);
 // the gloss, then the normal from its end : deferred.ps. The second one mends the first and has the height
 const base=I.picture(SIZE,SIZE,(x,y)=>[...at[y*SIZE+x].c,255]),bump=I.picture(SIZE,SIZE,(x,y)=>{const n=slope(x,y);return[at[y*SIZE+x].g*255,...[2,1,0].map(k=>(n[k]*.5+.5)*255)];}),rest=I.picture(SIZE,SIZE,(x,y)=>[128,128,128,height(x,y)*255]);
 if(dir){fs.mkdirSync(dir,{recursive:true});const f=n=>path.join(dir,n);I.dds(f('gore_pieces.dds'),base,'DXT1');I.dds(f('gore_pieces_bump.dds'),bump,'DXT5');I.dds(f('gore_pieces_bump#.dds'),rest,'DXT5');fs.writeFileSync(f('gore_pieces.thm'),thm('gore\\gore_pieces_bump'));}
 return{base,slope,gloss:(x,y)=>at[y*SIZE+x].g};}
const chunk=(id,...parts)=>{const b=Buffer.concat(parts),h=Buffer.alloc(8);h.writeUInt32LE(id);h.writeUInt32LE(b.length,4);return Buffer.concat([h,b]);},u32=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((v,i)=>b.writeUInt32LE(v>>>0,i*4));return b;},f32=(...a)=>{const b=Buffer.alloc(a.length*4);a.forEach((v,i)=>b.writeFloatLE(v,i*4));return b;},text=s=>Buffer.from(s+'\0','latin1');
// STextureParams::Save. The skin of people is of this material too
const thm=bump=>Buffer.concat([chunk(0x810,Buffer.from([0x12,0])),chunk(0x813,u32(1)),chunk(0x812,u32(0,0x101,0,0,0,0,SIZE,SIZE)),chunk(0x814,u32(0)),chunk(0x815,text(''),f32(1)),chunk(0x816,u32(0),f32(.75)),chunk(0x817,f32(.05),u32(2),text(bump)),chunk(0x818,text('')),chunk(0x819,Buffer.from([0]))]);

//////////////////////////////////////////////////////////////////////////
// The meshes : points with the place in the picture, neighbours that lie in one place get one normal
class Mesh{constructor(){this.P=[];this.uv=[];this.T=[];}
 // f(u,v) gives a point, u and v go from 0 to 1 over the field. turn(u,v) tells which way a square is cut, back that it is seen from its other side
 sheet(field,n,m,f,turn=()=>false,back=false){const [x,y,w,h]=FIELD[field],first=this.P.length;for(let j=0;j<=m;j++)for(let i=0;i<=n;i++){const u=i/n,v=j/m;this.P.push(f(u,v));this.uv.push([(x+GAP+u*(w-2*GAP))/SIZE,(y+GAP+v*(h-2*GAP))/SIZE]);}
  for(let j=0;j<m;j++)for(let i=0;i<n;i++){const a=first+j*(n+1)+i,b=a+1,c=a+n+1,d=c+1;for(const t of turn((i+.5)/n,(j+.5)/m)?[[a,c,b],[b,c,d]]:[[a,c,d],[a,d,b]])this.T.push(back?[t[0],t[2],t[1]]:t);}return this;}
 // a ball unfolded over the whole field, r(dir) is its radius
 lump(field,n,r,scale=[1,1,1],at=[0,0,0]){return this.sheet(field,n,n,(u,v)=>{let x=u*2-1,y=v*2-1;const z=1-Math.abs(x)-Math.abs(y);if(z<0)[x,y]=[(1-Math.abs(y))*(x<0?-1:1),(1-Math.abs(x))*(y<0?-1:1)];const d=unit([x,y,z]),R=r(d);return add(at,d.map((c,i)=>c*R*scale[i]));},(u,v)=>(u<.5)===(v<.5),true);}
 // along(t) is its middle line, r(t,angle) the radius ; closed where that is 0
 tube(field,n,m,along,r,flat=1){let side=[0,1,0];const rings=[];for(let j=0;j<=m;j++){const t=j/m,p=along(t),d=unit(sub(along(Math.min(1,t+.01)),along(Math.max(0,t-.01))));side=unit(sub(side,d.map(v=>v*dot(d,side))));rings.push([p,side,cross(d,side)]);}
  return this.sheet(field,n,m,(u,v)=>{const [p,a,b]=rings[Math.round(v*m)],g=(u%1)*2*Math.PI,R=r(v,g);return add(add(p,a,Math.cos(g)*R*flat),b,Math.sin(g)*R);},undefined,true);}
 // two sides of a thin thing, height(x,z) of its middle, edge(angle) its outline
 flap(above,below,n,edge,height,thick){const point=side=>(u,v)=>{let x=u*2-1,z=v*2-1;const q=Math.max(Math.abs(x),Math.abs(z)),l=Math.hypot(x,z)||1,g=Math.atan2(z,x),R=q*edge(g);x=x/l*R;z=z/l*R;return[x,height(x,z)+side*thick*Math.sqrt(1-q*q*.999),z];};this.sheet(above,n,n,point(1));return this.sheet(below,n,n,point(-1),undefined,true);}
 done(){const {P,uv,T}=this;let c=[0,0,0];const lo=[0,1,2].map(k=>Math.min(...P.map(p=>p[k]))),hi=[0,1,2].map(k=>Math.max(...P.map(p=>p[k])));c=lo.map((v,k)=>(v+hi[k])/2);this.P=P.map(p=>sub(p,c));this.half=hi.map((v,k)=>(v-lo[k])/2);this.R=Math.max(...this.P.map(p=>Math.hypot(...p)));
  const key=p=>p.map(v=>Math.round(v*2e4)).join(),N={},tan=P.map(()=>[0,0,0]),bin=P.map(()=>[0,0,0]);this.T=T.filter(t=>Math.hypot(...cross(sub(P[t[1]],P[t[0]]),sub(P[t[2]],P[t[0]])))>1e-10);
  for(const t of this.T){const [a,b,c]=t.map(i=>this.P[i]),e=sub(b,a),f=sub(c,a),n=cross(e,f),[p,q,r]=t.map(i=>uv[i]),du=[q[0]-p[0],r[0]-p[0]],dv=[q[1]-p[1],r[1]-p[1]],k=1/((du[0]*dv[1]-du[1]*dv[0])||1e-9);
   for(const i of t){const s=key(this.P[i]);N[s]=add(N[s]||[0,0,0],n);tan[i]=add(tan[i],[0,1,2].map(d=>(e[d]*dv[1]-f[d]*dv[0])*k));bin[i]=add(bin[i],[0,1,2].map(d=>(f[d]*du[0]-e[d]*du[1])*k));}}
  this.N=this.P.map(p=>unit(N[key(p)]||[0,1,0]));this.t=tan.map((t,i)=>unit(sub(t,this.N[i].map(v=>v*dot(t,this.N[i])))));this.b=bin.map((t,i)=>unit(sub(t,this.N[i].map(v=>v*dot(t,this.N[i])))));return this;}
 // MT_SKELETON_RIGID with one bone, and its only mesh : the renderer moves such a one as a whole
 ogf(){const box=[...this.half.map(v=>-v),...this.half,0,0,0,this.R],head=type=>chunk(1,Buffer.from([4,type,1,0]),f32(...box));
  const corners=Buffer.concat(this.P.map((p,i)=>Buffer.concat([f32(...p,...this.N[i],...this.t[i],...this.b[i],...this.uv[i]),u32(0)]))),faces=Buffer.alloc(this.T.length*6);this.T.flat().forEach((v,i)=>faces.writeUInt16LE(v,i*2));
  const mesh=Buffer.concat([head(5),chunk(2,text('gore\\gore_pieces'),text('models\\model')),chunk(3,u32(0x12071980,this.P.length),corners),chunk(4,u32(this.T.length*3),faces)]);
  const obb=f32(1,0,0,0,1,0,0,0,1,0,0,0,...this.half),shape=Buffer.concat([Buffer.from([1,0,0,0]),obb,f32(0,0,0,this.R),f32(0,0,0,0,1,0,0,0)]);
  const bone=Buffer.concat([u32(1),text('objects\\clothes'),shape,u32(0),...[0,1,2].map(()=>f32(0,0,1,1)),f32(1,1),u32(0),f32(0,0,1),f32(0,0,0,0,0,0),f32(1),f32(0,0,0)]);
  return Buffer.concat([head(10),chunk(9,chunk(0,mesh)),chunk(13,u32(1),text('piece'),text(''),obb),chunk(16,bone)]);}}

//////////////////////////////////////////////////////////////////////////
// What there is, in metres
const flesh=(seed,rough=1)=>d=>1+fbm(d[0]*1.4,d[1]*1.4,d[2]*1.4,3,seed)*.55*rough+ridge(d[0]*3.2,d[1]*3.2,d[2]*3.2,3,seed+9)*.16*rough;
const broken=(seed,r)=>(t,g)=>r*(1+.12*noise(Math.cos(g)*2,Math.sin(g)*2,t*9,seed))*(t<.02||t>.998?0:1);
const PIECES={
 meat_1:()=>new Mesh().lump('meat',22,flesh(1),[.06,.038,.046]),
 meat_2:()=>new Mesh().lump('meat',22,flesh(23),[.092,.03,.036]),
 meat_3:()=>new Mesh().lump('meat',18,flesh(37),[.056,.042,.044]).tube('bone',12,8,t=>[.02+t*.105,.004+t*.012,.002],(t,g)=>broken(3,.0135)(t,g)*(t>.7?1-.45*(noise(Math.cos(g)*3,Math.sin(g)*3,2,5)*.5+.5)*(t-.7)/.3:1)),
 bone_1:()=>new Mesh().tube('bone',14,18,t=>[t*.19-.095,Math.sin(t*3)*.006,0],(t,g)=>broken(7,.0125)(t,g)*(1+1.1*Math.exp(-(((t-.1)/.085)**2))*(1+.35*Math.cos(2*g)))*(t>.78?1-.75*(noise(Math.cos(g)*2.6,Math.sin(g)*2.6,1,8)*.5+.5)*(t-.78)/.22:1)).lump('meat',10,flesh(41,1.3),[.03,.018,.022],[-.05,.012,.008]),
 bone_2:()=>new Mesh().tube('bone',10,20,t=>{const a=(t-.5)*1.9;return[Math.sin(a)*.1,Math.cos(a)*.1,Math.sin(t*4)*.006];},(t,g)=>broken(13,.0078)(t,g)*(t>.85?1-.6*(t-.85)/.15:1),.55).lump('meat',10,flesh(53,1.4),[.034,.012,.016],[.03,.092,.004]).lump('meat',8,flesh(59,1.4),[.02,.01,.013],[-.045,.084,-.002]),
 skin_1:()=>new Mesh().flap('skin','meat',14,g=>.075*(1+.3*fbm(Math.cos(g)*1.6,Math.sin(g)*1.6,3,4,61)+.12*noise(Math.cos(g)*6,Math.sin(g)*6,1,62)),(x,z)=>x*x*5+z*x*3+fbm(x*14,z*14,2,3,63)*.028,.0055),
 skin_2:()=>new Mesh().flap('skin','meat',12,g=>.052*(1+.45*fbm(Math.cos(g)*1.9,Math.sin(g)*1.9,7,4,71)),(x,z)=>x*x*12-z*z*4+fbm(x*18,z*18,5,3,73)*.02,.005),
 gut_1:()=>new Mesh().tube('gut',12,46,t=>{const a=t*7.2,r=.03+.034*t;return[Math.cos(a)*r+.02*noise(t*4,1,1,81),.012*Math.sin(t*9)+.014*noise(t*5,3,2,82),Math.sin(a)*r+.02*noise(t*4,5,3,83)];},(t,g)=>.0125*(1+.13*Math.cos(t*22*2*Math.PI)+.1*noise(Math.cos(g),Math.sin(g),t*12,84))*(t<.001||t>.999?0:t<.05?.6+t*8:1)),
 drop_1:()=>new Mesh().lump('drop',6,d=>1+(d[2]<0?-d[2]*-d[2]*2.6:0),[.005,.005,.008]),	// its head is at +z
};

//////////////////////////////////////////////////////////////////////////
// To look at them, and for the sprites : a light from above on the left, what shines of it, and a paler one from behind
function draw(mesh,look,S,turn,zoom){const px=new Float32Array(S*S*4),far=new Float32Array(S*S).fill(-1e9),L=unit([-.5,.75,.55]),H=unit(add(L,[0,0,1]));const rot=p=>turn.map(r=>dot(r,p));const k=S*.5*zoom/mesh.R,P=mesh.P.map(p=>{const q=rot(p);return[S/2+q[0]*k,S/2-q[1]*k,q[2]*k];});
 for(const t of mesh.T){const [a,b,c]=t.map(i=>P[i]),A=(b[0]-a[0])*(c[1]-a[1])-(b[1]-a[1])*(c[0]-a[0]);if(Math.abs(A)<1e-9)continue;const x0=Math.max(0,Math.floor(Math.min(a[0],b[0],c[0]))),x1=Math.min(S-1,Math.ceil(Math.max(a[0],b[0],c[0]))),y0=Math.max(0,Math.floor(Math.min(a[1],b[1],c[1]))),y1=Math.min(S-1,Math.ceil(Math.max(a[1],b[1],c[1])));
  for(let y=y0;y<=y1;y++)for(let x=x0;x<=x1;x++){const w1=((x+.5-a[0])*(c[1]-a[1])-(y+.5-a[1])*(c[0]-a[0]))/A,w2=((b[0]-a[0])*(y+.5-a[1])-(b[1]-a[1])*(x+.5-a[0]))/A,w0=1-w1-w2;if(w0<0||w1<0||w2<0)continue;const Z=w0*a[2]+w1*b[2]+w2*c[2],o=y*S+x;if(Z<=far[o])continue;const W=[w0,w1,w2],get=l=>[0,1,2].map(d=>W.reduce((s,q,i)=>s+q*l[t[i]][d],0));
   let u=0,v=0;W.forEach((q,i)=>{u+=q*mesh.uv[t[i]][0];v+=q*mesh.uv[t[i]][1];});const X=clamp(Math.floor(u*SIZE),0,SIZE-1),Y=clamp(Math.floor(v*SIZE),0,SIZE-1),s=look.slope(X,Y);let n=unit(rot(add(add(get(mesh.N).map(q=>q*s[2]),get(mesh.t),s[0]),get(mesh.b),s[1])));if(n[2]<-.3&&rot(get(mesh.N))[2]<0)continue;
   far[o]=Z;const l=Math.max(0,dot(n,L))*.85+.3+.25*Math.max(0,-dot(n,L)),h=Math.pow(Math.max(0,dot(n,H)),40)*look.gloss(X,Y)**2*320;for(let d=0;d<3;d++)px[o*4+d]=clamp(look.base.px[(Y*SIZE+X)*4+d]*l+h,0,255);px[o*4+3]=255;}}
 return{w:S,h:S,px};}
const turned=(a,b)=>{const c=Math.cos(a),s=Math.sin(a),d=Math.cos(b),e=Math.sin(b);return[[c,0,-s],[s*e,d,c*e],[s*d,-e,c*d]];};
module.exports={PIECES,Mesh,pictures,draw,turned};

if(require.main===module){const [,,out,view]=process.argv;if(!out){console.log('node pieces.js <gamedata> [preview.png]');process.exit(1);}
 const look=pictures(path.join(out,'textures/gore'));fs.mkdirSync(path.join(out,'meshes/gore'),{recursive:true});const S=240,names=Object.keys(PIECES),W=S*names.length,sheet={w:W,h:S*2,px:new Float32Array(W*S*2*4)};
 names.forEach((n,i)=>{const m=PIECES[n]().done(),b=m.ogf();fs.writeFileSync(path.join(out,'meshes/gore',n+'.ogf'),b);console.log(n.padEnd(8),m.P.length,'corners',m.T.length,'triangles',m.half.map(v=>(v*200).toFixed(1)).join(' x '),'cm',b.length,'bytes');
  if(view)[turned(.6,.5),turned(2.6,-.4)].forEach((t,r)=>{const d=draw(m,look,S,t,.95);for(let y=0;y<S;y++)sheet.px.set(d.px.subarray(y*S*4,(y+1)*S*4),((r*S+y)*W+i*S)*4);});});
 if(view){I.png(view,sheet);I.png(view.replace(/\.png$/,'_atlas.png'),look.base);}}
