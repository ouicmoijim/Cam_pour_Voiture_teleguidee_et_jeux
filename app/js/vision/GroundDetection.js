// =============================================================================
//  GroundDetection — reconnaissance du sol, légère et stable, sans IA.
//
//   1. Grille 80x60 cellules : couleur moyenne (Y, Cb, Cr) + texture locale.
//   2. Modèle de sol (gaussienne diagonale) appris en continu sur la "graine"
//      = bas-centre de l'image (juste devant la voiture), avec rejet des
//      valeurs aberrantes (un objet devant la voiture ne pollue pas le modèle).
//   3. Distance de Mahalanobis → probabilité ; luminance peu pondérée (ombres).
//      Aucun sol possible au-dessus de l'horizon géométrique de la caméra.
//   4. Lissage temporel + hystérésis → stabilité malgré les secousses.
//   5. Filtre majoritaire 3x3 puis croissance de région depuis le bas : seul
//      le sol relié à la voiture est gardé.
//   6. Frontière haute par colonne (médiane + lissage) = limites du sol.
// =============================================================================
import { CONFIG } from '../config.js';

export class GroundResult {
  constructor(W, H) {
    this.W = W; this.H = H;
    this.prob = new Uint8Array(W * H);
    this.mask = new Uint8Array(W * H);
    this.top = new Int16Array(W).fill(H);
    this.cellW = 1; this.cellH = 1;          // taille d'une cellule en px vidéo
    this.horizonRow = H; this.groundCount = 0; this.coverage = 0; this.confidence = 0;
    this.sceneLuma = 128; this.groundLuma = 128; this.groundRGB = [128, 128, 128];
    this.valid = false; this.frameId = 0;
  }
  cellIsGround(cx, cy) {
    if (cx < 0 || cy < 0 || cx >= this.W || cy >= this.H) return false;
    return this.mask[cy * this.W + cx] === 1 && cy >= this.top[cx];
  }
  pixelIsGround(u, v) { return this.cellIsGround(Math.floor(u / this.cellW), Math.floor(v / this.cellH)); }
  footprintIsGround(u, v, r) {
    return this.pixelIsGround(u, v) && this.pixelIsGround(u - r, v) && this.pixelIsGround(u + r, v) &&
      this.pixelIsGround(u, v - r / 2) && this.pixelIsGround(u, v + r / 2);
  }
}

export class GroundDetection {
  constructor() {
    const g = CONFIG.ground;
    this.W = g.gridW; this.H = g.gridH; const N = this.W * this.H;
    this.fY = new Uint8Array(N); this.fCb = new Uint8Array(N); this.fCr = new Uint8Array(N); this.fT = new Uint8Array(N);
    this.prob = new Uint8Array(N); this.bin = new Uint8Array(N); this.tmp = new Uint8Array(N);
    this.queue = new Uint16Array(N);
    this.topF = new Float32Array(this.W).fill(this.H);
    this.mean = [0, 0, 0, 0]; this.vari = [1, 1, 1, 1];
    this.modelInit = false; this.reinitCount = 0; this.frameId = 0;
    this.result = new GroundResult(this.W, this.H);
    this.lastMs = 0;
  }

  // À appeler quand la taille de la vidéo change.
  configure(cam) {
    this.cam = cam;
    this.result.cellW = cam.w / this.W;
    this.result.cellH = cam.h / this.H;
    const hv = cam.horizonV + CONFIG.ground.horizonMarginPx * (cam.h / 240);
    this.minRow = Math.min(this.H - 1, Math.max(0, Math.ceil(hv / this.result.cellH)));
  }

  resetModel() { this.modelInit = false; }

  // sampler.rgba = 160x120 RGBA ; sampler.luma = 160x120
  process(sampler) {
    const t0 = performance.now();
    this.features(sampler);
    const out = this.result;
    this.updateModel(out);
    this.classify();
    this.cleanup(out);
    this.boundaries(out);
    this.statistics(out);
    out.prob.set(this.prob);
    out.frameId = ++this.frameId;
    this.lastMs = performance.now() - t0;
    return out;
  }

