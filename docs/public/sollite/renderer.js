// SolLite Minimal Elegant + SolPoly Jumbo Canvas 2D Renderer
// - Minimal Elegant tabletop: Pastel Tan archival surface with fine linen grain & soft sunlit gobo
// - SolPoly Jumbo cards (100% authentic port of LowPolyDeckGenerator::Jumbo):
//     * High-contrast porcelain plate (#fcfcfa) with oversized side-by-side top strip
//     * Chamfered geometric rank glyphs + crisp vector suit silhouettes via Path2D
//     * Bold centered suit emblem on A-10; 3D flat-shaded low-poly royal busts on J/Q/K
// - Ornate crimson & antique-gold diamond lattice card back (classic_atelier)

// Authentic SolEngine Classic Suit SVG paths (unit [-1, +1] coordinate space)
const SUIT_SVG_PATHS = [
  'M-0.4948,0.7103C-0.7284,0.6649 -0.8028,0.4301 -0.8010,0.2917C-0.7944,-0.1364 -0.3875,-0.4514 0.0000,-0.9993C0.3875,-0.4514 0.7940,-0.1364 0.8006,0.2917C0.8028,0.4301 0.7281,0.6649 0.4944,0.7103C0.4827,0.7118 0.4706,0.7121 0.4582,0.7121C0.2772,0.7121 0.1278,0.5631 0.1278,0.3818L0.1282,0.3664C0.1285,0.3433 0.1176,0.3313 0.1055,0.3313C0.0916,0.3316 0.0758,0.3488 0.0758,0.3858C0.0875,0.6012 0.1472,0.8110 0.2512,1.0000L-0.2516,1.0000C-0.1476,0.8110 -0.0875,0.6012 -0.0762,0.3858C-0.0762,0.3488 -0.0916,0.3316 -0.1058,0.3313C-0.1179,0.3313 -0.1285,0.3433 -0.1285,0.3664L-0.1282,0.3818C-0.1282,0.5631 -0.2772,0.7121 -0.4585,0.7121C-0.4706,0.7121 -0.4827,0.7118 -0.4948,0.7103Z',
  'M-0.8851,-0.4837C-0.8855,-0.6603 -0.8076,-0.8292 -0.6685,-0.9195C-0.6080,-0.9592 -0.5356,-0.9836 -0.4529,-0.9873L-0.4526,-0.9873C-0.1649,-1.0000 -0.0473,-0.7823 0.0000,-0.6035C0.0473,-0.7823 0.1649,-1.0000 0.4526,-0.9873L0.4529,-0.9873C0.5356,-0.9836 0.6077,-0.9592 0.6685,-0.9195C0.8076,-0.8292 0.8855,-0.6603 0.8851,-0.4837C0.8851,-0.4699 0.8848,-0.4560 0.8837,-0.4422C0.8829,-0.4273 0.8811,-0.4120 0.8789,-0.3967C0.8502,-0.1739 0.6991,0.0799 0.5130,0.3151C0.3900,0.4691 0.2796,0.6141 0.1937,0.7306C0.0739,0.8933 0.0004,1.0000 0.0004,1.0000L0.0000,0.9996L-0.0004,1.0000C-0.0004,1.0000 -0.0739,0.8933 -0.1937,0.7306C-0.2796,0.6141 -0.3900,0.4691 -0.5130,0.3151C-0.6991,0.0799 -0.8502,-0.1739 -0.8789,-0.3967C-0.8811,-0.4120 -0.8829,-0.4273 -0.8837,-0.4422C-0.8848,-0.4560 -0.8851,-0.4699 -0.8851,-0.4837Z',
  'M0.0000,1.0000C-0.2048,0.6412 -0.4484,0.3059 -0.7264,0.0002C-0.4484,-0.3056 -0.2048,-0.6408 0.0000,-1.0000C0.2048,-0.6408 0.4484,-0.3056 0.7264,0.0002C0.4484,0.3059 0.2048,0.6412 0.0000,1.0000Z',
  'M-0.9317,0.2696L-0.9317,0.2488C-0.9317,0.2422 -0.9317,0.2360 -0.9313,0.2294C-0.9295,0.1911 -0.9244,0.1556 -0.9167,0.1224C-0.8433,-0.2046 -0.5100,-0.2634 -0.3237,-0.1436C-0.2444,-0.0924 -0.2477,-0.1239 -0.2919,-0.1754C-0.5952,-0.5298 -0.4096,-0.9912 -0.0018,-1.0000L0.0015,-1.0000C0.4096,-0.9912 0.5948,-0.5298 0.2916,-0.1754C0.2474,-0.1239 0.2444,-0.0924 0.3233,-0.1436C0.5097,-0.2634 0.8429,-0.2046 0.9167,0.1224C0.9240,0.1556 0.9291,0.1911 0.9309,0.2294C0.9313,0.2360 0.9317,0.2422 0.9317,0.2488L0.9313,0.2594L0.9317,0.2696C0.9317,0.4984 0.7435,0.6865 0.5148,0.6865C0.3146,0.6865 0.1348,0.5429 0.1049,0.3445C0.1012,0.3208 0.0924,0.3069 0.0826,0.3051C0.0709,0.3073 0.0625,0.3277 0.0669,0.3697C0.0899,0.5890 0.1443,0.8034 0.2437,1.0000L-0.2441,1.0000C-0.1447,0.8034 -0.0902,0.5890 -0.0672,0.3697C-0.0628,0.3277 -0.0712,0.3073 -0.0829,0.3051C-0.0924,0.3069 -0.1016,0.3208 -0.1052,0.3445C-0.1352,0.5429 -0.3146,0.6865 -0.5152,0.6865C-0.7435,0.6865 -0.9317,0.4984 -0.9317,0.2696Z',
];

