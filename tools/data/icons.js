// node icons.js list <folder with the game's files> <materials.txt> <level.txt> <recipes.txt or -> <list>
// node icons.js png <folder with the .rgba of icons.cpp> <icons>
// The pictures the app shows of the game's items, enemies and effects: icons/{items,enemies,ui}/<code>.png, for the SD
// card. They are the user's own and stay out of this repository.
const fs = require('fs'), path = require('path'), zlib = require('zlib');
const [, , step, ...args] = process.argv;
// The game keeps these as masks and gives them their colours when it draws them: the light part, the dark one, and with
// a third what is on the right, apart from the piece at the top
const White = [255, 255, 255];
const Effects = {
  MiasmaGuard: ['BonusIcon72_MiasmaGuard_00^s', [232, 72, 132]],
  NotSlippy: ['BonusIcon72_Slip_00^s', [96, 208, 190]],
  SwimSpeedUp: ['BonusIcon72_Swim_00^s', [60, 170, 250]],
  LightEmission: ['BonusIcon72_Luminous_00^s', [250, 240, 170]],
  LifeRepair: ['BonusIcon72_HeartRepair_00^w', [240, 90, 90], [255, 220, 90]],
  AttackUpCold: ['BonusIcon72_AttackCold_00^w', White, White, [132, 248, 252]],
  AttackUpHot: ['BonusIcon72_AttackHot_00^w', White, White, [232, 132, 0]],
  AttackUpThunderstorm: ['BonusIcon72_AttackThun_00^w', White, White, [236, 236, 0]],
};

// 4 bytes a pixel
function paint(pixels, side, [, light, dark = light, apart]) {
  const top = new Uint8Array(side * side);
  if (apart) for (const next = [pixels.findIndex((v, i) => i % 4 === 3 && v > 40) >> 2]; next.length;) {
    const p = next.pop();
    if (top[p] || pixels[p * 4 + 3] <= 40) continue;
    top[p] = 1;
    next.push(...[p % side ? p - 1 : p, (p + 1) % side ? p + 1 : p, p - side, p + side].filter(n => n >= 0 && n < side * side));
  }
  for (let p = 0; p < side * side; p++) {
    const part = pixels[p * 4] / 255;
    for (let c = 0; c < 3; c++) pixels[p * 4 + c] = Math.round(apart && !top[p] && p % side > side * 0.43 ? apart[c] : light[c] * part + dark[c] * (1 - part));
  }
  return pixels;
}
const rows = file => fs.readFileSync(file, 'utf8').split('\n').map(l => l.split('\t'));

if (step === 'list') {
  const [game, materials, level, recipes, out] = args, lines = [], none = [];
  const add = (kind, code, from) => { const file = [from].flat().map(f => `${game}/UI/Tex/${f}.bntx.zs`).find(f => fs.existsSync(f)); if (file) lines.push(`${file}\t${kind}/${code}`); else none.push(code); };
  for (const r of rows(materials)) if (r[0] === 'material') add('items', r[1], 'Icon/' + r[1]);
  if (recipes !== '-') for (const r of rows(recipes)) if (r[0] === 'dish') add('items', r[1], 'Icon/' + r[1]);
  // Those fought again have the picture of the first time
  const enemies = new Set(rows(level).flatMap(r => r[0] === 'enemy' ? [r[1]] : r[0] === 'family' ? r.slice(1).map(s => s.split(':')[2]) : []));
  for (const e of enemies) add('enemies', e, [`PictureBook/${e}_Icon`, `PictureBook/${e.replace(/_Underground$/, '')}_Icon`]);
  const layout = `${game}/UI/LayoutArchive`, common = fs.readdirSync(layout).find(f => /^Common\..*\.blarc\.zs$/.test(f));
  fs.writeFileSync(out + '.bntx', require('./game.js').sarc(fs.readFileSync(`${layout}/${common}`))['timg/__Combined.bntx']);
  for (const [effect, [texture]] of Object.entries(Effects)) lines.push(`${out}.bntx\tui/${effect}\t${texture}`);
  fs.writeFileSync(out, lines.join('\n') + '\n');
  console.log(lines.length, 'icons, without one:', none.join(' ') || 'none');
} else if (step === 'png') {
  const [from, to] = args, side = 128;
  const crc = b => { let c = ~0; for (const v of b) { c ^= v; for (let i = 0; i < 8; i++) c = (c >>> 1) ^ (c & 1 ? 0xEDB88320 : 0); } return ~c >>> 0; };
  const chunk = (name, data) => { const b = Buffer.alloc(12 + data.length); b.writeUInt32BE(data.length, 0); b.write(name, 4, 'latin1'); data.copy(b, 8); b.writeUInt32BE(crc(b.subarray(4, 8 + data.length)), 8 + data.length); return b; };
  let count = 0;
  for (const kind of fs.readdirSync(from)) {
    fs.mkdirSync(path.join(to, kind), { recursive: true });
    for (const f of fs.readdirSync(path.join(from, kind))) {
      const pixels = fs.readFileSync(path.join(from, kind, f)), raw = Buffer.alloc(side * (side * 4 + 1)), head = Buffer.alloc(13);
      if (kind === 'ui') paint(pixels, side, Effects[f.replace(/\.rgba$/, '')]);
      for (let y = 0; y < side; y++) pixels.copy(raw, y * (side * 4 + 1) + 1, y * side * 4, (y + 1) * side * 4);
      head.writeUInt32BE(side, 0); head.writeUInt32BE(side, 4); head[8] = 8; head[9] = 6;
      fs.writeFileSync(path.join(to, kind, f.replace(/\.rgba$/, '.png')), Buffer.concat([Buffer.from('89504e470d0a1a0a', 'hex'), chunk('IHDR', head), chunk('IDAT', zlib.deflateSync(raw, { level: 9 })), chunk('IEND', Buffer.alloc(0))]));
      count++;
    }
  }
  console.log(count, 'PNGs');
} else throw Error('list or png');
