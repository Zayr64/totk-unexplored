// node gen_chests.js <folder with the game's files> <chests.txt>
// The treasure chests of the map and of the shrines, with what each one holds and how it is hidden: the file the app reads
// from sdmc:/switch/totk-companion/. It is made from the user's own game and stays out of this repository.
// Needs: Banc/{MainField,MinusField,SmallDungeon}, GameData, Mals/USen, RSDB/PouchActorInfo.
// What hides a chest: the links and groups of the placement data, as read by phatnguyen-v1/totk-progress (hints.py, MIT).
const { Game, byml, hash, base, layerOf, line, write } = require('./game.js');
const game = new Game(process.argv[2]);

const items = { ...game.message('ActorMsg/Attachment'), ...game.message('ActorMsg/PouchContent') }, missing = new Set();
const pouch = byml(game.one('RSDB', /PouchActorInfo/));
const maps = new Set(pouch.filter(r => r.TreasureMapContent).map(r => r.__RowId));
const upgrade = new Map(pouch.filter(r => r.ArmorNextRankActor).map(r => [r.__RowId, base(r.ArmorNextRankActor)]));
const bools = new Set(game.flags.Bool.map(f => f.Hash >>> 0)), ids = new Set(game.flags.Bool64bitKey.map(f => String(f.Hash)));

// The game's name of what a chest gives; the actor of a bundle is named as the thing in it
function named(actor) {
  for (let parts = actor.split('_'); parts.length; parts.pop()) {
    const name = items[parts.join('_') + '_Name'];
    if (name) return line(name);
  }
  missing.add(actor);
  return '';
}

// With what is fused to it: "Wooden Stick + Boulder"
const full = c => [dropOf(c), c.a.Dynamic?.Drop__DropActor_Attachment].filter(Boolean).map(named).filter(Boolean).join(' + ');

const Links = { FrozenInIce: 'ice', StuckInSludge: 'sludge', BuriedInSandPile: 'sand', BuriedInCrackObject: 'crack', ActorHold: 'construct' };
const flat = (a, b) => Math.hypot(a[0] - b[0], a[2] - b[2]);

const chests = [], linked = new Map(), mates = new Map(), shrines = [];
const add = (map, key, value) => map.has(key) ? map.get(key).push(value) : map.set(key, [value]);
const elsewhere = new Map(), Thing = /^(Weapon_|Item_|BombFruit|LightBall)/;
const files = game.list('Banc', /^Banc\/((MainField|MinusField)\/([A-J]-\d_(Static|Dynamic)|(Sky|Cave|DeepHole|LargeDungeon|Castle)\/.*)|SmallDungeon\/Dungeon\d+_.*)\.bcett\.byml/);
const seen = new Set();
for (const file of files) {
  const doc = byml(game.read(file)), actors = new Map((doc.Actors || []).map(a => [a.Hash, a]));
  for (const group of doc.AiGroups || []) {
    const members = (group.References || []).map(r => actors.get(r.Reference)).filter(a => a?.Gyaml && a.Translate);
    const near = members.filter(a => /^(Enemy_|WallCrack)/.test(a.Gyaml));
    if (near.length) for (const a of members) if (a.Gyaml.startsWith('TBox_')) mates.set(a.Hash, [...(mates.get(a.Hash) || []), ...near]);
  }
  for (const a of doc.Actors || []) {
    if (!file.includes('/SmallDungeon/')) {
      const things = Object.values(a.Dynamic || {}).filter(v => typeof v === 'string' && Thing.test(v));
      if (a.Gyaml?.startsWith('TBox_')) things.length = 0;
      if (Thing.test(a.Gyaml || '')) things.push(a.Gyaml);
      for (const t of things) elsewhere.set(t.replace(/_Bundle_.*/, ''), (elsewhere.get(t.replace(/_Bundle_.*/, '')) || 0) + 1);
    }
    for (const l of a.Links || []) if (a.Translate && (Links[l.Name] || l.Name === 'ModelBind' || l.Name === 'StackInfo')) add(linked, l.Dst, { name: l.Name, from: a });
    if (!a.Gyaml?.startsWith('TBox_') || !a.Translate || seen.has(a.Hash)) continue;
    seen.add(a.Hash);
    chests.push({ a, file });
  }
}

