// =============================================================================
//  GameUI — interface arcade façon cartoon, dessinée sur le calque HUD
//  (résolution de l'écran, donc nette sur téléphone comme sur PC).
//  Ancrages relatifs : s'adapte au portrait / paysage.
//  Contenu : score (compteur qui roule), pièces, combo, chrono, case d'objet
//  avec roulette, compteur de vitesse, barres de power-ups, popups de points,
//  bannières, feux de départ + compte à rebours, écran titre, écran d'arrivée.
// =============================================================================
import { CONFIG } from '../config.js';
import { clamp, saturate, ease, TAU } from '../core/util.js';
import { POWERUP_NAMES } from '../game/SpawnTable.js';
import { star } from '../effects/WaveEffect.js';

const INK = '#140c28';
const C = { yellow: '#ffdc00', orange: '#ff8c00', red: '#f02832', green: '#3cdc3c', cyan: '#00dcff', blue: '#1e5aff', pink: '#ff50c8', purple: '#aa3cff', white: '#ffffff' };
const FONT = '"Arial Black", "Segoe UI Black", Impact, system-ui, sans-serif';

export class GameUI {
  constructor() { this.shownScore = 0; this.showDebug = false; }

  // --------------------------------------------------------- primitives ----
  text(g, str, x, y, size, top, bottom = top, align = 'center', base = 'middle') {
    g.font = `900 ${size}px ${FONT}`;
    g.textAlign = align; g.textBaseline = base;
    g.lineJoin = 'round';
    g.lineWidth = Math.max(3, size * 0.22); g.strokeStyle = INK;
    g.strokeText(str, x, y + size * 0.06);
    g.strokeText(str, x, y);
    const gr = g.createLinearGradient(0, y - size / 2, 0, y + size / 2);
    gr.addColorStop(0, top); gr.addColorStop(1, bottom);
    g.fillStyle = gr; g.fillText(str, x, y);
  }

  panel(g, x, y, w, h, fill = 'rgba(20,12,40,0.72)', stroke = C.white) {
    const r = Math.min(h / 2, 14 * this.k);
    g.fillStyle = INK; g.beginPath(); g.roundRect(x, y + 3 * this.k, w, h, r); g.fill();
    g.fillStyle = fill; g.beginPath(); g.roundRect(x, y, w, h, r); g.fill();
    g.lineWidth = 2.5 * this.k; g.strokeStyle = stroke; g.stroke();
  }

  // -------------------------------------------------------------- rendu ----
  draw(g, W, H, s, now, info) {
    this.k = clamp(Math.min(W, H) / 400, 0.7, 2.2);
    const k = this.k, pad = 12 * k;
    this.shownScore += (s.score - this.shownScore) * 0.15;
    if (Math.abs(s.score - this.shownScore) < 0.5) this.shownScore = s.score;

    if (s.state === 'racing' || s.state === 'countdown') {
      this.scorePanel(g, pad, pad, s);
      this.timer(g, W / 2, pad, s);
      this.itemSlot(g, W - pad - 64 * k, pad, s, now);
      this.speedometer(g, W - pad - 70 * k, H - pad - 70 * k, s);
      this.powerBars(g, pad, H - pad, s);
    }
    for (const p of s.popups) this.popup(g, p, now, info);
    if (s.banner) this.banner(g, W, H, s.banner, now);
    if (s.state === 'countdown') this.countdown(g, W, H, s);
    if (s.state === 'title') this.title(g, W, H, s, now);
    if (s.state === 'finished') this.finish(g, W, H, s, now);
  }

