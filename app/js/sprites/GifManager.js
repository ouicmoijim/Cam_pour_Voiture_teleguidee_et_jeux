// =============================================================================
//  GifManager — animations du jeu = suites de 3-4 PNG (décodées par le
//  navigateur, aucune conversion nécessaire).
//
//  Ajouter une animation : mettre les PNG dans app/sprites/<nom>/ et une
//  entrée dans app/sprites/manifest.json :
//    "coin": { "frames": ["coin/1.png", "coin/2.png", "coin/3.png"], "ms": 120,
//              "loop": true, "pingpong": false, "anchor": "bottom" }
//  "anchor" = point posé au sol : "bottom" (objet debout) ou "center" (à plat).
//  Si un fichier manque, un placeholder procédural (TEST SEULEMENT) est dessiné.
// =============================================================================
import { TAU } from '../core/util.js';

const INK = '#140c28';

export class AnimatedSprite {
  constructor(name, frames, durations, opts = {}) {
    this.name = name;
    this.frames = frames;                    // HTMLImageElement | HTMLCanvasElement
    this.w = frames[0].width; this.h = frames[0].height;
    this.durations = durations;
    this.loop = opts.loop !== false;
    this.pingpong = !!opts.pingpong;
    this.anchorX = this.w / 2;
    this.anchorY = opts.anchor === 'center' ? this.h / 2 : this.h - 1;
    this.placeholder = !!opts.placeholder;
    this.seq = [...frames.keys()];
    if (this.pingpong) for (let i = frames.length - 2; i >= 1; --i) this.seq.push(i);
    this.totalMs = this.seq.reduce((s, i) => s + durations[i], 0);
  }
  frameAt(t) {
    if (this.frames.length <= 1 || !this.totalMs) return this.frames[0];
    if (!this.loop && t >= this.totalMs) return this.frames[this.frames.length - 1];
    t %= this.totalMs;
    for (const i of this.seq) { if (t < this.durations[i]) return this.frames[i]; t -= this.durations[i]; }
    return this.frames[0];
  }
}

function loadImage(url) {
  return new Promise((res, rej) => { const im = new Image(); im.onload = () => res(im); im.onerror = rej; im.src = url; });
}

export class GifManager {
  constructor(base = 'sprites/') { this.base = base; this.sprites = new Map(); }

  async load() {
    let manifest = {};
    try { manifest = await (await fetch(this.base + 'manifest.json', { cache: 'no-cache' })).json(); } catch (e) { manifest = {}; }
    await Promise.all(Object.entries(manifest).map(async ([name, def]) => {
      if (name.startsWith('_') || !Array.isArray(def.frames)) return;
      try {
        const frames = await Promise.all(def.frames.map((f) => loadImage(this.base + f)));
        const ms = def.frames.map((_, i) => (Array.isArray(def.ms) ? def.ms[i] : def.ms) || 120);
        this.sprites.set(name, new AnimatedSprite(name, frames, ms, def));
      } catch (e) {
        console.info(`[GIF] '${name}' : images absentes → placeholder`);
      }
    }));
  }

  get(name) { return this.sprites.get(name) || null; }

  // Renvoie le sprite, ou génère un placeholder de test s'il n'existe pas.
  ensure(name, shape, size = 32) {
    if (!this.sprites.has(name)) this.sprites.set(name, makePlaceholder(name, shape, size));
    return this.sprites.get(name);
  }
}

// -------------------------------------------------------------- Placeholders --
function makePlaceholder(name, shape, S) {
  const frames = [];
  for (let f = 0; f < 4; ++f) {
    const c = document.createElement('canvas'); c.width = S; c.height = S;
    const g = c.getContext('2d'); const cx = S / 2, cy = S / 2, r = S / 2 - 2;
    g.lineJoin = 'round'; g.lineWidth = 2; g.strokeStyle = INK;
    if (shape === 'coin') {
      const k = Math.max(0.12, Math.abs(Math.cos((f * Math.PI) / 4)));
      g.fillStyle = '#ffb414'; g.beginPath(); g.ellipse(cx, cy, r * k, r, 0, 0, TAU); g.fill(); g.stroke();
      g.fillStyle = '#ffdc00'; g.beginPath(); g.ellipse(cx - r * k * 0.25, cy - r * 0.25, r * k * 0.45, r * 0.45, 0, 0, TAU); g.fill();
    } else if (shape === 'itembox') {
      const cols = ['#00dcff', '#aa3cff', '#ff50c8', '#ffdc00'];
      g.fillStyle = cols[f]; g.beginPath(); g.roundRect(2, 2, S - 4, S - 4, 6); g.fill(); g.stroke();
      g.fillStyle = '#fff'; g.font = `900 ${S * 0.65}px system-ui`; g.textAlign = 'center'; g.textBaseline = 'middle';
      g.lineWidth = 3; g.strokeText('?', cx, cy + 1); g.fillText('?', cx, cy + 1);
    } else if (shape === 'hazard') {
      g.beginPath();
      for (let i = 0; i < 12; ++i) {
        const a = (i / 12) * TAU + f * 0.26, rr = i % 2 ? r * 0.5 : r;
        g.lineTo(cx + Math.cos(a) * rr, cy + Math.sin(a) * rr);
      }
      g.closePath(); g.fillStyle = f % 2 ? '#f02832' : '#ff8c00'; g.fill(); g.stroke();
      g.fillStyle = '#ffdc00'; g.beginPath(); g.arc(cx, cy, r / 4, 0, TAU); g.fill();
    } else if (shape === 'glitchbug') {
      g.lineWidth = 5; g.strokeStyle = INK; g.beginPath(); g.arc(cx, cy, r * 0.75, 0, TAU); g.stroke();
      g.lineWidth = 3; g.strokeStyle = f % 2 ? '#00dcff' : '#3cdc3c'; g.beginPath(); g.arc(cx, cy, r * 0.75, 0, TAU); g.stroke();
      g.fillStyle = f % 2 ? '#3cdc3c' : '#00dcff'; g.fillRect(cx - 4 + (f - 2) * 2, cy - 4, 8, 8);
    } else if (shape === 'boostpad') {
      for (let k = 0; k < 3; ++k) {
        const y0 = S * 0.78 - k * S * 0.24 - (f % 2) * 2;
        g.lineWidth = 6; g.strokeStyle = INK; g.beginPath(); g.moveTo(4, y0 + 8); g.lineTo(cx, y0); g.lineTo(S - 4, y0 + 8); g.stroke();
        g.lineWidth = 3; g.strokeStyle = (k + f) % 3 ? '#ff8c00' : '#ffdc00'; g.stroke();
      }
    }
    frames.push(c);
  }
  return new AnimatedSprite(name, frames, [120, 120, 120, 120], { anchor: shape === 'boostpad' ? 'center' : 'bottom', placeholder: true });
}
