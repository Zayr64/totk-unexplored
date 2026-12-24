// node gen_places.js <folder with the game's files> <places.txt> <materials.txt>
// Where the enemies, the materials, the ore and the animals are on the three maps, and where each material comes from:
// lying or growing, out of ore, from animals, enemies and dragons, or bought. The files the app reads from
// sdmc:/switch/totk-companion/, made from the user's own game: they stay out of this repository.
// Needs: Banc/{MainField,MinusField}, GameData, Mals/USen, RSDB/{ActorInfo,PouchActorInfo}, Pack/{Bootup,Actor}.
const { Game, MapFiles, byml, sarc, hash, base, caveOf, conditions, enemyData, line, placedLayer, placeNames, write } = require('./game.js');
const game = new Game(process.argv[2]);
const condition = conditions(game), placeOf = placeNames(game), { level, counts, nameOf: enemyName, steps } = enemyData(game);

const items = game.message('ActorMsg/PouchContent'), npcs = game.message('ActorMsg/Npc'), book = game.message('ActorMsg/PictureBook');
const pouch = new Map(byml(game.one('RSDB', /PouchActorInfo/)).map(r => [r.__RowId, r]));
const packs = new Set(game.list('Pack/Actor', /\.pack\.zs$/).map(base));
const nameOf = a => line(items[a + '_Name'] || '');
const isMaterial = a => pouch.get(a)?.PouchCategory === 'Material' && !!nameOf(a);

