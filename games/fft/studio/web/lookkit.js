// The TI look computed in the browser (STUDIO_PLAN P2 "The TI look", computed where it is
// shown): a view's kit (look.kit_bytes, GET /api/maps/N/kit/R.bin) holds every per-pixel
// input of a look, and render() repeats look.render / look.render_bank step for step, in
// the same order and the same float64 arithmetic, so a knob moves the picture at once and
// the picture is the PC's pixel for pixel (test_lookkit.py checks it under node).
// No DOM here: the page and the node test share this file.

export const GREYS = [255, 170, 85, 0];
export const TREATMENTS = ['off', 'contour', 'fill', 'dark', 'light', 'contrast'];   // look.TREATMENTS
export const VOL_BRIDGE = 2, VOL_THIN = 4;                                             // look.VOL_BRIDGE, VOL_THIN

// parse(buffer, inflate): inflate(Uint8Array) -> Uint8Array (zlib), sync or async
export async function parse(buf, inflate) {
  const dv = new DataView(buf);
  const magic = String.fromCharCode(...new Uint8Array(buf, 0, 4));
  if (magic !== 'T3LK') throw new Error('kit: bad magic ' + magic);
  const k = {version: dv.getUint16(4, true), W: dv.getUint16(6, true), H: dv.getUint16(8, true),
             top: dv.getUint16(10, true), rows: dv.getUint16(12, true)};
  const flags = dv.getUint8(14);
  k.hasBank = !!(flags & 1);
  k.outlineDefault = !!(flags & 4);
  k.rim = dv.getUint8(15);
  const pairs = dv.getUint32(16, true);
  k.q = [dv.getFloat64(20, true), dv.getFloat64(28, true), dv.getFloat64(36, true)];
  k.med = dv.getFloat64(44, true);
  const zlen = dv.getUint32(52, true);
  const nmat = k.version >= 2 ? dv.getUint16(56, true) : 0, start = k.version >= 2 ? 60 : 56;
  const nel = k.version >= 4 ? dv.getUint16(58, true) : 0;
  // after the stream, outside it: the thresholds without the underside (the look's
  // `thresholds` knob 1, look.kit_bytes 2026-12-22); absent from an older kit
  k.qtop = buf.byteLength >= start + zlen + 24
    ? [0, 8, 16].map(d => dv.getFloat64(start + zlen + d, true)) : null;
  // then the outer edge beside water (the `edge` knob 1, look.kit_bytes 2026-12-27): 1 a black line, 2 a white one
  const ze = start + zlen + 24, zn = buf.byteLength >= ze + 4 ? dv.getUint32(ze, true) : 0;
  k.shore = zn ? await inflate(new Uint8Array(buf, ze + 4, zn)) : new Uint8Array(k.W * k.H);
  // then a windmill's sails or gears, painted last (look._still): 1 white .. 4 black, 5 the line around them
  const zs = ze + 4 + zn, sn = zn && buf.byteLength >= zs + 4 ? dv.getUint32(zs, true) : 0;
  k.still = sn ? await inflate(new Uint8Array(buf, zs + 4, sn)) : null;
  const body = await inflate(new Uint8Array(buf, start, zlen));
  const b = body.buffer.slice(body.byteOffset, body.byteOffset + body.byteLength);
  const n = k.W * k.H;
  let o = 0;
  const lum = new Float64Array(b, o, pairs); o += 8 * pairs;
  const sat = new Float64Array(b, o, pairs); o += 8 * pairs;
  const mode = k.version >= 3 ? new Float64Array(b, o, pairs) : lum; if (k.version >= 3) o += 8 * pairs;
  const idx = flags & 2 ? new Uint32Array(b.slice(o, o + 4 * n)) : new Uint16Array(b.slice(o, o + 2 * n));
  o += (flags & 2 ? 4 : 2) * n;
  k.small = new Float64Array(n); k.sat = new Float64Array(n); k.mode = new Float64Array(n);
  for (let i = 0; i < n; i++) { k.small[i] = lum[idx[i]]; k.sat[i] = sat[idx[i]]; k.mode[i] = mode[idx[i]]; }
  const u8 = new Uint8Array(b);
  k.bits = u8.slice(o, o + n); o += n;
  k.pal = new Int8Array(b.slice(o, o + n)); o += n;
  k.rimd = u8.slice(o, o + n); o += n;
  k.extra = u8.slice(o, o + n); o += n;
  // the materials (look.materials): each pixel's mean and target, NaN where none
  k.matM = new Float64Array(n).fill(NaN); k.matT = new Float64Array(n).fill(NaN);
  let matIdx = null;
  if (nmat) {
    const M = new Float64Array(b.slice(o, o + 8 * nmat)); o += 8 * nmat;
    const T = new Float64Array(b.slice(o, o + 8 * nmat)); o += 8 * nmat;
    matIdx = u8.slice(o, o + n);
    for (let i = 0; i < n; i++) { const j = u8[o + i]; if (j) { k.matM[i] = M[j - 1]; k.matT[i] = T[j - 1]; } }
    o += n;
  }
  // the marks (1 wall facing left, 2 right, 4 seam, 8 an element's edge)
  k.marks = k.version >= 3 ? u8.slice(o, o + n) : new Uint8Array(n);
  if (k.version >= 3) o += n;
  // the wall elements (look.elements): kind (0 door P, 1 window F, 2 timber C), number,
  // each pixel's element and the element whose ring it is (0 none, else 1 + index)
  k.elkinds = u8.slice(o, o + nel); o += nel;
  const nums = new DataView(b, o, 2 * nel); o += 2 * nel;
  k.elnames = Array.from({length: nel}, (_, i) => 'PFC'[k.elkinds[i]] + nums.getUint16(2 * i, true));
  k.elem = k.version >= 4 ? u8.slice(o, o + n) : new Uint8Array(n); if (k.version >= 4) o += n;
  k.ring = k.version >= 4 ? u8.slice(o, o + n) : new Uint8Array(n); if (k.version >= 4) o += n;
  // the 3D breaks (look._breaks): bits 0-1 the right pair (1 silhouette, 2 fold), 2 the line
  // on the right pixel; 3-5 the same with the pixel below
  k.brk = k.version >= 5 ? u8.slice(o, o + n) : new Uint8Array(n); if (k.version >= 5) o += n;
  // the lighting by facing (look.relight_tables): each wall pixel's facing (0 none), then the
  // target's 101 percentiles and each facing's
  k.facing = k.version >= 6 ? u8.slice(o, o + n) : new Uint8Array(n); if (k.version >= 6) o += n;
  k.relight = k.version >= 6 ? new Float64Array(b.slice(o, o + 8 * 505)) : new Float64Array(505); if (k.version >= 6) o += 8 * 505;
  // the master-view lighting (look.master_tables): this view's left and right walls'
  // percentiles, then views 0-3's (-1: a side too small); the sides are marks 16 / 32
  k.master = k.version >= 7 ? new Float64Array(b.slice(o, o + 8 * 1010)) : new Float64Array(1010).fill(-1);
  if (k.version >= 7) o += 8 * 1010;
  // each material's mean in this view (the unify knob, look.kit matV) and each pixel's ground
  // kind (look._grain: 1 natural ground, the blocks knob; 2 a tree, the trees knob)
  k.matV = new Float64Array(n).fill(NaN);
  k.grain = new Uint8Array(n);
  if (k.version >= 8) {
    const V = new Float64Array(b.slice(o, o + 8 * nmat)); o += 8 * nmat;
    if (matIdx) for (let i = 0; i < n; i++) if (matIdx[i]) k.matV[i] = V[matIdx[i] - 1];
    k.grain = u8.slice(o, o + n); o += n;
  }
  return k;
}

