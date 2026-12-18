// =============================================================================
//  WaveEffect — étourdissement : ondes circulaires depuis le centre,
//  tourbillon (spirale) plus fort au centre qui change de sens, pulsation
//  radiale, ondulation horizontale et double vision (image fantôme tournée).
//  Surimpression cartoon : étoiles qui tournent au-dessus de l'image.
// =============================================================================
import { CONFIG } from '../config.js';
import { TAU } from '../core/util.js';

export class WaveEffect {
  get glslUniforms() { return 'uniform float uWave, uWaveAmp, uWaveFreq, uWaveSpeed, uSwirl, uPulse, uWobble, uGhost;'; }

  get glslFunctions() {
    return `
void waveWarp(inout vec2 c, inout vec2 g, float R){
  g = c;
  if (uWave <= 0.0) return;
  float r = length(c), a = atan(c.y, c.x), rho = r / R;
  float swirl = uSwirl * uWave * (1.0 - rho) * (1.0 - rho) * sin(uTime * 0.9);
  float ang = swirl + uWaveAmp * uWave * sin(r * uWaveFreq - uTime * uWaveSpeed);
  float rr = r * (1.0 + uPulse * uWave * sin(r * uWaveFreq * 0.5 - uTime * uWaveSpeed * 0.8));
  float wob = uWobble * uWave * sin(c.y * 20.0 + uTime * uWaveSpeed * 1.3);
  c = vec2(cos(a + ang), sin(a + ang)) * rr + vec2(wob, 0.0);
  float ga = a + ang + uGhost * uWave * sin(uTime * 2.1);
  g = vec2(cos(ga), sin(ga)) * rr - vec2(wob, 0.0);
}`;
  }

  setUniforms(gl, u, I) {
    const P = CONFIG.fx.wave;
    gl.uniform1f(u.uWave, I);
    gl.uniform1f(u.uWaveAmp, P.amplitude);
    gl.uniform1f(u.uWaveFreq, P.frequency);
    gl.uniform1f(u.uWaveSpeed, P.speed);
    gl.uniform1f(u.uSwirl, P.swirl);
    gl.uniform1f(u.uPulse, P.pulse);
    gl.uniform1f(u.uWobble, P.wobble);
    gl.uniform1f(u.uGhost, P.ghost ? 0.24 : 0);
  }

  overlay(ctx, r, I, now) {
    if (I < 0.3) return;
    const t = now * 0.004, n = 5;
    for (let i = 0; i < n; ++i) {
      const a = t + (i * TAU) / n;
      const x = r.x + r.w * (0.5 + Math.cos(a) * 0.22), y = r.y + r.h * (0.2 + Math.sin(a) * 0.05);
      const s = (r.h / 240) * (5 + 3 * (Math.sin(a) + 1) * I);
      star(ctx, x, y, s, a, i % 2 ? '#ffdc00' : '#ffffff');
    }
  }
}

export function star(ctx, x, y, s, rot, fill) {
  ctx.beginPath();
  for (let k = 0; k < 10; ++k) {
    const ang = rot + (k * Math.PI) / 5 - Math.PI / 2, rr = k % 2 ? s * 0.45 : s;
    ctx.lineTo(x + Math.cos(ang) * rr, y + Math.sin(ang) * rr);
  }
  ctx.closePath();
  ctx.lineJoin = 'round'; ctx.lineWidth = Math.max(1.5, s * 0.3); ctx.strokeStyle = '#140c28';
  ctx.stroke(); ctx.fillStyle = fill; ctx.fill();
}