// Authentic SolPoly chamfered 16x24 rank glyph SVG paths (ranks 1..13)
const RANK_SVG_PATHS = [
  '',
  'M3,24 L0,24 L0,10 L4,0 L12,0 L16,10 L16,24 L13,24 L13,15 L3,15 Z M3,12 L13,12 L13,9 L10.5,3 L5.5,3 L3,9 Z',
  'M0,3 L3,0 L13,0 L16,3 L16,10 L13,13 L3,19 L3,21 L16,21 L16,24 L0,24 L0,17 L13,10 L13,3 L3,3 L3,7 L0,7 Z',
  'M0,3 L3,0 L13,0 L16,3 L16,10 L13,12 L16,14 L16,21 L13,24 L3,24 L0,21 L0,18 L3,18 L3,21 L13,21 L13,14 L6,14 L6,10 L13,10 L13,3 L3,3 L3,6 L0,6 Z',
  'M10,0 L14,0 L14,15 L16,15 L16,18 L14,18 L14,24 L11,24 L11,18 L0,18 L0,14 L10,0 Z M11,15 L11,4 L3,15 Z',
  'M0,0 L16,0 L16,3 L3,3 L3,10 L13,10 L16,13 L16,21 L13,24 L3,24 L0,21 L0,18 L3,18 L3,21 L13,21 L13,13 L0,13 Z',
  'M3,0 L13,0 L16,3 L16,6 L13,6 L13,3 L3,3 L3,10 L13,10 L16,13 L16,21 L13,24 L3,24 L0,21 L0,3 Z M3,13 L3,21 L13,21 L13,13 Z',
  'M0,0 L16,0 L16,4 L7,24 L3,24 L12,3 L0,3 Z',
  'M3,0 L13,0 L16,3 L16,10 L13,12 L16,14 L16,21 L13,24 L3,24 L0,21 L0,14 L3,12 L0,10 L0,3 Z M3,3 L3,10 L13,10 L13,3 Z M3,14 L3,21 L13,21 L13,14 Z',
  'M3,0 L13,0 L16,3 L16,21 L13,24 L3,24 L0,21 L0,18 L3,18 L3,21 L13,21 L13,14 L3,14 L0,11 L0,3 Z M3,3 L3,11 L13,11 L13,3 Z',
  'M1,0 L4,0 L4,24 L1,24 Z M7,0 L13,0 L15,2 L15,22 L13,24 L7,24 L5,22 L5,2 Z M8,3 L8,21 L12,21 L12,3 Z',
  'M12,0 L16,0 L16,21 L13,24 L3,24 L0,21 L0,16 L3,16 L3,21 L12,21 Z',
  'M3,0 L13,0 L16,3 L16,20 L14,22 L17,25 L14,26 L11,23 L3,23 L0,20 L0,3 Z M3,3 L3,20 L13,20 L13,3 Z',
  'M0,0 L3,0 L3,10 L12,0 L16,0 L7,11 L16,24 L12,24 L4,13 L3,14 L3,24 L0,24 Z',
];

const SUIT_PATHS_2D = SUIT_SVG_PATHS.map((p) => new Path2D(p));
const RANK_PATHS_2D = RANK_SVG_PATHS.map((p) => (p ? new Path2D(p) : null));

const LIGHT_LEN = Math.hypot(-0.52, -0.62, 0.59);
const LIGHT_DIR = [-0.52 / LIGHT_LEN, -0.62 / LIGHT_LEN, 0.59 / LIGHT_LEN];

function drawPoly(g, pts, fill) {
  g.beginPath();
  g.moveTo(pts[0][0], pts[0][1]);
  for (let i = 1; i < pts.length; i++) g.lineTo(pts[i][0], pts[i][1]);
  g.closePath();
  g.fillStyle = fill;
  g.fill();
}

function drawSuitVec(g, suit, cx, cy, radius, color) {
  const path = SUIT_PATHS_2D[suit];
  if (!path) return;
  g.save();
  g.translate(cx, cy);
  g.scale(radius, radius);
  g.fillStyle = color;
  g.fill(path);
  g.restore();
}

function drawRankVec(g, rank, cx, cy, h, color, outlineW = 0) {
  const path = RANK_PATHS_2D[rank];
  if (!path) return;
  const sc = h / 24.0;
  g.save();
  g.translate(cx - 8.0 * sc, cy - 12.0 * sc);
  g.scale(sc, sc);
  g.fillStyle = color;
  g.fill(path, 'evenodd');
  if (outlineW > 0) {
    g.strokeStyle = color;
    g.lineWidth = outlineW / sc;
    g.lineJoin = 'round';
    g.stroke(path);
  }
  g.restore();
}

