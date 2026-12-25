// node data.js <folder of the unpacked gamedata> <out.lua> : the graph, the first points of the ways, the objects and the profiles of people, from game.graph, all.spawn and gameplay\*.xml
const fs = require('fs'), path = require('path');
const [, , gd, out] = process.argv;
const chunks = b => { const r = []; for (let p = 0; p + 8 <= b.length;) { const id = b.readUInt32LE(p), s = b.readUInt32LE(p + 4); r[id] = b.subarray(p + 8, p + 8 + s); p += 8 + s; } return r; };
class Reader {
	constructor(b, p = 0) { this.b = b; this.p = p; }
	skip(n) { this.p += n; return this; }
	u8() { return this.b[this.p++]; }
	u16() { this.p += 2; return this.b.readUInt16LE(this.p - 2); }
	u32() { this.p += 4; return this.b.readUInt32LE(this.p - 4); }
	s32() { this.p += 4; return this.b.readInt32LE(this.p - 4); }
	f() { this.p += 4; return +this.b.readFloatLE(this.p - 4).toFixed(3); }
	v() { return [this.f(), this.f(), this.f()]; }
	s() { const e = this.b.indexOf(0, this.p), s = this.b.toString('latin1', this.p, e); this.p = e + 1; return s; }
}
const q = s => '"' + s.replace(/[\\"]/g, '\\$&').replace(/\r?\n/g, '\\n').replace(/[\r\0]/g, '') + '"';
const lines = ['data = { levels = {}, vertices = {}, ways = {}, objects = {}, profiles = {}, characters = {} }', 'local l, v, w, o, p, c = data.levels, data.vertices, data.ways, data.objects, data.profiles, data.characters'];

const g = new Reader(fs.readFileSync(path.join(gd, 'game.graph')), 1), count = g.u16(); g.skip(4 + 4 + 16);
for (let n = g.u8(); n--;) { const name = g.s(); g.v(); const id = g.u8(); g.s(); g.skip(16); lines.push(`l[${id}] = ${q(name)}`); }
for (let i = 0, base = g.p; i < count; i++) {
	const r = new Reader(g.b, base + i * 42), local = r.v(), global = r.v(), id = r.u32(), type = [r.u8(), r.u8(), r.u8(), r.u8()], edges = new Reader(g.b, base + r.u32()), E = [];
	r.skip(4); for (let n = r.u8(); n--;) E.push(edges.u16(), edges.f());
	lines.push(`v[${i}] = { level_point = {${local}}, game_point = {${global}}, level_id = ${id & 255}, node = ${id >>> 8}, type = {${type}}, edges = {${E}} }`);
}

const spawn = chunks(fs.readFileSync(path.join(gd, 'spawns', 'all.spawn')));
for (const way of chunks(chunks(spawn[3])[1])) {
	const [name, points] = chunks(way), r = new Reader(chunks(chunks(chunks(points)[1])[0])[1]);
	const first = r.s(), position = r.v(), flags = r.u32(), node = r.u32(), vertex = r.u16();
	lines.push(`w[${q(new Reader(name).s())}] = { ${vertex}, ${node}, ${position}, ${q(first)}, ${flags} }`);
}
const is_person = r => /^\w*$/.test(r.skip(4).s()) && /^[a-z]\w{3,}$/i.test(r.skip(4).s());
let n = 0;
for (const c of chunks(chunks(spawn[1])[1])) {
	const r = new Reader(chunks(chunks(c)[1])[0], 4), section = r.s(), name = r.s(), position = r.skip(2).v();
	r.skip(12 + 8 + 2 + 2 + 2); const client = r.u16(); r.skip(client + 2 + 2);
	const o = [`section = ${q(section)}`, `name = ${q(name)}`, `position = {${position}}`];
	const person = is_person(new Reader(r.b, r.p));
	if (person) {	// CSE_ALifeTraderAbstract goes first
		r.skip(4); o.push(`character = ${q(r.s())}`); r.skip(4); o.push(`profile = ${q(r.s())}`, `community = ${r.s32()}`, `rank = ${r.s32()}`); r.skip(4); r.s();
	}
	o.push(`vertex = ${r.u16()}`); r.skip(8); o.push(`node = ${r.u32()}`, `flags = ${r.u32()}`, `ini = ${q(r.s())}`, `story = ${r.u32()}`); r.skip(4);
	if (person) { r.s(); r.skip(1 + 3); o.push(`health = ${r.f()}`); }
	lines.push(`o[${++n}] = { ${o.join(', ')} }`);
}

const tag = (s, name) => (s.match(new RegExp(`<${name}>\\s*([^<]*?)\\s*</${name}>`)) || [])[1];
for (const f of fs.readdirSync(path.join(gd, 'config', 'gameplay')).filter(f => /^(npc_profile|character_desc).*xml$/.test(f))) {
	const xml = fs.readFileSync(path.join(gd, 'config', 'gameplay', f), 'latin1').replace(/<!--[^]*?-->/g, '');
	for (const [, id, body] of xml.matchAll(/<character id\s*=\s*"([^"]+)"[^>]*>([^]*?)<\/character>/g))
		lines.push(`p[${q(id)}] = { class = ${q((tag(body, 'class') || '').toLowerCase())}, character = ${q(tag(body, 'specific_character') || '')} }`);
	for (const [, id, rest, body] of xml.matchAll(/<specific_character id\s*=\s*"([^"]+)"([^>]*)>([^]*?)<\/specific_character>/g))
		if (tag(body, 'community')) lines.push(`c[${q(id)}] = { class = ${q((tag(body, 'class') || '').toLowerCase())}, community = ${q(tag(body, 'community'))}, rank = ${+tag(body, 'rank')}, terrain = ${q(tag(body, 'terrain_sect') || '')}, random = ${!/no_random\s*=\s*"1"/.test(rest)} }`);
}
fs.writeFileSync(out, lines.join('\n') + '\n', 'latin1'); console.log(`${count} vertices, ${n} objects, ${lines.length} lines`);
