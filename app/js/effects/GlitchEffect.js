// =============================================================================
//  GlitchEffect — perturbation numérique : bandes horizontales décalées,
//  séparation des canaux RGB, déchirures verticales, inversion, postérisation,
//  bruit, lignes perdues, lignes de balayage, macro-blocs corrompus.
//  Le motif est re-tiré au hasard toutes les 40-140 ms (saccades), plus vite
//  quand l'intensité monte. Tout le calcul par pixel est dans le shader.
// =============================================================================
import { CONFIG } from '../config.js';
import { Rng } from '../core/util.js';

export class GlitchEffect {
  constructor() { this.rng = new Rng(777); this.seed = 1; this.next = 0; this.blocks = []; }

  get glslUniforms() { return 'uniform float uGlitch, uGSeed, uGShift, uGSplit;'; }

  get glslFunctions() {
    return `
vec3 glitchSample(vec2 uv){
  if (uGlitch <= 0.0) return tex(uv);
  float bands = mix(8.0, 40.0, hash(uGSeed));
  float band = floor(uv.y * bands);
  float active = step(1.0 - (0.12 + 0.55 * uGlitch), hash(band * 13.1 + uGSeed * 7.7));
  uv.x += (hash(band + uGSeed * 3.3) - 0.5) * 2.0 * uGlitch * uGShift * active;
  uv.y += active * step(0.8, hash(band * 1.7 + uGSeed)) * (hash(band * 2.3 + uGSeed) - 0.5) * 0.15 * uGlitch;
  float split = uGlitch * uGSplit * (0.35 + 0.65 * active);
  vec3 col = vec3(tex(uv + vec2(split, 0.0)).r, tex(uv).g, tex(uv - vec2(split, 0.0)).b);
  float m = hash(band * 5.1 + uGSeed * 1.3);
  if (m < 0.08 * uGlitch * active) col = 1.0 - col;
  else if (m < 0.23 * uGlitch * active) col = floor(col * 4.0) / 4.0;
  if (hash(band * 9.7 + uGSeed) < 0.12 * uGlitch * active) {
    float n = hash(dot(floor(uv * vec2(160.0, 120.0)), vec2(12.9898, 78.233)) + uGSeed);
    if (n > 0.7) col = vec3(n);
  }
  if (hash(band * 3.9 + uGSeed) < 0.04 * uGlitch * active) col = vec3(0.0, 0.86, 1.0);
  if (uGlitch > 0.6 && mod(gl_FragCoord.y, 2.0) < 1.0) col *= 0.6;
  return col;
}`;
  }

  reseed(I) {
    const P = CONFIG.fx.glitch;
    this.seed = this.rng.uniform(0, 100);
    this.blocks = [];
    const n = Math.floor(I * 8 * this.rng.uniform());
    const cols = ['#ff50c8', '#00dcff', '#3cdc3c', '#000000', '#aa3cff'];
    for (let i = 0; i < n; ++i) {
      this.blocks.push({ x: this.rng.range(0, 39) / 40, y: this.rng.range(0, 29) / 30, w: this.rng.range(1, 6) / 40,
        h: this.rng.range(1, 3) / 30, c: cols[this.rng.next() % cols.length], a: this.rng.uniform(0.3, 0.8) });
    }
    return P;
  }

  setUniforms(gl, u, I, now) {
    const P = CONFIG.fx.glitch;
    if (I > 0 && now >= this.next) {
      this.reseed(I);
      this.next = now + (P.reseedMinMs + this.rng.uniform() * (P.reseedMaxMs - P.reseedMinMs)) * (1.6 - I);
    }
    gl.uniform1f(u.uGlitch, I);
    gl.uniform1f(u.uGSeed, this.seed);
    gl.uniform1f(u.uGShift, P.maxShift);
    gl.uniform1f(u.uGSplit, P.maxSplit);
  }

  overlay(ctx, r, I) {
    for (const b of this.blocks) {
      ctx.globalAlpha = b.a * I;
      ctx.fillStyle = b.c;
      ctx.fillRect(r.x + b.x * r.w, r.y + b.y * r.h, b.w * r.w, b.h * r.h);
    }
    ctx.globalAlpha = 1;
  }
}
