// node numbers.js <game_relations.ltx> <name=value>... : changes numbers of [ranks_properties], everything else stays byte for byte
const fs = require('fs'), [file, ...numbers] = process.argv.slice(2);
let text = fs.readFileSync(file, 'latin1');
const begin = text.indexOf('[ranks_properties]'), end = text.indexOf('\n[', begin);
let section = text.slice(begin, end);
for (const number of numbers) {
	const [name, value] = number.split('=');
	const line = new RegExp('^(' + name + '\\s*=\\s*)[^\\s;]+', 'm');
	if (!line.test(section)) { console.error(name + ' is not in [ranks_properties]'); process.exit(1); }
	section = section.replace(line, (_, head) => head + value);
	console.log('try ' + name + ' = ' + value);
}
fs.writeFileSync(file, text.slice(0, begin) + section + text.slice(end), 'latin1');
