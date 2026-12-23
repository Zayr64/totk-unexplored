// node gen_armor.js <folder with the game's files> <armor.txt>
// Every armor piece: its set, what it does, its levels with what each one takes, and where it comes from (shops, statues
// and chests). The file the app reads from sdmc:/switch/totk-companion/, made from the user's own game: it stays out of
// this repository.
// Needs: Banc, GameData, Mals/USen, RSDB/PouchActorInfo, Pack/Actor/{Armor_,Npc_,TwnObj_DemonStatue,FldObj_AmosStatue}.
// Which tables hold the shops and the upgrades: as read by phatnguyen-v1/totk-progress (build_outfits.py, MIT).
const { Game, byml, sarc, hash, base, layerOf, line, write } = require('./game.js');
const game = new Game(process.argv[2]);

const items = game.message('ActorMsg/PouchContent'), npcs = game.message('ActorMsg/Npc'), buffs = game.message('StaticMsg/Buff');
const pouch = new Map(byml(game.one('RSDB', /PouchActorInfo/)).map(r => [r.__RowId, r]));
const nameOf = actor => line(items[actor + '_Name'] || '');
// Some materials are named, and kept, as what is picked up: Item_Plant_O is Item_PlantGet_O
const kept = actor => { const got = actor.replace(/^(?:Item|Animal)_([A-Za-z]+)_/, 'Item_$1Get_'); return !nameOf(actor) && nameOf(got) ? got : actor; };

// The game has no names for its sets, only these words of its own
const Sets = {
  Hylia: 'Hylian', HyliaArmor: "Soldier's", Climb: 'Climbing', Sheikah: 'Stealth', NightGlow: 'Radiant', Gerudo: 'Desert Voe', Goron: 'Flamebreaker',
  Rito: 'Snowquill', Zora: 'Zora', Rubber: 'Rubber', Power: 'Barbarian', Korok: 'of the Wild', RoyalGuard: 'Royal Guard', Ancient: 'Divine Helms', Dark: 'Dark',
  Phantom: 'Phantom', PhantomGanon: 'Evil Spirit', Tingle: "Tingle's", Kishin: 'Fierce Deity', OcarinaOfTime: 'of Time', WindWaker: 'of the Wind',
  TwilightPrincess: 'of Twilight', SkywardSword: 'of the Sky', Zelda1: 'of the Hero', Awakening: 'of Awakening', ChemicalFire: 'Ember', ChemicalIce: 'Frostbite',
  ChemicalElectric: 'Charged', Diving: 'Glide', LightEmission: "Miner's", MagicArmor: 'Mystic', NotSlippy: 'Froggy', UnderGround: 'Depths', Yiga: 'Yiga',
  Zonanium: 'Zonaite', Archaic: 'Archaic',
};
const Loose = { '024': 'Gerudo jewelry', '025': 'Gerudo jewelry', '026': 'Gerudo jewelry', '027': 'Gerudo jewelry', '028': 'Gerudo jewelry', '029': 'Gerudo jewelry',
  '045': 'Monster masks', '055': 'Monster masks', '056': 'Monster masks', '1125': 'Monster masks', '022': 'Monster masks', 1043: 'Archaic', 1044: 'Archaic', '049': 'Boots', 141: 'Boots' };

// What the game does without naming it
const Effects = {
  SpinAttack: 'Charge attack', ClimbWaterfall: 'Climbs waterfalls', NightGlow: 'Glows at night', EnableUseSwordBeam: 'Master Sword beam', WakeWind: 'Whistles up wind',
  ClimbSpeedUpOnlyHorizontaly: 'Climbs sideways faster', Moisturizing: 'Moisture', SoulPowerUpWater: 'Stronger water vow', SoulPowerUpWind: 'Stronger wind vow',
  SoulPowerUpFire: 'Stronger fire vow', SoulPowerUpLightning: 'Stronger lightning vow', SoulPowerUpSpirit: 'Stronger spirit vow', MaskBokoblin: 'Bokoblin disguise',
  MaskMoriblin: 'Moblin disguise', MaskLizalfos: 'Lizalfos disguise', MaskLynel: 'Lynel disguise', MaskHorablin: 'Horriblin disguise', MaskAll: 'Monster disguise', YigaDisguise: 'Yiga disguise',
};

