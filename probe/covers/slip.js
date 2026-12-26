// slip.js <slip.txt> : the axis of the swing of the feet against the way he goes, over windows of about half a second; by the mental state and by the way he moves
const M={};for(const l of require('fs').readFileSync(process.argv[2],'latin1').split('\n')){const m=l.match(/SLIP (\d+) (\d+) (\S+) (\S+) dir (\S+) (\S+) l (\S+) (\S+) r (\S+) (\S+) mental (\d) move (\d) body (\d)/);if(m)(M[m[2]]=M[m[2]]||[]).push(m.slice(1).map(Number));}
const deg=(a,b)=>{let d=Math.abs(a-b)*180/Math.PI%360;return d>180?360-d:d};const T={},worst=[];let n=0;
for(const id in M){const r=M[id];for(let i=0;i<r.length;){let j=i;while(j<r.length&&r[j][0]<r[i][0]+500)j++;const w=r.slice(i,j);i=j;if(w.length<8)continue;const a=w[0],b=w[w.length-1],dx=b[2]-a[2],dz=b[3]-a[3],t=(b[0]-a[0])/1000,v=Math.hypot(dx,dz)/t;if(v<.7||t>.8)continue;
 // the direction in which the feet spread most, relative to each other
 let xx=0,zz=0,xz=0;for(const k of w){const x=k[6]-k[8],z=k[7]-k[9];xx+=x*x;zz+=z*z;xz+=x*z;}
 let mx=0,mz=0;for(const k of w){mx+=k[6]-k[8];mz+=k[7]-k[9];}mx/=w.length;mz/=w.length;xx=xx/w.length-mx*mx;zz=zz/w.length-mz*mz;xz=xz/w.length-mx*mz;
 const axis=.5*Math.atan2(2*xz,zz-xx),way=Math.atan2(dx,dz);const ax=Math.atan2(Math.sin(axis),Math.cos(axis));let d=deg(ax,way);if(d>90)d=180-d;const swing=Math.sqrt(xx+zz);if(swing<.08)continue;
 const key=['free','danger','panic'][w[0][10]]+' '+['walk','run','stand'][w[0][11]]+' '+['crouch','stand'][w[0][12]];const s=T[key]=T[key]||{n:0,bad:0,sum:0};s.n++;s.sum+=d;n++;if(d>50){s.bad++;const body=Math.atan2(a[4],a[5]);worst.push([a[0],id,key,'swing against the way',d.toFixed(0),'body against the way',deg(body,way).toFixed(0),'speed',v.toFixed(1)].join(' '));}}}
for(const k in T)console.log(k.padEnd(22),'windows',T[k].n,'mean',(T[k].sum/T[k].n).toFixed(0),'worse than 50 degrees',(100*T[k].bad/T[k].n).toFixed(0)+'%');console.log('all',n);console.log(worst.slice(0,16).join('\n'));