function emitJumboCourt3D(g, suit, rank) {
  const skin   = ['#b9836b', '#cf9982', '#e2b29d', '#f0cab8'];
  const silver = ['#475569', '#64748b', '#94a3b8', '#cbd5e1'];
  const gold   = ['#92400e', '#b45309', '#d97706', '#f59e0b'];

  let robe, trim;
  if (suit === 1 || suit === 2) {
    robe = ['#7f1d1d', '#9e1b24', '#c8202a', '#e11d48'];
    trim = gold;
  } else if (suit === 0) {
    robe = ['#0f172a', '#1e293b', '#334155', '#475569'];
    trim = silver;
  } else {
    robe = ['#1c1917', '#292524', '#44403c', '#57534e'];
    trim = silver;
  }

  // Grounded royal mantle extending cleanly to bottom card edge (100x140 card space)
  drawPoly(g, [[19, 114], [50, 110], [50, 139.2], [11, 139.2]], robe[1]);
  drawPoly(g, [[50, 110], [81, 114], [89, 139.2], [50, 139.2]], robe[2]);
  drawPoly(g, [[44, 112], [56, 112], [59, 139.2], [41, 139.2]], trim[1]);

  const tris = [];
  const sym = (a, b, c, ramp) => {
    tris.push([a, b, c, ramp]);
    tris.push([[-a[0], a[1], a[2]], [-c[0], c[1], c[2]], [-b[0], b[1], b[2]], ramp]);
  };

  const shW = 26.5;
  sym([0, 12, 8], [10, 8, 5], [shW, 16, 2], robe);
  sym([0, 12, 8], [shW, 16, 2], [0, 34, 4], robe);

  const collarMat = rank === 13 ? gold : (rank === 12 ? silver : trim);
  sym([0, 10, 9], [8.5, 12, 7.5], [0, 20, 8.5], collarMat);

  const forehead = [0, -14, 8.5], cheek = [10.5, -2, 6], chin = [0, 10, 7.5], jaw = [8, 5, 5];
  sym(forehead, cheek, [0, -2, 9.5], skin);
  sym([0, -2, 9.5], cheek, chin, skin);
  sym(cheek, jaw, chin, skin);

  const hairTop = [13, -14, 4], hairMid = [16.5, 2, 3];
  sym(forehead, hairTop, cheek, robe);
  sym(cheek, hairTop, hairMid, robe);
  sym(cheek, hairMid, jaw, robe);

  if (rank === 11) {
    sym([0, -25, 7], [16.5, -19, 5], forehead, robe);
    sym(forehead, [16.5, -19, 5], hairTop, trim);
  } else if (rank === 12) {
    sym(forehead, hairTop, [11, -21, 5], silver);
    sym([0, -33, 6.5], [4.5, -20, 6], forehead, silver);
    sym([4.5, -20, 6], [11, -31, 4.5], [11, -21, 5], silver);
    sym([11, -21, 5], [17.5, -27.5, 3.5], hairTop, silver);
  } else {
    sym([0, -30, 7], [5.5, -21, 6.5], forehead, gold);
    sym([5.5, -21, 6.5], [13, -29, 5], hairTop, gold);
    sym(forehead, [5.5, -21, 6.5], hairTop, gold);
    sym([0, 4, 9], jaw, [0, 14, 7], robe);
    sym(jaw, [12, 9, 4], [0, 14, 7], robe);
  }

  // Flat-shade + painter's sort (exact match to emitTris at cx=50, cy=96.5, scale=1.24)
  const cx = 50.0, cy = 96.5, s = 1.24;
  const items = tris.map(([v0, v1, v2, ramp], idx) => {
    const ux = v1[0] - v0[0], uy = v1[1] - v0[1], uz = v1[2] - v0[2];
    const vx = v2[0] - v0[0], vy = v2[1] - v0[1], vz = v2[2] - v0[2];
    let nx = uy * vz - uz * vy;
    let ny = uz * vx - ux * vz;
    let nz = ux * vy - uy * vx;
    const len = Math.hypot(nx, ny, nz) || 1;
    nx /= len; ny /= len; nz /= len;
    if (nz < 0) { nx = -nx; ny = -ny; nz = -nz; }
    const dot = nx * LIGHT_DIR[0] + ny * LIGHT_DIR[1] + nz * LIGHT_DIR[2];
    const intensity = Math.max(0, Math.min(1, 0.5 + 0.5 * dot));
    const col = ramp[Math.min(3, (intensity * 4) | 0)];
    return {
      depth: (v0[2] + v1[2] + v2[2]) / 3,
      idx,
      pts: [
        [cx + v0[0] * s, cy + v0[1] * s],
        [cx + v1[0] * s, cy + v1[1] * s],
        [cx + v2[0] * s, cy + v2[1] * s],
      ],
      col,
    };
  });

  items.sort((a, b) => (a.depth - b.depth) || (a.idx - b.idx));
  for (let i = 0; i < items.length; i++) {
    drawPoly(g, items[i].pts, items[i].col);
  }

  // Crisp chest suit crest
  drawSuitVec(g, suit, 50.0, 126.5, 6.2, '#fcfcfa');
}

