// acts.js <log> [rank...] : what people of a rank do, from the PROBE_ACT lines
const fs=require('fs');const [,,f,...only]=process.argv;const enumText=fs.readFileSync(__dirname+'/../../src/xrGame/stalker_decision_space.h','latin1');
const names=enumText.slice(enumText.indexOf('enum EWorldOperators')).match(/eWorldOperator\w+/g).filter(n=>n!=='eWorldOperatorDummy').map(n=>n.replace('eWorldOperator',''));
const rank={},R={};let from=0,lines=fs.readFileSync(f,'latin1').split(/\r?\n/);
for(const l of lines){let m=l.match(/PROBE_MASTERY (\d+) rank (\d+)/);if(m){rank[m[1]]=+m[2];continue;}
 m=l.match(/PROBE_ACT (\d+) act (-?\d+) in_cover (\d) looked (\d) held (\d) detoured (\d) sudden (\d) sees (\d) enemy (-?\d+) seen (\d+) ms ago, move (\d) body (\d) done (\d) speed ([\d.]+) cover (\d) smart (\d)/);if(!m)continue;
 const r=rank[m[1]];if(r===undefined||(only.length&&!only.includes(String(r))))continue;if(+m[9]===0&&0)continue;const o=R[r]=R[r]||{n:0,sees:0,recent:0,moves:0,crouch:0,acts:{},actor:0,ids:new Set()};o.n++;o.ids.add(m[1]);o.sees+=+m[8];if(+m[10]<3000)o.recent++;if(+m[14]>.5)o.moves++;if(+m[12]===0)o.crouch++;if(m[9]==='0')o.actor++;const a=names[m[2]]||m[2];(o.acts[a]=o.acts[a]||[0,0,0]);o.acts[a][0]++;o.acts[a][1]+=+m[8];if(+m[14]>.5)o.acts[a][2]++;}
for(const r of Object.keys(R).sort((a,b)=>a-b)){const o=R[r];if(o.n<8)continue;const p=x=>(100*x/o.n).toFixed(0)+'%';console.log(`rank ${r}: ${o.ids.size} people, ${o.n} looks (3 s each); sees the enemy ${p(o.sees)}, saw him within 3 s ${p(o.recent)}, moves ${p(o.moves)}, crouches ${p(o.crouch)}, the actor is his enemy ${p(o.actor)}`);
 console.log('   '+Object.entries(o.acts).sort((a,b)=>b[1][0]-a[1][0]).slice(0,12).map(([k,v])=>`${k} ${p(v[0])} (sees ${v[1]}, moves ${v[2]})`).join('; '));}
