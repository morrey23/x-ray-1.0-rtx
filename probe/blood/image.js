// Noise, and the files of the pictures : dds with its small levels (DXT1, DXT5), png to look at. Nothing in here is taken from the game
const fs=require('fs'),z=require('zlib');
const lerp=(a,b,t)=>a+(b-a)*t,clamp=(v,a=0,b=1)=>v<a?a:v>b?b:v,step=(a,b,v)=>{const t=clamp((v-a)/(b-a));return t*t*(3-2*t);},mix=(a,b,t)=>a.map((v,i)=>lerp(v,b[i],t));
const random=seed=>{let s=seed>>>0;return()=>{s=(s+0x6d2b79f5)>>>0;let t=Math.imul(s^(s>>>15),1|s);t=(t+Math.imul(t^(t>>>7),61|t))^t;return((t^(t>>>14))>>>0)/4294967296;};};
const hash=(x,y,z,k)=>{let h=Math.imul(x,374761393)^Math.imul(y,668265263)^Math.imul(z,2147483647^x)^Math.imul(k,1274126177);h=Math.imul(h^(h>>>13),1274126177);h^=h>>>16;return(h>>>0)/4294967296;};
// -1..1, by slopes that point anywhere : by values alone it would show the grid
const SLOPES=(()=>{const r=random(5),l=[];while(l.length<256){const v=[r()*2-1,r()*2-1,r()*2-1],m=Math.hypot(...v);if(m<1&&m>.1)l.push(v.map(c=>c/m));}return l;})();
function noise(x,y,z,seed=0){const X=Math.floor(x),Y=Math.floor(y),Z=Math.floor(z),f=t=>t*t*t*(t*(t*6-15)+10),u=f(x-X),v=f(y-Y),w=f(z-Z),h=(a,b,c)=>{const s=SLOPES[hash(X+a,Y+b,Z+c,seed)*256|0];return s[0]*(x-X-a)+s[1]*(y-Y-b)+s[2]*(z-Z-c);};
 return clamp(1.55*lerp(lerp(lerp(h(0,0,0),h(1,0,0),u),lerp(h(0,1,0),h(1,1,0),u),v),lerp(lerp(h(0,0,1),h(1,0,1),u),lerp(h(0,1,1),h(1,1,1),u),v),w),-1,1);}
const fbm=(x,y,z,n=4,seed=0)=>{let s=0,a=.5;for(let i=0;i<n;i++){s+=a*noise(x,y,z,seed+i);x*=2.03;y*=2.03;z*=2.03;a*=.5;}return s;};
const ridge=(x,y,z,n=4,seed=0)=>{let s=0,a=.5;for(let i=0;i<n;i++){s+=a*(1-2*Math.abs(noise(x,y,z,seed+i)));x*=2.03;y*=2.03;z*=2.03;a*=.5;}return s;};

// a picture is {w,h,px} : four floats of 0..255 for a pixel
const picture=(w,h,f)=>{const px=new Float32Array(w*h*4);for(let y=0;y<h;y++)for(let x=0;x<w;x++){const c=f(x,y);for(let k=0;k<4;k++)px[(y*w+x)*4+k]=clamp(c[k]??255,0,255);}return{w,h,px};};
// the colour of what is not seen does not get into a smaller level : it would be a dark rim
function half({w,h,px},weighted){const W=Math.max(1,w>>1),H=Math.max(1,h>>1),o=new Float32Array(W*H*4);
 for(let y=0;y<H;y++)for(let x=0;x<W;x++){let s=[0,0,0,0],m=0;for(let j=0;j<2;j++)for(let i=0;i<2;i++){const p=(Math.min(h-1,y*2+j)*w+Math.min(w-1,x*2+i))*4,a=weighted?px[p+3]+.01:1;for(let k=0;k<3;k++)s[k]+=px[p+k]*a;s[3]+=px[p+3];m+=a;}
  const q=(y*W+x)*4;for(let k=0;k<3;k++)o[q+k]=s[k]/m;o[q+3]=s[3]/4;}return{w:W,h:H,px:o};}