  scorePanel(g, x, y, s) {
    const k = this.k;
    this.panel(g, x, y, 150 * k, 70 * k);
    this.text(g, String(Math.round(this.shownScore)).padStart(5, '0'), x + 12 * k, y + 22 * k, 26 * k, C.yellow, C.orange, 'left');
    // pièce + compteur
    const cx = x + 22 * k, cy = y + 52 * k, r = 9 * k;
    g.fillStyle = C.orange; g.beginPath(); g.arc(cx, cy, r, 0, TAU); g.fill();
    g.lineWidth = 2 * k; g.strokeStyle = INK; g.stroke();
    g.fillStyle = C.yellow; g.beginPath(); g.arc(cx - 2 * k, cy - 2 * k, r * 0.55, 0, TAU); g.fill();
    this.text(g, 'x' + s.coins, cx + 16 * k, cy, 18 * k, C.white, C.white, 'left');
    if (s.combo >= 2) this.text(g, 'COMBO X' + Math.min(s.combo, 5), x + 150 * k + 10 * k, y + 22 * k, 18 * k, C.pink, C.purple, 'left');
  }

  timer(g, cx, y, s) {
    const k = this.k, t = Math.ceil(s.timeLeft / 1000), m = Math.floor(t / 60), sec = String(t % 60).padStart(2, '0');
    const hurry = s.state === 'racing' && t <= 10;
    const sz = (hurry ? 30 + 4 * Math.abs(Math.sin(s.elapsed / 160)) : 28) * k;
    this.panel(g, cx - 56 * k, y, 112 * k, 44 * k);
    this.text(g, `${m}:${sec}`, cx, y + 23 * k, sz, hurry ? C.red : C.white, hurry ? C.orange : C.cyan);
  }

  itemSlot(g, x, y, s, now) {
    const k = this.k, S = 64 * k;
    this.panel(g, x, y, S, S, 'rgba(20,12,40,0.72)', s.held ? C.yellow : C.white);
    const name = s.roulette ? s.rouletteShow : s.held;
    if (name) this.itemIcon(g, name, x + S / 2, y + S / 2, S * 0.36, now);
    if (s.held && !s.roulette) this.text(g, 'ESPACE / OBJET', x + S / 2, y + S + 12 * k, 10 * k, C.white);
  }

  itemIcon(g, name, cx, cy, r, now) {
    g.lineWidth = 3 * this.k; g.strokeStyle = INK;
    if (name === 'turbo') {
      g.fillStyle = C.orange; g.beginPath();
      g.moveTo(cx - r * 0.3, cy - r); g.lineTo(cx + r * 0.6, cy - r * 0.1); g.lineTo(cx + r * 0.05, cy - r * 0.1);
      g.lineTo(cx + r * 0.3, cy + r); g.lineTo(cx - r * 0.6, cy + r * 0.1); g.lineTo(cx - r * 0.05, cy + r * 0.1); g.closePath();
      g.stroke(); g.fill();
    } else if (name === 'shield') {
      g.fillStyle = C.cyan; g.beginPath();
      g.moveTo(cx, cy - r); g.lineTo(cx + r * 0.85, cy - r * 0.6); g.lineTo(cx + r * 0.7, cy + r * 0.3);
      g.lineTo(cx, cy + r); g.lineTo(cx - r * 0.7, cy + r * 0.3); g.lineTo(cx - r * 0.85, cy - r * 0.6); g.closePath();
      g.stroke(); g.fill();
      g.fillStyle = C.white; g.beginPath(); g.arc(cx - r * 0.25, cy - r * 0.3, r * 0.18, 0, TAU); g.fill();
    } else if (name === 'mega') {
      star(g, cx, cy, r, now * 0.003, C.pink);
      this.text(g, 'X2', cx, cy + 1, r * 0.8, C.white);
    }
  }