// numpy.percentile, method 'linear' (numpy 2: virtual index (n-1)*q, _lerp)
export function percentile(sorted, pct) {
  const n = sorted.length, vi = (n - 1) * (pct / 100);
  if (vi >= n - 1) return sorted[n - 1];
  const i = Math.floor(vi), a = sorted[i], b = sorted[i + 1], t = vi - i, d = b - a;
  return t >= 0.5 ? b - d * (1 - t) : a + d * t;
}

// look.relit: v through the table xp -> fp (101 values each at off), linearly between the
// last entry at or below v and the next, clamped outside
export function relit(v, t, xo, fo) {
  if (v <= t[xo]) return t[fo];
  if (v >= t[xo + 100]) return t[fo + 100];
  let lo = 0, hi = 100;                        // t[xo+lo] <= v < t[xo+hi]
  while (hi - lo > 1) { const mid = (lo + hi) >> 1; if (t[xo + mid] <= v) lo = mid; else hi = mid; }
  const a = t[xo + lo], b = t[xo + lo + 1], r = (v - a) / (b - a);
  return t[fo + lo] + r * (t[fo + lo + 1] - t[fo + lo]);
}

const quant = (s, q0, q1, q2) => s > q2 ? 0 : s > q1 ? 1 : s > q0 ? 2 : 3;

