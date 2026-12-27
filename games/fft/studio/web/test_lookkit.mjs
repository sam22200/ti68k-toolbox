// games/fft/studio/test_lookkit.py's browser side under node: web/lookkit.js on every case of
// a manifest (the format tools/ti3ds/test/lookkit_test.c reads), compared with the PC's picture.
import {readFileSync} from 'node:fs';
import {inflateSync} from 'node:zlib';
import {parse, render, rgba, water, GREYS, TREATMENTS} from './lookkit.js';

const MODES = ['none', 'still', 'rapid', 'static', 'falls', 'plain'];

const STYLES = ['c2', 'c2-light', 'flat', 'bank'];
let kit = null, exp = null, li = 0, looks = 0, bad = 0, kp = '';
for (const line of readFileSync(process.argv[2], 'utf8').split('\n')) {
  const f = line.trim().split(/\s+/);
  if (f[0] === 'K') {
    kp = f[1];
    const b = readFileSync(f[1]);
    kit = await parse(b.buffer.slice(b.byteOffset, b.byteOffset + b.byteLength), u => new Uint8Array(inflateSync(u)));
    kit.rot = Number(f[4]);                         // the view it draws: a look's per-view lighting
    exp = readFileSync(f[2]); li = 0;
  } else if (f[0] === 'W') {                       // the water over the first look's picture
    const size = kit.W * kit.rows, w = readFileSync(f[4]), base = new Uint8Array(size);
    for (let i = 0; i < size; i++) base[i] = GREYS.indexOf(exp[i]);
    const out = water(kit, base, Number(f[3]), MODES[Number(f[1])], ['texture', 'light', 'dark', 'scales-light', 'scales-dark'][Number(f[2])]);
    let diff = 0;
    for (let i = 0; i < size; i++) if (GREYS[out[i]] !== w[i]) diff++;
    looks++;
    if (diff) { bad++; console.log(`JS ${kp} water ${f[1]}/${f[2]}/${f[3]}: ${diff} px differ`); }
  } else if (f[0] === 'L') {
    const n = Number(f[13]), offsets = {};
    for (let j = 0; j < n; j++) offsets[f[14 + 2 * j]] = Number(f[15 + 2 * j]);
    const ne = Number(f[14 + 2 * n]), elements = {};
    for (let j = 0; j < ne; j++) elements[f[15 + 2 * n + 2 * j]] = TREATMENTS[Number(f[16 + 2 * n + 2 * j])];
    const look = {style: STYLES[Number(f[1])], contrast: Number(f[2]), brightness: Number(f[3]), shadow: Number(f[4]),
                  colour: Number(f[5]), rim: Number(f[6]) < 0 ? null : Number(f[6]),
                  outline: Number(f[7]) < 0 ? null : Number(f[7]), matter: Number(f[8]), crisp: Number(f[9]), light: Number(f[10]),
                  seams: Number(f[11]), features: Number(f[12]), elements, offsets, volumes: Number(f[15 + 2 * n + 2 * ne]),
                  fold: Number(f[16 + 2 * n + 2 * ne]), relight: Number(f[17 + 2 * n + 2 * ne]),
                  relight_view: Number(f[18 + 2 * n + 2 * ne]), views: {}};
    const nv = Number(f[19 + 2 * n + 2 * ne]);
    for (let j = 0; j < nv; j++) {
      const b = 20 + 2 * n + 2 * ne + 3 * j;
      look.views[f[b]] = {relight: Number(f[b + 1]), relight_view: Number(f[b + 2])};
    }
    look.under = Number(f[20 + 2 * n + 2 * ne + 3 * nv]);
    look.thresholds = Number(f[21 + 2 * n + 2 * ne + 3 * nv]);
    look.unify = Number(f[22 + 2 * n + 2 * ne + 3 * nv]);
    look.blocks = Number(f[23 + 2 * n + 2 * ne + 3 * nv]);
    look.trees = Number(f[24 + 2 * n + 2 * ne + 3 * nv]);
    look.edge = Number(f[25 + 2 * n + 2 * ne + 3 * nv]);
    const g = render(kit, look), px = g && rgba(kit, g), size = kit.W * kit.rows;
    let diff = g ? 0 : -1;
    if (g) for (let i = 0; i < size; i++) if (px[4 * i] !== exp[li * size + i]) diff++;
    looks++;
    if (diff) { bad++; console.log(`JS ${kp} look ${li}: ${diff} px differ`); }
    li++;
  }
}
console.log(`lookkit JS: ${looks} looks, ${bad} differ`);
process.exit(bad ? 1 : 0);