function emitJumboJoker3D(g, isRed) {
  // 3D flat-shaded low-poly Jester bust matching SolPoly court art
  const primary = isRed
    ? ['#8f141e', '#b81d29', '#dc2634', '#f44756']
    : ['#181c28', '#252b3d', '#363f58', '#4c5775'];
  const accent = isRed
    ? ['#1d2436', '#2c364f', '#3d4a6b', '#54648c']
    : ['#7b1e6a', '#9e2889', '#c236a8', '#de52c4'];
  const gold   = ['#8f6916', '#b88a1e', '#dfb032', '#f7d25b'];
  const skin   = ['#b98e68', '#d2a67d', '#e4bc96', '#f2d0ae'];

  const tris = [];
  const addTri = (v0, v1, v2, ramp) => tris.push([v0, v1, v2, ramp]);
  const addQuad = (v0, v1, v2, v3, ramp) => {
    addTri(v0, v1, v2, ramp);
    addTri(v0, v2, v3, ramp);
  };

  // Jester Motley Torso (split primary / accent)
  addQuad([-24, 30, 0], [0, 30, 7], [0, 10, 7], [-18, 12, 2], primary);
  addQuad([0, 30, 7], [24, 30, 0], [18, 12, 2], [0, 10, 7], accent);

  // Scalloped Gold Collar
  addTri([-18, 12, 3], [-8, 18, 8], [0, 10, 8], gold);
  addTri([0, 10, 8], [-8, 18, 8], [8, 18, 8], gold);
  addTri([0, 10, 8], [8, 18, 8], [18, 12, 3], gold);

  // Chiseled Head & Neck
  addQuad([-6, 12, 4], [6, 12, 4], [5, 5, 6], [-5, 5, 6], skin);
  addTri([-11, -13, 3], [0, -17, 10], [0, -1, 13], skin);
  addTri([0, -17, 10], [11, -13, 3], [0, -1, 13], skin);
  addTri([-11, -13, 3], [0, -1, 13], [-9, 4, 6], skin);
  addTri([11, -13, 3], [9, 4, 6], [0, -1, 13], skin);
  addTri([-9, 4, 6], [0, -1, 13], [0, 9, 10], skin);
  addTri([9, 4, 6], [0, 9, 10], [0, -1, 13], skin);

  // 3-Pronged Jester Cap (Left, Center, Right horns curving outward)
  // Left horn (primary)
  addTri([-11, -13, 6], [-26, -24, 2], [-6, -20, 10], primary);
  addTri([-26, -24, 2], [-30, -12, 1], [-14, -15, 5], primary);
  // Center horn (gold/accent)
  addTri([-7, -18, 9], [0, -34, 8], [7, -18, 9], gold);
  addTri([-7, -18, 9], [0, -24, 13], [0, -34, 8], accent);
  addTri([7, -18, 9], [0, -34, 8], [0, -24, 13], primary);
  // Right horn (accent)
  addTri([11, -13, 6], [6, -20, 10], [26, -24, 2], accent);
  addTri([26, -24, 2], [14, -15, 5], [30, -12, 1], accent);

  // Golden Cap Bells (small diamond facets at horn tips)
  const addBell = (bx, by) => {
    addTri([bx, by - 4.5, 9], [bx + 4, by, 7], [bx, by + 4.5, 9], gold);
    addTri([bx, by - 4.5, 9], [bx, by + 4.5, 9], [bx - 4, by, 7], gold);
  };
  addBell(-30, -11);
  addBell(0, -35);
  addBell(30, -11);

  const cx = 50.0, cy = 96.5, s = 1.18;
  const items = tris.map(([v0, v1, v2, ramp], idx) => {
    const ux = v1[0] - v0[0], uy = v1[1] - v0[1], uz = v1[2] - v0[2];
    const vx = v2[0] - v0[0], vy = v2[1] - v0[1], vz = v2[2] - v0[2];
    let nx = uy * vz - uz * vy;
    let ny = uz * vx - ux * vz;
    let nz = ux * vy - uy * vx;
    const len = Math.hypot(nx, ny, nz) || 1;
    nx /= len; ny /= len; nz /= len;
    if (nz < 0) { nx = -nx; ny = -ny; nz = -nz; }
    const dot = nx * LIGHT_DIR[0] + ny * LIGHT_DIR[1] + nz * LIGHT_DIR[2];
    const intensity = Math.max(0, Math.min(1, 0.5 + 0.5 * dot));
    const col = ramp[Math.min(3, (intensity * 4) | 0)];
    return {
      depth: (v0[2] + v1[2] + v2[2]) / 3,
      idx,
      pts: [
        [cx + v0[0] * s, cy + v0[1] * s],
        [cx + v1[0] * s, cy + v1[1] * s],
        [cx + v2[0] * s, cy + v2[1] * s],
      ],
      col,
    };
  });

  items.sort((a, b) => (a.depth - b.depth) || (a.idx - b.idx));
  for (let i = 0; i < items.length; i++) {
    drawPoly(g, items[i].pts, items[i].col);
  }
}

function drawStarVec(g, cx, cy, outerR, innerR, color) {
  g.save();
  g.beginPath();
  for (let i = 0; i < 10; i++) {
    const r = (i % 2 === 0) ? outerR : innerR;
    const a = -Math.PI * 0.5 + (i * Math.PI) / 5;
    const x = cx + Math.cos(a) * r;
    const y = cy + Math.sin(a) * r;
    if (i === 0) g.moveTo(x, y);
    else g.lineTo(x, y);
  }
  g.closePath();
  g.fillStyle = color;
  g.fill();
  g.restore();
}

function roundRectPath(ctx, x, y, w, h, r) {
  const rad = Math.min(r, w * 0.5, h * 0.5);
  ctx.beginPath();
  ctx.moveTo(x + rad, y);
  ctx.arcTo(x + w, y, x + w, y + h, rad);
  ctx.arcTo(x + w, y + h, x, y + h, rad);
  ctx.arcTo(x, y + h, x, y, rad);
  ctx.arcTo(x, y, x + w, y, rad);
  ctx.closePath();
}

export class MinimalElegantRenderer {
  constructor(canvas) {
    this.canvas = canvas;
    this.ctx = canvas.getContext('2d', { alpha: false });
    this.dpr = 1;
    this.viewW = 1280;
    this.viewH = 720;

    // Baked offscreen caches
    this.bgCanvas = null;
    this.grainPattern = null;
    this.cardCache = new Map(); // key: "s_r" or "back" -> offscreen canvas
    this.cachedCardW = 0;
    this.cachedCardH = 0;
    this.cachedDpr = 0;

    // Reusable sort scratch array (zero per-frame GC churn)
    this._drawList = [];
  }