// look: {style, contrast, brightness, shadow, colour, matter, crisp, light, seams, features, elements, offsets, rim,
// outline, percentiles}; the
// window's greys 0..3 (rows x W), or null when the kit cannot compute it (other percentiles)
export function render(k, look) {
  const W = k.W, top = k.top, rows = k.rows;
  const p = {contrast: 0.65, brightness: 0, shadow: 0, colour: 0, matter: 0, crisp: 0, light: 0, relight: 0.5, relight_view: -1, under: 3, thresholds: 0, unify: 0, blocks: 0, trees: 0, edge: 0, seams: 3, features: 0, elements: {}, volumes: 2, fold: 3, style: 'c2', offsets: {}, rim: null, outline: null, ...look};
  const vo = (look.views || {})[String(k.rot)];   // this view's own lighting (look.render, user 2026-12-11)
  if (vo) Object.assign(p, {relight: vo.relight, relight_view: vo.relight_view});
  if (p.percentiles && String(p.percentiles.map(Number)) !== '25,55,82') return null;
  const rim = p.rim === null || p.rim === undefined ? k.rim : p.rim;
  const outline = p.outline === null || p.outline === undefined ? k.outlineDefault : !!p.outline;
  const out = new Uint8Array(rows * W);
  const offs = Object.entries(p.offsets || {}).map(([a, s]) => [Number(a), Number(s)]).filter(x => x[1]);
  if (p.style === 'bank') {
    if (!k.hasBank) return null;
    for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++) {
      const i = (top + y) * W + x;
      let g = k.extra[i] & 3;
      if (k.bits[i] & 16) for (const [pl, s] of offs) if (k.pal[i] === pl) g = Math.min(3, Math.max(0, g + s));
      if (outline && k.bits[i] & 32) g = 0;
      const rb = k.rimd[i] >> 4;
      if (rim && rb > 0 && rb <= rim) g = 3;
      out[y * W + x] = g;
    }
    return out;
  }
  if (Number(p.thresholds) && !k.qtop) return null;   // an older kit: the PC draws it
  const [q0, q1, q2] = Number(p.thresholds) ? k.qtop : k.q, n = W * k.H;
  const c = Number(p.contrast), br = Number(p.brightness), col = Number(p.colour), sh = Number(p.shadow), mt = Number(p.matter);
  const cr = Number(p.crisp), li = Number(p.light), seams = Number(p.seams);   // 1 everywhere, 2 on the water, 3 and half the others
  // each element's treatment (look.treatments): its own, else its kind's, else the features knob's
  const own = p.elements || {};
  const treat = Uint8Array.from([0, ...k.elnames.map(nm => nm in own ? TREATMENTS.indexOf(own[nm])
    : nm[0] in own ? TREATMENTS.indexOf(own[nm[0]]) : Number(p.features))]);
  const anyt = treat.some(t => t);
  const bshift = (br * (q2 - q0)) / 4;
  const st = [q1 + (q0 - q1) * c - bshift, q1 + (q1 - q1) * c - bshift, q1 + (q2 - q1) * c - bshift];
  // the luminance the greys are cut from: the colour knob folds the saturation in
  let small = k.small;
  // towards each pixel's commonest source sample (the texture's flat areas)
  if (cr) {
    small = new Float64Array(n);
    for (let i = 0; i < n; i++) small[i] = k.small[i] + cr * (k.mode[i] - k.small[i]);
  }
  // each material's mean in this view moved towards its four views' (look.render unify)
  const un = Number(p.unify);
  if (un) {
    small = new Float64Array(small);
    for (let i = 0; i < n; i++) {
      const M = k.matM[i];
      if (M === M) small[i] = small[i] + un * (M - k.matV[i]);
    }
  }
  // the materials pulled apart: each one's grain calmed, its mean moved to its target
  if (mt) {
    small = new Float64Array(small);
    for (let i = 0; i < n; i++) {
      const M = k.matM[i];
      if (M === M) small[i] = M + (1 - mt / 2) * (small[i] - M) + mt * (k.matT[i] - M);
    }
  }
  // a tree's materials each one grey: their target (look.render trees)
  if (Number(p.trees)) {
    small = new Float64Array(small);
    for (let i = 0; i < n; i++) if (k.grain[i] === 2 && k.matT[i] === k.matT[i]) small[i] = k.matT[i];
  }
  // a light from one side: + lights the walls facing left, darkens those facing right
  if (li) {
    if (small === k.small) small = new Float64Array(k.small);
    for (let i = 0; i < n; i++) {
      const sd = k.marks[i] & 1 ? -1 : k.marks[i] & 2 ? 1 : 0;
      if (sd) small[i] = small[i] - ((li * sd) * (q2 - q0)) / 4;
    }
  }
  if (col) {
    const from = small;
    small = new Float64Array(n);
    for (let i = 0; i < n; i++) small[i] = from[i] - ((col * (k.sat[i] - k.med)) * (q2 - q0)) / 2;
  }
  // each wall facing moved towards the lit facings' luminance (look.relight_tables)
  const rl = Number(p.relight), rv = Number(p.relight_view);
  if (rl && rv >= 0) {
    // every view's left and right walls lit as the master view's (look.master_tables)
    if (small === k.small) small = new Float64Array(k.small);
    for (let s = 0; s < 2; s++) {
      const xo = 101 * s, fo = 101 * (2 * (1 + rv) + s), bit = s ? 32 : 16;
      if (k.master[xo] < 0 || k.master[fo] < 0) continue;
      for (let i = 0; i < n; i++)
        if (k.marks[i] & bit) { const v = small[i]; small[i] = v + rl * (relit(v, k.master, xo, fo) - v); }
    }
  } else if (rl) {
    if (small === k.small) small = new Float64Array(k.small);
    for (let i = 0; i < n; i++) {
      const f = k.facing[i];
      if (f) { const v = small[i]; small[i] = v + rl * (relit(v, k.relight, 101 * f, 0) - v); }
    }
  }
  // natural ground in blocks (look.blocks_blur): each region's mean over a (2r+1)^2 square
  const bl = Number(p.blocks), region = bl ? blockRegions(k) : null;
  if (bl) small = blocksBlur(k, small, region, bl);
  // the walls' own black threshold (the shadow knob), from all the canvas's walls
  let shade = null;
  if (sh) {
    let cnt = 0, nw = 0;
    for (let i = 0; i < n; i++) if (k.bits[i] & 2) { nw++; if (small[i] <= st[0]) cnt++; }
    if (nw) {
      const wv = new Float64Array(nw);
      for (let i = 0, j = 0; i < n; i++) if (k.bits[i] & 2) wv[j++] = small[i];
      wv.sort();
      const share = (cnt / nw) * 100;
      const v = percentile(wv, Math.min(100, Math.max(0, share - 15 * sh)));
      shade = [Math.min(v, st[1] - 1e-6), st[1], st[2]];
    }
  }
  const ledges = p.style === 'c2' || p.style === 'c2-light', lt = p.style === 'c2-light' ? 1 : 2, under = Number(p.under);
  const cut = i => shade && k.bits[i] & 2 ? quant(small[i], shade[0], shade[1], shade[2]) : quant(small[i], st[0], st[1], st[2]);
  const voted = bl ? blocksMajority(k, cut, region) : null;   // look.blocks_majority on the cut greys
  for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++) {
    const i = (top + y) * W + x, bits = k.bits[i];
    let g = voted && region[i] ? voted[i] : cut(i);
    if (bits & 1) g = 0;
    if (bits & 4) g = quant(k.small[i], q0, q1, q2);
    if (!(bits & 1)) for (const [pl, s] of offs) if (k.pal[i] === pl) g = Math.min(3, Math.max(0, g + s));
    const mk = k.marks[i];
    if (seams && mk & 4 && (seams === 1 || bits & 4 || (seams === 3 && !((top + y + x) & 1)))
        && !(bl && k.grain[i] === 1 && !(bits & 4))) g = Math.min(g + 1, 3);   // a seam: one grey darker, none on blocks
    if (anyt && k.elem[i]) {                           // a wall element: fill, or contour (its edge black)
      const t = treat[k.elem[i]], kd = k.elkinds[k.elem[i] - 1];
      if (t === 2) g = kd === 0 ? 3 : kd === 1 ? 2 : g <= 1 ? 3 : g;
      if (t === 1 && mk & 8) g = 3;
      if (t === 3) g = Math.min(g + 1, 3);             // one grey darker
      if (t === 4) g = Math.max(g - 1, 0);             // one grey lighter
      if (t === 5) g = g <= 1 ? 0 : 3;                 // contrast: to white or black
    } else if (anyt && k.ring[i]) {                    // its ring white: contour, a filled window's frame
      const t = treat[k.ring[i]], kd = k.elkinds[k.ring[i] - 1];
      if (t === 1 || (t === 2 && kd === 1)) g = 0;
    }
    if (bits & 128) g = under;                       // the underside one grey, black by default
    if (ledges && bits & 8) g = g >= lt ? 0 : 3;
    if (outline && bits & 32) g = 0;                 // the decor's white silhouette
    const rd = k.rimd[i] & 15;
    if (rim && rd > 0 && rd <= rim) g = 3;
    out[y * W + x] = g;
  }
  if (Number(p.volumes)) volumes(k, out, Number(p.volumes), ledges, Number(p.fold));
  if (Number(p.edge) && ledges) for (let j = 0, i = top * W; j < rows * W; j++, i++)   // the outer edge's line beside water too
    if (k.shore[i] && !(outline && k.bits[i] & 32)) out[j] = k.shore[i] === 2 && under >= lt ? 0 : 3;
  if (k.still) for (let j = 0, i = top * W; j < rows * W; j++, i++) {
    const s = k.still[i];
    if (s) out[j] = s === 5 ? (out[j] < 2 ? 3 : 0) : s - 1;
  }
  return out;
}

