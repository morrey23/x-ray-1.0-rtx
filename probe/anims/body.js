// a man from a library of motions and a visual : his bones, his poses, a limb that reaches for a place, new motions for the library
const fs=require('fs');const O=require('./omf.js'),F=require('./fold.js');
// vectors and matrices
const sub=(a,b)=>a.map((v,i)=>v-b[i]),add=(a,b)=>a.map((v,i)=>v+b[i]),mulv=(a,s)=>a.map(v=>v*s),dot=(a,b)=>a.reduce((s,v,i)=>s+v*b[i],0),len=a=>Math.hypot(...a),nrm=a=>mulv(a,1/(len(a)||1)),cross=(a,b)=>[a[1]*b[2]-a[2]*b[1],a[2]*b[0]-a[0]*b[2],a[0]*b[1]-a[1]*b[0]],mix=(p,q,t)=>add(mulv(p,1-t),mulv(q,t));
const only=m=>({...m,c:[0,0,0]}),at=(m,c)=>({...m,c}),inv=m=>{const r={i:[m.i[0],m.j[0],m.k[0]],j:[m.i[1],m.j[1],m.k[1]],k:[m.i[2],m.j[2],m.k[2]],c:[0,0,0]};r.c=mulv(F.dir(r,m.c),-1);return r;};
const rot=(ax,a)=>{const [x,y,z]=nrm(ax),c=Math.cos(a),s=Math.sin(a),t=1-c;return{i:[t*x*x+c,t*x*y+s*z,t*x*z-s*y],j:[t*x*y-s*z,t*y*y+c,t*y*z+s*x],k:[t*x*z+s*y,t*y*z-s*x,t*z*z+c],c:[0,0,0]};},Y=[0,1,0];
const smooth=x=>x*x*(3-2*x);
const slerp=(a,b,t)=>{let d=dot(a,b);if(d<0){b=mulv(b,-1);d=-d;}if(d>.9995)return F.norm(add(a,mulv(sub(b,a),t)));const o=Math.acos(d);return add(mulv(a,Math.sin((1-t)*o)/Math.sin(o)),mulv(b,Math.sin(t*o)/Math.sin(o)));};
const turned=(a,b,t)=>F.rotation(slerp(F.norm(F.quat(a)),F.norm(F.quat(b)),t));
Object.assign(exports,{sub,add,mulv,dot,len,nrm,cross,mix,only,at,inv,rot,Y,smooth,turned});
exports.open=(lib,visual)=>{
// the skeleton
const g=fs.readFileSync(visual);const chunk=(b,s,e,id)=>{for(let p=s;p+8<=e;){const i=b.readUInt32LE(p)&0x7fffffff,z=b.readUInt32LE(p+4);if(i===id)return[p+8,p+8+z];p+=8+z;}};const str=p=>{let q=p;while(g[q])q++;return[g.toString('latin1',p,q).toLowerCase(),q+1];};
const bones=[],parent={},kids={};{let [p]=chunk(g,0,g.length,13);const n=g.readUInt32LE(p);p+=4;for(let i=0;i<n;i++){let a,c;[a,p]=str(p);[c,p]=str(p);p+=60;bones.push(a);parent[a]=c;}}for(const b of bones)(kids[parent[b]]=kids[parent[b]]||[]).push(b);
const L=O.read(lib),index=b=>L.bones.findIndex(n=>n.toLowerCase()===b),motion=n=>L.motions.find(m=>m.name.toLowerCase()===n);
const local=(n,f)=>{const m=motion(n);if(!m)throw Error('no motion '+n);const r={};for(const b of bones)r[b]=F.at(O.track(m.keys[index(b)],m.length),f);return r;};
const world=l=>{const w={};for(const b of bones)w[b]=w[parent[b]]?F.mul(w[parent[b]],l[b]):l[b];return w;};
const basis=(d,n)=>{const x=nrm(d),z=nrm(n);return{i:x,j:cross(z,x),k:z,c:[0,0,0]};};
// a limb a - b - c : c comes to the target, the bend looks to the pole and stays above the floor
const bend=(w,a,b,c,target,pole)=>{const A=w[a].c,la=len(sub(w[b].c,A)),lb=len(sub(w[c].c,w[b].c)),d=Math.min(len(sub(target,A)),(la+lb)*.995),v=nrm(sub(target,A)),end=add(A,mulv(v,d)),cos=(la*la+d*d-lb*lb)/(2*la*d);
 const B=add(add(A,mulv(v,la*cos)),mulv(nrm(sub(pole,mulv(v,dot(pole,v)))),la*Math.sqrt(Math.max(0,1-cos*cos))));const o1=sub(w[b].c,A),o2=sub(w[c].c,w[b].c),n0=cross(o1,o2),n1=cross(sub(B,A),sub(end,B));
 const R1=F.mul(basis(sub(B,A),n1),inv(basis(o1,n0))),R2=F.mul(basis(sub(end,B),n1),inv(basis(o2,n0)));return{a:at(F.mul(R1,only(w[a])),A),b:at(F.mul(R2,only(w[b])),B),end,R2};};
const limb=(w,a,b,c,target,pole)=>{for(let k=0;;k+=.15){const r=bend(w,a,b,c,target,[pole[0],pole[1]+k,pole[2]]);if(r.b.c[1]>=.045||k>4){w[a]=r.a;w[b]=r.b;return r;}}};
const follow=(w,l,b)=>{for(const k of kids[b]||[]){w[k]=F.mul(w[b],l[k]);follow(w,l,k);}};
const low=w=>Math.min(...bones.map(b=>w[b].c[1]));
const push=(name,frames,flags)=>{if(motion(name))throw Error('it is there already '+name);const keys=L.bones.map(n=>{const b=n.toLowerCase();if(!bones.includes(b))throw Error('no bone '+n);let last=null;const R=[],T=[];for(const l of frames){let q=F.norm(F.quat(l[b]));if(last&&dot(q,last)<0)q=mulv(q,-1);last=q;R.push(q);T.push(l[b].c);}if(parent[b]&&T.every(t=>len(sub(t,T[0]))<.002))T.fill(T[0]);return O.pack(R,T);});
 L.defs.push({name,flags,part:65535,motion:L.motions.length,speed:1,power:1,accrue:4,falloff:4,marks:[]});L.motions.push({name,length:frames.length,keys});};
// all of him at once
const moved=(l,turn,x,z)=>{const m=F.mul(rot(Y,turn),l.bip01_pelvis);return{...l,bip01_pelvis:{...m,c:add(m.c,[x,0,z])}};};
const write=out=>{const bytes=O.write(L,out),B=O.read(out);L.motions.forEach((m,i)=>{if(!m.keys.every((k,j)=>k.equals(B.motions[i].keys[j])))throw Error('read back '+m.name);});console.log(bytes,'bytes,',L.motions.length,'motions, read back, the same');};
return{bones,parent,L,motion,local,world,limb,follow,low,push,moved,write};};