  resize(cssW, cssH, dpr) {
    this.viewW = Math.max(100, cssW);
    this.viewH = Math.max(100, cssH);
    this.dpr = Math.min(2.5, Math.max(1, dpr || 1));
    this.canvas.width = Math.round(this.viewW * this.dpr);
    this.canvas.height = Math.round(this.viewH * this.dpr);
    this._bakeBackground();
  }

  _ensureGrainPattern() {
    if (this.grainPattern) return this.grainPattern;
    const tile = document.createElement('canvas');
    tile.width = 128;
    tile.height = 128;
    const g = tile.getContext('2d');
    const img = g.createImageData(128, 128);
    const d = img.data;
    // Deterministic subtle linen-paper weave + fine archival grain
    let s = 1337;
    const rand = () => {
      s = (s * 1664525 + 1013904223) >>> 0;
      return (s & 0xffff) / 65535;
    };
    for (let y = 0; y < 128; y++) {
      for (let x = 0; x < 128; x++) {
        const idx = (y * 128 + x) * 4;
        const weave = ((x & 3) === 0 ? 5 : 0) + ((y & 3) === 0 ? 5 : 0);
        const n = (rand() - 0.5) * 14 + weave;
        const v = Math.max(0, Math.min(255, 128 + n));
        d[idx] = v;
        d[idx + 1] = v - 2;
        d[idx + 2] = v - 6;
        d[idx + 3] = 16; // ultra-subtle overlay
      }
    }
    g.putImageData(img, 0, 0);
    this.grainPattern = this.ctx.createPattern(tile, 'repeat');
    return this.grainPattern;
  }

  _bakeBackground() {
    const w = this.canvas.width;
    const h = this.canvas.height;
    if (!this.bgCanvas) this.bgCanvas = document.createElement('canvas');
    this.bgCanvas.width = w;
    this.bgCanvas.height = h;
    const g = this.bgCanvas.getContext('2d');
    g.save();
    g.scale(this.dpr, this.dpr);

    const vw = this.viewW;
    const vh = this.viewH;

    // 1. Minimal Elegant Pastel Tan base gradient (lit gently from upper-left)
    const cx = vw * 0.42;
    const cy = vh * 0.34;
    const rad = Math.hypot(vw, vh) * 0.78;
    const baseGrad = g.createRadialGradient(cx, cy, rad * 0.04, cx, cy, rad);
    baseGrad.addColorStop(0.0, '#e3d5be');
    baseGrad.addColorStop(0.45, '#d5c3a6');
    baseGrad.addColorStop(0.85, '#c2ae8e');
    baseGrad.addColorStop(1.0, '#b39d7b');
    g.fillStyle = baseGrad;
    g.fillRect(0, 0, vw, vh);

    // 2. Subtle architectural sunlit window gobo (diagonal warm light shafts)
    g.save();
    g.translate(vw * 0.45, vh * 0.45);
    g.rotate(-0.42);
    const shaftGrad = g.createLinearGradient(-vw * 0.7, 0, vw * 0.7, 0);
    shaftGrad.addColorStop(0.0, 'rgba(65, 44, 24, 0.06)');
    shaftGrad.addColorStop(0.24, 'rgba(255, 248, 230, 0.07)');
    shaftGrad.addColorStop(0.48, 'rgba(65, 44, 24, 0.05)');
    shaftGrad.addColorStop(0.72, 'rgba(255, 248, 230, 0.06)');
    shaftGrad.addColorStop(1.0, 'rgba(65, 44, 24, 0.07)');
    g.fillStyle = shaftGrad;
    g.fillRect(-vw, -vh, vw * 2, vh * 2);
    g.restore();

    // 3. Archival paper/linen micro-grain
    const pat = this._ensureGrainPattern();
    if (pat) {
      g.fillStyle = pat;
      g.fillRect(0, 0, vw, vh);
    }

    // 4. Soft warm photographic vignette (echoes filmic_grade + scene_darkness)
    const vig = g.createRadialGradient(vw * 0.5, vh * 0.48, Math.min(vw, vh) * 0.32, vw * 0.5, vh * 0.5, Math.hypot(vw, vh) * 0.62);
    vig.addColorStop(0.0, 'rgba(40, 26, 14, 0.0)');
    vig.addColorStop(0.75, 'rgba(40, 26, 14, 0.06)');
    vig.addColorStop(1.0, 'rgba(34, 22, 12, 0.24)');
    g.fillStyle = vig;
    g.fillRect(0, 0, vw, vh);

    g.restore();
  }

  _ensureCardCache(cardW, cardH) {
    const rw = Math.round(cardW);
    const rh = Math.round(cardH);
    if (rw <= 4 || rh <= 4) return;
    if (Math.abs(rw - this.cachedCardW) <= 1 &&
        Math.abs(rh - this.cachedCardH) <= 1 &&
        this.cachedDpr === this.dpr &&
        this.cardCache.size > 0) {
      return;
    }
    this.cardCache.clear();
    this.cachedCardW = rw;
    this.cachedCardH = rh;
    this.cachedDpr = this.dpr;
    this.cardCache.set('back', this._renderCardBack(rw, rh, this.dpr));
  }

  _getCardSprite(suit, rank, faceUp) {
    if (!faceUp) return this.cardCache.get('back');
    const key = `${suit}_${rank}`;
    let sprite = this.cardCache.get(key);
    if (!sprite) {
      sprite = this._renderCardFace(this.cachedCardW, this.cachedCardH, this.dpr, suit, rank);
      this.cardCache.set(key, sprite);
    }
    return sprite;
  }