// the blocks knob's two regions (look.block_masks): natural ground's tops 1, its sides 2
function blockRegions(k) {
  const n = k.W * k.H, r = new Uint8Array(n);
  for (let i = 0; i < n; i++)
    if (k.grain[i] === 1 && !(k.bits[i] & (1 | 4 | 128))) r[i] = k.bits[i] & 2 ? 2 : 1;
  return r;
}

// look.blocks_blur: each region pixel's luminance the mean of its region's pixels over the
// (2r+1)^2 square, summed dy then dx as numpy does
function blocksBlur(k, small, region, r) {
  const W = k.W, H = k.H, out = new Float64Array(small);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, reg = region[i];
    if (!reg) continue;
    let s = 0, c = 0;
    for (let dy = -r; dy <= r; dy++) {
      const yy = y + dy;
      if (yy < 0 || yy >= H) continue;
      for (let dx = -r; dx <= r; dx++) {
        const xx = x + dx, j = yy * W + xx;
        if (xx < 0 || xx >= W || region[j] !== reg) continue;
        s += small[j]; c++;
      }
    }
    out[i] = s / c;
  }
  return out;
}

// look.blocks_majority: a region pixel whose grey fewer of its 8 neighbours in the region share
// than the most shared one, held by five or more, takes that grey (the darkest on a tie); read
// from the cut greys before the vote (cut(i)), the whole canvas
function blocksMajority(k, cut, region) {
  const W = k.W, H = k.H, n = W * H, g = new Int8Array(n).fill(-1), out = new Int8Array(n).fill(-1);
  for (let i = 0; i < n; i++) if (region[i]) g[i] = cut(i);
  for (let y = 0; y < H; y++) for (let x = 0; x < W; x++) {
    const i = y * W + x, reg = region[i];
    if (!reg) continue;
    const cnt = [0, 0, 0, 0];
    for (let dy = -1; dy <= 1; dy++) for (let dx = -1; dx <= 1; dx++) {
      if (!dy && !dx) continue;
      const yy = y + dy, xx = x + dx;
      if (yy < 0 || yy >= H || xx < 0 || xx >= W) continue;
      const j = yy * W + xx;
      if (region[j] === reg) cnt[g[j]]++;
    }
    let best = cnt[3], maj = 3;
    for (let c = 2; c >= 0; c--) if (cnt[c] > best) { best = cnt[c]; maj = c; }
    out[i] = best >= 5 && cnt[g[i]] < best ? maj : g[i];
  }
  return out;
}

