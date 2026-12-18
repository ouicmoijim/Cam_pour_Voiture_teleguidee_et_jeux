// =============================================================================
//  util.js — petites fonctions communes : bornes, interpolation, easing,
//  générateur aléatoire déterministe.
// =============================================================================
export const clamp = (v, lo, hi) => (v < lo ? lo : v > hi ? hi : v);
export const saturate = (t) => clamp(t, 0, 1);
export const lerp = (a, b, t) => a + (b - a) * t;
export const TAU = Math.PI * 2;

export const ease = {
  outCubic: (t) => 1 - (1 - t) ** 3,
  inCubic: (t) => t * t * t,
  outBack: (t) => { const c1 = 1.70158, c3 = c1 + 1, u = t - 1; return 1 + c3 * u * u * u + c1 * u * u; },
  outElastic: (t) => (t <= 0 ? 0 : t >= 1 ? 1 : 2 ** (-10 * t) * Math.sin((t * 10 - 0.75) * (TAU / 3)) + 1),
};

// xorshift32 : rapide et reproductible
export class Rng {
  constructor(seed = 0x9e3779b9) { this.s = seed >>> 0 || 0x9e3779b9; }
  next() { let s = this.s; s ^= s << 13; s ^= s >>> 17; s ^= s << 5; this.s = s >>> 0; return this.s; }
  uniform(lo = 0, hi = 1) { return lo + (hi - lo) * (this.next() / 4294967296); }
  range(lo, hi) { return lo + (this.next() % (hi - lo + 1)); }
  chance(p) { return this.uniform() < p; }
}

// Insertion triée sur place (petits tableaux)
export function median(arr) {
  const a = Array.from(arr).sort((x, y) => x - y);
  return a[a.length >> 1];
}
