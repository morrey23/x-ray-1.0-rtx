// trials.js [name=value] : many sets of numbers against the aims, the nearest first; with numbers only this set. Two kinds of a duel : in the open at 10, 25 and 50 m, and by glimpses as they are
// measured by duels.lua : they see each other for a second now and then at 10-32 m, half of the time on the move, and hide again. Who has fled with a wound may heal it before the next one
const S=require('./strength.js'),{R,man,weapon,duel,arm,rounds,shot,npcDamage,lerp}=S;const ak=weapon('wpn_ak74'),at=[[10,.35],[25,.45],[50,.2]],aims=[[900,100,.9],[900,450,.7],[450,100,.78],[600,300,.7]];
const armors={armA:arm.vest,armB:arm.vest};
const open=(a,b,n)=>at.reduce((s,[d,w])=>{let k=0;for(let i=0;i<n;i++)k+=duel(man(a,ak,.2),man(b,ak,.2),d,armors)[0];return s+w*k/n;},0);
function glimpses(a,bs){const M=[man(a,ak,.2),...bs.map(b=>man(b,ak,.2))],hp=M.map(()=>1),heal=M.map(m=>Math.max(lerp('healing',Math.min(m.rank/900,1)),.03)*.5);
 for(let n=0;n<60;n++){const alive=M.map((_,i)=>i).filter(i=>i&&hp[i]>.1);if(!alive.length)return 1;const foes=alive.filter(()=>Math.random()<1/Math.sqrt(alive.length));if(!foes.length)continue;const d=10+22*Math.random(),end=.3-Math.log(1-Math.random())*.9;
  const all=[];const add=(i,target)=>{for(const[t,g]of rounds(M[i],d,Math.random()<.5?10:3)){if(t>end)break;all.push([t,i,target,g]);}};add(0,foes[0]);for(const i of foes)add(i,0);all.sort((x,y)=>x[0]-y[0]);
  for(const[,i,j,g]of all){if(hp[i]<=.1||hp[j]<=.1)continue;hp[j]-=npcDamage(ak,shot(g,d,Math.random()<.4),arm.vest);}
  if(hp[0]<=.1)return 0;for(let i=0;i<M.length;i++)if(hp[i]>.1&&hp[i]<.7&&Math.random()<heal[i])hp[i]=Math.min(hp[i]+.5,1);}return .5;}
const seen=(a,bs,n)=>{let k=0;for(let i=0;i<n;i++)k+=glimpses(a,bs);return k/n;};
const given=process.argv.slice(2).some(x=>x.includes('='));const p=x=>(100*x).toFixed(0).padStart(3)+'%';
function show(n){return aims.map(([a,b])=>[open(a,b,n),seen(a,[b],n*2)]);}
console.log('open / glimpses : '+aims.map(a=>a[0]+':'+a[1]+' aim '+100*a[2]+' %').join(', '));
if(given||process.argv[2]==='now'){console.log(show(1500).map(w=>w.map(p).join('/')).join('   '),'  900 against 2, 4 of 100, 4 of 150 :',[[100,100],[100,100,100,100],[150,150,150,150]].map(b=>p(seen(900,b,2000))).join(' '),'  150:150',p(seen(150,[150],2000)));process.exit();}
const out=[];for(const dn of[.4,.5,.6])for(const de of[.09,.14,.2])for(const ce of[1,1.3])for(const bn of[1,1.3])for(const be of[.6,.8,1])for(const le of[.6,.75]){Object.assign(R,{dispersion_novice_k:dn,dispersion_experienced_k:de,clumsiness_experienced_k:ce,burst_novice_k:bn,burst_experienced_k:be,delay_experienced_k:le});
 const w=show(120);out.push({e:w.reduce((s,x,i)=>s+.4*(x[0]-aims[i][2])**2+.6*(x[1]-aims[i][2])**2,0),w,p:[dn,de,ce,bn,be,le]});}
out.sort((a,b)=>a.e-b.e);console.log('dispersion n e, clumsiness e, burst n e, delay e');for(const o of out.slice(0,16))console.log(o.p.join(' ').padEnd(26),o.w.map(w=>w.map(p).join('/')).join('   '),' error',Math.sqrt(o.e/4).toFixed(3));