  features(s) {
    const { W, H } = this, SW = s.w, d = s.rgba, L = s.luma;
    for (let cy = 0; cy < H; ++cy) {
      for (let cx = 0; cx < W; ++cx) {
        const i = cy * W + cx;
        const p0 = (cy * 2 * SW + cx * 2) * 4, p1 = p0 + 4, p2 = p0 + SW * 4, p3 = p2 + 4;
        const r = (d[p0] + d[p1] + d[p2] + d[p3]) >> 2;
        const g = (d[p0 + 1] + d[p1 + 1] + d[p2 + 1] + d[p3 + 1]) >> 2;
        const b = (d[p0 + 2] + d[p1 + 2] + d[p2 + 2] + d[p3 + 2]) >> 2;
        this.fY[i] = (77 * r + 150 * g + 29 * b) >> 8;
        this.fCb[i] = Math.max(0, Math.min(255, 128 + ((-43 * r - 85 * g + 128 * b) >> 8)));
        this.fCr[i] = Math.max(0, Math.min(255, 128 + ((128 * r - 107 * g - 21 * b) >> 8)));
        const l0 = cy * 2 * SW + cx * 2;
        const a = L[l0], bb = L[l0 + 1], c = L[l0 + SW], e = L[l0 + SW + 1];
        this.fT[i] = Math.abs(a - bb) + Math.abs(c - e) + Math.abs(a - c) + Math.abs(bb - e);
      }
    }
    // écart avec les voisins (bords d'objets)
    for (let cy = 0; cy < H; ++cy) {
      for (let cx = 0; cx < W; ++cx) {
        const i = cy * W + cx, y = this.fY[i];
        let t = this.fT[i];
        if (cx + 1 < W) t += Math.abs(y - this.fY[i + 1]);
        if (cy + 1 < H) t += Math.abs(y - this.fY[i + W]);
        this.fT[i] = t > 255 ? 255 : t;
      }
    }
  }

  dist2(i) {
    const g = CONFIG.ground, m = this.mean, v = this.vari;
    const dY = this.fY[i] - m[0], dCb = this.fCb[i] - m[1], dCr = this.fCr[i] - m[2];
    let dT = this.fT[i] - m[3]; if (dT < 0) dT = 0;     // plus lisse que le modèle : jamais pénalisé
    return g.wLuma * dY * dY / v[0] + g.wChroma * (dCb * dCb / v[1] + dCr * dCr / v[2]) + g.wTexture * dT * dT / v[3];
  }

  updateModel(out) {
    const g = CONFIG.ground, { W, H } = this;
    const c0 = Math.floor(W * (0.5 - g.seedHalfWidth)), c1 = Math.floor(W * (0.5 + g.seedHalfWidth));
    const s = [0, 0, 0, 0], s2 = [0, 0, 0, 0];
    let n = 0, total = 0;
    for (let r = H - g.seedRows; r < H; ++r) {
      for (let c = c0; c < c1; ++c) {
        const i = r * W + c; ++total;
        if (this.modelInit && this.dist2(i) > g.distOut) continue;
        const f = [this.fY[i], this.fCb[i], this.fCr[i], this.fT[i]];
        for (let k = 0; k < 4; ++k) { s[k] += f[k]; s2[k] += f[k] * f[k]; }
        ++n;
      }
    }
    const ratio = total ? n / total : 0;
    if (!this.modelInit) {
      if (!n) return;
      for (let k = 0; k < 4; ++k) {
        this.mean[k] = s[k] / n;
        this.vari[k] = Math.max((s2[k] / n - this.mean[k] ** 2) * 2, g.minVar[k]);
      }
      this.modelInit = true; this.reinitCount = 0; out.confidence = 1;
      return;
    }
    out.confidence = ratio;
    // le sol devant ne ressemble plus au modèle (autre pièce) → on réapprend
    if (ratio < g.reinitRatio) { if (++this.reinitCount > g.reinitFrames) this.modelInit = false; return; }
    this.reinitCount = 0;
    for (let k = 0; k < 4; ++k) {
      const m = s[k] / n, v = s2[k] / n - m * m;
      this.mean[k] += g.modelAlpha * (m - this.mean[k]);
      this.vari[k] = Math.max(this.vari[k] + g.modelAlpha * (v * 2 - this.vari[k]), g.minVar[k]);
    }
  }

