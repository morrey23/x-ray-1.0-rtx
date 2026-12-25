// reads and writes a library of motions (.omf) : the parts, the definitions and the keys as they lie in the file
const fs=require('fs');
const FL={T:1,NOR:2,T16:4};
exports.read=file=>{const b=fs.readFileSync(file);const find=(s,e,id)=>{for(let p=s;p+8<=e;){const i=b.readUInt32LE(p),z=b.readUInt32LE(p+4);if((i&0x7fffffff)===id){if(i>>>31)throw Error('compressed chunk');return[p+8,p+8+z];}p+=8+z;}return null;};
 const top=[];for(let p=0;p+8<=b.length;){top.push([b.readUInt32LE(p),b.readUInt32LE(p+4)]);p+=8+b.readUInt32LE(p+4);}
 const str=p=>{let q=p;while(b[q])q++;return[b.toString('latin1',p,q),q+1];};const L={file,top,parts:[],bones:[],defs:[],motions:[]};
 let [p,e]=find(0,b.length,15);L.version=b.readUInt16LE(p);p+=2;const np=b.readUInt16LE(p);p+=2;
 for(let i=0;i<np;i++){let name,n;[name,p]=str(p);const c=b.readUInt16LE(p);p+=2;const part={name,bones:[]};for(let k=0;k<c;k++){[n,p]=str(p);const id=b.readUInt32LE(p);p+=4;L.bones[id]=n;part.bones.push(id);}L.parts.push(part);}
 const nd=b.readUInt16LE(p);p+=2;
 for(let i=0;i<nd;i++){const d={};[d.name,p]=str(p);d.flags=b.readUInt32LE(p);d.part=b.readUInt16LE(p+4);d.motion=b.readUInt16LE(p+6);[d.speed,d.power,d.accrue,d.falloff]=[8,12,16,20].map(o=>b.readFloatLE(p+o));p+=24;d.marks=[];
  if(L.version>=4){const c=b.readUInt32LE(p);p+=4;for(let k=0;k<c;k++){let q=p;while(b[q]!==13&&b[q]!==10)q++;const m={name:b.toString('latin1',p,q),at:[]};while(b[q]===13||b[q]===10)q++;m.eol=b.toString('latin1',p+m.name.length,q);p=q;const t=b.readUInt32LE(p);p+=4;for(let j=0;j<t;j++){m.at.push([b.readFloatLE(p),b.readFloatLE(p+4)]);p+=8;}d.marks.push(m);}}
  L.defs.push(d);}
 if(p!==e)throw Error('parameters end '+p+' '+e);
 const [ms,me]=find(0,b.length,14);const nb=L.bones.length;
 for(let c=ms;c+8<=me;){const id=b.readUInt32LE(c)&0x7fffffff,z=b.readUInt32LE(c+4);let q=c+8;const end=q+z;c=end;if(id===0){L.count=b.readUInt32LE(q);continue;}const m={id};[m.name,q]=str(q);m.length=b.readUInt32LE(q);q+=4;m.keys=[];
  for(let i=0;i<nb;i++){const s=q,f=b[q++];q+=(f&FL.NOR)?8:4+m.length*8;q+=(f&FL.T)?4+m.length*((f&FL.T16)?6:3)+24:12;m.keys.push(b.subarray(s,q));}
  if(q!==end)throw Error(m.name+' ends '+q+' '+end);L.motions.push(m);}
 return L;};
// one bone of a motion : rotations and translations
exports.track=(raw,length)=>{let q=0;const f=raw[q++];const T={f,R:[],T:[]};const n=(f&FL.NOR)?1:length;if(!(f&FL.NOR)){T.crcR=raw.readUInt32LE(q);q+=4;}for(let k=0;k<n;k++,q+=8)T.R.push([0,2,4,6].map(d=>raw.readInt16LE(q+d)));
 if(f&FL.T){T.crcT=raw.readUInt32LE(q);q+=4;const w=(f&FL.T16)?6:3;const K=[];for(let k=0;k<length;k++,q+=w)K.push((f&FL.T16)?[0,2,4].map(d=>raw.readInt16LE(q+d)):[0,1,2].map(d=>raw.readInt8(q+d)));T.S=[0,4,8].map(d=>raw.readFloatLE(q+d));T.I=[12,16,20].map(d=>raw.readFloatLE(q+d));T.T=K.map(k=>k.map((v,d)=>v*T.S[d]+T.I[d]));}else T.T=[[0,4,8].map(d=>raw.readFloatLE(q+d))];return T;};