// the volumes knob (look._volumes) on the window's greys, in place: where two neighbours break
// in 3D but took one grey, the farther one becomes a line (black on light, white on dark);
// a fold's line (no silhouette asked for the pixel) moves `fold` greys only
function volumes(k, out, level, ledges, fold) {
  const W = k.W, rows = k.rows, top = k.top, n = rows * W;
  const cand = new Uint8Array(n), sil = new Uint8Array(n);
  let hit = new Uint8Array(n);
  const led = j => ledges && (k.bits[top * W + j] & 8);
  for (const [sh, dx, dy] of [[0, 1, 0], [3, 0, 1]])
    for (let y = 0; y < rows - dy; y++) for (let x = 0; x < W - dx; x++) {
      const a = y * W + x, c = a + dy * W + dx, bits = k.brk[top * W + a] >> sh;
      if (!(bits & 1) && !((bits & 2) && level >= 2)) continue;
      const t = bits & 4 ? c : a;
      cand[t] = 1;
      if (bits & 1) sil[t] = 1;
      if (out[a] === out[c] && !led(a) && !led(c)) hit[t] = 1;
    }
  // none inside a piece thin against the background (a spire's ornament)
  const bg = (x, y) => x >= 0 && x < W && (k.bits[(top + y) * W + x] & 1);
  for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++) {
    let l = 0, r = 0;
    for (let d = 1; d <= VOL_THIN; d++) { l = l || bg(x - d, y); r = r || bg(x + d, y); }
    if (l && r) cand[y * W + x] = hit[y * W + x] = 0;
  }
  const around = (m, x, y) => {
    let s = 0;
    for (let v = -1; v <= 1; v++) for (let u = -1; u <= 1; u++)
      if ((u || v) && x + u >= 0 && x + u < W && y + v >= 0 && y + v < rows) s += m[(y + v) * W + x + u];
    return s;
  };
  for (let it = 0; it < VOL_BRIDGE; it++) {
    const next = hit.slice();
    for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++)
      if (cand[y * W + x] && !hit[y * W + x] && around(hit, x, y)) next[y * W + x] = 1;
    hit = next;
  }
  const keep = hit.slice();
  for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++) if (hit[y * W + x] && !around(hit, x, y)) keep[y * W + x] = 0;
  for (let j = 0; j < n; j++) if (keep[j]) {
    const step = sil[j] ? 3 : fold;
    out[j] = out[j] >= 2 ? Math.max(out[j] - step, 0) : Math.min(out[j] + step, 3);
  }
}

