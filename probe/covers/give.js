// give.js <gamedata of the branch> <gamedata of the game> <where the old files are kept> : puts the configs and scripts of the branch into the game,
// what was there before goes to <kept>/old, the names of those that were not there to <kept>/new, see take_back in cover.sh
const fs = require('fs'), path = require('path');
const [from, to, kept] = process.argv.slice(2);
const added = [];
const walk = dir => fs.readdirSync(path.join(from, dir), { withFileTypes: true }).forEach(e => {
	const name = dir + '/' + e.name;
	if (e.isDirectory()) return walk(name);
	const data = fs.readFileSync(path.join(from, name)), target = path.join(to, name);
	if (fs.existsSync(target)) {
		if (fs.readFileSync(target).equals(data)) return;
		fs.mkdirSync(path.join(kept, 'old', dir), { recursive: true });
		fs.copyFileSync(target, path.join(kept, 'old', name));
	} else {
		added.push(name);
		fs.mkdirSync(path.join(to, dir), { recursive: true });
	}
	fs.writeFileSync(target, data);
});
['config', 'scripts'].filter(d => fs.existsSync(path.join(from, d))).forEach(walk);
if (added.length) fs.writeFileSync(path.join(kept, 'new'), added.join('\n') + '\n');
