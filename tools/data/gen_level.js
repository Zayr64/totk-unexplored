// node gen_level.js <folder with the game's files> <level.txt>
// The game's hidden level: the enemies whose defeats count, the ranks each family goes through and what each weapon turns
// into. The file the app reads from sdmc:/switch/totk-companion/, made from the user's own game: it stays out of this
// repository.
// Needs: GameData, Mals/USen, Pack/Bootup, RSDB/ActorInfo. What the file holds and how the game uses it: stonelantern/totk-notes (MIT).
const { Game, hash, base, enemyData, write } = require('./game.js');
const game = new Game(process.argv[2]);

const { level, counts, nameOf, steps } = enemyData(game);
const ints = new Set(game.flags.Int.map(f => f.Hash >>> 0));

const lines = [['rate', level.EnemyAttackPowerRate, level.WeaponAttackPowerRate, level.NoDamageDefeatedRate, level.HeadShotRate, level.GuardJustRate, level.BossPlayerSkillPonintRate].map(v => typeof v === 'number' ? +v.toFixed(6) : v).join('\t')];
const missing = [], unnamed = [];
const flag = h => { h >>>= 0; if (!ints.has(h)) missing.push(h); return h; };
for (const p of level.PointDefineList) {
  const e = p.LevelSensorGameDataElement, actor = base(e.ActorName);
  if (!nameOf(actor)) unnamed.push(actor);
  if (hash('DefeatedEnemyNum.' + actor) !== e.DefeatedNumGameDataHash >>> 0) missing.push(actor);
  lines.push(['enemy', actor, nameOf(actor), p.Point, p.MaxNum ?? 10, p.IsEnableBossPlayerSkillRate ? 1 : 0, flag(e.DefeatedNumGameDataHash), flag(e.DefeatedNoDamageCountHash), flag(e.HeadShotCountHash), flag(e.GuardJustCountHash), flag(e.JustAvoidCountHash)].join('\t'));
}
for (const g of level.EnemyGroupList) lines.push(['family', ...steps(g).map(s => { const a = base(s.ActorName); if (!nameOf(a)) unnamed.push(a); return [a, s.ConvertPointThreshold, counts.get(a) || a, nameOf(a)].join(':'); })].join('\t'));
const weapons = new Map();
for (const g of level.WeaponGroupList) {
  const of = steps(g).map(s => { const a = base(s.ActorName); weapons.set(a, nameOf(a)); return [a, s.ConvertPointThreshold, s.Plus || 0].join(':'); });
  lines.push(['series', ...of].join('\t'));
}
for (const [a, n] of weapons) { if (!n) unnamed.push(a); lines.push(['weapon', a, n].join('\t')); }
write(process.argv[3], '# TOTK_COMPANION_LEVEL 1', lines);
const n = k => lines.filter(l => l.startsWith(k + '\t')).length;
console.log(`${n('enemy')} enemies, ${n('family')} families, ${n('series')} series, ${n('weapon')} weapons; flags not found:`, missing.join(' ') || 'none', '| without a name:', unnamed.join(' ') || 'none');