// --- What an actor gives when it is picked, broken or defeated: how many of each on average ---
const given = new Map();
function gives(actor) {
  if (given.has(actor)) return given.get(actor);
  const out = new Map();
  given.set(actor, out);
  if (!packs.has(actor)) return out;
  const files = sarc(game.read(`Pack/Actor/${actor}.pack.zs`)), at = p => p.replace(/^(\?|Work\/)/, '').replace(/\.gyml$/, '.bgyml');
  // A file leaves to its parent what it does not change
  const whole = p => { const own = files[at(p)] ? byml(files[at(p)]) || {} : {}; return own.$parent ? { ...whole(own.$parent), ...own } : own; };
  // Its parts: its own, or those of the first of its parents with one
  const part = name => { for (let p = `Actor/${actor}.engine__actor__ActorParam.bgyml`; p && files[at(p)];) { const o = byml(files[at(p)]); if (o.Components?.[name]) return whole(o.Components[name]); p = o.$parent; } return {}; };
  const add = (item, n, chance = 1) => {
    item = item.replace(/_Bundle_.*/, '');
    if (!isMaterial(item) || !(n > 0)) return;
    const of = out.get(item) || out.set(item, { n: 0, chance: 0 }).get(item);
    of.n += n;
    of.chance = 1 - (1 - of.chance) * (1 - chance);
  };
  const names = Object.keys(files), own = (re, field) => names.filter(n => re.test(n) && whole(n)[field]);
  // The tables with a name, or for burning and freezing, are for other moments
  for (const t of part('DropRef').DropTableResourceList || []) {
    const table = whole(t);
    if ((table.DropReason || 'Normal') !== 'Normal' || (table.DropTableName || 'Normal') !== 'Normal') continue;
    for (const l of table.DropTableElementResourceList || []) {
      const list = whole(l), rolls = ((list.MinNumberOfDropChance ?? 1) + (list.MaxNumberOfDropChance ?? 1)) / 2;
      for (const e of list.DropTableElement || []) { const p = (e.DropProbability ?? 0) / 100; add(base(e.DropActorName), rolls * p, 1 - (1 - p) ** rolls); };
    }
  }
  // The horn on its head, one: its table names it, but for the red Bokoblin, which has the one of the game's own default.
  // Those of bones have the table of their family and no horn.
  const table = p => { const o = whole(p); return o.Components?.HornTypeAndAttachmentMappingTable || ''; };
  const horn = /_Bone_/.test(actor) ? '' : own(/^GameParameter\/GameParameterTable\//, 'Components').map(table).filter(Boolean), of = [horn].flat().find(h => actor.endsWith(base(h))) || [horn].flat()[0];
  if (of) add(base(whole(of).HornTypeAndAttachmentMapping?.[0]?.AttachmentName), 1);
  else if (actor === 'Enemy_Bokoblin_Junior') add('Item_Enemy_77', 1);
  // And what a dragon carries, one of each
  if (/^Enemy_Dragon_/.test(actor)) for (const n of own(/^Component\/ActorHolderParam\//, 'ActorHoldSettings')) for (const h of Object.values(byml(files[n]).ActorHoldSettings)) add(base(h.Actor), 1);
  return out;
}

// --- What is placed ---
const Kinds = ['wild', 'ore', 'animal', 'enemy', 'dragon', 'shop'];
const points = new Set(level.PointDefineList.map(p => base(p.LevelSensorGameDataElement.ActorName)));
const ranks = new Map(level.EnemyGroupList.flatMap((g, family) => steps(g).map(s => [base(s.ActorName), family + 1])));
const counted = actor => { const a = actor.replace(/_Dummy$/, ''); return points.has(a) ? a : counts.get(a) || a; };
const Not = /OwnedByNpc|_forDisplay|_GoronDisplay|^Item_(CookSet|Roast|Boiled|Chilled)|^Obj_MineralGrain|^Enemy_Army/;
const once = new Set(game.flags.Bool64bitKey.filter(f => f.ResetTypeValue === 80 || f.ResetTypeValue === 82).map(f => String(f.Hash)));
const ids = new Set(game.flags.Bool64bitKey.map(f => String(f.Hash)));

const unread = new Set(), groups = new Map(), caves = [''], whens = [''], sources = new Map(), animals = new Map(), left = {}, report = { enemies: 0, others: 0, noId: 0 };
const Sure = { n: 1, chance: 1 };
const indexIn = (list, v) => { const i = list.indexOf(v); return i < 0 ? list.push(v) - 1 : i; };
const source = (item, kind, key, label, { n, chance }) => { const of = sources.get(item) || sources.set(item, new Map()).get(item), k = kind + ':' + key; if (!of.has(k)) of.set(k, { kind, key, label, n, chance }); };
// The few that need what the app does not read are always shown
// The bosses of the temples are gone once the quest of their sage is done: nothing in the map tells
const Sages = { Rito: 'Wind', Goron: 'Fire', Zora: 'Zora', Gerudo: 'Gerudo', Zonau: 'Soul' };
const appears = p => { try { return condition(p.FlagName) + (p.IsNegation ? ' !' : ''); } catch (e) { if (!/^operation/.test(e.message)) throw e; unread.add(p.FlagName); return ''; } };
function place(key, file, a, { family = 0, id = '' } = {}) {
  const [x, y, z] = a.Translate, layer = placedLayer(file, y), sage = Sages[/^Enemy_DungeonBoss_([A-Za-z]+)$/.exec(a.Gyaml)?.[1]];
  const own = a.Presence?.FlagName ? appears(a.Presence) : '', when = sage ? (own ? own + ' ' : '') + condition(`SageOf${sage}_IsCompleted_Exp`) + (own ? ' ! &' : ' !') : own;
  const group = [key, layer, indexIn(caves, caveOf(game, file)), family, once.has(id) ? 1 : 0, indexIn(whens, when), id ? 'id' : ''].join('\t'); // with ids or without, not mixed
  (groups.get(group) || groups.set(group, []).get(group)).push([Math.round(x), Math.round(z), ...(id ? [id] : [])].join(','));
}
const Ore = { Obj_Mineral_A_01: 'A_01', Obj_MineralBury_A_01: 'A_01', Obj_Mineral_B_01: 'B_01', Obj_Mineral_B_02: 'B_01', Obj_Mineral_C_01: 'C_01', Obj_Mineral_D_01: 'D_01' };
const rails = new Map(), dragons = [], shopGoods = new Map(), stands = new Map();
for (const file of game.list('Pack/Actor', /\/(Npc|TwnObj_|FldObj_AmosStatue)/)) {
  const files = sarc(game.read(file)), n = Object.keys(files).find(n => n.startsWith('Component/ShopParam/'));
  const goods = n ? (byml(files[n]).GoodsList || []).filter(i => isMaterial(base(i.Actor).replace(/_Bundle_.*/, ''))) : [];
  if (goods.length) shopGoods.set(base(file), goods);
}
for (const file of game.list('Banc', MapFiles)) {
  const doc = byml(game.read(file));
  for (const r of doc.Rails || []) rails.set(r.Hash, r.Points.map(p => p.Translate));
  for (const a of doc.Actors || []) {
    const g = a.Gyaml || '';
    if (!a.Translate) continue;
    if (shopGoods.has(g)) stands.set(g, [...(stands.get(g) || []), { at: a.Translate, layer: placedLayer(file, a.Translate[1]) }]);
    if (!/^(Enemy_|MiasmaSwarm|Item_|Animal_|Obj_Mineral|BombFruit|ConfusionFruit|SmokeFruit|LightBall|BeeHome)/.test(g) || Not.test(g)) continue;
    if (/^Enemy_Dragon_/.test(g)) { dragons.push({ a, file }); continue; }
    const id = ids.has(String(a.Hash)) ? String(a.Hash) : '';
    if (/^(Enemy_|MiasmaSwarm)/.test(g)) {
      const key = counted(g);
      if (!id) report.noId++;
      if (!enemyName(key)) { left[g] = (left[g] || 0) + 1; continue; }
      report.enemies++;
      place(key, file, a, { family: a.Dynamic?.IsLevelSensorTarget === true ? ranks.get(g) || ranks.get(key) || 0 : 0, id });
      // One of its other shapes may carry nothing
      for (const [item, n] of gives(key).size ? gives(key) : gives(g)) source(item, 'enemy', key, enemyName(key), n);
      continue;
    }
    const itself = g.replace(/_Bundle_.*|_Static$|_NoReaction$/, '').replace('LightBallBud_', 'LightBall_'), gone = once.has(id) ? id : '';
    if (Ore[g]) {
      report.others++;
      place('Obj_Mineral_' + Ore[g], file, a);
      for (const [item, n] of gives(g)) source(item, 'ore', 'Obj_Mineral_' + Ore[g], line(book[`Obj_Mineral_${Ore[g]}_Name`]), n);
    } else if (isMaterial(itself)) { report.others++; place(itself, file, a, { id: gone }); source(itself, 'wild', itself, '', Sure); }
    else {
      const got = [...gives(g)], animal = line(book[g + '_Name'] || book[(counts.get(g) || '') + '_Name'] || '');
      if (!got.length) { left[g] = (left[g] || 0) + 1; continue; }
      report.others++;
      // Fish and insects are caught, plants and mushrooms picked: the thing itself. The rest is hunted.
      if (/^(Item_|Animal_(Fish|Insect)_)/.test(g) && got.length === 1) { place(got[0][0], file, a, { id: gone }); source(got[0][0], 'wild', got[0][0], '', Sure); continue; }
      const key = animals.get(animal || g) || animals.set(animal || g, g).get(animal || g);
      place(key, file, a, { id: gone });
      for (const [item, n] of got) source(item, 'animal', key, animal, n);
    }
  }
}
// The ranks no enemy is placed at: some of those placed become them
for (const key of ranks.keys()) for (const [item, of] of gives(key)) source(item, 'enemy', counted(key), enemyName(counted(key)), of);
// The dragons: a point every 400 m or so of the way they fly. The one of the last fight carries nothing to keep.
const Step = 400;
for (const { a, file } of dragons) {
  const key = a.Gyaml, name = enemyName(key) || enemyName(key.replace(/_\d+$/, ''));
  if (/_002$/.test(key) || !gives(key).size) continue;
  for (const [item, n] of gives(key)) source(item, 'dragon', key, name, n);
  let last = null;
  // Of several ways, the first is the one flown on every day
  for (const p of rails.get((a.Rails || [])[0]?.Dst) || []) {
    const from = last || p, long = Math.hypot(p[0] - from[0], p[2] - from[2]), n = Math.max(1, Math.round(long / Step));
    for (let i = last ? 1 : 0; i <= (last ? n : 0); i++) { const at = from.map((v, k) => v + (p[k] - v) * i / n); place(key, at[1] < -100 ? 'Banc/MinusField/way' : 'Banc/MainField/way', { Translate: at }); }
    last = p;
  }
}
// The shops: at most two stands of each seller, as the armor's
const later = g => !!(g.ReleaseRequirements?.IsCheckReleaseGameData && g.ReleaseRequirements.ReleaseGameData);
const lines = [], materials = [...pouch.keys()].filter(isMaterial), shops = new Map();
for (const [shop, goods] of shopGoods)
  for (const g of goods) {
    const whole = base(g.Actor), item = whole.replace(/_Bundle_.*/, ''), n = pouch.get(whole)?.BundleActorNum || 1, info = pouch.get(whole) || pouch.get(item);
    if (g.Currency && g.Currency !== 'MinusRupee') continue; // the forges of the Depths trade ore for energy
    const price = Math.max(0, Math.round(((info.BuyingPrice || pouch.get(item).BuyingPrice || 0) + (g.PriceOffset || 0)) / (info.BuyingPrice ? n : 1)));
    for (const s of (stands.get(shop) || []).slice(0, 2)) {
      const where = placeOf(s.at), row = [s.layer, s.at[0].toFixed(0), s.at[2].toFixed(0), price, g.Currency === 'MinusRupee' ? 1 : 0, later(g) ? 1 : 0, where || line(npcs[shop + '_Name'] || '')];
      const of = shops.get(item) || shops.set(item, []).get(item);
      if (!of.some(o => o[6] === row[6] && o[3] === row[3] && o[0] === row[0])) of.push(row);
    }
  }
const none = [];
for (const item of materials) {
  const of = [...(sources.get(item)?.values() || [])].sort((a, b) => Kinds.indexOf(a.kind) - Kinds.indexOf(b.kind) || b.n - a.n), sold = shops.get(item) || [];
  lines.push(['material', item, nameOf(item), pouch.get(item).SellingPrice || 0].join('\t'));
  for (const s of of) lines.push([s.kind, s.key, Math.max(1, Math.round(s.chance * 100)), s.label].join('\t'));
  for (const s of sold.sort((a, b) => a[3] - b[3])) lines.push(['shop', ...s].join('\t'));
  if (!of.length && !sold.length) none.push(item + '=' + nameOf(item));
}
const placed = [...groups].map(([k, v]) => ['at', ...k.split('\t').slice(0, -1), v.join(' ')].join('\t'));
write(process.argv[3], '# TOTK_COMPANION_PLACES 1', [...caves.map((c, i) => ['cave', i, c].join('\t')).slice(1), ...whens.map((c, i) => ['when', i, c].join('\t')).slice(1), ...placed]);
write(process.argv[4], '# TOTK_COMPANION_MATERIALS 1', lines);
console.log(report, `${groups.size} groups, ${caves.length - 1} caves, ${whens.length - 1} conditions, ${materials.length} materials`);
console.log('conditions not read:', [...unread].join(' ') || 'none');
console.log('materials from nowhere:', none.length, none.join(', '));
console.log('placed and left out:', Object.entries(left).map(e => e.join(' ')).join(', '));
