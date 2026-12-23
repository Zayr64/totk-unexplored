// Readers of the game's files (BYML, SARC, MSBT) and what the generators share. The files come from the user's own game,
// decompressed, in a folder laid out like the romfs.
const fs = require('fs'), path = require('path');

function byml(d) {
  const magic = d.length < 16 ? '' : d.toString('latin1', 0, 2), little = magic === 'YB'; // the table of flags is big endian
  if (!little && magic !== 'BY') throw Error('not a BYML');
  const u = o => little ? d.readUInt32LE(o) : d.readUInt32BE(o), u24 = o => little ? d.readUIntLE(o, 3) : d.readUIntBE(o, 3);
  const u64 = o => little ? d.readBigUInt64LE(o) : d.readBigUInt64BE(o);
  const table = o => {
    if (!o) return [];
    const list = [];
    for (let i = 0, n = u24(o + 1); i < n; i++) { const s = o + u(o + 4 + i * 4); list.push(d.toString('utf8', s, d.indexOf(0, s))); }
    return list;
  };
  const keys = table(u(4)), strings = table(u(8));
  const value = (t, p) => {
    const raw = u(p);
    switch (t) {
      case 0xA0: return strings[raw];
      case 0xD0: return !!raw;
      case 0xD1: return raw | 0;
      case 0xD2: return little ? d.readFloatLE(p) : d.readFloatBE(p);
      case 0xD3: return raw;
      case 0xD4: return BigInt.asIntN(64, u64(raw));
      case 0xD5: return u64(raw);
      case 0xD6: return little ? d.readDoubleLE(raw) : d.readDoubleBE(raw);
      case 0xFF: return null;
      default: return node(raw);
    }
  };
  const node = o => {
    const t = d[o], n = u24(o + 1);
    if (t === 0xC0) { const v = o + 4 + ((n + 3) & ~3), r = []; for (let i = 0; i < n; i++) r.push(value(d[o + 4 + i], v + i * 4)); return r; }
    if (t === 0xC1) { const r = {}; for (let i = 0; i < n; i++) { const p = o + 4 + i * 8; r[keys[u24(p)]] = value(d[p + 3], p + 4); } return r; }
    if (t === 0x20 || t === 0x21) { // a map by hash: its keys in hexadecimal
      const e = t === 0x20 ? 8 : 12, types = o + 4 + n * e, r = {};
      for (let i = 0; i < n; i++) { const p = o + 4 + i * e; r[(t === 0x20 ? u(p + 4) : u64(p + 4)).toString(16)] = value(d[types + i], p); }
      return r;
    }
    throw Error('BYML node ' + t.toString(16));
  };
  return u(12) ? node(u(12)) : null;
}

function sarc(b) {
  const count = b.readUInt16LE(0x1A), data = b.readUInt32LE(0xC), names = 0x20 + count * 16 + 8, files = {};
  for (let i = 0; i < count; i++) {
    const p = 0x20 + i * 16, name = names + (b.readUInt32LE(p + 4) & 0xFFFF) * 4;
    files[b.toString('utf8', name, b.indexOf(0, name))] = b.subarray(data + b.readUInt32LE(p + 8), data + b.readUInt32LE(p + 12));
  }
  return files;
}

// { label: text } of a message file, without the control tags
function msbt(d) {
  if (d.toString('latin1', 0, 8) !== 'MsgStdBn') throw Error('not an MSBT');
  const labels = {}, texts = [];
  for (let i = 0, o = 0x20, n = d.readUInt16LE(0xE); i < n; i++) {
    const magic = d.toString('latin1', o, o + 4), size = d.readUInt32LE(o + 4), body = o + 16;
    if (magic === 'LBL1') {
      for (let g = 0, groups = d.readUInt32LE(body); g < groups; g++) {
        let p = body + d.readUInt32LE(body + 8 + g * 8);
        for (let c = d.readUInt32LE(body + 4 + g * 8); c > 0; c--) { const l = d[p]; labels[d.toString('utf8', p + 1, p + 1 + l)] = d.readUInt32LE(p + 1 + l); p += 5 + l; }
      }
    } else if (magic === 'TXT2') {
      const count = d.readUInt32LE(body);
      for (let t = 0; t < count; t++) {
        let p = body + d.readUInt32LE(body + 4 + t * 4), text = '';
        const end = t + 1 < count ? body + d.readUInt32LE(body + 8 + t * 4) : body + size;
        while (p + 1 < end) {
          const c = d.readUInt16LE(p);
          if (!c) break;
          if (c === 0x0E) p += 8 + d.readUInt16LE(p + 6);
          else if (c === 0x0F) p += 6;
          else { text += String.fromCharCode(c); p += 2; }
        }
        texts.push(text);
      }
    }
    o = (body + size + 15) & ~15;
  }
  return Object.fromEntries(Object.entries(labels).map(([l, i]) => [l, texts[i] ?? '']));
}

// The hash of a flag's name (MurmurHash3, 32 bits, seed 0)
function hash(name) {
  const b = Buffer.from(name), n = b.length >> 2, rol = (x, r) => (x << r) | (x >>> (32 - r)), mix = k => Math.imul(rol(Math.imul(k, 0xcc9e2d51), 15), 0x1b873593);
  let h = 0, k = 0;
  for (let i = 0; i < n; i++) h = (Math.imul(rol(h ^ mix(b.readUInt32LE(i * 4)), 13), 5) + 0xe6546b64) | 0;
  for (let i = b.length - 1; i >= n * 4; i--) k = (k << 8) | b[i];
  if (b.length & 3) h ^= mix(k);
  h ^= b.length;
  h = Math.imul(h ^ (h >>> 16), 0x85ebca6b);
  h = Math.imul(h ^ (h >>> 13), 0xc2b2ae35);
  return (h ^ (h >>> 16)) >>> 0;
}

class Game {
  constructor(folder) { this.folder = folder; this.texts = {}; }
  read(name) { return fs.readFileSync(path.join(this.folder, name)); }
  // The files under `folder` whose path matches, sorted
  list(folder, re) {
    const out = [], walk = f => { for (const e of fs.readdirSync(path.join(this.folder, f), { withFileTypes: true })) { const p = f + '/' + e.name; if (e.isDirectory()) walk(p); else if (re.test(p)) out.push(p); } };
    walk(folder);
    return out.sort();
  }
  one(folder, re) { const found = this.list(folder, re); if (found.length !== 1) throw Error(`${found.length} files for ${folder} ${re}`); return this.read(found[0]); }
  message(name) { this.mals ??= sarc(this.one('Mals', /USen/)); return this.texts[name] ??= this.mals[name + '.msbt'] ? msbt(this.mals[name + '.msbt']) : {}; }
  get flags() { return this.data ??= byml(this.one('GameData', /GameDataList\.Product.*\.byml/)).Data; }
  get places() { return this.names ??= { ...this.message('LocationMsg/Location'), ...this.message('LocationMsg/Dungeon') }; }
}

const base = p => p ? p.replace(/^.*\//, '').replace(/\..*$/, '') : '';
const layerOf = (field, height) => field === 'MinusField' ? 0 : height >= 750 ? 2 : 1; // Data::Layer
const line = text => text.replace(/\s+/g, ' ').trim();

// Writes a data file: its first line, one line per entry, and how many lines there are before the last one
function write(file, header, lines) {
  for (const l of lines) if (/[\r\n]/.test(l)) throw Error('a line with a break: ' + l);
  fs.writeFileSync(file, [header, ...lines, `END ${lines.length + 1}`].join('\n') + '\n');
}

module.exports = { Game, byml, sarc, msbt, hash, base, layerOf, line, write };
