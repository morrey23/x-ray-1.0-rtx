// node spots.js <levelDir> <gamemtl.xr> : cover points as in CCoverManager, then the walls that fit the poses, by rays (AT=x,z R=metres)
const fs=require('fs');const dir=process.argv[2];
const MT=(()=>{const b=fs.readFileSync(process.argv[3]);const chunk=(s,e,id)=>{for(let p=s;p+8<=e;){const i=b.readUInt32LE(p)&0x7fffffff,z=b.readUInt32LE(p+4);if(id===undefined||i===id)return[p+8,p+8+z];p+=8+z;}};
 const m=new Map(),[s,e]=chunk(0,b.length,0x1002);for(let p=s;p+8<=e;){const z=b.readUInt32LE(p+4),a=p+8,c=a+z;const main=chunk(a,c,0x1000),fl=chunk(a,c,0x1001),fa=chunk(a,c,0x1003);let q=main[0]+4;while(b[q])q++;m.set(b.readUInt32LE(main[0]),{name:b.toString('latin1',main[0]+4,q),fl:b.readUInt32LE(fl[0]),vis:b.readFloatLE(fa[0]+8),shoot:b.readFloatLE(fa[0])});p=c;}return m;})();
// geometry
const cf=fs.readFileSync(dir+'/level.cform');const nv=cf.readUInt32LE(4),nf=cf.readUInt32LE(8);const bb=[0,1,2,3,4,5].map(i=>cf.readFloatLE(12+i*4));
if(36+nv*12+nf*16!==cf.length)throw Error('cform size');
const V=new Float32Array(cf.buffer.slice(cf.byteOffset+36,cf.byteOffset+36+nv*12)),F=new Uint32Array(cf.buffer.slice(cf.byteOffset+36+nv*12,cf.byteOffset+cf.length));
const CS=2,GX=Math.ceil((bb[3]-bb[0])/CS)+1,GZ=Math.ceil((bb[5]-bb[2])/CS)+1;const cell=new Map();let used=0;
for(let i=0;i<nf;i++){const m=MT.get(F[i*4+3]&0x3fff);if(m&&((m.fl&(1<<7))||m.vis>.5))continue;used++;
 const a=F[i*4]*3,b=F[i*4+1]*3,c=F[i*4+2]*3;const x0=Math.floor((Math.min(V[a],V[b],V[c])-bb[0])/CS),x1=Math.floor((Math.max(V[a],V[b],V[c])-bb[0])/CS),z0=Math.floor((Math.min(V[a+2],V[b+2],V[c+2])-bb[2])/CS),z1=Math.floor((Math.max(V[a+2],V[b+2],V[c+2])-bb[2])/CS);
 for(let x=x0;x<=x1;x++)for(let z=z0;z<=z1;z++){const k=x*GZ+z;let l=cell.get(k);if(!l)cell.set(k,l=[]);l.push(i);}}
const stamp=new Uint32Array(nf);let ray=0,rays=0;
function tri(i,ox,oy,oz,dx,dy,dz,max){const a=F[i*4]*3,b=F[i*4+1]*3,c=F[i*4+2]*3;const ax=V[a],ay=V[a+1],az=V[a+2],e1x=V[b]-ax,e1y=V[b+1]-ay,e1z=V[b+2]-az,e2x=V[c]-ax,e2y=V[c+1]-ay,e2z=V[c+2]-az;
 const px=dy*e2z-dz*e2y,py=dz*e2x-dx*e2z,pz=dx*e2y-dy*e2x;const det=e1x*px+e1y*py+e1z*pz;if(Math.abs(det)<1e-9)return max;const q=1/det,tx=ox-ax,ty=oy-ay,tz=oz-az;const u=(tx*px+ty*py+tz*pz)*q;if(u<0||u>1)return max;
 const rx=ty*e1z-tz*e1y,ry=tz*e1x-tx*e1z,rz=tx*e1y-ty*e1x;const v=(dx*rx+dy*ry+dz*rz)*q;if(v<0||u+v>1)return max;const t=(e2x*rx+e2y*ry+e2z*rz)*q;return t>0&&t<max?t:max;}
