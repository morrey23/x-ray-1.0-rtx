// give.js <gamedata of the branch> <gamedata of the game> <where the old files are kept> : puts the configs, scripts and what the blood is made of from the branch into the game,
// objects.ltx, the sections that only the probe has, to the end of its system.ltx; what was there before goes to <kept>/old, the names of those that were not there to <kept>/new, see take_back in cover.sh
const fs = require('fs'), path = require('path');
const [from, to, kept] = process.argv.slice(2);
const added = [];
const keep = name => {
	const old = path.join(kept, 'old', name);
	fs.mkdirSync(path.dirname(old), { recursive: true });
	fs.copyFileSync(path.join(to, name), old);
};
const give = name => {
	const data = fs.readFileSync(path.join(from, name)), target = path.join(to, name);
	if (fs.existsSync(target)) {
		if (fs.readFileSync(target).equals(data)) return;
		keep(name);
	} else {
		added.push(name);
		fs.mkdirSync(path.dirname(target), { recursive: true });
	}
	fs.writeFileSync(target, data);
};
const walk = dir => fs.readdirSync(path.join(from, dir), { withFileTypes: true }).forEach(e => e.isDirectory() ? walk(dir + '/' + e.name) : give(dir + '/' + e.name));
['config', 'scripts', 'textures/pfx', 'meshes/gore'].filter(d => fs.existsSync(path.join(from, d))).forEach(walk);
['particles_blood.xr'].filter(n => fs.existsSync(path.join(from, n))).forEach(give);
if (added.length) fs.writeFileSync(path.join(kept, 'new'), added.join('\n') + '\n');
const system = 'config/system.ltx';
if (!added.includes(system) && !fs.existsSync(path.join(kept, 'old', system))) keep(system);
fs.appendFileSync(path.join(to, system), '\r\n' + fs.readFileSync(path.join(__dirname, 'objects.ltx'), 'latin1'), 'latin1');
