// =============================================================================
//  VisualOdometry — mouvement de la voiture estimé À PARTIR DU SOL VU.
//  Des patches texturés du sol (luminance 160x120) sont suivis d'une image à
//  l'autre (SAD + sous-pixel), reprojetés sur le sol (CameraModel), puis une
//  transformée rigide 2D (Procruste) est ajustée sur les paires après rejet des
//  aberrations. → vitesse estimée + déplacement des objets virtuels.
// =============================================================================
import { CONFIG } from '../config.js';
import { clamp, median } from '../core/util.js';

// Transformation du repère voiture entre deux instants : p' = R·p + b
export class Motion {
  constructor() { this.reset(); }
  reset() { this.c = 1; this.s = 0; this.bx = 0; this.bz = 0; this.dt = 0; this.inliers = 0; this.valid = false; return this; }
  apply(e) { const x = this.c * e.x - this.s * e.z + this.bx, z = this.s * e.x + this.c * e.z + this.bz; e.x = x; e.z = z; }
  get angle() { return Math.atan2(this.s, this.c); }
  get forward() { return -this.bz; }
  // this ← n ∘ this (accumule plusieurs images)
  compose(n) {
    const c = n.c * this.c - n.s * this.s, s = n.s * this.c + n.c * this.s;
    const bx = n.c * this.bx - n.s * this.bz + n.bx, bz = n.s * this.bx + n.c * this.bz + n.bz;
    Object.assign(this, { c, s, bx, bz, dt: this.dt + n.dt, inliers: n.inliers, valid: this.valid || n.valid });
  }
}

// Interpolation sous-pixel "en V" (équiangulaire) : la SAD a un minimum en
// pointe, pas en parabole → moins de biais vers les pixels entiers.
function subpixel(l, c, r) {
  const den = 2 * (Math.max(l, r) - c);
  return den > 1e-3 ? clamp((l - r) / den, -0.5, 0.5) : 0;
}

export class VisualOdometry {
  constructor(w, h) {
    this.w = w; this.h = h;
    this.prev = new Uint8Array(w * h);
    this.hasPrev = false; this.prevMs = 0; this.speed = 0; this.lastPatches = 0;
    const S = CONFIG.vo.search, N = 2 * S + 1;
    this.sad = new Float64Array(N * N);
  }

  contrast(img, px, py) {
    const P = CONFIG.vo.patch, W = this.w;
    let sum = 0;
    for (let y = 0; y < P - 1; y += 2) {
      const r = (py + y) * W + px;
      for (let x = 0; x < P - 1; x += 2) sum += Math.abs(img[r + x] - img[r + x + 1]) + Math.abs(img[r + x] - img[r + x + W]);
    }
    return sum;
  }

  track(cur, px, py) {
    const { patch: P, search: S } = CONFIG.vo, W = this.w, N = 2 * S + 1, prev = this.prev, sad = this.sad;
    let best = Infinity, bx = 0, by = 0;
    for (let dy = -S; dy <= S; ++dy) {
      for (let dx = -S; dx <= S; ++dx) {
        let s = 0;
        for (let y = 0; y < P && s < best; ++y) {
          const a = (py + y) * W + px, b = (py + y + dy) * W + px + dx;
          for (let x = 0; x < P; ++x) s += Math.abs(prev[a + x] - cur[b + x]);
        }
        sad[(dy + S) * N + dx + S] = s;
        if (s < best) { best = s; bx = dx; by = dy; }
      }
    }
    if (best > P * P * 18) return null;     // appariement ambigu
    // L'arrêt anticipé laisse des scores PARTIELS (sous-estimés) chez les
    // voisins calculés après le meilleur → biais de l'interpolation. On
    // recalcule donc les 4 voisins en entier.
    const full = (dx, dy) => {
      let s = 0;
      for (let y = 0; y < P; ++y) {
        const a = (py + y) * W + px, b = (py + y + dy) * W + px + dx;
        for (let x = 0; x < P; ++x) s += Math.abs(prev[a + x] - cur[b + x]);
      }
      return s;
    };
    let fx = bx, fy = by;
    const ix = bx + S, iy = by + S;
    if (ix > 0) sad[iy * N + ix - 1] = full(bx - 1, by);
    if (ix < N - 1) sad[iy * N + ix + 1] = full(bx + 1, by);
    if (iy > 0) sad[(iy - 1) * N + ix] = full(bx, by - 1);
    if (iy < N - 1) sad[(iy + 1) * N + ix] = full(bx, by + 1);
    if (ix > 0 && ix < N - 1) {
      fx += subpixel(sad[iy * N + ix - 1], sad[iy * N + ix], sad[iy * N + ix + 1]);
    }
    if (iy > 0 && iy < N - 1) {
      fy += subpixel(sad[(iy - 1) * N + ix], sad[iy * N + ix], sad[(iy + 1) * N + ix]);
    }
    return [fx, fy];
  }

