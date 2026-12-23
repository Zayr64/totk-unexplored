// The regions of the Skyview Towers for the app, from the picture that regions.cpp makes.
//
//   node gen_regions.js <regions.pgm> <romfs/map_data.json> <out: regions.txt>
//
// regions.txt, its fields separated by tabs, everything in pixels of a grid that covers the map, from its north west corner:
//   grid    width, height
//   region  name                          in the order of their numbers, from 1
//   row     region,length,region,length...  one for each row of the grid, "=" for one like that before it
const fs = require('fs');
const [pgm, data, out] = process.argv.slice(2);
const file = fs.readFileSync(pgm), head = file.subarray(0, 40).toString('latin1').match(/^P5\n(\d+) (\d+)\n255\n/);
const W = +head[1], H = +head[2], grid = file.subarray(head[0].length);
const at = (x, y) => (x < 0 || y < 0 || x >= W || y >= H ? 0 : grid[y * W + x]);
const px = p => [Math.floor((p.x + 6000) / 12000 * W), Math.floor((p.z + 5000) / 10000 * H)];

// A region has the name of its tower, the only one inside it
const names = [];
for (const place of JSON.parse(fs.readFileSync(data, 'utf8')).locations) {
  const name = place.display_name.match(/^(.*) Skyview Tower$/);
  if (!name) continue;
  const region = at(...px(place.position));
  if (!region || names[region]) throw new Error('a tower outside the regions, or two in one: ' + place.display_name);
  names[region] = name[1];
}
const count = names.length - 1;
for (let i = 1; i <= count; i++) if (!names[i]) throw new Error('region without a tower: ' + i);
if (grid.reduce((a, b) => Math.max(a, b)) !== count) throw new Error('more regions than towers');

const rows = [];
let before = '';
for (let y = 0; y < H; y++) {
  const runs = [];
  for (let x = 0; x < W; ) { const start = x, region = at(x, y); while (x < W && at(x, y) === region) x++; runs.push(region, x - start); }
  const row = runs.join();
  rows.push(row === before ? '=' : row);
  before = row;
}
const lines = ['# TOTK_COMPANION_REGIONS 1', `grid\t${W}\t${H}`, ...names.slice(1).map(n => 'region\t' + n), ...rows.map(r => 'row\t' + r)];
fs.writeFileSync(out, lines.join('\n') + `\nEND ${lines.length}\n`);
console.log(`${count} regions, ${fs.statSync(out).size} bytes`);