function pick(ox,oy,oz,dx,dy,dz,max){rays++;ray++;let best=max,x=Math.floor((ox-bb[0])/CS),z=Math.floor((oz-bb[2])/CS);const sx=dx>0?1:-1,sz=dz>0?1:-1;const ix=Math.abs(dx)<1e-9?Infinity:CS/Math.abs(dx),iz=Math.abs(dz)<1e-9?Infinity:CS/Math.abs(dz);
 let nx=ix===Infinity?Infinity:((dx>0?(x+1)*CS:x*CS)-(ox-bb[0]))/dx,nz=iz===Infinity?Infinity:((dz>0?(z+1)*CS:z*CS)-(oz-bb[2]))/dz,t=0;
 for(;;){const l=cell.get(x*GZ+z);if(l)for(const i of l){if(stamp[i]===ray)continue;stamp[i]=ray;best=tri(i,ox,oy,oz,dx,dy,dz,best);}t=Math.min(nx,nz);if(t>=best||x<0||z<0||x>GX||z>GZ)return best;if(nx<nz){x+=sx;nx+=ix;}else{z+=sz;nz+=iz;}}}
const los=(a,b)=>{const d=[b[0]-a[0],b[1]-a[1],b[2]-a[2]],l=Math.hypot(...d);return pick(a[0],a[1],a[2],d[0]/l,d[1]/l,d[2]/l,l)>=l;};
// ai map
const ai=fs.readFileSync(dir+'/level.ai');const N=ai.readUInt32LE(4),sz=ai.readFloatLE(8),fy=ai.readFloatLE(12),ab=[0,1,2,3,4,5].map(i=>ai.readFloatLE(16+i*4));if(56+N*21!==ai.length)throw Error('ai size');
const row=Math.floor((ab[5]-ab[2])/sz+1e-3+1.5),INV=0x7fffff;
const link=(i,k)=>{const o=56+i*21;return k===0?ai.readUInt32LE(o)&INV:k===1?(ai.readUInt32LE(o+2)>>>7)&INV:k===2?(ai.readUInt32LE(o+5)>>>6)&INV:(ai.readUInt32LE(o+8)>>>5)&INV;};
const cov=(i,k)=>(ai.readUInt16LE(56+i*21+12)>>(k*4))&15,ok=v=>v<N;
const pos=i=>{const o=56+i*21+16,xz=ai.readUIntLE(o,3);return[Math.floor(xz/row)*sz+ab[0],ai.readUInt16LE(o+3)/65535*fy+ab[1],(xz%row)*sz+ab[2]];};
const tmp=new Uint8Array(N);for(let i=0;i<N;i++){if(cov(i,0)+cov(i,1)+cov(i,2)+cov(i,3)===0)continue;for(let k=0;k<4;k++)if(!ok(link(i,k))){tmp[i]=1;break;}}
const cv=(i,a,b)=>{const l=link(i,a);if(!ok(l))return 0;const m=link(l,b);return ok(m)&&tmp[m];},cp=(i,k,a,b)=>!ok(link(i,k))&&(!ok(link(i,a))||!ok(link(i,b))||cv(i,a,k)||cv(i,b,k));
const pts=[];for(let i=0;i<N;i++)if(tmp[i]&&(process.env.EDGE||cp(i,0,1,3)||cp(i,2,1,3)||cp(i,1,0,2)||cp(i,3,0,2)))pts.push(i);
console.log(dir.split('/').pop(),'tris',nf,'solid',used,'nodes',N,'cell',sz.toFixed(2),'cover points',pts.length);

// patterns measured in stalker_animation.omf ; side: + right, - left, looking at the enemy ; the back is at the wall
const OPEN=12,BACK=.35,REACH=1.5;let gap=0,gapSide=0;
const PT=[{t:'norm_left',hide:-.17,peek:-.89,hs:[.4,1,1.5,1.7],fire:[1.25,1.45]},{t:'norm_right',hide:.30,peek:.80,hs:[.4,1,1.5,1.7],fire:[1.25,1.45]},
 {t:'cr_left',hide:-.16,peek:-.90,hs:[.4,.7,1.05],fire:[.75,.95]},{t:'cr_right',hide:.29,peek:.67,hs:[.4,.7,1.05],fire:[.7,.9]},{t:'cr_up',hide:-.07,peek:-.1,hs:[.4,.7,1.0],fire:[1.2,1.4]},
 {t:'bar_0',hide:-.15,peek:.39,hs:[.4,1,1.4,1.6],fire:[1.35,1.55]},{t:'bar_3',hide:-.21,peek:.41,hs:[.4,.8,1.2,1.4],fire:[1.05,1.25]},{t:'bar_2',hide:.1,peek:.07,hs:[.3,.5,.7],fire:[.9,1.05]}];
