// strength.js [name=value ...] : the table of strength by the numbers of the config and the formulas of the engine, an open ground, nobody hides. name=value : a trial number of [ranks_properties]
const {ini}=require('./ini.js');const R=ini('ranks_properties');for(const a of process.argv.slice(2)){const m=a.match(/^(\w+)=(.*)$/);if(m)R[m[1]]=m[2];}
const num=(r,k)=>parseFloat(String(r[k]||'0').split(',').pop());const Q=ini('fire_queue_params'),ST=ini('stalker');
const gauss=s=>{let u=0;while(!u)u=Math.random();return s*Math.sqrt(-2*Math.log(u))*Math.cos(2*Math.PI*Math.random());};
// geo=1 : equal steps are equal parts and not equal differences, when both ends are above zero; contrast=x stretches the way between the ends round its middle
const lerp=(n,k)=>{const a=num(R,n+'_novice_k'),b=num(R,n+'_experienced_k'),c=+(R.contrast||1);k=.5+(k-.5)*c;return +R.geo&&a>0&&b>0?a*Math.pow(b/a,k):a+(b-a)*k;};
const cl=(x,a,b)=>Math.min(Math.max(x,a),b);
const powder=a=>{let r=1;for(const[k,v]of[['9x18',.4],['9x19',.5],['11.43x23',.5],['9x39',.7],['12x7',2],['7.62x54',1.7],['pkm',1.7],['gauss',0]])if(a.includes(k))r=v;return r;};
function weapon(s){const w=ini(s),A=ini(w.ammo_class.split(',')[0].trim());return{s,hit:num(w,'hit_power')*num(A,'k_hit'),rpm:num(w,'rpm'),disp:num(w,'fire_dispersion_base')*num(A,'k_disp'),speed:num(w,'bullet_speed'),mag:num(w,'ammo_mag_size'),type:num(w,'ef_weapon_type'),ap:num(A,'k_ap'),n:num(A,'buck_shot'),prob:num(w,'hit_probability_gd_novice')||1,
 difficulty:cl(w.difficulty!==undefined?num(w,'difficulty'):.08*num(w,'inv_weight')+.25*Math.max(powder(w.ammo_class),num(w,'hit_power'))+.3*Math.min(60/num(w,'bullet_speed'),1),0,1)};}
const armors={jacket:'kurtka_mask_damage',vest:'gilet_mask_damage',suit:'kombez_kupol_damage',exo:'exo_helmet_damage'};
const arm=Object.fromEntries(Object.entries(armors).map(([k,s])=>{const a=ini(s);return[k,{body:parseFloat(a.bip01_spine1.split(',')[1]),head:parseFloat(a.bip01_head.split(',')[1])}];}));
// where a bullet that passes x, y metres from the middle of a man has hit : 0 nothing, 1 body and thighs, 2 head, 3 an arm that hardly counts
function part(x,y,crouch){const h=crouch?1.2:1.75,m=crouch?.6:.95;const z=m+y;x=Math.abs(x);if(z<0||z>h)return 0;if(z>h-.24)return x<.1?2:0;const legs=crouch?.25:.8;if(z<legs)return x>.03&&x<.19?1:0;return x<.2?1:x<.29?3:0;}
function shot(dispDeg,d,crouch){const a=cl(gauss(1)*dispDeg/3/.7975,-dispDeg,dispDeg),t=Math.PI*Math.random(),r=Math.tan(a*Math.PI/180)*d;return part(r*Math.sin(t),r*Math.cos(t),crouch);}
function npcDamage(w,p,a){if(!p)return 0;const b=p===2?a.head:a.body;return w.hit*(w.ap>b?Math.max((w.ap-b)/w.ap,.1):.1)*(p===2?4:p===3?.55:1);}
const actorImm={novice:.15,stalker:.5,veteran:.75,master:1};
function man(rank,w,spread=0){const k=cl(rank/900,0,1),pk=()=>cl(k+(Math.random()*2-1)*spread,0,1);const clum=1+(lerp('clumsiness',pk())-1)*w.difficulty,delay=lerp('delay',pk());return{rank,w,disp:lerp('dispersion',k),clum,delay,vis:lerp('visibility',pk()),aim:.5*Math.sqrt(delay*clum)};}
function queue(m,d,hip){const p={5:'pstl',9:'shtg',10:'mchg',11:'snp'}[m.w.type]||'auto';let dist=hip?0:d;if(p==='pstl'&&m.delay<1)dist*=.5;const z=dist>30?'far':dist>15?'medium':'close';let a=num(Q,`${p}_min_queue_size_${z}`),b=num(Q,`${p}_max_queue_size_${z}`);if(p==='pstl'&&m.delay<1)a=b=2;else if(b>2){const f=Math.max(.6*m.clum-.2,dist<=30&&R.burst_near?+R.burst_near:0);a=Math.max(Math.floor(f*a),2);b=Math.max(Math.floor(f*b),3);}
 return{a,b,p:num(Q,`${p}_min_queue_interval_${z}`)*m.delay/1000,q:num(Q,`${p}_max_queue_interval_${z}`)*m.delay/1000};}
