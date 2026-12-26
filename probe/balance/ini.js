// ini.js : the config of the game as the engine sees it. ini(section) with inheritance, node ini.js <section> [regex]
const fs=require('fs'),path=require('path');const S={},P={};const dir=process.env.CFG||path.join(__dirname,'cfg');	// CFG=<folder> : config of the archives (dbextract.js), over it that of game/gamedata, over it that of the branch
function load(f){const d=path.dirname(f);let cur=null;let t;try{t=new TextDecoder('windows-1251').decode(fs.readFileSync(f));}catch(e){console.error('no',f);return;}
 for(let l of t.split(/\r?\n/)){const inc=l.match(/^\s*#include\s+"([^"]+)"/);if(inc){const n=inc[1].replace(/\\/g,'/');if(n.includes('*')){}else{const p=path.join(d,n);load(fs.existsSync(p)?p:path.join(dir,n));}continue;}
  l=l.replace(/;.*/,'').trim();if(!l)continue;const m=l.match(/^\[([^\]]+)\]\s*(?::\s*(.*))?$/);if(m){cur=m[1].trim().toLowerCase();S[cur]={};P[cur]=(m[2]||'').split(',').map(s=>s.trim().toLowerCase()).filter(Boolean);continue;}
  if(!cur)continue;const i=l.indexOf('=');if(i<0)S[cur][l]='';else S[cur][l.slice(0,i).trim()]=l.slice(i+1).trim();}}
load(path.join(dir,'system.ltx'));
exports.ini=function ini(s){s=s.toLowerCase();if(!S[s])return null;let r={};for(const p of P[s])Object.assign(r,ini(p)||{});return Object.assign(r,S[s]);};exports.sections=S;exports.parents=P;
if(require.main===module){const [,,s,re]=process.argv;const r=exports.ini(s);if(!r){console.log('none; like:',Object.keys(S).filter(k=>k.includes(s)).join(' '));}else for(const k in r)if(!re||new RegExp(re,'i').test(k))console.log(k.padEnd(34),r[k]);}