let hitTri=-1;const triN=(ox,oy,oz,dx,dz,m)=>{let best=m,id=-1;ray++;rays++;for(let x=Math.floor((Math.min(ox,ox+dx*m)-bb[0])/CS);x<=Math.floor((Math.max(ox,ox+dx*m)-bb[0])/CS);x++)for(let z=Math.floor((Math.min(oz,oz+dz*m)-bb[2])/CS);z<=Math.floor((Math.max(oz,oz+dz*m)-bb[2])/CS);z++)for(const i of cell.get(x*GZ+z)||[]){if(stamp[i]===ray)continue;stamp[i]=ray;const t=tri(i,ox,oy,oz,dx,0,dz,best);if(t<best){best=t;id=i;}}
 if(id<0)return null;const A=F[id*4]*3,B=F[id*4+1]*3,C=F[id*4+2]*3;const u=[0,1,2].map(d=>V[B+d]-V[A+d]),v=[0,1,2].map(d=>V[C+d]-V[A+d]);let n=[u[1]*v[2]-u[2]*v[1],u[2]*v[0]-u[0]*v[2],u[0]*v[1]-u[1]*v[0]];const l=Math.hypot(...n)||1;n=n.map(q=>q/l);if(n[0]*dx+n[2]*dz>0)n=n.map(q=>-q);return{t:best,n};};
const floor=(x,y,z)=>{const t=pick(x,y+.7,z,0,-1,0,1.3);return t<1.3?y+.7-t:null;};
function poses(p){const r=[],seen=[];for(let k=0;k<16;k++){const a=k*Math.PI/8,q=triN(p[0],p[1]+.7,p[2],Math.sin(a),Math.cos(a),REACH);if(!q||Math.abs(q.n[1])>.5)continue;const l=Math.hypot(q.n[0],q.n[2]),d=[-q.n[0]/l,-q.n[2]/l];if(d[0]*Math.sin(a)+d[1]*Math.cos(a)<.7)continue;if(seen.some(e=>e[0]*d[0]+e[1]*d[1]>.95))continue;seen.push(d);
  const s=[d[1],-d[0]],bx=p[0]+Math.sin(a)*q.t-d[0]*BACK,bz=p[2]+Math.cos(a)*q.t-d[1]*BACK;let up=false,upGap=false,side=false;
  for(const m of PT)for(let n=0;n<21;n++){const u=(n&1?1:-1)*Math.ceil(n/2)*.1,x=bx+s[0]*u,z=bz+s[1]*u,y=floor(x,p[1],z);if(y===null||Math.abs(y-p[1])>.4)continue;
   const at=(o,h,dx,dz,mx)=>pick(x+s[0]*o,y+h,z+s[1]*o,dx,0,dz,mx);
   if(!m.hs.every(h=>at(m.hide,h,d[0],d[1],.8)<.8))continue;const g=Math.sign(m.peek);
   if(m.t!=='cr_up'){if(at(0,.8,s[0]*g,s[1]*g,Math.abs(m.peek)+.25)<Math.abs(m.peek)+.25)continue;const f=floor(x+s[0]*m.peek,y,z+s[1]*m.peek);if(f===null||Math.abs(f-y)>.3)continue;}
   else if(at(m.peek,1.2,d[0],d[1],1)>=1&&at(m.peek,1.55,d[0],d[1],1)<1)upGap=true;
   if(!m.fire.every(h=>at(m.peek,h,d[0],d[1],OPEN)>=OPEN))continue;
   if(m.t==='cr_up')up=true;else side=true;r.push({d,t:m.t,at:[x,y,z],h:[x+s[0]*m.hide,y+m.hs[m.hs.length-1]-.1,z+s[1]*m.hide],e:[x+s[0]*m.peek,y+m.fire[0]+.05,z+s[1]*m.peek]});break;}
  if(upGap&&!up){gap++;if(side)gapSide++;}}return r;}
const t0=process.hrtime.bigint();rays=0;const P=new Map(),cnt={};let any=0;for(const i of pts){const q=poses(pos(i));if(q.length){any++;P.set(i,q);}for(const t of new Set(q.map(x=>x.t)))cnt[t]=(cnt[t]||0)+1;}
const ms=Number(process.hrtime.bigint()-t0)/1e6;console.log('usable',any,(any/pts.length*100).toFixed(0)+'%',JSON.stringify(cnt),'rays/point',(rays/pts.length).toFixed(0),'ms total',ms.toFixed(0),'us/ray',(ms*1000/rays).toFixed(1));

const C=(process.env.AT||'-205,-145').split(',').map(Number),R=+(process.env.R||90);const best={};
for(const [i,q] of P)for(const o of q){const d=Math.hypot(o.at[0]-C[0],o.at[2]-C[1]);if(d>R)continue;(best[o.t]??=[]).push({r:+d.toFixed(0),at:o.at.map(v=>+v.toFixed(2)),d:o.d.map(v=>+v.toFixed(3)),i});}
for(const k in best){best[k].sort((a,b)=>a.r-b.r);console.log(k,best[k].length);for(const o of best[k].slice(0,8))console.log('  ',JSON.stringify(o));}