function hidden({ a }) {
  const at = a.Translate, links = linked.get(a.Hash) || [], near = mates.get(a.Hash) || [];
  for (const { name, from } of links) {
    if (Links[name]) return Links[name];
    if (name === 'ModelBind' && from.Gyaml?.startsWith('Vine_End')) return 'vine';
    if (name === 'StackInfo' && flat(from.Translate, at) < 1.5) return from.Gyaml?.startsWith('Obj_Cage') ? 'cage' : 'covered';
  }
  if (near.some(o => o.Gyaml === 'WallCrack' && flat(o.Translate, at) < 2 && Math.abs(o.Translate[1] - at[1]) < 4)) return 'crack';
  if (a.Gyaml.includes('_Enemy') && near.some(o => o.Gyaml.startsWith('Enemy_')))
    return a.Gyaml.includes('Enemy_Carrier') ? 'cart' : a.Gyaml.includes('Assassin') ? 'yiga' : 'enemies';
  return a.Dynamic?.PlacementMotion_MotionType === 2 ? 'buried' : '-';
}

// Those the map has already under other names are left out: Sage's Wills, old maps and Yiga schematics
const dropOf = c => c.a.Dynamic?.Drop__DropActor || '';
const kept = chests.filter(c => { const d = dropOf(c); return d !== 'Obj_SageWill' && !maps.has(d) && !d.startsWith('Obj_AutoBuilderDraftAssassin_'); });
const field = kept.filter(c => !c.file.includes('/SmallDungeon/'));
// Rare: a weapon in at most two chests of the map that is hardly anywhere else either, in the hands of an enemy or lying
// about. No material is: those of the chests come from the enemies, the plants and the ore too.
const single = d => d.replace(/_Bundle_.*/, ''), times = new Map();
for (const c of field) times.set(single(dropOf(c)), (times.get(single(dropOf(c))) || 0) + 1);
const isRare = d => times.get(single(d)) <= 2 && (elsewhere.get(single(d)) || 0) <= 5;

const kinds = [[/^Armor_/, 'armor'], [/^Weapon_/, 'weapon'], [/^(Item_|BombFruit|LightBall)/, 'material'], [/^SpObj_/, 'device'], [/^Energy/, 'energy'], [/^PutRupee/, 'rupees'], [/Arrow/, 'arrows'], [/^Obj_/, 'key']];
const kindOf = d => (kinds.find(([re]) => re.test(d)) || [0, 'other'])[1];
const lines = [], count = {}, report = { noFlag: 0, noDrop: 0 };
for (const c of field) {
  const { a, file } = c, drop = dropOf(c), id = String(a.Hash), own = hash('IsTreasureBoxOpen.' + id);
  if (!drop) { report.noDrop++; continue; }
  const flag = bools.has(own) ? own : 0;
  if (!flag && !ids.has(id)) { report.noFlag++; continue; }
  const kind = kindOf(drop), forGood = kind === 'armor' || kind === 'key', rare = forGood || (kind === 'weapon' && isRare(drop));
  // What is kept for good counts as had however it came; an armor, at any of its levels
  const had = [];
  if (forGood) for (let l = drop; l && had.length < 6; l = upgrade.get(l)) had.push(hash('IsGet.' + l));
  const cave = file.match(/\/Cave\/((?:Cave|Well)_(?:[A-Za-z]+_)?\d{4})/);
  // The low sky islands are under the height where the map changes, and the temples of the sky are not among its files
  const [x, y, z] = a.Translate.map(v => v.toFixed(2));
  lines.push(['chest', id, flag, x, y, z, file.includes('/Sky/') || y >= 1000 ? 2 : Math.min(1, layerOf(file.split('/')[1], y)), rare ? 1 : 0, kind, hidden(c), had.join(',') || '-', full(c), cave ? line(game.places[cave[1]] || '') : ''].join('\t'));
  const k = (rare ? 'rare ' : '') + kind;
  count[k] = (count[k] || 0) + 1;
}
for (const c of kept.filter(c => c.file.includes('/SmallDungeon/'))) {
  const flag = hash('IsTreasureBoxOpen.' + c.a.Hash), shrine = c.file.match(/(Dungeon\d+)_/)[1];
  if (!bools.has(flag)) { report.noFlag++; continue; }
  shrines.push(['shrine', hash('DungeonState.' + shrine), flag, full(c)].join('\t'));
}
write(process.argv[3], '# TOTK_COMPANION_CHESTS 1', [...lines, ...shrines]);
const by = i => Object.entries(lines.reduce((r, l) => { const v = l.split('\t')[i]; r[v] = (r[v] || 0) + 1; return r; }, {})).map(e => e.join(' ')).join(', ');
console.log(`${files.length} files, ${chests.length} chests: ${lines.length} on the map, ${shrines.length} in shrines, left out`, report);
console.log('kinds', count, '| layers', by(6), '| hidden', by(9), '| own flag', lines.filter(l => l.split('\t')[2] !== '0').length);
console.log('without a name:', [...missing].join(' ') || 'none');