// the greys with the preview units over them, as RGBA for an ImageData
export function rgba(k, greys) {
  const W = k.W, rows = k.rows, px = new Uint8ClampedArray(rows * W * 4);
  for (let y = 0; y < rows; y++) for (let x = 0; x < W; x++) {
    const j = y * W + x, u = k.extra[(k.top + y) * W + x] >> 4;
    const v = GREYS[u ? u - 1 : greys[j]];
    px[4 * j] = px[4 * j + 1] = px[4 * j + 2] = v; px[4 * j + 3] = 255;
  }
  return px;
}

// frame t (the TI's 30 fps) of the battle's water over a view's final greys (window rows,
// every 8 frames, rapid 4, static none) in white over a flat surface (light 1, dark 2, or the
// look's texture); falls also pours WATERFALL.md's ropes on the falling faces (kit bit 64)
const WOB = [0, 0, 0, 1, 1, 1, 1, 1, 0, 0, 0, -1, -1, -1, -1, -1];
const SCALES = [8392243, 409730, 14731009, 15212289, 2051076, 131296, 14891008, 532580, 7347724, 15736449, 12599796, 917536];   // look.SCALES: Lenalia's tile, 12 rows x 24 columns
const md = (a, n) => ((a % n) + n) % n;
export function water(k, greys, t, mode, tone) {
  const out = Uint8Array.from(greys);
  if (!['still', 'rapid', 'static', 'falls', 'plain'].includes(mode)) return out;
  const W = k.W, rows = k.rows, ph = mode === 'static' ? 0 : (t >> (mode === 'rapid' ? 2 : 3)) & 3;
  const at = (x, y) => (k.top + y) * W + x;
  const fall = (x, y) => mode === 'falls' && (k.bits[at(x, y)] & 64) && !(k.extra[at(x, y)] >> 4);
  const wet = (x, y) => (k.bits[at(x, y)] & 4) && !(k.extra[at(x, y)] >> 4) && !fall(x, y);
  for (let y = 0; y < rows; y++) {
    const cy = k.top + y;
    const flat = {light: 1, dark: 2}[tone], sc = {'scales-light': [0, 1], 'scales-dark': [1, 2]}[tone];
    if (flat !== undefined) for (let x = 0; x < W; x++) if (wet(x, y)) out[y * W + x] = flat;   // one flat grey
    if (sc) for (let x = 0; x < W; x++) if (wet(x, y)) out[y * W + x] = sc[(SCALES[cy % 12] >> (x % 24)) & 1];   // the scales
    if (mode !== 'plain' && !(cy & 1)) for (let x = 0; x + 1 < W; x += 2) {   // plain: the glints off, the surface alone
      if ((((x >> 1) + 3 * (cy >> 1)) & 7) !== ph || !wet(x, y) || !wet(x + 1, y)) continue;
      out[y * W + x] = out[y * W + x + 1] = 0;
    }
    if (mode === 'falls') for (let x = 0; x < W; x++) if (fall(x, y)) {
      const i = cy - (t >> 1) + 5 * (x >> 3), u = md(x + WOB[md(i, 16)], 8);
      out[y * W + x] = u < 2 + (md(i, 14) < 6) ? 0 : 1;
    }
  }
  return out;
}
