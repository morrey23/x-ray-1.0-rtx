// the pelvis of Call of Pripyat hangs under root_stalker and bip01, ours is the root : the three are folded into one
const O=require('./omf.js');const I=1/32767;
// Fmatrix::rotation, mul_43 and Fquaternion::set of the engine
const rotation=([x,y,z,w])=>({i:[1-2*(y*y+z*z),2*(x*y-w*z),2*(x*z+w*y)],j:[2*(x*y+w*z),1-2*(x*x+z*z),2*(y*z-w*x)],k:[2*(x*z-w*y),2*(y*z+w*x),1-2*(x*x+y*y)],c:[0,0,0]});
const dir=(m,v)=>[0,1,2].map(d=>m.i[d]*v[0]+m.j[d]*v[1]+m.k[d]*v[2]);const mul=(a,b)=>({i:dir(a,b.i),j:dir(a,b.j),k:dir(a,b.k),c:dir(a,b.c).map((v,d)=>v+a.c[d])});
const quat=M=>{const [a,b,c]=[M.i,M.j,M.k];const t=a[0]+b[1]+c[2];let x,y,z,w,s;if(t>0){s=Math.sqrt(t+1);w=s/2;s=.5/s;x=(c[1]-b[2])*s;y=(a[2]-c[0])*s;z=(b[0]-a[1])*s;}
 else if(a[0]>b[1]&&a[0]>c[2]){s=Math.sqrt(a[0]-(b[1]+c[2])+1);x=s/2;s=.5/s;w=(c[1]-b[2])*s;y=(a[1]+b[0])*s;z=(a[2]+c[0])*s;}
 else if(b[1]>c[2]){s=Math.sqrt(b[1]-(c[2]+a[0])+1);y=s/2;s=.5/s;w=(a[2]-c[0])*s;z=(b[2]+c[1])*s;x=(b[0]+a[1])*s;}
 else{s=Math.sqrt(c[2]-(a[0]+b[1])+1);z=s/2;s=.5/s;w=(b[0]-a[1])*s;x=(c[0]+a[2])*s;y=(c[1]+b[2])*s;}return[x,y,z,w];};
const norm=q=>{const l=Math.hypot(...q)||1;return q.map(v=>v/l);};
const at=(t,f)=>{const m=rotation(norm(t.R[Math.min(f,t.R.length-1)].map(v=>v*I)));m.c=t.T[Math.min(f,t.T.length-1)];return m;};
const inverse=m=>{const r={i:[m.i[0],m.j[0],m.k[0]],j:[m.i[1],m.j[1],m.k[1]],k:[m.i[2],m.j[2],m.k[2]],c:[0,0,0]};r.c=dir(r,m.c).map(v=>-v);return r;};
// where the root of a motion is at its end, their engine leaves the object there
const root=(L,m)=>at(O.track(m.keys[L.bones.indexOf('root_stalker')],m.length),m.length-1);
// rotations and translations of the folded pelvis, frame by frame ; frame : where the object of the motion is in the frame that we want
const pelvis=(L,m,frame)=>{const ts=['root_stalker','bip01','bip01_pelvis'].map(n=>L.bones.indexOf(n)).map(i=>O.track(m.keys[i],m.length));const R=[],T=[];let last=null;for(let f=0;f<m.length;f++){let w=mul(mul(at(ts[0],f),at(ts[1],f)),at(ts[2],f));if(frame)w=mul(frame,w);let q=norm(quat(w));if(last&&q.reduce((s,v,d)=>s+v*last[d],0)<0)q=q.map(v=>-v);last=q;R.push(q);T.push(w.c);}return{R,T,parts:ts};};
// keys of a motion in the order of our bones
const convert=(ours,L,m,frame)=>ours.bones.map((n,i)=>{if(i===0){const p=pelvis(L,m,frame);return O.pack(p.R,p.T);}const j=L.bones.indexOf(n);if(j<0)throw Error('no bone '+n);return m.keys[j];});
const angle=(a,b)=>2*Math.acos(Math.min(1,Math.abs(norm(a).reduce((s,v,d)=>s+v*norm(b)[d],0))))*180/Math.PI;
// world places of all the bones, the parents from a visual
const pose=(L,tracks,parent,f)=>{const w={};for(const n of Object.keys(parent)){const i=L.bones.indexOf(n);if(i<0)continue;const l=at(tracks[i],f);w[n]=parent[n]&&w[parent[n]]?mul(w[parent[n]],l):l;}return w;};
module.exports={rotation,inverse,root,mul,quat,norm,at,pelvis,convert,angle,pose,dir};
