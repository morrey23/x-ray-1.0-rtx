// seen men only : frames in which the pose stands still although he turns or walks, jumps of the head, and the angle between where he goes and where his legs look
const L=require('fs').readFileSync(process.argv[2],'latin1').split('\n');const M={};
for(const l of L){const m=l.match(/GAZE (\d+) (\d+) head (\S+) gun (\S+) body (\S+) pos (\S+) (\S+) (\S+) seen (\d) feet (\S+) (\S+) (\S+) (\S+)/);if(m)(M[m[2]]=M[m[2]]||[]).push({t:+m[1],head:+m[3],gun:+m[4],body:+m[5],x:+m[6],z:+m[8],seen:+m[9],f:[+m[10],+m[11],+m[12],+m[13]]});}
const d=(a,b)=>{let x=b-a;while(x>180)x-=360;while(x<-180)x+=360;return x;};
for(const seen of [1,0]){let n=0,same=0,big=0,moving=0,mis={},misLong=0,frames=0,jumps=[],slide=0,plant=0;
for(const id in M){const r=M[id];let run=0;for(let i=1;i<r.length;i++){const a=r[i-1],b=r[i];const dt=(b.t-a.t)/1000;if(dt<=0||dt>.2||b.seen!==seen)continue;n++;
 const pose=Math.abs(d(a.head,b.head))+Math.abs(d(a.gun,b.gun))+Math.hypot(...b.f.map((v,k)=>v-a.f[k]));if(pose<1e-6)same++;
 const h=Math.abs(d(a.head,b.head));if(h>12){big++;jumps.push([h,id,i]);}
 const j=Math.max(0,i-4);const dx=b.x-r[j].x,dz=b.z-r[j].z,T=(b.t-r[j].t)/1000,v=Math.hypot(dx,dz)/T;
 if(v>.6){moving++;const dir=Math.atan2(dx,dz)*180/Math.PI;const e=d(b.body,dir);const q=Math.round(e/90)*90;const res=Math.abs(e-q);const k=res<10?'<10':res<20?'10-20':res<30?'20-30':'30-45';mis[k]=(mis[k]||0)+1;if(res>=25){if(++run===9)misLong++;}else run=0;}else run=0;}}
console.log(seen?'видимые':'невидимые','кадров',n,'| поза стоит',(100*same/n).toFixed(0)+'%','| прыжок головы >12 гр/кадр:',big,'| идут',moving,'| ноги мимо направления, гр:',JSON.stringify(mis),'| дольше 0.3 с мимо на 25+:',misLong);
if(seen){for(const [h,id,i] of jumps.sort((a,b)=>b[0]-a[0]).slice(0,4)){const r=M[id];console.log('  ',id,'голова/ствол/тело:',r.slice(Math.max(0,i-4),i+5).map(y=>[y.head,y.gun,y.body].map(v=>v.toFixed(0)).join('/')).join('  '));}}}
