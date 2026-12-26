// node notice.js <library.omf> <visual of a stalker.ogf> : how long it takes to notice a man, in the open and behind a wall of 1 m,
// when the eyes try points in the box that he had when he appeared, as the engine did, and when they try points on his hit shapes.
// The rules are those of Vision::o_trace, CVisualMemoryManager::visible and CSheduler : one point in two updates, a new one when it is hidden,
// what has been gathered is lost when he is hidden for one update.
const M=require('../anims/measure.js'),G=require('../anims/hold_ogf.js');const [lib,ogf]=process.argv.slice(2);const V=M.open(lib,ogf),S=G.shapes(ogf);
const EYE=1.65,WALL=1,BEFORE=.5,INSIDE=.9;const rnd=()=>Math.random();const dir=()=>{const z=rnd()*2-1,a=rnd()*2*Math.PI,r=Math.sqrt(1-z*z);return[r*Math.cos(a),r*Math.sin(a),z];};
const at=(m,p)=>[0,1,2].map(d=>m.i[d]*p[0]+m.j[d]*p[1]+m.k[d]*p[2]+m.c[d]);
const parts=Object.keys(S).filter(b=>S[b].type===1).map(b=>{const B=S[b].box,h=B.slice(12);return{b,h,m:{i:B.slice(0,3),j:B.slice(3,6),k:B.slice(6,9),c:B.slice(9,12)},area:8*(h[0]*h[1]+h[1]*h[2]+h[2]*h[0])};});
const total=parts.reduce((s,p)=>s+p.area,0);console.log('parts by area, %:',parts.map(p=>p.b.replace('bip01_','')+' '+(100*p.area/total).toFixed(0)).join(', '));
const FRAMES=32,kept={};const frames=n=>kept[n]??=[...Array(FRAMES)].map((_,i)=>V.get(n,i/(FRAMES-1)).w);const on=(w,p,l)=>at(w[p.b],at(p.m,l));
const pick=()=>{let x=rnd()*total;for(const p of parts){x-=p.area;if(x<=0){const v=dir();return{p,l:v.map((c,d)=>c*p.h[d]*INSIDE)};}}return pick();};
const corners=w=>{const lo=[9,9,9],hi=[-9,-9,-9];for(const p of parts)for(let i=0;i<8;i++){const q=on(w,p,p.h.map((h,d)=>i>>d&1?h:-h));q.forEach((v,d)=>{lo[d]=Math.min(lo[d],v);hi[d]=Math.max(hi[d],v);});}return[lo.map(v=>v-.05),hi.map(v=>v+.05)];};
const BOX=corners(frames('norm_torso_2_aim_0')[0]),inBox=l=>[0,1,2].map(d=>(BOX[0][d]+BOX[1][d])/2+l[d]*(BOX[1][d]-BOX[0][d])/2);
// is the point seen from a place EYE high and far metres before him
const seen=(q,far,wall)=>{if(q[1]<0)return false;if(!wall)return true;const t=(q[2]-BEFORE)/(q[2]-far);if(q[2]>BEFORE)return true;return q[1]+(EYE-q[1])*t>WALL;};
const share=(m,far,wall,old)=>{let k=0;const N=20000;for(let i=0;i<N;i++){const w=frames(m)[Math.floor(rnd()*FRAMES)];const c=old?null:pick();k+=seen(old?inBox(dir().map(v=>v*.7)):on(w,c.p,c.l),far,wall);}return k/N;};
// till he is noticed, seconds, median and 90 % ; one who has not been after 60 s never is
const wait=(m,far,wall,old,crouch,state)=>{const [threshold,quant,range]=state,step=(100+525*far/200)/1000,rate=(range-far)/(range-.1)*(crouch?.5:1)/quant;const T=[];const w0=frames(m);const sec=V.get(m,0).seconds;
 for(let i=0;i<1500;i++){let c=old?[0,0,0]:pick(),t0=rnd()*sec,v=false,value=0,t=0,k=rnd()<.5?1:0;for(;t<60;t+=step,k++){if(k%2){const w=w0[Math.min(FRAMES-1,Math.floor(((t+t0)/sec%1)*FRAMES))];v=seen(old?inBox(c):on(w,c.p,c.l),far,wall);if(!v)c=old?dir().map(x=>x*.7):pick();}if(v){value+=rate*step;if(value>=threshold)break;}else value=0;}T.push(t);}
 T.sort((a,b)=>a-b);const f=x=>x>=60?'never':x.toFixed(1);return`${f(T[750]).padStart(5)} ${f(T[1350]).padStart(5)}`;};
const CASES=[['stands','norm_torso_2_aim_0',0],['crouches','cr_idle_0',1],['crouches over the wall','cr_cover_2_up_attack_idle_0',1],['hides','cr_cover_2_up_idle_0',1]];const top=m=>Math.max(...frames(m).map(w=>corners(w)[1][1]))-.05;
for(const [name,state] of [['calm',[80,.005,80]],['in danger',[40,.001,100]]]){console.log(`\n${name} : share of the points that are seen, then seconds till he is noticed, half of the watchers and nine of ten`);console.log('                                  metres | the box: share  half  9/10 | the body: share  half  9/10');
 for(const [n,m,c] of CASES){if(!V.has(m)){console.log(n,'no motion',m);continue;}for(const wall of [false,true])for(const far of [10,25,50])console.log(`${(n+(wall?', wall':', open')+' ('+top(m).toFixed(2)+' m)').padEnd(38)} ${String(far).padStart(2)} |      ${share(m,far,wall,true).toFixed(3)} ${wait(m,far,wall,true,c,state)} |       ${share(m,far,wall,false).toFixed(3)} ${wait(m,far,wall,false,c,state)}`);}}
