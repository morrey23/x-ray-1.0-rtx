// node merge_beast.js <ours.omf> <library of Call of Pripyat.omf> <out.omf> [<our visual.ogf> <out visual.ogf> <the library as the visual names it>]
// The motions of a beast that we have not got are put after ours, which stay as they are : the beasts of both games have the same bones, nothing has to be folded as it is for people (merge.js).
// A visual that has its motions inside gets a reference to the library instead, or it would not have the new ones, and their numbers have to be the same in all the visuals of the beast.
// For the bloodsucker : node merge_beast.js bloodsucker_animations.omf krovosos_animation.omf out/bloodsucker_animations.omf krovosos.ogf out/krovosos/krovosos.ogf "monsters\bloodsucker_animations"
// For the dogs, who leap with it and smell, dig and howl : node merge_beast.js dog_animation.omf dog_animation.omf(of Call of Pripyat) out/dog_animation.omf dog/dog.ogf out/dog/dog.ogf "monsters\dog_animation"
// Neither the libraries nor the results belong to the repository, they are files of the games.
const fs=require('fs');const O=require('./omf.js');
const [ours,theirs,out,visual,visual_out,ref]=process.argv.slice(2);if(!out||(visual&&!ref)){console.log('node merge_beast.js <ours.omf> <theirs.omf> <out.omf> [<visual.ogf> <out.ogf> <reference>]');process.exit(1);}
const OLD=/0ld|\(|^test_|^_|^!|^\$|_$/;	// what their animators have left behind
const A=O.read(ours),L=O.read(theirs),name=m=>m.name.toLowerCase();
const same=A.bones.length===L.bones.length&&A.bones.every((b,i)=>b.toLowerCase()===L.bones[i].toLowerCase());if(!same)throw Error('the bones are not the same');
if(A.parts.length!==L.parts.length||A.parts.some((p,i)=>p.bones.length!==L.parts[i].bones.length))throw Error('the parts are not the same');
A.motions.forEach((m,i)=>{if(A.defs[i].motion!==i||A.defs[i].name.toLowerCase()!==name(m))throw Error('definition '+i);});
const own=A.motions.length,had=new Set(A.motions.map(name)),taken=[];
L.motions.forEach((m,i)=>{if(had.has(name(m))||OLD.test(m.name))return;A.defs.push({...L.defs[i],motion:A.motions.length});A.motions.push(m);taken.push(`${m.name} ${(m.length/30/L.defs[i].speed).toFixed(2)}s`);});
A.version=L.version;const size=O.write(A,out);console.log('ours',own,'+',taken.length,'motions,',size,'bytes:',taken.join(', '));
const B=O.read(out);A.motions.forEach((m,i)=>{const n=B.motions[i];if(n.name!==m.name||n.length!==m.length||!m.keys.every((k,j)=>k.equals(n.keys[j])))throw Error('read back '+m.name);});if(JSON.stringify(A.defs)!==JSON.stringify(B.defs))throw Error('definitions');console.log('read back, the same');
if(!visual)process.exit(0);
const V=O.read(visual);if(V.motions.length!==own||!V.motions.every((m,i)=>name(m)===name(A.motions[i])&&m.keys.every((k,j)=>k.equals(A.motions[i].keys[j]))))throw Error('the motions of the visual are not those of the library');
const g=fs.readFileSync(visual),keep=[];for(let p=0;p+8<=g.length;){const id=g.readUInt32LE(p)&0x7fffffff,z=g.readUInt32LE(p+4);if(id!==14&&id!==15)keep.push(g.subarray(p,p+8+z));p+=8+z;}
const text=Buffer.from(ref+'\0','latin1'),head=Buffer.alloc(8);head.writeUInt32LE(19,0);head.writeUInt32LE(text.length,4);fs.writeFileSync(visual_out,Buffer.concat([...keep,head,text]));
console.log(visual_out,g.length,'->',fs.statSync(visual_out).size,'bytes, refers to',ref);
