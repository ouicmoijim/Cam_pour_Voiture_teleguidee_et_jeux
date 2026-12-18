// =============================================================================
//  SpeedEffect — sensation de vitesse : fisheye centré (le centre grossit,
//  r_src = r·(1 − s·(1 − ρ²)), bord fixe), flou radial en périphérie,
//  vignettage, et lignes de vitesse qui filent vers les bords.
//  L'intensité suit la vitesse estimée (setBase) + les turbos (trigger).
// =============================================================================
import { CONFIG } from '../config.js';
import { Rng, TAU } from '../core/util.js';

export class SpeedEffect {
  constructor() {
    this.rng = new Rng(4242);
    this.lines = Array.from({ length: CONFIG.fx.speed.lines }, () => ({ alive: false, angle: 0, rho: 0, len: 0, speed: 0 }));
    this.last = 0;
  }

  get glslUniforms() { return 'uniform float uSpeed, uBulge, uBlur, uVignette;'; }

  get glslFunctions() {
    return `
void speedWarp(inout vec2 c, float R, inout float vig){
  if (uSpeed <= 0.0) return;
  float rho = clamp(length(c) / R, 0.0, 1.0);
  c *= 1.0 - uBulge * uSpeed * (1.0 - rho * rho);
  vig = max(vig, uVignette * uSpeed * rho * rho * rho);
}
vec3 speedSample(vec2 c, float R){
  vec2 uv = vec2(c.x / uAspect, c.y) + 0.5;
  vec3 col = glitchSample(uv);
  if (uSpeed > 0.0) {
    float rho = clamp(length(c) / R, 0.0, 1.0);
    float b = uBlur * uSpeed * max(0.0, (rho - 0.45) / 0.55);
    if (b > 0.0005) {
      vec2 dir = normalize(c + vec2(1e-5));
      vec2 d = vec2(dir.x / uAspect, dir.y) * b;
      col = (col + glitchSample(uv - d) + glitchSample(uv - 2.0 * d)) / 3.0;
    }
  }
  return col;
}`;
  }

  setUniforms(gl, u, I, now) {
    const P = CONFIG.fx.speed;
    gl.uniform1f(u.uSpeed, I);
    gl.uniform1f(u.uBulge, P.bulge);
    gl.uniform1f(u.uBlur, P.blur);
    gl.uniform1f(u.uVignette, P.vignette);
    // animation des lignes (naissent au milieu, accélèrent vers les bords)
    const dt = this.last ? Math.min((now - this.last) / 1000, 0.1) : 0;
    this.last = now;
    for (const l of this.lines) {
      if (!l.alive || l.rho > 1.15) {
        l.alive = this.rng.chance(0.3 + 0.7 * I);
        l.angle = this.rng.uniform(0, TAU);
        l.rho = this.rng.uniform(0.3, 0.65);
        l.len = this.rng.uniform(0.06, 0.12) + 0.18 * I;
        l.speed = this.rng.uniform(1.2, 2.4);
        continue;
      }
      l.rho += dt * l.speed * (1 + 3 * I) * (0.4 + l.rho);
    }
  }

  overlay(ctx, r, I) {
    if (I < 0.15) return;
    const cx = r.x + r.w / 2, cy = r.y + r.h / 2, R = Math.hypot(r.w, r.h) / 2;
    ctx.strokeStyle = '#ffffff';
    ctx.lineCap = 'round';
    for (const l of this.lines) {
      if (!l.alive) continue;
      const ca = Math.cos(l.angle), sa = Math.sin(l.angle), r0 = l.rho * R, r1 = (l.rho + l.len) * R;
      ctx.globalAlpha = 0.25 + 0.55 * I;
      ctx.lineWidth = (r.h / 240) * (1 + 2 * l.rho * I);
      ctx.beginPath(); ctx.moveTo(cx + ca * r0, cy + sa * r0); ctx.lineTo(cx + ca * r1, cy + sa * r1); ctx.stroke();
    }
    ctx.globalAlpha = 1;
  }
}