// the spread of the i-th round of a burst, degrees. stance : 3 he stands and aims, 2 crouches, 10 from the hip
function disp(m,i,stance){const rec=Math.max(1+(i)*(1-2*60/m.w.rpm),1);return Math.min(m.w.disp+m.disp*stance*m.clum*(1+.1*(m.clum-1)*rec),10);}
// the times of his rounds, till max seconds : when he sees the enemy at zero
function*rounds(m,d,stance){const hip=stance===10;let t=(hip?.15*m.delay:m.aim)+.1,mag=m.w.mag;for(;;){const q=queue(m,d,hip);let n=q.a+Math.floor(Math.random()*(q.b-q.a+1));for(let i=0;i<n;i++){yield[t,disp(m,i,stance)];t+=60/m.w.rpm;if(!--mag){t+=3*m.aim/.5;mag=m.w.mag;break;}}t+=.3+q.p+Math.random()*(q.q-q.p);}}
function duel(a,b,d,o={}){const A=rounds(a,d,o.stanceA||3),B=rounds(b,d,o.stanceB||3);let na=A.next().value,nb=B.next().value,ha=1,hb=1;if(o.lateB)nb[0]+=o.lateB;while(na[0]<60||nb[0]<60){if(na[0]<=nb[0]){for(let i=0;i<a.w.n;i++)hb-=npcDamage(a.w,shot(na[1],d,o.crouchB),o.armB);if(hb<=.1)return[1,na[0]];na=A.next().value;}else{for(let i=0;i<b.w.n;i++)ha-=npcDamage(b.w,shot(nb[1]+0,d,o.crouchA),o.armA);if(ha<=.1)return[0,nb[0]];nb=B.next().value;}}return[.5,60];}
// one man against n, in the open : everybody fires at him, he fires at them one after another
function against(a,bs,d,o){const A=rounds(a,d,3),B=bs.map(b=>({it:rounds(b,d,3),hp:1,m:b}));let na=A.next().value,shift=0,ha=1;for(const b of B)b.n=b.it.next().value;for(;;){const live=B.filter(b=>b.hp>.1);if(!live.length)return 1;const b=live.reduce((x,y)=>x.n[0]<=y.n[0]?x:y);if(na[0]+shift>60&&b.n[0]>60)return .5;if(na[0]+shift<=b.n[0]){const v=live[0];for(let i=0;i<a.w.n;i++)v.hp-=npcDamage(a.w,shot(na[1],d),o.armB);if(v.hp<=.1)shift+=a.aim*.7;na=A.next().value;}else{for(let i=0;i<b.m.w.n;i++)ha-=npcDamage(b.m.w,shot(b.n[1],d),o.armA);if(ha<=.1)return 0;b.n=b.it.next().value;}}}
const med=a=>a.sort((x,y)=>x-y)[a.length>>1];
function row(m,d,damage,crouch,N=600){let h=0,s=0,T=[];for(let k=0;k<N;k++){let hp=1,done=0;for(const[t,g]of rounds(m,d,3)){let hit=false;for(let i=0;i<m.w.n;i++){const p=shot(g,d,crouch);if(p)hit=true;hp-=damage(m.w,p);}s++;h+=hit;if(hp<=.1){T.push(t);break;}if(t>60){T.push(60);break;}}}return{p:h/s,t:med(T)};}
module.exports={R,man,weapon,row,duel,arm,npcDamage,shot,rounds,disp,queue,actorImm,num,ini,med,lerp};
if(require.main===module){const ak=weapon('wpn_ak74');const f=(x,n=2)=>x.toFixed(n);console.log('AK-74 difficulty',f(ak.difficulty));
 console.log('rank | aim s | spread 1st/8th round, deg | burst, pause at 25 m | hits at 10/25/50 m | s to kill a man in a vest 10/25/50 | the actor (jacket, gd_master) 10/25/50');
 for(const r of[0,150,300,450,600,750,900]){const m=man(r,ak),q=queue(m,25);const ds=[10,25,50];const v=ds.map(d=>row(m,d,(w,p)=>npcDamage(w,p,arm.vest)));const act=ds.map(d=>row(m,d,(w,p)=>p&&Math.random()<w.prob?w.hit*(p===2?1.5:1)*actorImm.master:0));
  console.log(String(r).padStart(4),'|',f(m.aim),'|',f(disp(m,0,3)),'/',f(disp(m,7,3)),'|',q.a+'-'+q.b,f(q.p,1)+'-'+f(q.q,1),'|',v.map(x=>(100*x.p).toFixed(0)+'%').join(' '),'|',v.map(x=>f(x.t,1)).join(' '),'|',act.map(x=>f(x.t,1)).join(' '));}
 const win=(a,b,d,o)=>{let n=0;for(let i=0;i<1500;i++)n+=duel(man(a,ak,num(R,'spread')),man(b,ak,num(R,'spread')),d,o)[0];return(100*n/1500).toFixed(0)+'%';};
 console.log('one against one in the open, both have vests, the first wins, at 10 / 25 / 50 m');for(const[a,b]of[[150,150],[900,900],[900,100],[900,450],[450,100],[600,300]])console.log(a+':'+b,[10,25,50].map(d=>win(a,b,d,{armA:arm.vest,armB:arm.vest})).join(' / '));
 const many=(a,b,n,d)=>{let s=0;for(let i=0;i<1000;i++)s+=against(man(a,ak,.2),Array.from({length:n},()=>man(b,ak,.2)),d,{armA:arm.vest,armB:arm.vest});return(s/10).toFixed(0)+'%';};for(const n of[2,4])console.log('900 against '+n+' of 100',[10,25,50].map(d=>many(900,100,n,d)).join(' / '));}
