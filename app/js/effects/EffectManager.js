// =============================================================================
//  EffectManager — effets plein écran sur la carte graphique (WebGL).
//  Les trois effets sont combinés dans UN SEUL passage de shader (rapide même
//  sur un téléphone d'entrée de gamme). Chaque effet a une intensité 0-1 :
//   • trigger(nom, i, durée, attaque, relâche) → impulsion temporisée
//   • setBase(nom, i)                          → niveau continu (ex. vitesse)
//  C'est ici que se branchera le futur "provocateur".
//  Les surimpressions (lignes de vitesse, étoiles, macro-blocs) sont dessinées
//  en 2D par drawOverlays() sur le calque du HUD.
//  Sans WebGL : l'image est affichée sans effets (repli 2D).
// =============================================================================
import { CONFIG } from '../config.js';
import { Rng, TAU } from '../core/util.js';
import { GlitchEffect } from './GlitchEffect.js';
import { WaveEffect } from './WaveEffect.js';
import { SpeedEffect } from './SpeedEffect.js';

const VERT = `
attribute vec2 aPos; varying vec2 vUv;
void main(){ vUv = vec2(aPos.x * 0.5 + 0.5, 0.5 - aPos.y * 0.5); gl_Position = vec4(aPos, 0.0, 1.0); }`;

export class EffectManager {
  constructor(canvas) {
    this.canvas = canvas;
    this.effects = { wave: new WaveEffect(), speed: new SpeedEffect(), glitch: new GlitchEffect() };
    this.slots = {};
    for (const k of Object.keys(this.effects)) this.slots[k] = { base: 0, peak: 0, start: 0, attack: 0, hold: 0, release: 0, current: 0, enabled: true };
    this.rng = new Rng(12345);
    this.gl = canvas.getContext('webgl', { antialias: false, premultipliedAlpha: false, preserveDrawingBuffer: false });
    this.ctx2d = null;
    if (this.gl) this.initGL(); else this.ctx2d = canvas.getContext('2d');
    this.rect = { x: 0, y: 0, w: 1, h: 1 };
  }

  get webgl() { return !!this.gl; }

