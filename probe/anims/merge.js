// node merge.js <ours.omf> <out.omf> <library of Call of Pripyat>... [--story] : our library unchanged and after it the motions that we have not got.
// Our pelvis is the root, theirs hangs under root_stalker and bip01 : the three are folded into one, the keys of the other bones are copied as they are.
// Their engine moves the object by root_stalker, ours stands still : all the motions of a pose are brought into the frame of the hidden man, attack_idle is played at the edge
// where attack_in has carried him, a motion that enters a pose ends in it.
// Neither the libraries nor the result belong to the repository, they are files of the games.
const fs=require('fs');const O=require('./omf.js'),F=require('./fold.js');
const story=process.argv.includes('--story');const [ours,out,...libs]=process.argv.slice(2).filter(a=>!a.startsWith('--'));
if(!libs.length){console.log('node merge.js <ours.omf> <out.omf> <library>... [--story]');process.exit(1);}
const STORY=/^(pri_|jup_|zat_|cut_|zulus_|soldier_kam_)/;	// scenes of their story
const STATE=/^(loophole_.+?_(?:attack|look|no_look))_(?:idle|shoot|out)(?:_.*)?$/;
const ENTER=/^(?:loophole_.+_in_(?:front|back|left|right|front_left|front_right)_0|animpoint_.+_in_\d+)$/;
const frame=(L,by,m)=>{const n=m.name.toLowerCase(),s=n.match(STATE);if(s){const e=by.get(s[1]+'_in_0'),t=O.track(m.keys[L.bones.indexOf('root_stalker')],m.length);const begun=Math.hypot(...t.T[0])>.01;	// loophole_10 is in this frame already
 return e&&!begun?F.root(L,e):null;}return ENTER.test(n)?F.inverse(F.root(L,m)):null;};
const A=O.read(ours);const own=A.motions.length,names=new Set(A.motions.map(m=>m.name.toLowerCase()));
A.motions.forEach((m,i)=>{if(A.defs[i].motion!==i||A.defs[i].name.toLowerCase()!==m.name.toLowerCase())throw Error('definition '+i);});
for(const f of libs){const L=O.read(f),by=new Map(L.motions.map(m=>[m.name.toLowerCase(),m]));let moved=0,taken=0,left=0,had=0;const part=L.parts.map(p=>{const i=A.parts.findIndex(q=>q.name.toLowerCase()===p.name.toLowerCase());if(i<0)throw Error('part '+p.name);const mine=new Set(A.parts[i].bones.map(b=>A.bones[b]));for(const b of p.bones)if(b>1&&!mine.has(L.bones[b]))console.log('  ',f,'has',L.bones[b],'in',p.name);return i;});
 L.motions.forEach((m,i)=>{const n=m.name.toLowerCase(),d=L.defs[i];if(names.has(n)){had++;return;}if(!story&&STORY.test(n)){left++;return;}
  const fr=frame(L,by,m);if(fr&&(Math.hypot(...fr.c)>.005||Math.abs(fr.k[0])>.01||fr.k[2]<0))moved++;
  names.add(n);taken++;A.defs.push({...d,part:d.part===65535?65535:part[d.part],motion:A.motions.length});A.motions.push({name:m.name,length:m.length,keys:F.convert(A,L,m,fr)});});
 console.log(f.split(/[\\/]/).pop().padEnd(38),'motions',String(L.motions.length).padStart(4),'| already here',String(had).padStart(3),'| scenes of the story left out',String(left).padStart(3),'| taken',taken,'| brought into the frame of the pose',moved);}
const size=O.write(A,out);console.log('ours',own,'+',A.motions.length-own,'=',A.motions.length,'motions,',fs.statSync(ours).size,'->',size,'bytes');
if(A.motions.length>=0x3fff)console.log('! more than the engine takes');
// read back : ours are the same bytes, the new ones are what was written
const B=O.read(out);A.motions.forEach((m,i)=>{const n=B.motions[i];if(n.name!==m.name||n.length!==m.length||!m.keys.every((k,j)=>k.equals(n.keys[j])))throw Error('read back '+m.name);});if(JSON.stringify(A.defs)!==JSON.stringify(B.defs))throw Error('definitions');console.log('read back, the same');
