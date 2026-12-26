// chrono.js <log> : the clock of a fight from the PROBE_ACT lines (every man says one in 3 s), deaths, wounds, who is alive and in what state
const fs=require('fs');const L=fs.readFileSync(process.argv[2],'latin1').split(/\r?\n/);const rank={},names=fs.readFileSync(__dirname+'/../../src/xrGame/stalker_decision_space.h','latin1');
const ops=names.slice(names.indexOf('enum EWorldOperators')).match(/eWorldOperator\w+/g).map(n=>n.replace('eWorldOperator',''));
let t=0;const count={},st={};
for(const l of L){let m;if(m=l.match(/PROBE_MASTERY (\d+) rank (\d+)/))rank[m[1]]=+m[2];
 if(m=l.match(/PROBE_ACT (\d+) act/)){count[m[1]]=(count[m[1]]||0)+1;}
 if(/FIGHT started|ARENA /.test(l)){if(/ARENA/.test(l))console.log('T'+t,l.replace('[LUA] ',''));}
 if(m=l.match(/PROBE_ACT (\d+) act (-?\d+).*sees (\d) enemy (-?\d+) seen (\d+)/)){if(rank[m[1]]===undefined)continue;const c=count[m[1]]*3;if(!st[m[1]])st[m[1]]={t0:t};t=Math.max(t,st[m[1]].t0+c);st[m[1]].act=ops[m[2]]||m[2];}
 if(m=l.match(/PROBE_WOUNDED (\S+?_1?)(\d+): (.*)/)){console.log('T'+t,'WOUND',l.slice(14,150));}
 if(m=l.match(/PROBE_DEATH (\S+) kill:(.*)/)){const id=m[1].match(/1(\d+)$/)[1];console.log('T'+t,'DEATH',m[1],'rank',rank[id],m[2],'was in',(st[id]||{}).act);}
 if(/PROBE_LASTSTAND .*falls/.test(l))console.log('T'+t,l.slice(0,200));
 if(/PROBE_(HELP|JUMP|ESCAPE|BLIND|LAUNCHER)/.test(l))console.log('T'+t,l.slice(0,130));}
