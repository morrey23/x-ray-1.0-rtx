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
// rotations and translations of the folded pelvis, frame by frame
const pelvis=(L,m)=>{const ts=['root_stalker','bip01','bip01_pelvis'].map(n=>L.bones.indexOf(n)).map(i=>O.track(m.keys[i],m.length));const R=[],T=[];let last=null;for(let f=0;f<m.length;f++){const w=mul(mul(at(ts[0],f),at(ts[1],f)),at(ts[2],f));let q=norm(quat(w));if(last&&q.reduce((s,v,d)=>s+v*last[d],0)<0)q=q.map(v=>-v);last=q;R.push(q);T.push(w.c);}return{R,T,parts:ts};};
// keys of a motion in the order of our bones
const convert=(ours,L,m)=>ours.bones.map((n,i)=>{if(i===0){const p=pelvis(L,m);return O.pack(p.R,p.T);}const j=L.bones.indexOf(n);if(j<0)throw Error('no bone '+n);return m.keys[j];});
const angle=(a,b)=>2*Math.acos(Math.min(1,Math.abs(norm(a).reduce((s,v,d)=>s+v*norm(b)[d],0))))*180/Math.PI;
// world places of all the bones, the parents from a visual
const pose=(L,tracks,parent,f)=>{const w={};for(const n of Object.keys(parent)){const i=L.bones.indexOf(n);if(i<0)continue;const l=at(tracks[i],f);w[n]=parent[n]&&w[parent[n]]?mul(w[parent[n]],l):l;}return w;};
module.exports={rotation,mul,quat,norm,at,pelvis,convert,angle,pose,dir};