  speedometer(g, cx, cy, s) {
    const k = this.k, R = 60 * k, a0 = Math.PI * 0.8, a1 = Math.PI * 2.2;
    g.fillStyle = INK; g.beginPath(); g.arc(cx, cy + 3 * k, R, 0, TAU); g.fill();
    g.fillStyle = 'rgba(20,12,40,0.75)'; g.beginPath(); g.arc(cx, cy, R, 0, TAU); g.fill();
    g.lineWidth = 2.5 * k; g.strokeStyle = C.white; g.stroke();
    // arc coloré (vert → jaune → rouge)
    const segs = 24;
    for (let i = 0; i < segs; ++i) {
      const t0 = i / segs, t1 = (i + 1) / segs;
      g.strokeStyle = t0 < 0.5 ? C.green : t0 < 0.8 ? C.yellow : C.red;
      g.globalAlpha = t0 <= s.speedRatio ? 1 : 0.25;
      g.lineWidth = 9 * k; g.beginPath(); g.arc(cx, cy, R - 12 * k, a0 + (a1 - a0) * t0, a0 + (a1 - a0) * t1 - 0.02); g.stroke();
    }
    g.globalAlpha = 1;
    const a = a0 + (a1 - a0) * s.speedRatio;
    g.lineCap = 'round';
    g.strokeStyle = INK; g.lineWidth = 7 * k; g.beginPath(); g.moveTo(cx, cy); g.lineTo(cx + Math.cos(a) * (R - 18 * k), cy + Math.sin(a) * (R - 18 * k)); g.stroke();
    g.strokeStyle = C.red; g.lineWidth = 3.5 * k; g.stroke();
    g.lineCap = 'butt';
    g.fillStyle = C.white; g.beginPath(); g.arc(cx, cy, 6 * k, 0, TAU); g.fill();
    this.text(g, String(Math.round(s.kmh)), cx, cy + 26 * k, 22 * k, C.white, C.cyan);
    this.text(g, 'KM/H', cx, cy + 44 * k, 10 * k, C.yellow);
  }

  powerBars(g, x, yBottom, s) {
    const k = this.k, bars = [];
    if (s.turboLeft > 0) bars.push(['TURBO', s.turboLeft / 3000, C.orange]);
    if (s.shieldLeft > 0) bars.push(['BOUCLIER', s.shieldLeft / 6000, C.cyan]);
    if (s.megaLeft > 0) bars.push(['MEGA X2', s.megaLeft / 8000, C.pink]);
    if (s.stunLeft > 0) bars.push(['ETOURDI', s.stunLeft / 2500, C.red]);
    bars.forEach(([label, f, col], i) => {
      const y = yBottom - (i + 1) * 30 * k, w = 140 * k, h = 22 * k;
      this.panel(g, x, y, w, h);
      g.fillStyle = col; g.beginPath(); g.roundRect(x + 4 * k, y + 4 * k, (w - 8 * k) * saturate(f), h - 8 * k, 6 * k); g.fill();
      this.text(g, label, x + w / 2, y + h / 2, 12 * k, C.white);
    });
  }

  popup(g, p, now, info) {
    const t = (now - p.start) / 900, k = this.k;
    const pt = info.toScreen(p.x, p.y);
    g.globalAlpha = 1 - t * t;
    this.text(g, p.text, pt.x, pt.y - 40 * k * ease.outCubic(t), 22 * k * (1 + 0.3 * Math.sin(t * Math.PI)), C.white, p.color);
    g.globalAlpha = 1;
  }

  banner(g, W, H, b, now) {
    const t = saturate((now - b.start) / b.dur), k = this.k;
    const sc = t < 0.3 ? ease.outElastic(t / 0.3) : 1;
    const a = t > 0.8 ? 1 - (t - 0.8) / 0.2 : 1;
    g.save(); g.globalAlpha = a; g.translate(W / 2, H * 0.36); g.scale(sc, sc); g.rotate(-0.05);
    this.text(g, b.text, 0, 0, 54 * k, b.top, b.bottom);
    g.restore();
  }

