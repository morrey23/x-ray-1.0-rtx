// the weapon on the back : how deep it is and how far it hangs from the skin
const C=require('./hold_clip.js'),W=require('./hold_weapons.js');const seen=new Set();
for(const s in W.S){if(!/^wpn_/.test(s)||/addon|_m\d+$|_hud$|_up_|_up$|binoc|knife/.test(s)||!W.get(s,'visual')||W.get(s,'strap_position')===undefined)continue;const k=W.get(s,'visual')+W.get(s,'strap_position')+W.get(s,'strap_orientation');if(seen.has(k))continue;seen.add(k);
 const p=W.get(s,'strap_position').split(',').map(Number),o=W.get(s,'strap_orientation').split(',').map(x=>+x*Math.PI/180);const off=C.hpb(o[0],o[1],o[2],p);const bone=W.get(s,'strap_bone0');const o1=[];
 for(const m of ['norm_torso_0_idle_1','norm_torso_0_walk_1','norm_torso_0_escape_0'].filter(x=>C.L.has(x))){const w=C.L.get(m,.3).w;const R=w.bip01_spine2,D=C.norm(C.sub(w.bip01_spine1.c,R.c)),r=C.norm(C.cross(R.j,D)),N=C.norm(C.cross(D,r));const X=C.mul({i:r,j:N,k:D,c:R.c},off);const q=C.measure(w,s,true,X);
  const P=C.body(w),g=C.gun(s);let far=9;for(const v of g.pts){const x=C.app(X,v);for(const u of P){const e=(u[0]-x[0])**2+(u[1]-x[1])**2+(u[2]-x[2])**2;if(e<far)far=e;}}
  o1.push(m.replace('norm_torso_0_','')+' '+(100*q.share).toFixed(0)+'% '+Object.entries(q.out).map(([a,[d]])=>a+' '+(d*100).toFixed(0)).join('/')+(q.share?'':' off by '+(Math.sqrt(far)*100).toFixed(0)));}
 console.log(s.padEnd(18),bone?'':'NO BONES',o1.join(' | '));}