  _renderCardBack(w, h, dpr) {
    const c = document.createElement('canvas');
    c.width = Math.max(1, Math.round(w * dpr));
    c.height = Math.max(1, Math.round(h * dpr));
    const g = c.getContext('2d');
    g.scale(dpr, dpr);

    const r = Math.max(4, w * 0.072);

    // Warm ivory border
    roundRectPath(g, 0.5, 0.5, w - 1, h - 1, r);
    g.fillStyle = '#faf6ed';
    g.fill();
    g.strokeStyle = 'rgba(72, 54, 34, 0.30)';
    g.lineWidth = 1;
    g.stroke();

    // Inner crimson atelier field
    const pad = Math.max(3.5, w * 0.068);
    const ix = pad;
    const iy = pad;
    const iw = w - pad * 2;
    const ih = h - pad * 2;
    const ir = Math.max(2, r * 0.55);

    g.save();
    roundRectPath(g, ix, iy, iw, ih, ir);
    const bg = g.createLinearGradient(ix, iy, ix + iw, iy + ih);
    bg.addColorStop(0, '#7c212a');
    bg.addColorStop(0.5, '#641720');
    bg.addColorStop(1, '#4c1018');
    g.fillStyle = bg;
    g.fill();
    g.clip();

    // Diamond lattice crosshatch in antique gold
    const step = Math.max(8, w * 0.145);
    g.strokeStyle = 'rgba(218, 184, 114, 0.34)';
    g.lineWidth = Math.max(0.7, w * 0.0085);
    g.beginPath();
    for (let d = -ih; d < iw + ih; d += step) {
      g.moveTo(ix + d, iy);
      g.lineTo(ix + d + ih, iy + ih);
      g.moveTo(ix + d + ih, iy);
      g.lineTo(ix + d, iy + ih);
    }
    g.stroke();

    // Delicate centered compass/rosette filigree
    const cx = w * 0.5;
    const cy = h * 0.5;
    const ro = Math.min(iw, ih) * 0.24;
    g.strokeStyle = 'rgba(228, 198, 134, 0.58)';
    g.lineWidth = Math.max(0.9, w * 0.011);
    g.beginPath();
    g.moveTo(cx, cy - ro * 1.25);
    g.lineTo(cx + ro * 0.88, cy);
    g.lineTo(cx, cy + ro * 1.25);
    g.lineTo(cx - ro * 0.88, cy);
    g.closePath();
    g.fillStyle = 'rgba(72, 16, 22, 0.82)';
    g.fill();
    g.stroke();

    g.beginPath();
    g.arc(cx, cy, ro * 0.34, 0, Math.PI * 2);
    g.fillStyle = 'rgba(226, 194, 126, 0.72)';
    g.fill();
    g.restore();

    // Double antique-gold hairline frame
    roundRectPath(g, ix, iy, iw, ih, ir);
    g.strokeStyle = '#c8a35a';
    g.lineWidth = Math.max(1.0, w * 0.014);
    g.stroke();

    const inset2 = pad + Math.max(2, w * 0.025);
    roundRectPath(g, inset2, inset2, w - inset2 * 2, h - inset2 * 2, Math.max(1.5, ir * 0.7));
    g.strokeStyle = 'rgba(232, 204, 144, 0.45)';
    g.lineWidth = 0.75;
    g.stroke();

    return c;
  }

  _renderCardFace(w, h, dpr, suit, rank) {
    const c = document.createElement('canvas');
    c.width = Math.max(1, Math.round(w * dpr));
    c.height = Math.max(1, Math.round(h * dpr));
    const g = c.getContext('2d');
    g.scale(dpr, dpr);

    const r = Math.max(4, w * 0.072);
    const inkCol = (suit === 1 || suit === 2) ? '#d1121f' : '#0f1117';

    // Clip to rounded card silhouette (high-contrast glare-friendly porcelain white plate)
    g.save();
    roundRectPath(g, 0.5, 0.5, w - 1, h - 1, r);
    g.fillStyle = '#fcfcfa';
    g.fill();
    g.clip();

    // Scale into SolPoly Jumbo canonical 100x140 coordinate space
    g.save();
    g.scale(w / 100.0, h / 140.0);

    // Center art: 3D flat-shaded Joker (rank === 0), royal bust (J/Q/K), or jumbo suit emblem (A..10)
    if (rank === 0) {
      const isRed = (suit === 1 || suit === 2);
      emitJumboJoker3D(g, isRed);
      // Top strip: bold "JKR" badge + golden star
      g.fillStyle = inkCol;
      g.font = '800 18px system-ui, -apple-system, sans-serif';
      g.textAlign = 'left';
      g.textBaseline = 'middle';
      g.fillText('JKR', 9.0, 21.5);
      drawStarVec(g, 76.0, 21.5, 13.5, 6.0, '#d49b1a');
    } else if (rank >= 11 && rank <= 13) {
      emitJumboCourt3D(g, suit, rank);
      drawRankVec(g, rank, 25.0, 21.5, 32.5, inkCol, 1.05);
      drawSuitVec(g, suit, 75.0, 21.5, 14.0, inkCol);
    } else {
      const pipRadius = rank === 1 ? 41.0 : 38.0;
      drawSuitVec(g, suit, 50.0, 91.0, pipRadius, inkCol);
      drawRankVec(g, rank, 25.0, 21.5, 32.5, inkCol, 1.05);
      drawSuitVec(g, suit, 75.0, 21.5, 14.0, inkCol);
    }

    g.restore();
    g.restore();

    // Crisp perimeter separation border
    roundRectPath(g, 0.5, 0.5, w - 1, h - 1, r);
    g.strokeStyle = 'rgba(72, 54, 34, 0.30)';
    g.lineWidth = 1;
    g.stroke();

    return c;
  }