// the crc of xrCore, the engine shares equal keys by it
const TAB=new Uint32Array(256);for(let i=0;i<256;i++){let c=i;for(let k=0;k<8;k++)c=c&1?(c>>>1)^0xEDB88320:c>>>1;TAB[i]=c>>>0;}
exports.crc32=b=>{let c=0xffffffff;for(const x of b)c=(c>>>8)^TAB[(c^x)&255];return(c^0xffffffff)>>>0;};
exports.FL=FL;
const i16=(a,w)=>{const b=Buffer.alloc(a.length*w*2);a.forEach((k,i)=>k.forEach((v,d)=>b.writeInt16LE(v,(i*w+d)*2)));return b;};
const u32=v=>{const b=Buffer.alloc(4);b.writeUInt32LE(v>>>0);return b;},u16=v=>{const b=Buffer.alloc(2);b.writeUInt16LE(v);return b;},f32=(...a)=>{const b=Buffer.alloc(4*a.length);a.forEach((v,i)=>b.writeFloatLE(v,i*4));return b;},sz=s=>Buffer.from(s+'\0','latin1');
// rotations as unit quaternions x y z w, translations in metres
exports.pack=(R,T)=>{const same=(a,e)=>a.every(k=>k.every((v,d)=>Math.abs(v-a[0][d])<=e));const q=R.map(k=>k.map(v=>Math.max(-32767,Math.min(32767,Math.round(v*32767)))));const out=[];let f=0;const one=same(q,0);if(one)f|=FL.NOR;const still=same(T,1e-5);if(!still)f|=FL.T|FL.T16;out.push(Buffer.from([f]));
 const rk=i16(one?[q[0]]:q,4);if(!one)out.push(u32(exports.crc32(rk)));out.push(rk);
 if(still)out.push(f32(...T[0]));else{const lo=[0,1,2].map(d=>Math.min(...T.map(t=>t[d]))),hi=[0,1,2].map(d=>Math.max(...T.map(t=>t[d])));const I=lo.map((v,d)=>(v+hi[d])/2),S=lo.map((v,d)=>(hi[d]-v)/2/32767);const tk=i16(T.map(t=>t.map((v,d)=>S[d]>0?Math.max(-32767,Math.min(32767,Math.round((v-I[d])/S[d]))):0)),3);out.push(u32(exports.crc32(tk)),tk,f32(...S,...I));}return Buffer.concat(out);};
exports.write=(L,file)=>{const chunk=(id,d)=>Buffer.concat([u32(id),u32(d.length),d]);const M=[chunk(0,u32(L.motions.length))];L.motions.forEach((m,i)=>M.push(chunk(i+1,Buffer.concat([sz(m.name),u32(m.length),...m.keys]))));
 const P=[u16(L.version),u16(L.parts.length)];for(const p of L.parts){P.push(sz(p.name),u16(p.bones.length));for(const id of p.bones)P.push(sz(L.bones[id]),u32(id));}P.push(u16(L.defs.length));for(const d of L.defs){P.push(sz(d.name),u32(d.flags),u16(d.part),u16(d.motion),f32(d.speed,d.power,d.accrue,d.falloff));if(L.version>=4){P.push(u32(d.marks.length));for(const m of d.marks){P.push(Buffer.from(m.name+m.eol,'latin1'),u32(m.at.length));for(const a of m.at)P.push(f32(...a));}}}
 const parts={14:Buffer.concat(M),15:Buffer.concat(P)};const out=Buffer.concat(L.top.map(([id])=>chunk(id,parts[id&0x7fffffff])));fs.writeFileSync(file,out);return out.length;};
