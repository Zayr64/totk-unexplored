// node gen_quests.js <folder with the game's files> <quests.txt>
// The quests: where each one is taken and from whom, what it waits for, and the log's text and the markers of every step.
// The file the app reads from sdmc:/switch/totk-companion/, made from the user's own game: it stays out of this repository.
// Needs: Banc, GameData, Mals/USen, RSDB/Challenge.
// The game's conditions, as read by phatnguyen-v1/totk-progress (savefile.py, MIT): a program in postfix.
const { Game, byml, hash, base, layerOf, line, write } = require('./game.js');
const game = new Game(process.argv[2]);

const index = list => new Map(list.map(f => [f.Hash >>> 0, f]));
const bools = index(game.flags.Bool), enums = index(game.flags.Enum), programs = index(game.flags.BoolExp);

// A condition as the app runs it: "b<flag>" a flag, "e<flag>=<value>,<value>..." any of those values, then & | !
function condition(name) {
  const run = h => {
    if (bools.has(h)) return ['b' + h];
    const program = programs.get(h);
    if (!program) throw Error('no condition ' + name);
    const out = [];
    let of = null;
    for (const [code, arg] of program.Values) {
      const op = Number(code), value = Number(arg);
      if (op === 0) out.push('b' + value);
      else if (op === 10) out.push(...run(value));
      else if (op === 1 || op === 12) of = { flag: value, after: op === 12 };
      else if (op === 2) {
        const steps = enums.get(of.flag).Values.map(Number), at = steps.indexOf(value);
        if (at < 0) throw Error('no such step in ' + name);
        const values = of.after ? steps.slice(at + 1) : [value];
        if (!values.length) throw Error('never true: ' + name);
        out.push(`e${of.flag}=${values.join(',')}`);
      } else if (op >= 3 && op <= 5) out.push('&|!'[op - 3]);
      else throw Error(`operation ${op} in ${name}`);
    }
    return out;
  };
  const program = run(hash(name));
  let depth = 0;
  for (const t of program) { depth += t === '!' ? 0 : /[&|]/.test(t) ? -1 : 1; if (depth < 1) throw Error('a broken program: ' + name); }
  if (depth !== 1) throw Error('a broken program: ' + name);
  return program.join(' ');
}

const rows = byml(game.one('RSDB', /Challenge/));
const point = p => { const q = p.Pos || p.AlternativePos; return q && (q.X || q.Z) ? [q.X, q.Y, q.Z] : null; };
const flat = (a, b) => Math.hypot(a[0] - b[0], a[2] - b[2]);

// Where the givers stand, and the places
const givers = new Set(rows.map(r => base(r.RequestActor)).filter(Boolean)), stands = new Map();
for (const file of game.list('Banc', /^Banc\/(MainField|MinusField)\/.*\.bcett\.byml/))
  for (const a of byml(game.read(file)).Actors || [])
    if (givers.has(a.Gyaml) && a.Translate) stands.set(a.Gyaml, [...(stands.get(a.Gyaml) || []), a.Translate]);
const places = new Map();
for (const file of game.list('Banc', /locationarea\.byml/))
  for (const list of Object.values(byml(game.read(file)) || {}))
    if (Array.isArray(list)) for (const l of list) if (l.LocationName && l.Trans?.[0]) places.set(base(l.LocationName), l.Trans[0]);

// Where a quest is taken. A giver may stand in several places along the game (the table says none of when): where they
// stand near the place the log names (where a step sends back to them there, if it does); near the first step; where a
// step sends back to them; then that place.
function start(row) {
  const giver = base(row.RequestActor), place = base(row.RequestLocation);
  const at = /^Map(Area|Region)_/.test(place) ? null : places.get(place); // an area is too large to tell anything
  const points = (row.Steps || []).flatMap(s => s.DestinationPoint || []), first = points.map(point).find(Boolean);
  const back = points.filter(p => giver && base(p.Actor) === giver).map(point).find(Boolean), standing = stands.get(giver) || [];
  const near = (a, b) => a && b && flat(a, b) <= 300;
  const nearest = to => [...standing].sort((a, b) => flat(a, to) - flat(b, to))[0];
  for (const to of [at, first]) {
    const found = to && nearest(to);
    if (near(found, to)) return near(back, found) ? [back, 'step of the giver, near where they stand'] : [found, 'stands'];
  }
  if (back) return [back, 'step of the giver'];
  if (standing.length === 1) return [standing[0], 'stands'];
  if (at) return [at, 'place'];
  if (standing.length) return [nearest(first || standing[0]), 'stands, the nearest'];
  return first ? [first, 'first step'] : [places.get(place) || null, places.has(place) ? 'area' : 'none'];
}

const Kinds = { Main: 'main', ImportantMini: 'adventure', Sub: 'shrine' }, how = {}, lines = [], count = {}, nowhere = [];
const npc = game.message('ActorMsg/Npc');
rows.sort((a, b) => (a.SortIndex || 0) - (b.SortIndex || 0) || (a.__RowId < b.__RowId ? -1 : 1));
for (const row of rows) {
  const id = base(row.__RowId), text = game.message('ChallengeMsg/Info_' + id), flag = hash('Step_' + id);
  if (!text.Name) continue; // mini-games and the like: not in the quest log
  if (!enums.has(flag)) throw Error('no flag for ' + id);
  const kind = Kinds[row.Category] || 'side', [at, from] = start(row);
  how[from] = (how[from] || 0) + 1;
  if (!at) nowhere.push(id);
  const [x, y, z] = at || [0, 0, 0];
  lines.push(['quest', id, flag, kind, at ? layerOf('', y) === 1 && y < -50 ? 0 : layerOf('', y) : -1, x.toFixed(2), y.toFixed(2), z.toFixed(2),
    row.DependFlagName ? condition(row.DependFlagName) : '-', line(text.Name), line(npc[base(row.RequestActor) + '_Name'] || ''),
    line(game.places[base(row.RequestLocation)] || '')].join('\t'));
  count[kind] = (count[kind] || 0) + 1;
  let said = ''; // a step without a text of its own leaves that of the one before in the log
  for (const s of row.Steps || []) {
    if (s.Name === 'NotReady' || s.Name === 'Ready') continue;
    lines.push(['step', hash(s.Name), said = line(text[s.Name] || '') || said].join('\t'));
    for (const p of s.DestinationPoint || []) {
      const q = point(p);
      if (q) lines.push(['marker', layerOf('', q[1]) === 1 && q[1] < -50 ? 0 : layerOf('', q[1]), ...q.map(v => v.toFixed(2)), p.BlackOutFlag ? condition(p.BlackOutFlag) : '-'].join('\t'));
    }
  }
}
write(process.argv[3], '# TOTK_COMPANION_QUESTS 1', lines);
const of = k => lines.filter(l => l.startsWith(k + '\t')).length;
console.log(`${of('quest')} quests`, count, `${of('step')} steps, ${of('marker')} markers, ${lines.filter(l => l.startsWith('quest') && l.split('\t')[8] !== '-').length} wait for something`);
console.log('start from', how, 'nowhere:', nowhere.join(' ') || 'none', '| without a giver', lines.filter(l => l.startsWith('quest') && !l.split('\t')[10]).length, 'without a place', lines.filter(l => l.startsWith('quest') && !l.split('\t')[11]).length);
console.log('steps without a text:', lines.filter(l => l.startsWith('step') && !l.split('\t')[2]).length);