function params(actor) {
  const files = sarc(game.read(`Pack/Actor/${actor}.pack.zs`)), found = re => { const n = Object.keys(files).find(n => re.test(n)); return n ? byml(files[n]) : {}; };
  // A file may leave to its parent what it does not change
  const armors = Object.keys(files).filter(n => n.startsWith('Component/ArmorParam/')).map(n => byml(files[n]));
  const ref = (found(/^GameParameter\/GameParameterTable\//).Components || {}).EnhancementMaterial;
  return { armor: Object.assign({}, ...armors.reverse()), upgrade: ref && files[ref.slice(1)] ? byml(files[ref.slice(1)]) : {} };
}

// Where shops stand, and the chests with armor
const shops = new Map(), stands = new Map(), chests = new Map();
for (const file of game.list('Pack/Actor', /\/(Npc_|TwnObj_DemonStatue|FldObj_AmosStatue)/)) {
  const files = sarc(game.read(file)), n = Object.keys(files).find(n => n.startsWith('Component/ShopParam/'));
  const goods = n ? (byml(files[n]).GoodsList || []).filter(i => base(i.Actor).startsWith('Armor_')) : [];
  if (goods.length) shops.set(base(file), goods);
}
for (const file of game.list('Banc', /^Banc\/(MainField|MinusField)\/.*\.bcett\.byml/))
  for (const a of byml(game.read(file)).Actors || []) {
    if (!a.Translate) continue;
    const layer = file.includes('/Sky/') || a.Translate[1] >= 1000 ? 2 : Math.min(1, layerOf(file.split('/')[1], a.Translate[1]));
    const put = (map, key, value) => map.set(key, [...(map.get(key) || []), value]);
    if (shops.has(a.Gyaml)) put(stands, a.Gyaml, { at: a.Translate, layer });
    const drop = a.Gyaml?.startsWith('TBox_') && a.Dynamic?.Drop__DropActor || '';
    if (drop.startsWith('Armor_')) put(chests, drop, { at: a.Translate, layer, id: String(a.Hash) });
  }
const places = [];
for (const file of game.list('Banc', /locationarea\.byml/)) {
  const lists = byml(game.read(file)) || {};
  for (const kind of ['City', 'District', 'Stable'])
    for (const l of lists[kind] || []) if (l.Trans?.[0] && game.places[base(l.LocationName)]) places.push([l.Trans[0], line(game.places[base(l.LocationName)])]);
}
const placeOf = at => { const near = places.map(([p, n]) => [Math.hypot(p[0] - at[0], p[1] - at[1], p[2] - at[2]), n]).sort((a, b) => a[0] - b[0])[0]; return near && near[0] < 300 ? near[1] : ''; };

// The pieces: not the upgrades, the ones with the hood down (_B) nor a second one with the same name
const armor = [...pouch.values()].filter(r => r.PouchCategory === 'Armor').map(r => r.__RowId);
const next = new Map(armor.map(a => [a, base(pouch.get(a).ArmorNextRankActor)])), upgrades = new Set(next.values());
const number = a => Number((a.match(/^Armor_(\d+)/) || [0, 1e9])[1]);
armor.sort((a, b) => number(a) - number(b) || (a < b ? -1 : 1));
const Slots = ['Head', 'Upper', 'Lower'], names = new Set(), sets = new Map(), materials = new Map(), effects = new Set(), count = { pieces: 0, levels: 0, none: [] };
for (const actor of armor) {
  const name = nameOf(actor), slot = Slots.indexOf(actor.replace(/^.*_/, ''));
  if (upgrades.has(actor) || !name || slot < 0 || names.has(name)) continue;
  names.add(name);
  const chain = [actor];
  while (next.get(chain.at(-1)) && pouch.has(next.get(chain.at(-1))) && chain.length < 5) chain.push(next.get(chain.at(-1)));
  const all = chain.map(params), info = pouch.get(actor), lines = [];
  const types = [...new Set((all[0].armor.ArmorEffect || []).map(e => e.ArmorEffectType).filter(t => t && t !== 'None'))];
  const effect = types.map(t => { const n = line(buffs[t] || Effects[t] || ''); if (!n) effects.add(t); return n; }).filter(Boolean).join(', ');
  lines.push(['piece', actor, slot, name, effect].join('\t'));
  chain.forEach((a, i) => {
    const up = i ? all[i - 1].upgrade : {}, needs = (up.Items || []).map(m => { const item = kept(base(m.Actor)); materials.set(item, nameOf(item)); return item + ':' + (m.Number || 1); });
    lines.push(['level', hash('IsGet.' + a), pouch.get(a).EquipmentPerformance ?? all[i].armor.BaseDefense ?? 0, up.Price || 0, needs.join(',') || '-'].join('\t'));
    count.levels++;
  });
  let sources = 0;
  for (const c of new Set(chain.flatMap(a => chests.get(a) || []))) { lines.push(['chest', c.id, c.layer, ...c.at.map(v => v.toFixed(2))].join('\t')); sources++; }
  const statues = [];
  for (const [shop, goods] of shops) {
    const g = goods.find(g => base(g.Actor) === actor);
    if (!g) continue;
    const need = g.ReleaseRequirements || {}, later = !!(need.IsCheckReleaseGameData && need.ReleaseGameData), again = !!need.IsCheckGetFlag && !later;
    const price = Math.max(0, (info.BuyingPrice || 0) + (g.PriceOffset || 0)), poes = g.Currency === 'MinusRupee', statue = shop.startsWith('TwnObj_DemonStatue');
    for (const s of (stands.get(shop) || []).slice(0, statue ? 1 : 2)) {
      const who = nameOf(shop) || line(npcs[shop + '_Name'] || npcs[shop.replace(/_[A-Za-z]+\d*$/, '') + '_Name'] || '') || (statue ? 'Bargainer Statue' : '');
      const l = ['shop', who, statue ? '' : placeOf(s.at), price, poes ? 'poes' : 'rupees', again ? 'again' : later ? 'f' + hash(need.ReleaseGameData) : 'now', s.layer, ...s.at.map(v => v.toFixed(2))].join('\t');
      (statue ? statues : lines).push(l);
      sources++;
    }
  }
  lines.push(...statues);
  if (!sources) count.none.push(name);
  count.pieces++;
  const series = all[0].armor.SeriesName, set = Sets[series] || Loose[(actor.match(/_(\d+)_/) || [])[1]] || name;
  sets.set(set, [...(sets.get(set) || []), lines]);
}
// The quests of the four Great Fairies: a star N needs N of them done
const fairies = ['Tribune16', 'Fairy2', 'Fairy3', 'Fairy4'].map(q => 'fairy\t' + hash('Step_' + q));
const out = [...materials].map(([a, n]) => ['material', a, n].join('\t')).concat(fairies);
for (const [name, pieces] of sets) {
  pieces.sort((a, b) => a[0].split('\t')[2] - b[0].split('\t')[2]);
  out.push('set\t' + name, ...pieces.flat());
}
write(process.argv[3], '# TOTK_COMPANION_ARMOR 1', out);
console.log(`${count.pieces} pieces in ${sets.size} sets, ${count.levels} levels, ${materials.size} materials (${[...materials.values()].filter(n => !n).length} without a name), effects without a name:`, [...effects].join(' ') || 'none');
console.log('sources:', out.filter(l => l.startsWith('chest')).length, 'chests,', out.filter(l => l.startsWith('shop')).length, 'shops; none for', count.none.length, 'pieces');