  render(frame, dragState, hudData, nowMs) {
    const ctx = this.ctx;
    const cardW = frame[0];
    const cardH = frame[1];
    const pileCount = frame[2] | 0;
    const cardCount = frame[3] | 0;
    const hintValid = frame[11] > 0.5;
    const hintFromPile = frame[12] | 0;
    const hintCardIdx = frame[13] | 0;
    const hintToPile = frame[14] | 0;

    this._ensureCardCache(cardW, cardH);

    // 1. Blit pre-baked Minimal Elegant tabletop
    ctx.setTransform(1, 0, 0, 1, 0, 0);
    if (this.bgCanvas) {
      ctx.drawImage(this.bgCanvas, 0, 0);
    }
    ctx.scale(this.dpr, this.dpr);

    const cornerR = Math.max(4, cardW * 0.072);
    const pileOffset = 16;

    // 2. Draw recessed empty-slot table markings
    for (let pi = 0; pi < pileCount; pi++) {
      const off = pileOffset + pi * 7;
      const type = frame[off] | 0;
      const showSlot = frame[off + 1] > 0.5;
      if (!showSlot) continue;

      const px = frame[off + 2];
      const py = frame[off + 3];
      const angle = frame[off + 4];
      const pCards = frame[off + 6] | 0;

      ctx.save();
      if (Math.abs(angle) > 0.001) {
        ctx.translate(px + cardW * 0.5, py + cardH * 0.5);
        ctx.rotate(angle);
        ctx.translate(-cardW * 0.5, -cardH * 0.5);
      } else {
        ctx.translate(px, py);
      }

      roundRectPath(ctx, 0, 0, cardW, cardH, cornerR);
      ctx.fillStyle = 'rgba(78, 56, 34, 0.085)';
      ctx.fill();
      ctx.strokeStyle = 'rgba(84, 62, 38, 0.24)';
      ctx.lineWidth = 1.25;
      ctx.stroke();

      // Subtle slot emblem when empty
      if (pCards === 0) {
        ctx.fillStyle = 'rgba(88, 66, 42, 0.34)';
        ctx.textAlign = 'center';
        ctx.textBaseline = 'middle';
        if (type === 0) {
          ctx.font = `600 ${Math.round(cardW * 0.34)}px Georgia, serif`;
          ctx.fillText('\u21BA', cardW * 0.5, cardH * 0.5); // ↺ Stock redeal
        } else if (type === 2) {
          ctx.font = `600 ${Math.round(cardW * 0.30)}px Georgia, serif`;
          ctx.fillText('A', cardW * 0.5, cardH * 0.5);
        } else if (type === 4) {
          ctx.strokeStyle = 'rgba(88, 66, 42, 0.28)';
          ctx.lineWidth = 1.5;
          ctx.beginPath();
          ctx.arc(cardW * 0.5, cardH * 0.5, cardW * 0.14, 0, Math.PI * 2);
          ctx.stroke();
        }
      }

      // Highlight drop target during drag or hint
      const isDropHover = dragState && dragState.hoverPile === pi;
      const isHintDest = hintValid && hintToPile === pi;
      if (isDropHover || isHintDest) {
        const pulse = isHintDest ? (0.55 + 0.45 * Math.sin(nowMs * 0.006)) : 0.9;
        roundRectPath(ctx, -2, -2, cardW + 4, cardH + 4, cornerR + 2);
        ctx.strokeStyle = isDropHover
          ? 'rgba(198, 152, 68, 0.92)'
          : `rgba(212, 162, 58, ${pulse.toFixed(2)})`;
        ctx.lineWidth = 2.5;
        ctx.stroke();
      }
      ctx.restore();
    }

    // 3. Collect cards and sort by z-order (airborne/dragged cards always float on top)
    const cardBase = pileOffset + pileCount * 7;
    const list = this._drawList;
    list.length = 0;

    for (let i = 0; i < cardCount; i++) {
      const off = cardBase + i * 14;
      const flags = frame[off + 13] | 0;
      if (flags & 2) continue; // animDelaySec > 0 (not yet launched from deck)

      const pileIdx = frame[off] | 0;
      const cardIdx = frame[off + 1] | 0;
      const elevation = frame[off + 10];
      const baseZ = frame[off + 11];

      const isDragged = dragState &&
        dragState.fromPile === pileIdx &&
        cardIdx >= dragState.startCardIdx;

      const sortKey = isDragged
        ? (2000000 + cardIdx)
        : (elevation > 1.0 ? (1000000 + Math.round(elevation * 100) + baseZ) : baseZ);

      list.push({ off, sortKey, isDragged, pileIdx, cardIdx });
    }

    list.sort((a, b) => a.sortKey - b.sortKey);

    // 4. Draw cards with smooth 2.5D flip, rotation & elevation shadow
    for (let i = 0; i < list.length; i++) {
      const item = list[i];
      const off = item.off;
      const suit = frame[off + 3] | 0;
      const rawRank = frame[off + 4] | 0;
      const cflags = frame[off + 13] | 0;
      const rank = (cflags & 4) ? 0 : rawRank;
      const faceUp = frame[off + 5] > 0.5;
      let cx = frame[off + 6];
      let cy = frame[off + 7];
      const angle = frame[off + 8];
      const flipAngle = frame[off + 9];
      let elev = frame[off + 10];
      const blocked = frame[off + 12] > 0.5;

      if (item.isDragged) {
        cx += dragState.dx;
        cy += dragState.dy;
        elev = Math.max(elev, 16);
      }

      // 2.5D horizontal flip foreshortening
      const cosFlip = Math.cos(flipAngle);
      const showFace = Math.abs(flipAngle) < 0.02 ? faceUp : (cosFlip >= 0);
      const scaleX = Math.max(0.04, Math.abs(cosFlip));

      const sprite = this._getCardSprite(suit, rank, showFace);
      if (!sprite) continue;

      ctx.save();
      ctx.translate(cx + cardW * 0.5, cy + cardH * 0.5);
      if (Math.abs(angle) > 0.0005) ctx.rotate(angle);
      if (scaleX < 0.999) ctx.scale(scaleX, 1);

      // Soft warm shadow scaled by elevation
      const lift = Math.max(0, elev);
      ctx.shadowColor = lift > 4 ? 'rgba(36, 22, 10, 0.30)' : 'rgba(36, 22, 10, 0.17)';
      ctx.shadowBlur = 3.5 + lift * 0.85;
      ctx.shadowOffsetX = 1.0 + lift * 0.28;
      ctx.shadowOffsetY = 1.6 + lift * 0.45;

      ctx.drawImage(sprite, -cardW * 0.5, -cardH * 0.5, cardW, cardH);

      // Clear shadow before overlays
      ctx.shadowColor = 'transparent';
      ctx.shadowBlur = 0;
      ctx.shadowOffsetX = 0;
      ctx.shadowOffsetY = 0;

      // Subtle shade for blocked planar cards (Pyramid/TriPeaks)
      if (blocked && showFace) {
        roundRectPath(ctx, -cardW * 0.5, -cardH * 0.5, cardW, cardH, cornerR);
        ctx.fillStyle = 'rgba(46, 32, 18, 0.12)';
        ctx.fill();
      }

      // Golden hint highlight on source card
      if (hintValid && item.pileIdx === hintFromPile && item.cardIdx === hintCardIdx) {
        const pulse = 0.55 + 0.45 * Math.sin(nowMs * 0.007);
        roundRectPath(ctx, -cardW * 0.5 - 1.5, -cardH * 0.5 - 1.5, cardW + 3, cardH + 3, cornerR + 1.5);
        ctx.strokeStyle = `rgba(218, 165, 48, ${pulse.toFixed(2)})`;
        ctx.lineWidth = 3;
        ctx.stroke();
      }

      ctx.restore();
    }

    // 5. Script-driven zone highlights (set_zone_highlight)
    if (hudData && hudData.zoneHighlights && hudData.zoneHighlights.length > 0) {
      const pulseVal = 0.72 + 0.28 * Math.sin(nowMs * 0.0045);
      for (const h of hudData.zoneHighlights) {
        if (h.zoneIdx < 0 || h.zoneIdx >= pileCount) continue;
        const poff = pileOffset + h.zoneIdx * 7;
        const px = frame[poff + 2];
        const py = frame[poff + 3];
        const pang = frame[poff + 4];
        const alpha = h.pulse ? pulseVal : 0.92;
        let strokeCol = `rgba(218, 165, 48, ${alpha.toFixed(2)})`;
        let fillCol = `rgba(218, 165, 48, ${(0.13 * alpha).toFixed(3)})`;
        if (h.style === 1) {
          strokeCol = `rgba(42, 184, 192, ${alpha.toFixed(2)})`;
          fillCol = `rgba(42, 184, 192, ${(0.13 * alpha).toFixed(3)})`;
        } else if (h.style === 2) {
          strokeCol = `rgba(224, 72, 62, ${alpha.toFixed(2)})`;
          fillCol = `rgba(224, 72, 62, ${(0.14 * alpha).toFixed(3)})`;
        }
        ctx.save();
        ctx.translate(px + cardW * 0.5, py + cardH * 0.5);
        if (Math.abs(pang) > 0.0005) ctx.rotate(pang);
        roundRectPath(ctx, -cardW * 0.5 - 3, -cardH * 0.5 - 3, cardW + 6, cardH + 6, cornerR + 3);
        ctx.fillStyle = fillCol;
        ctx.fill();
        ctx.strokeStyle = 'rgba(24, 16, 10, 0.55)';
        ctx.lineWidth = 4.5;
        ctx.stroke();
        ctx.strokeStyle = strokeCol;
        ctx.lineWidth = 2.6;
        ctx.stroke();
        ctx.restore();
      }
    }

    // 6. Optional blackboard badges (for RPG / scoring / path games)
    if (hudData && hudData.badges && hudData.badges.length > 0) {
      ctx.save();
      ctx.font = '600 12px system-ui, -apple-system, sans-serif';
      ctx.textAlign = 'center';
      ctx.textBaseline = 'middle';
      for (const b of hudData.badges) {
        if (!b.text) continue;
        let bx = b.x;
        let by = b.y;
        if (b.zoneIdx >= 0 && b.zoneIdx < pileCount) {
          const poff = pileOffset + b.zoneIdx * 7;
          bx = frame[poff + 2] + cardW * 0.5;
          by = frame[poff + 3] - 14;
        }
        if (b.floatDur > 0) {
          const p = Math.min(1, b.age / b.floatDur);
          by -= p * 26;
          ctx.globalAlpha = Math.max(0, 1 - p);
        } else {
          ctx.globalAlpha = 1;
        }
        const tw = ctx.measureText(b.text).width + 16;
        roundRectPath(ctx, bx - tw * 0.5, by - 11, tw, 22, 11);
        ctx.fillStyle = b.highlight ? 'rgba(130, 32, 38, 0.90)' : 'rgba(42, 32, 22, 0.80)';
        ctx.fill();
        ctx.fillStyle = '#fdf8ee';
        ctx.fillText(b.text, bx, by);
      }
      ctx.restore();
    }
  }
}
