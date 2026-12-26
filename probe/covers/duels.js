// node duels.js <log>... : the table of duels.lua, all the logs together
const fs = require('fs'), path = require('path');
const pairs = new Map(), sides = new Map(), series = new Set();
const header = path.join(__dirname, '../../src/xrGame/stalker_decision_space.h');
let names = []; try { const t = fs.readFileSync(header, 'latin1'); names = t.slice(t.indexOf('enum EWorldOperators')).match(/eWorldOperator\w+/g).map(n => n.replace('eWorldOperator', '')); } catch (e) { }
const get = (map, key, make) => { if (!map.has(key)) map.set(key, make()); return map.get(key); };
const fields = ['time', 'shots', 'hits', 'damage', 'taken', 'damage_taken', 'friendly', 'sees', 'idle', 'seen', 'moves', 'stands', 'weak', 'down'];
for (const file of process.argv.slice(2)) {
  for (const line of fs.readFileSync(file, 'latin1').split(/\r?\n/)) {
    let m = line.match(/DUEL (series of .*)/); if (m) series.add(m[1]);
    m = line.match(/DUEL round \d+ of (\S+) at (\S+) swap (\d) : winner (\w+) in (\d+) s, left (-?\d+) of (\d+) and (-?\d+) of (\d+)/);
    if (m) {
      const p = get(pairs, m[1], () => ({ n: 0, a_wins: 0, b_wins: 0, nobody: 0, time: 0, lostA: 0, lostB: 0, ofA: +m[7], ofB: +m[9] }));
      p.n++; p[m[4]]++; p.time += +m[5]; p.lostA += m[7] - m[6]; p.lostB += m[9] - m[8]; continue;
    }
    m = line.match(/DUEL man (\d+) of (\S+) round (\d+) side (\w) rank (\d+) : (.*) acts (.*)/); if (!m) continue;
    const s = get(sides, m[2] + ' ' + m[4], () => ({ rank: m[5], men: 0, sight: [], shot: [], hit: [], react: [], distance: 0, acts: {}, ...Object.fromEntries(fields.map(f => [f, 0])) }));
    const v = Object.fromEntries([...m[6].matchAll(/(\w+) (-?[\d.]+)/g)].map(x => [x[1], +x[2]]));
    s.men++; for (const f of fields) s[f] += v[f] || 0;
    if (v.first_sight >= 0) s.sight.push(v.first_sight); if (v.first_shot >= 0) s.shot.push(v.first_shot); if (v.first_hit >= 0) s.hit.push(v.first_hit);
    if (v.first_sight >= 0 && v.first_shot >= v.first_sight) s.react.push(v.first_shot - v.first_sight);
    if (v.hits) s.distance += v.hits * v.hit_distance;
    for (const a of m[7].split(',')) { const [id, t] = a.split('='); if (t) s.acts[id] = (s.acts[id] || 0) + +t; }
  }
}
const median = a => a.length ? a.sort((x, y) => x - y)[a.length >> 1].toFixed(1) : '-';
const percent = (x, all) => all ? (100 * x / all).toFixed(0) + '%' : '-';
// where the true part lies with a probability of 95 % (Wilson)
const bounds = (k, n) => { const z = 1.96, p = k / n, d = 1 + z * z / n, c = p + z * z / (2 * n), w = z * Math.sqrt(p * (1 - p) / n + z * z / (4 * n * n)); return [Math.max(0, (c - w) / d), Math.min(1, (c + w) / d)].map(x => (100 * x).toFixed(0)).join('-'); };
const table = rows => { const w = rows[0].map((_, i) => Math.max(...rows.map(r => String(r[i]).length))); for (const r of rows) console.log(r.map((c, i) => i ? String(c).padStart(w[i]) : String(c).padEnd(w[i])).join('  ')); };
for (const s of series) console.log(s);
if (!pairs.size) { console.log('no round has been finished'); process.exit(); }
console.log('\nWho wins. A round that nobody has won in time counts as a half for the bounds');
table([['pair', 'rounds', 'first', 'second', 'nobody', 'first wins', '95 %', 'lost', 'and', 's']].concat([...pairs].map(([k, p]) => { const wins = p.a_wins + p.nobody / 2; return [k, p.n, p.a_wins, p.b_wins, p.nobody, percent(wins, p.n), bounds(wins, p.n), `${(p.lostA / p.n).toFixed(1)} of ${p.ofA}`, `${(p.lostB / p.n).toFixed(1)} of ${p.ofB}`, (p.time / p.n).toFixed(0)]; })));
console.log('\nHow they fight : medians of the seconds since the beginning, parts of the time of life. idle : of the time that he sees an enemy, without a shot for 1.5 s. weak : hardly stands, down : lies');
table([['side', 'men', 'sight', 'shot', 'sight-shot', 'hit', 'shots', 'hits', 'accuracy', 'at m', 'damage', 'taken', 'sees', 'idle', 'is seen', 'moves', 'upright', 'weak', 'down', 'own men hit']].concat([...sides].map(([k, s]) => [k, s.men, median(s.sight), median(s.shot), median(s.react), median(s.hit),
  (s.shots / s.men).toFixed(1), (s.hits / s.men).toFixed(1), percent(s.hits, s.shots), s.hits ? (s.distance / s.hits).toFixed(0) : '-', (s.damage / s.men).toFixed(2), (s.damage_taken / s.men).toFixed(2), percent(s.sees, s.time), percent(s.idle, s.sees), percent(s.seen, s.time), percent(s.moves, s.time), percent(s.stands, s.time), percent(s.weak, s.time), percent(s.down, s.time), s.friendly])));
console.log('\nWhat they do, parts of the time of life');
for (const [k, s] of sides) console.log(k + ' : ' + Object.entries(s.acts).sort((a, b) => b[1] - a[1]).slice(0, 9).map(([id, t]) => `${id >= 1000 ? names[id - 1000] || 'script' : names[id] || '?'} ${percent(t, s.time)}`).join(', '));