  // luma : 160x120 de l'image courante ; ground : GroundResult ; cam : CameraModel
  process(luma, ground, cam, nowMs) {
    const m = new Motion();
    const V = CONFIG.vo;
    if (!this.hasPrev) { this.prev.set(luma); this.hasPrev = true; this.prevMs = nowMs; return m; }
    m.dt = (nowMs - this.prevMs) / 1000;
    this.prevMs = nowMs;
    const sx = cam.w / this.w, sy = cam.h / this.h;   // luma → pixels vidéo
    const ROWS = 4, COLS = 6, margin = V.search + 1;
    const yMin = Math.max((this.h >> 1) - 6, margin), yMax = this.h - V.patch - margin;
    const xMin = margin, xMax = this.w - V.patch - margin;
    const matches = [];
    for (let r = 0; r < ROWS && matches.length < V.maxPatches; ++r) {
      const py = Math.round(yMin + ((yMax - yMin) * r) / (ROWS - 1));
      for (let c = 0; c < COLS && matches.length < V.maxPatches; ++c) {
        const px = Math.round(xMin + ((xMax - xMin) * c) / (COLS - 1));
        const u1 = (px + V.patch / 2) * sx, v1 = (py + V.patch / 2) * sy;
        if (!ground.pixelIsGround(u1, v1)) continue;
        if (this.contrast(this.prev, px, py) < V.minContrast) continue;
        const g1 = cam.imageToGround(u1, v1);
        if (!g1 || g1.z > V.maxZ) continue;
        const d = this.track(luma, px, py);
        if (!d) continue;
        const g2 = cam.imageToGround(u1 + d[0] * sx, v1 + d[1] * sy);
        if (!g2) continue;
        matches.push([g1.x, g1.z, g2.x, g2.z]);
      }
    }
    this.lastPatches = matches.length;
    this.prev.set(luma);
    if (matches.length < V.minInliers) { this.speed *= 0.97; return m; }

    const mx = median(matches.map((q) => q[2] - q[0])), mz = median(matches.map((q) => q[3] - q[1]));
    const inl = matches.filter((q) => Math.abs(q[2] - q[0] - mx) < V.outlierM && Math.abs(q[3] - q[1] - mz) < V.outlierM);
    if (inl.length < V.minInliers) { this.speed *= 0.97; return m; }
    // Modèle "voiture" (pas de glissement latéral) : rotation φ autour de
    // l'essieu arrière (à L derrière la caméra) + avance d. Petits angles :
    //   dx ≈ −φ·(z + L)      dz ≈ φ·x − d
    // Moindres carrés linéaires sur (φ, d) : système 2x2.
    const L = V.pivotBehindM;
    let a11 = 0, a12 = 0, a22 = 0, g1 = 0, g2 = 0;
    for (const q of inl) {
      const x = q[0], z = q[1] + L, dx = q[2] - q[0], dz = q[3] - q[1];
      // résidus : rx = dx + φ·z ; rz = dz − φ·x + d   → jacobiens (z, 0) et (−x, 1)
      a11 += z * z + x * x; a12 += -x; a22 += 1;
      g1 += z * dx - x * dz; g2 += dz;
    }
    const n = inl.length, det = a11 * a22 - a12 * a12;
    if (Math.abs(det) < 1e-9) { this.speed *= 0.97; return m; }
    const phi = clamp(-(a22 * g1 - a12 * g2) / det, -0.3, 0.3);
    const d = -(-a12 * g1 + a11 * g2) / det;
    m.c = Math.cos(phi); m.s = Math.sin(phi);
    // p' = R·(p + (0,L)) − (0,L) − (0,d)
    m.bx = -m.s * L;
    m.bz = m.c * L - L - d;
    m.inliers = n; m.valid = true;
    if (m.dt > 1e-3) {
      let v = m.forward / m.dt;
      if (v < 0) v = 0;
      if (v > 15) v = this.speed;
      this.speed += V.speedSmooth * (v - this.speed);
    }
    return m;
  }
}