const c565=c=>(Math.round(clamp(c[0]/255)*31)<<11)|(Math.round(clamp(c[1]/255)*63)<<5)|Math.round(clamp(c[2]/255)*31),u565=c=>[(c>>11)*255/31,((c>>5)&63)*255/63,(c&31)*255/31];
function colors(b,o,t,weighted){let m=[0,0,0],n=0;const W=t.map(c=>weighted?c[3]+1:1);t.forEach((c,i)=>{for(let k=0;k<3;k++)m[k]+=c[k]*W[i];n+=W[i];});m=m.map(v=>v/n);
 let d=[1,1,1];for(let r=0;r<6;r++){const e=[0,0,0];t.forEach((c,i)=>{const q=(c[0]-m[0])*d[0]+(c[1]-m[1])*d[1]+(c[2]-m[2])*d[2];for(let k=0;k<3;k++)e[k]+=(c[k]-m[k])*q*W[i];});const l=Math.hypot(...e);if(l<1e-6)break;d=e.map(v=>v/l);}
 let lo=0,hi=0;for(const c of t){const q=(c[0]-m[0])*d[0]+(c[1]-m[1])*d[1]+(c[2]-m[2])*d[2];lo=Math.min(lo,q);hi=Math.max(hi,q);}
 let a=c565(m.map((v,k)=>v+d[k]*hi)),c=c565(m.map((v,k)=>v+d[k]*lo));if(a<c)[a,c]=[c,a];const p=[u565(a),u565(c)];p.push(mix(p[0],p[1],1/3),mix(p[0],p[1],2/3));
 b.writeUInt16LE(a,o);b.writeUInt16LE(c,o+2);let bits=0;if(a!==c)t.forEach((q,i)=>{let best=0,e=1e9;p.forEach((v,k)=>{const s=(v[0]-q[0])**2+(v[1]-q[1])**2+(v[2]-q[2])**2;if(s<e){e=s;best=k;}});bits|=best<<(2*i);});b.writeUInt32LE(bits>>>0,o+4);}
function alphas(b,o,t){const hi=Math.round(Math.max(...t.map(c=>c[3]))),lo=Math.round(Math.min(...t.map(c=>c[3])));b[o]=hi;b[o+1]=lo;if(hi===lo)return;const p=[hi,lo];for(let i=1;i<7;i++)p.push(((7-i)*hi+i*lo)/7);let bits=0n;t.forEach((c,i)=>{let best=0,e=1e9;p.forEach((v,k)=>{const s=Math.abs(v-c[3]);if(s<e){e=s;best=k;}});bits|=BigInt(best)<<BigInt(3*i);});for(let i=0;i<6;i++)b[o+2+i]=Number((bits>>BigInt(8*i))&255n);}
// weighted : alpha tells how much is seen, else it is a number of its own
function dds(file,pic,format,weighted=false){const five=format==='DXT5',S=five?16:8,levels=[pic];while(levels.at(-1).w>4||levels.at(-1).h>4)levels.push(half(levels.at(-1),weighted));	// no smaller ones than a block
 const hd=Buffer.alloc(128);hd.write('DDS ');[[4,124],[8,0xa1007],[12,pic.h],[16,pic.w],[20,(pic.w>>2)*(pic.h>>2)*S],[28,levels.length],[76,32],[80,4],[108,0x401008]].forEach(([o,v])=>hd.writeUInt32LE(v,o));hd.write(format,84);const all=[hd];
 for(const l of levels){const b=Buffer.alloc((l.w>>2)*(l.h>>2)*S);let o=0;for(let y=0;y<l.h;y+=4)for(let x=0;x<l.w;x+=4){const t=[];for(let j=0;j<4;j++)for(let i=0;i<4;i++){const p=((y+j)*l.w+x+i)*4;t.push([l.px[p],l.px[p+1],l.px[p+2],l.px[p+3]]);}if(five){alphas(b,o,t);o+=8;}colors(b,o,t,weighted);o+=8;}all.push(b);}
 fs.writeFileSync(file,Buffer.concat(all));}
const table=[...Array(256)].map((_,n)=>{let c=n;for(let k=0;k<8;k++)c=c&1?0xedb88320^(c>>>1):c>>>1;return c>>>0;}),crc=b=>{let c=~0>>>0;for(const v of b)c=table[(c^v)&255]^(c>>>8);return(~c)>>>0;};
// over a checker of two greys
function png(file,{w,h,px}){const raw=Buffer.alloc((w*3+1)*h);for(let y=0;y<h;y++)for(let x=0;x<w;x++){const p=(y*w+x)*4,a=px[p+3]/255,g=((x>>4)+(y>>4))&1?150:115;for(let k=0;k<3;k++)raw[y*(w*3+1)+1+x*3+k]=px[p+k]*a+g*(1-a);}
 const part=(t,d)=>{const l=Buffer.alloc(8);l.writeUInt32BE(d.length);l.write(t,4);const e=Buffer.alloc(4);e.writeUInt32BE(crc(Buffer.concat([Buffer.from(t),d])));return Buffer.concat([l,d,e]);},hd=Buffer.alloc(13);hd.writeUInt32BE(w);hd.writeUInt32BE(h,4);hd[8]=8;hd[9]=2;
 fs.writeFileSync(file,Buffer.concat([Buffer.from([137,80,78,71,13,10,26,10]),part('IHDR',hd),part('IDAT',z.deflateSync(raw)),part('IEND',Buffer.alloc(0))]));}
module.exports={lerp,clamp,step,mix,random,noise,fbm,ridge,picture,dds,png};
