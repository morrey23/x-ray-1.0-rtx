// node pairs.js <log>... : how the pairs of a squad keep together, from the lines PROBE_PAIR : how far partners are from each other,
// how often one of them runs or loads his weapon while the other fires, how often both do it at once
const fs = require('fs');
const names = ['none', 'press', 'pincer', 'search', 'attack', 'raid', 'strike', 'break away', 'fall back', 'rest'];
const sides = new Map(), count = {}, plans = {};
const add = (name, n = 1) => count[name] = (count[name] || 0) + n;
const fires = s => s === 'fires' || s === 'aims';
for (const file of process.argv.slice(2)) for (const line of fs.readFileSync(file, 'latin1').split(/\r?\n/)) {
  let m = line.match(/PROBE_PAIR state (\S+) (\w+) plan (\d) keeps (\d) : (.+) : ([\d.]+) m, enemy ([\d.]+) m/);
  if (!m) {
    if (/runs forward, .*first of a pair/.test(line)) add('runs of the first'); if (/runs forward, .*second of a pair/.test(line)) add('runs of the second');
    if (/runs forward, .*by himself/.test(line)) add('runs by himself'); if (/runs forward, .*avenges/.test(line)) add('runs to avenge');
    if (/PROBE_PAIR .* are a pair/.test(line)) add('pairs'); if (/PROBE_PAIR .* joins /.test(line)) add('the odd one joins');
    if (/PROBE_PAIR .* avenges his partner/.test(line)) add('avengers'); if (/PROBE_HELP .* goes to his partner/.test(line)) add('goes to his wounded partner'); else if (/PROBE_HELP .* goes to /.test(line)) add('goes to another wounded one');
    if (/PROBE_CRY .* : cover me,/.test(line)) add('"cover me"'); if (/PROBE_CRY .* : i cover you,/.test(line)) add('"i cover you"');
    continue;
  }
  const men = m[5].split(', ').map(t => t.split(' ')).map(([id, state]) => ({ id, state: state.replace('*', '') }));
  if (men.length < 2) { add('seconds of a man whose partner lies, flees or is not in the fight'); continue; }
  const plan = names[+m[3]];
  for (const key of [m[2], m[2] + ' ' + plan]) {
    if (!sides.has(key)) sides.set(key, { n: 0, keeps: 0, distance: [], enemy: [], run: 0, run_covered: 0, both_run: 0, load: 0, load_covered: 0, both_load: 0, one_fires: 0, nobody: 0 });
    const s = sides.get(key), states = men.map(x => x.state), is = f => states.filter(f).length;
    const run = is(x => x === 'runs'), load = is(x => x === 'loads' || x === 'heals'), fire = is(fires);
    s.n++; s.keeps += +m[4]; s.distance.push(+m[6]); s.enemy.push(+m[7]);
    if (run) { s.run++; if (fire) s.run_covered++; if (run > 1) s.both_run++; }
    if (load) { s.load++; if (fire) s.load_covered++; if (load > 1) s.both_load++; }
    if (fire) s.one_fires++; else if (!run && !load) s.nobody++;
  }
}
if (!sides.size) { console.log('no pairs in this log'); process.exit(); }
const percent = (x, all) => all ? (100 * x / all).toFixed(0) + '%' : '-';
const median = a => a.sort((x, y) => x - y)[a.length >> 1].toFixed(1);
const part = (a, f) => percent(a.filter(f).length, a.length);
const table = rows => { const w = rows[0].map((_, i) => Math.max(...rows.map(r => String(r[i]).length))); for (const r of rows) console.log(r.map((c, i) => i ? String(c).padStart(w[i]) : String(c).padEnd(w[i])).join('  ')); };
console.log('Seconds of all pairs. covered : of the seconds when one of them runs or loads, the other fires or sees the enemy; hides : neither fires, runs nor loads');
table([['side', 'seconds', 'keep', 'median m', '< 3 m', '3-9 m', '> 15 m', 'enemy m', 'one runs', 'covered', 'both run', 'one loads', 'covered', 'both load', 'one fires', 'both hide']].concat([...sides].sort((a, b) => a[0] < b[0] ? -1 : 1).map(([k, s]) => [k, s.n, percent(s.keeps, s.n), median(s.distance), part(s.distance, d => d < 3), part(s.distance, d => d >= 3 && d <= 9), part(s.distance, d => d > 15), median(s.enemy),
  percent(s.run, s.n), percent(s.run_covered, s.run), percent(s.both_run, s.n), percent(s.load, s.n), percent(s.load_covered, s.load), percent(s.both_load, s.n), percent(s.one_fires, s.n), percent(s.nobody, s.n)])));
console.log(Object.entries(count).map(([k, n]) => `${k} : ${n}`).join(', '));
