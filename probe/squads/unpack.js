// node unpack.js <out folder> <regular expression of names> <archive>... : unpacks the archives of the game the way LocatorAPI reads them
const fs=require('fs'),path=require('path');
const [,,out,re,...dbs]=process.argv;const pat=new RegExp(re,'i');
function rnd(seed){let s=seed>>>0;return r=>{s=(Math.imul(0x08088405,s)+1)>>>0;return Number((BigInt(s)*BigInt(r))>>32n);};}
const back=(()=>{const a=[...Array(256).keys()],r=rnd(20091958);for(let i=0;i<2048;i++){const j=r(256);let k=r(256);while(j===k)k=r(256);[a[j],a[k]]=[a[k],a[j]];}const b=[];a.forEach((v,i)=>b[v]=i);return b;})();
function decode(b){const r=rnd(20031955),o=Buffer.alloc(b.length);for(let i=0;i<b.length;i++)o[i]=back[b[i]^(r(256)&255)];return o;}
const dc=[],dl=[];{let c=0;for(const [l,n] of [[3,1],[4,3],[5,8],[6,12],[7,24],[8,16]])for(let i=0;i<n;i++,c++)for(let k=0;k<(1<<(8-l));k++){dc.push(c);dl.push(l);}}
function lzhuf(b){const N=4096,F=60,TH=2,NC=256-TH+F,T=NC*2-1,R=T-1;let p=4,gb=0,gl=0;const size=b.readUInt32LE(0),o=Buffer.alloc(size);
 const freq=new Uint32Array(T+1),prnt=new Int32Array(T+NC+1),son=new Int32Array(T);
 const fill=()=>{while(gl<=8){const i=p<b.length?b[p++]:0;gb|=i<<(8-gl);gl+=8;}};
 const bit=()=>{fill();const i=gb;gb=(gb<<1)&0xffff;gl--;return(i>>15)&1;},byte=()=>{fill();const i=gb;gb=(gb<<8)&0xffff;gl-=8;return(i>>8)&255;};
 for(let i=0;i<NC;i++){freq[i]=1;son[i]=i+T;prnt[i+T]=i;}for(let i=0,j=NC;j<=R;i+=2,j++){freq[j]=freq[i]+freq[i+1];son[j]=i;prnt[i]=prnt[i+1]=j;}freq[T]=0xffff;prnt[R]=0;
 const reconst=()=>{let j=0;for(let i=0;i<T;i++)if(son[i]>=T){freq[j]=(freq[i]+1)>>1;son[j]=son[i];j++;}
  for(let i=0,j=NC;j<T;i+=2,j++){let k=i+1;const f=freq[j]=freq[i]+freq[k];for(k=j-1;f<freq[k];k--);k++;freq.copyWithin(k+1,k,j);freq[k]=f;son.copyWithin(k+1,k,j);son[k]=i;}
  for(let i=0;i<T;i++){const k=son[i];if(k>=T)prnt[k]=i;else prnt[k]=prnt[k+1]=i;}};
 const upd=c=>{if(freq[R]===0x4000)reconst();c=prnt[c+T];do{const k=++freq[c];let l=c+1;if(k>freq[l]){while(k>freq[++l]);l--;freq[c]=freq[l];freq[l]=k;const i=son[c];prnt[i]=l;if(i<T)prnt[i+1]=l;const j=son[l];son[l]=i;prnt[j]=c;if(j<T)prnt[j+1]=c;son[c]=j;c=l;}}while((c=prnt[c])!==0);};
 const text=new Uint8Array(N+F).fill(32);let r=N-F,n=0;
 while(n<size){let c=son[R];while(c<T){c+=bit();c=son[c];}c-=T;upd(c);if(c<256){o[n++]=c;text[r]=c;r=(r+1)&(N-1);}else{let i=byte();const hi=dc[i]<<6;let j=dl[i]-2;while(j--)i=(i<<1)+bit();const pos=(r-(hi|(i&63))-1)&(N-1),len=c-255+TH;for(let k=0;k<len&&n<size;k++){const v=text[(pos+k)&(N-1)];o[n++]=v;text[r]=v;r=(r+1)&(N-1);}}}
 return o;}
function lzo(s,size){const d=Buffer.alloc(size);let ip=0,op=0,t=0,m=0,st=0;
 const lit=n=>{while(n-->0)d[op++]=s[ip++];},cpy=(o,n)=>{let q=op-o;if(q<0)throw Error('lzo back');while(n-->0)d[op++]=d[q++];};
 if(s[0]>17){t=s[ip++]-17;lit(t);st=t<4?t:4;}
 for(;;){t=s[ip++];if(t<16){if(st===0){if(t===0){while(s[ip]===0){t+=255;ip++;}t+=15+s[ip++];}lit(t+3);st=4;continue;}
   if(st===4){m=0x801+(t>>2)+(s[ip++]<<2);cpy(m,3);}else{m=1+(t>>2)+(s[ip++]<<2);cpy(m,2);}st=t&3;lit(st);continue;}
  let n,x;if(t>=64){m=1+((t>>2)&7)+(s[ip++]<<3);n=(t>>5)+1;x=t&3;}
  else if(t>=32){n=t&31;if(n===0){while(s[ip]===0){n+=255;ip++;}n+=31+s[ip++];}n+=2;x=s[ip]|(s[ip+1]<<8);ip+=2;m=1+(x>>2);x&=3;}
  else{const h=(t&8)<<11;n=t&7;if(n===0){while(s[ip]===0){n+=255;ip++;}n+=7+s[ip++];}n+=2;x=s[ip]|(s[ip+1]<<8);ip+=2;m=h+(x>>2);if(m===0)break;m+=0x4000;x&=3;}
  cpy(m,n);st=x;lit(st);}
 if(op!==size)throw Error('lzo size '+op+' '+size);return d;}
for(const f of dbs){const h=fs.openSync(f,'r'),sz=fs.fstatSync(h).size;let p=0;const q=Buffer.alloc(8);let hdr;while(p<sz){fs.readSync(h,q,0,8,p);const id=q.readUInt32LE(0)&0x7fffffff,s=q.readUInt32LE(4);if(id===1){hdr=Buffer.alloc(s);fs.readSync(h,hdr,0,s,p+8);break;}p+=8+s;}
 const t=lzhuf(decode(hdr));let n=0,all=0;for(let i=0;i<t.length;){const bs=t.readUInt16LE(i);i+=2;const real=t.readUInt32LE(i),comp=t.readUInt32LE(i+4),name=t.toString('latin1',i+12,i+bs-4),ptr=t.readUInt32LE(i+bs-4);i+=bs;all++;if(!pat.test(name))continue;n++;
  if(out==='-'){console.log(path.basename(f),name,real,comp);continue;}if(!real)continue;const b=Buffer.alloc(comp);fs.readSync(h,b,0,comp,ptr);const w=path.join(out,name.replace(/\.\./g,'_'));fs.mkdirSync(path.dirname(w),{recursive:true});fs.writeFileSync(w,comp===real?b:lzo(b,real));console.log('wrote',w,real);}
 console.log(path.basename(f),'files',all,'matched',n);}
