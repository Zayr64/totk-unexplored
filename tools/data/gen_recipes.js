// node gen_recipes.js <folder with the game's files> <recipes.txt>
// The cooking: the effects, the ingredients, the rules of the pot and the dishes of the game's own recipe book, with the
// flag of having made each one. The file the app reads from sdmc:/switch/totk-companion/, made from the user's own game:
// it stays out of this repository.
// Needs: Cooking/{CookingTable,RecipeCardTable}, Mals/USen, RSDB/{PouchActorInfo,Tag}.
const { Game, byml, base, hash, line, write } = require('./game.js');
const game = new Game(process.argv[2]);
const names = game.message('ActorMsg/PouchContent'), words = game.message('StaticMsg/CookEffect');
const nameOf = a => line(names[a + '_Name'] || ''), wordOf = effect => line(words[(effect === 'LifeRepair' ? 'HeartRepair' : effect) + '_Name'] || '').trim();
const pouch = byml(game.one('RSDB', /PouchActorInfo/)), rows = [], warn = s => console.error('warning: ' + s);
const float = v => String(Math.round(v * 10000) / 10000);

// The tags of each actor: a table of bits, a line per actor
const table = byml(game.one('RSDB', /Tag\.Product/)), tags = new Map();
for (let i = 0; i < table.PathList.length / 3; i++) {
  const own = table.TagList.filter((_, j) => { const bit = i * table.TagList.length + j; return table.BitTable[bit >> 3] >> (bit & 7) & 1; });
  tags.set(table.PathList[3 * i + 1], own);
}

const cooking = byml(game.one('Cooking', /CookingTable\./)), system = cooking.SystemData;
const effects = system.EffectList, life = effects.find(e => e.Name === 'LifeRecover');
rows.push(['system', life.Rate, life.MaxLv, life.SuperSuccessAddVolume, system.SuperSuccessAddEffectiveTime, system.FailActorName,
  ...system.SuperSuccessRateList.sort((a, b) => a.MaterialTypeNum - b.MaterialTypeNum).map(r => r.Rate)]);

const materials = pouch.filter(r => r.PouchCategory === 'Material' && nameOf(r.__RowId) && (tags.get(r.__RowId) || []).includes('Cook'));
const used = new Set(materials.map(r => r.CureEffectType));
for (const e of effects) {
  if (e === life || !used.has(e.Name)) continue;
  if (!wordOf(e.Name)) warn('no word for ' + e.Name);
  rows.push(['effect', e.Name, wordOf(e.Name), e.BaseTime, e.MinLv, e.MaxLv, float(e.Rate), e.SuperSuccessAddVolume]);
}
const inRules = new Set(), rules = [];
for (const [list, single] of [[cooking.RecipeList, 0], [cooking.SingleRecipeList, 1]])
  for (const r of list) {
    if (r.MaterialList.length > 5 || (single && r.SingleRecipeMaterialNum > 1)) warn('unexpected rule for ' + r.ResultActorName);
    const slots = r.MaterialList.map(m => m.TargetList.map(t => { if (t.Type === 'Tag') inRules.add(t.Name); return (t.Type === 'Tag' ? '#' : '') + t.Name; }).join(','));
    if (r.Bonus?.Level) warn('a rule adds levels: ' + r.ResultActorName);
    rules.push(['recipe', single, r.ResultActorName, r.Bonus?.Heart || 0, r.Bonus?.Time || 0, ...slots]);
  }
inRules.add('CookSpice');
const items = new Set();
for (const r of materials) {
  const effect = r.CureEffectType && r.CureEffectType !== 'None' ? r.CureEffectType : '-';
  items.add(r.__RowId);
  rows.push(['item', r.__RowId, nameOf(r.__RowId), r.HitPointRecover || 0, effect, effect === '-' ? 0 : r.CureEffectLevel || 0,
    r.SpiceBoostEffectiveTime || 0, r.SpiceBoostHitPointRecover || 0, r.SpiceBoostSuccessRate || 0, r.CannotSell ? 0 : r.SellingPrice || 0,
    tags.get(r.__RowId).filter(t => inRules.has(t)).join(',') || '-']);
}
rows.push(...rules);

const results = new Set(rules.map(r => r[2])), byActor = new Map(pouch.map(r => [r.__RowId, r]));
for (const card of byml(game.one('Cooking', /RecipeCardTable/)).RecipeArray) {
  const flag = hash(`RecipeCard.Content.${card}.IsCooked`), elixir = card.match(/^(Item_Cook_C_17)_(\w+)$/);
  if (!game.flags.Bool.some(f => Number(BigInt(f.Hash) & 0xffffffffn) === flag)) warn('no flag for ' + card);
  if (elixir) {
    const effect = effects.find(e => e.Name === elixir[2]);
    if (!effect || !used.has(effect.Name)) { warn('no effect for ' + card); continue; }
    rows.push(['dish', card, `${wordOf(effect.Name)} ${nameOf(elixir[1])}`, flag, 'elixir', effect.Name]);
  } else if (results.has(card)) rows.push(['dish', card, nameOf(card), flag, 'pot', '-']);
  else {
    // The table names what lies in the world; in the pouch, some of it goes by another code
    const world = base(byActor.get(card)?.PrimaryFoodMaterial || ''), from = items.has(world) ? world : world.replace(/_(Fish|Insect|Plant|Mushroom)_/, '_$1Get_').replace('Animal_', 'Item_'), how = /^Item_Chilled/.test(card) ? 'cold' : /^Item_Boiled/.test(card) ? 'spring' : 'fire';
    if (!items.has(from)) warn(`${card} is made from "${from}"`);
    rows.push(['dish', card, nameOf(card), flag, how, from]);
  }
  if (!rows[rows.length - 1][2]) warn('no name for ' + card);
}
write(process.argv[3], '# TOTK_COMPANION_RECIPES 1', rows.map(r => r.join('\t')));
const count = k => rows.filter(r => r[0] === k).length;
console.log(`${count('effect')} effects, ${count('item')} ingredients, ${count('recipe')} rules, ${count('dish')} dishes`);