  countdown(g, W, H, s) {
    const k = this.k, step = Math.floor(s.elapsed / 1200), local = (s.elapsed % 1200) / 1200;
    // feux de départ
    const n = 3, r = 16 * k, gap = 44 * k, x0 = W / 2 - gap, y = H * 0.2;
    this.panel(g, x0 - 30 * k, y - 28 * k, gap * 2 + 60 * k, 56 * k, 'rgba(20,12,40,0.9)');
    for (let i = 0; i < n; ++i) {
      const on = i <= step;
      g.fillStyle = on ? (step >= 2 ? C.green : C.red) : '#3a2c4a';
      g.beginPath(); g.arc(x0 + i * gap, y, r, 0, TAU); g.fill();
      g.lineWidth = 3 * k; g.strokeStyle = INK; g.stroke();
      if (on) { g.fillStyle = 'rgba(255,255,255,0.6)'; g.beginPath(); g.arc(x0 + i * gap - r * 0.3, y - r * 0.3, r * 0.3, 0, TAU); g.fill(); }
    }
    const label = ['3', '2', '1'][step];
    if (label) {
      const sc = 1.6 - 0.6 * ease.outBack(Math.min(1, local * 2));
      g.save(); g.globalAlpha = 1 - Math.max(0, local - 0.7) / 0.3; g.translate(W / 2, H * 0.5); g.scale(sc, sc);
      this.text(g, label, 0, 0, 110 * k, C.yellow, C.red);
      g.restore();
    }
  }

  title(g, W, H, s, now) {
    const k = this.k;
    g.fillStyle = 'rgba(20,12,40,0.45)'; g.fillRect(0, 0, W, H);
    const word = 'KART CAM', size = 64 * k;
    g.font = `900 ${size}px ${FONT}`;
    const total = g.measureText(word).width;
    let x = W / 2 - total / 2;
    for (let i = 0; i < word.length; ++i) {
      const ch = word[i], w = g.measureText(ch).width;
      const y = H * 0.32 + Math.sin(now * 0.004 + i * 0.6) * 8 * k;
      this.text(g, ch, x + w / 2, y, size, i % 2 ? C.yellow : C.orange, i % 2 ? C.orange : C.red);
      g.font = `900 ${size}px ${FONT}`;
      x += w;
    }
    this.text(g, 'RECORD ' + s.best, W / 2, H * 0.48, 22 * k, C.cyan, C.blue);
    if (Math.floor(now / 500) % 2) this.text(g, 'TOUCHE  START  OU  ENTREE', W / 2, H * 0.62, 20 * k, C.white, C.yellow);
  }

  finish(g, W, H, s, now) {
    const k = this.k, t = saturate(s.elapsed / 700);
    // bandeau à damier
    const cell = 18 * k, y0 = H * 0.18 - (1 - ease.outCubic(t)) * H * 0.4;
    for (let r = 0; r < 2; ++r) for (let c = 0; c * cell < W; ++c) {
      g.fillStyle = (r + c) % 2 ? INK : C.white; g.fillRect(c * cell, y0 + r * cell, cell, cell);
    }
    this.text(g, 'ARRIVEE !', W / 2, y0 + cell * 4, 60 * k * (0.6 + 0.4 * ease.outElastic(t)), C.yellow, C.red);
    const pw = Math.min(W * 0.8, 360 * k), ph = 170 * k, px = W / 2 - pw / 2, py = H * 0.45;
    g.globalAlpha = t; this.panel(g, px, py, pw, ph, 'rgba(20,12,40,0.88)');
    this.text(g, 'SCORE  ' + s.score, W / 2, py + 34 * k, 30 * k, C.yellow, C.orange);
    this.text(g, 'PIECES  ' + s.coins, W / 2, py + 74 * k, 22 * k, C.white, C.cyan);
    this.text(g, s.newBest ? 'NOUVEAU RECORD !' : 'RECORD  ' + s.best, W / 2, py + 110 * k, 22 * k, s.newBest ? C.pink : C.cyan, s.newBest ? C.purple : C.blue);
    if (Math.floor(now / 500) % 2) this.text(g, 'START = REJOUER', W / 2, py + 146 * k, 16 * k, C.white);
    g.globalAlpha = 1;
    if (s.newBest) for (let i = 0; i < 8; ++i) {
      const a = now * 0.002 + (i * TAU) / 8;
      star(g, W / 2 + Math.cos(a) * pw * 0.55, py + ph / 2 + Math.sin(a) * ph * 0.7, 9 * k, a, i % 2 ? C.yellow : C.pink);
    }
  }
}

export { POWERUP_NAMES, CONFIG };
