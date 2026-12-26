// phase.js <log> <rank> <rank2> : seconds of men by what they do, apart for the healthy and for those who hardly stand, only the first fight of the log
const fs=require('fs');const [,,f,...rs]=process.argv;const L=fs.readFileSync(f,'latin1').split(/\r?\n/);const h=fs.readFileSync(__dirname+'/../../src/xrGame/stalker_decision_space.h','latin1');
const ops=h.slice(h.indexOf('enum EWorldOperators')).match(/eWorldOperator\w+/g).map(n=>n.replace('eWorldOperator',''));const rank={},heavy={},R={};let fights=0;
for(const l of L){let m;if(/ARENA soldiers/.test(l)&&++fights===2)break;if(m=l.match(/PROBE_MASTERY (\d+) rank (\d+)/))rank[m[1]]=m[2];
 if(m=l.match(/PROBE_WOUNDED \S+?_1(\d+): \w+ -> (\w+)/))heavy[m[1]]=m[2]==='heavy';
 m=l.match(/PROBE_ACT (\d+) act (-?\d+) in_cover (\d).*sees (\d) enemy (-?\d+) seen (\d+) ms ago, move (\d) body (\d) done (\d) speed ([\d.]+) cover (\d) smart (\d)/);if(!m||!rs.includes(rank[m[1]]))continue;
 const k=rank[m[1]]+(heavy[m[1]]?' heavy':' healthy');const o=R[k]=R[k]||{n:0,sees:0,moves:0,seesMoves:0,up:0,acts:{}};o.n++;const sees=+m[4],mv=+m[10]>.5;o.sees+=sees;if(mv)o.moves++;if(sees&&mv)o.seesMoves++;if(+m[8])o.up++;const a=ops[m[2]];const q=o.acts[a]=o.acts[a]||[0,0];q[0]++;q[1]+=sees;}
for(const k in R){const o=R[k],p=x=>(100*x/o.n).toFixed(0)+'%';console.log(`${k}: ${o.n*3} man-seconds, sees ${p(o.sees)} (of these on the move ${o.seesMoves} of ${o.sees}), moves ${p(o.moves)}, upright ${p(o.up)}`);console.log('   ',Object.entries(o.acts).sort((a,b)=>b[1][0]-a[1][0]).map(([a,q])=>`${a} ${p(q[0])}${q[1]?' sees '+q[1]:''}`).join(', '));}
