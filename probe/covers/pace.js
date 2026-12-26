// node pace.js game.log : after pace.lua, how the time of a fight is spent, by ranks and by actions, and what has been used
const L=require('fs').readFileSync(process.argv[2],'latin1').split('\n');
const names={17:'get ready',18:'post combat',19:'kill',20:'retreat',21:'take cover',22:'look out',23:'hold',25:'detour',27:'smart cover',28:'steal up',29:'kill unseen',36:'wounded',39:'grenade',59:'smart cover'};
const act={},band={},acts={};const B=r=>r<300?'novice':r<600?'middle':'expert';let from=0,to=0;
for(const l of L){let m;if(m=l.match(/PROBE_ACT (\d+) act (-?\d+)/)){act[m[1]]=+m[2];continue}
 if(!(m=l.match(/PACE (\d+) (\d+) (\S+) rank (-?\d+) gone ([\d.]+) move (\d) body (\d) enemy (\d+) sees (\d)/)))continue;
 from=from||+m[1];to=+m[1];const g=+m[5],how=g>2.6?'runs':g>.5?'walks':'stands',a=act[m[2]]??-1,smart=a===59||a===27;
 for(const k of[B(+m[4]),'all']){const b=band[k]??={n:0,men:new Set,runs:0,walks:0,stands:0,pose:0,open:0};b.n++;b.men.add(m[2]);b[how]++;if(smart)b.pose++;else if(how==='stands'&&m[9]==='1'&&m[7]==='1')b.open++}
 const c=acts[a]??={n:0,runs:0,walks:0,stands:0};c.n++;c[how]++}
const p=(x,n)=>(100*x/n).toFixed(0).padStart(3)+'%';console.log(((to-from)/1000).toFixed(0)+' s');
for(const k of['novice','middle','expert','all'])if(band[k]){const b=band[k];console.log(k.padEnd(7),String(b.men.size).padStart(3)+' men',String(b.n).padStart(5)+' s  runs',p(b.runs,b.n),' walks',p(b.walks,b.n),' stands',p(b.stands,b.n),' | in a pose',p(b.pose,b.n),' stands in the open before an enemy',p(b.open,b.n))}
console.log(Object.entries(acts).sort((x,y)=>y[1].n-x[1].n).slice(0,11).map(([a,c])=>`${names[a]??a} ${c.n} s, stands${p(c.stands,c.n)}`).join(' | '));
const n=r=>L.filter(l=>r.test(l)).length,plan={};for(const l of L){const m=l.match(/PROBE_PLAN squad \S+ \(\w+\) [a-z ]+ -> ([a-z ]+?) :/);if(m)plan[m[1]]=(plan[m[1]]||0)+1}
console.log('grenades',n(/PROBE_ACT \d+ act 39 /),' smoke',n(/PROBE_SMOKE/),' joined',n(/PROBE_JOIN/),' poses',n(/PROBE_POSE/),' jumps',n(/PROBE_JUMP/),' heals',n(/PROBE_HEAL/),' drags',n(/PROBE_DRAG/),' plans',JSON.stringify(plan));