  initGL() {
    const gl = this.gl;
    const frag = `precision mediump float;\nvarying vec2 vUv;\nuniform sampler2D uTex;\nuniform vec2 uScale, uOffset;\n` +
      `uniform float uTime, uAspect, uSeed;\n` +
      Object.values(this.effects).map((e) => e.glslUniforms).join('\n') + '\n' +
      `float hash(float n){ return fract(sin(n) * 43758.5453); }\n` +
      `vec3 tex(vec2 uv){ return texture2D(uTex, clamp(uv, 0.001, 0.999)).rgb; }\n` +
      // ordre imposé par les dépendances GLSL : glitch ← speed ; wave indépendant
      [this.effects.glitch, this.effects.wave, this.effects.speed].map((e) => e.glslFunctions).join('\n') + `
void main(){
  vec2 uv = (vUv - uOffset) / uScale;
  if (uv.x < 0.0 || uv.x > 1.0 || uv.y < 0.0 || uv.y > 1.0) { gl_FragColor = vec4(0.06, 0.04, 0.1, 1.0); return; }
  vec2 c = uv - 0.5; c.x *= uAspect;              // coordonnées isotropes centrées
  float R = length(vec2(0.5 * uAspect, 0.5));
  vec2 ghost = c;
  waveWarp(c, ghost, R);
  float vig = 0.0;
  speedWarp(c, R, vig);
  speedWarp(ghost, R, vig);
  vec3 col = speedSample(c, R);
  if (uWave > 0.4) col = mix(col, speedSample(ghost, R), 0.5);
  col *= 1.0 - vig;
  gl_FragColor = vec4(col, 1.0);
}`;
    const sh = (type, src) => {
      const s = gl.createShader(type); gl.shaderSource(s, src); gl.compileShader(s);
      if (!gl.getShaderParameter(s, gl.COMPILE_STATUS)) throw new Error(gl.getShaderInfoLog(s) + '\n' + src);
      return s;
    };
    const p = gl.createProgram();
    gl.attachShader(p, sh(gl.VERTEX_SHADER, VERT));
    gl.attachShader(p, sh(gl.FRAGMENT_SHADER, frag));
    gl.linkProgram(p);
    if (!gl.getProgramParameter(p, gl.LINK_STATUS)) throw new Error(gl.getProgramInfoLog(p));
    this.prog = p; gl.useProgram(p);
    const buf = gl.createBuffer();
    gl.bindBuffer(gl.ARRAY_BUFFER, buf);
    gl.bufferData(gl.ARRAY_BUFFER, new Float32Array([-1, -1, 1, -1, -1, 1, 1, 1]), gl.STATIC_DRAW);
    const loc = gl.getAttribLocation(p, 'aPos');
    gl.enableVertexAttribArray(loc);
    gl.vertexAttribPointer(loc, 2, gl.FLOAT, false, 0, 0);
    this.tex = gl.createTexture();
    gl.bindTexture(gl.TEXTURE_2D, this.tex);
    const filt = CONFIG.display.pixelated ? gl.NEAREST : gl.LINEAR;
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MIN_FILTER, filt);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_MAG_FILTER, filt);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_S, gl.CLAMP_TO_EDGE);
    gl.texParameteri(gl.TEXTURE_2D, gl.TEXTURE_WRAP_T, gl.CLAMP_TO_EDGE);
    this.u = {};
    const n = gl.getProgramParameter(p, gl.ACTIVE_UNIFORMS);
    for (let i = 0; i < n; ++i) { const info = gl.getActiveUniform(p, i); this.u[info.name] = gl.getUniformLocation(p, info.name); }
  }

  // ------------------------------------------------------------ commandes --
  trigger(name, intensity, durMs, attackMs = 150, releaseMs = 450) {
    const s = this.slots[name]; if (!s) return;
    Object.assign(s, { peak: intensity, start: performance.now(), attack: attackMs, hold: Math.max(0, durMs - attackMs), release: releaseMs });
  }
  setBase(name, i) { if (this.slots[name]) this.slots[name].base = i; }
  stop(name) { const s = this.slots[name]; if (s) { s.peak = 0; s.base = 0; } }
  stopAll() { for (const k in this.slots) this.stop(k); }
  intensity(name) { return this.slots[name]?.current || 0; }

  evaluate(s, now) {
    let env = 0;
    if (s.peak > 0) {
      const e = now - s.start;
      if (e < s.attack) env = (s.peak * e) / s.attack;
      else if (e < s.attack + s.hold) env = s.peak;
      else if (e < s.attack + s.hold + s.release) env = s.peak * (1 - (e - s.attack - s.hold) / s.release);
    }
    return s.enabled ? Math.min(1, Math.max(env, s.base)) : 0;
  }

  // Zone de la vidéo à l'écran ('contain' ou 'cover')
  layout(vw, vh) {
    const W = this.canvas.width, H = this.canvas.height;
    const s = CONFIG.display.fit === 'cover' ? Math.max(W / vw, H / vh) : Math.min(W / vw, H / vh);
    const w = vw * s, h = vh * s;
    this.rect = { x: (W - w) / 2, y: (H - h) / 2, w, h };
    return this.rect;
  }

  // ---------------------------------------------------------------- rendu --
  render(source, now) {
    for (const [k, s] of Object.entries(this.slots)) s.current = this.evaluate(s, now);
    const vw = source.width, vh = source.height, r = this.layout(vw, vh);
    if (!this.gl) {
      const c = this.ctx2d; c.fillStyle = '#0f0a1a'; c.fillRect(0, 0, this.canvas.width, this.canvas.height);
      c.imageSmoothingEnabled = !CONFIG.display.pixelated; c.drawImage(source, r.x, r.y, r.w, r.h);
      return;
    }
    const gl = this.gl, u = this.u;
    gl.viewport(0, 0, this.canvas.width, this.canvas.height);
    gl.bindTexture(gl.TEXTURE_2D, this.tex);
    gl.texImage2D(gl.TEXTURE_2D, 0, gl.RGB, gl.RGB, gl.UNSIGNED_BYTE, source);
    gl.uniform2f(u.uScale, r.w / this.canvas.width, r.h / this.canvas.height);
    gl.uniform2f(u.uOffset, r.x / this.canvas.width, r.y / this.canvas.height);
    gl.uniform1f(u.uTime, now / 1000);
    gl.uniform1f(u.uAspect, vw / vh);
    for (const [k, fx] of Object.entries(this.effects)) fx.setUniforms(gl, u, this.slots[k].current, now);
    gl.drawArrays(gl.TRIANGLE_STRIP, 0, 4);
  }

  drawOverlays(ctx, now) {
    for (const [k, fx] of Object.entries(this.effects)) {
      const i = this.slots[k].current;
      if (i > 0.02) fx.overlay(ctx, this.rect, i, now);
    }
  }
}

export { TAU };