  classify() {
    const g = CONFIG.ground, { W, H } = this, span = g.distOut - g.distIn, a = g.temporalAlpha;
    for (let r = 0; r < H; ++r) {
      for (let c = 0; c < W; ++c) {
        const i = r * W + c;
        let p = 0;
        if (r >= this.minRow && this.modelInit) {
          const d = this.dist2(i);
          p = d <= g.distIn ? 255 : d >= g.distOut ? 0 : (255 * (g.distOut - d)) / span;
        }
        const pr = this.prob[i] * (1 - a) + p * a;
        this.prob[i] = pr;
        this.bin[i] = pr > (this.bin[i] ? g.threshOff : g.threshOn) ? 1 : 0;
      }
    }
  }

  cleanup(out) {
    const { W, H } = this;
    for (let r = 0; r < H; ++r) {
      for (let c = 0; c < W; ++c) {
        let cnt = 0, tot = 0;
        for (let dr = -1; dr <= 1; ++dr) {
          const rr = r + dr; if (rr < 0 || rr >= H) continue;
          for (let dc = -1; dc <= 1; ++dc) {
            const cc = c + dc; if (cc < 0 || cc >= W) continue;
            cnt += this.bin[rr * W + cc]; ++tot;
          }
        }
        this.tmp[r * W + c] = cnt * 2 > tot ? 1 : 0;
      }
    }
    const mask = out.mask; mask.fill(0);
    let head = 0, tail = 0;
    const bottom = (H - 1) * W;
    for (let c = 0; c < W; ++c) if (this.tmp[bottom + c]) { mask[bottom + c] = 1; this.queue[tail++] = bottom + c; }
    while (head < tail) {
      const i = this.queue[head++], r = (i / W) | 0, c = i - r * W;
      if (c > 0 && this.tmp[i - 1] && !mask[i - 1]) { mask[i - 1] = 1; this.queue[tail++] = i - 1; }
      if (c < W - 1 && this.tmp[i + 1] && !mask[i + 1]) { mask[i + 1] = 1; this.queue[tail++] = i + 1; }
      if (r > 0 && this.tmp[i - W] && !mask[i - W]) { mask[i - W] = 1; this.queue[tail++] = i - W; }
      if (r < H - 1 && this.tmp[i + W] && !mask[i + W]) { mask[i + W] = 1; this.queue[tail++] = i + W; }
    }
  }

  boundaries(out) {
    const { W, H } = this, raw = new Int16Array(W);
    for (let c = 0; c < W; ++c) {
      let r = H - 1;
      if (!out.mask[r * W + c]) { raw[c] = H; continue; }
      while (r > 0 && out.mask[(r - 1) * W + c]) --r;
      raw[c] = r;
    }
    const win = [0, 0, 0, 0, 0];
    for (let c = 0; c < W; ++c) {
      for (let k = -2; k <= 2; ++k) win[k + 2] = raw[Math.min(W - 1, Math.max(0, c + k))];
      win.sort((a, b) => a - b);
      const target = win[2];
      // un obstacle qui apparaît est accepté vite, un sol qui se libère plus lentement
      const k = target > this.topF[c] ? 0.6 : CONFIG.ground.topSmooth;
      this.topF[c] += k * (target - this.topF[c]);
      out.top[c] = Math.round(this.topF[c]);
    }
    out.horizonRow = Array.from(out.top).sort((a, b) => a - b)[W >> 1];
  }

  statistics(out) {
    const { W } = this, N = W * this.H;
    let n = 0, sumY = 0, allY = 0, sR = 0, sG = 0, sB = 0;
    for (let i = 0; i < N; ++i) {
      allY += this.fY[i];
      const r = (i / W) | 0, c = i - r * W;
      if (out.mask[i] && r >= out.top[c]) {
        ++n; const y = this.fY[i], cb = this.fCb[i] - 128, cr = this.fCr[i] - 128;
        sumY += y;
        sR += y + 1.402 * cr; sG += y - 0.344 * cb - 0.714 * cr; sB += y + 1.772 * cb;
      }
    }
    out.groundCount = n;
    out.coverage = n / N;
    out.sceneLuma = allY / N;
    if (n) {
      out.groundLuma = sumY / n;
      out.groundRGB = [sR / n, sG / n, sB / n].map((v) => Math.max(0, Math.min(255, v | 0)));
    }
    out.valid = this.modelInit && n > W * 2;
  }
}
