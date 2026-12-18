// =============================================================================
//  GameManager — logique de la course :
//   titre → compte à rebours → course chronométrée → arrivée → (rejouer)
//  Déplace les objets avec le mouvement estimé, les fait apparaître sur le sol,
//  gère ramassage, combos, roulette d'objets, pièges, power-ups, record
//  (localStorage), et déclenche les effets. Dessine le monde (objets au sol) ;
//  l'interface est dans ui/GameUI.js.
// =============================================================================
import { CONFIG } from '../config.js';
import { SPAWN_TABLE, POWERUPS, POWERUP_NAMES } from './SpawnTable.js';
import { RandomSpawner } from './RandomSpawner.js';
import { SpriteRenderer } from '../sprites/SpriteRenderer.js';
import { saturate, ease } from '../core/util.js';

const APPEAR_MS = 350, COLLECT_MS = 400, VANISH_MS = 450;
const C = { yellow: '#ffdc00', orange: '#ff8c00', red: '#f02832', green: '#3cdc3c', cyan: '#00dcff', blue: '#1e5aff', pink: '#ff50c8', purple: '#aa3cff' };

export class GameManager {
  constructor(gifs, fx) {
    this.gifs = gifs; this.fx = fx;
    this.spawner = new RandomSpawner(SPAWN_TABLE);
    this.sprites = SPAWN_TABLE.map((d) => gifs.ensure(d.sprite, d.shape, 32));
    this.ents = Array.from({ length: CONFIG.game.maxEntities }, () => ({ active: false }));
    this.popups = [];
    this.banner = null;
    this.best = Number(localStorage.getItem('kartcam.best') || 0);
    this.speed = 0;
    this.extSpeed = null;            // vitesse fournie par la voiture (volet "controle")
    this.decalLayer = document.createElement('canvas');
    this.maskCanvas = document.createElement('canvas');
    this.resetRace(0);
    this.enter('title', 0);
  }

  // ---------------------------------------------------------- commandes ----
  requestStart() { this.startReq = true; }
  requestUseItem() { this.useReq = true; }
  setExternalSpeed(ms) { this.extSpeed = ms; }

  resetRace(now) {
    for (const e of this.ents) e.active = false;
    this.popups = []; this.banner = null;
    Object.assign(this, { score: 0, coins: 0, combo: 0, lastCoin: -1e9, newBest: false, held: null, roulette: false,
      rouletteStart: 0, turboUntil: now, shieldUntil: now, megaUntil: now, stunUntil: now });
    this.fx?.stopAll();
  }

  enter(state, now) {
    this.state = state; this.stateStart = now;
    if (state === 'racing') { this.spawner.reset(now); this.say('GO!', C.green, C.yellow, 900, now); }
    if (state === 'finished') {
      if (this.score > this.best) { this.best = this.score; this.newBest = true; localStorage.setItem('kartcam.best', String(this.best)); }
      this.fx?.stopAll();
    }
  }

  // ------------------------------------------------------------- update ----
  // motion : Motion (null si pas de nouvelle image ce tour-ci)
  update(ground, cam, motion, voSpeed, now) {
    const G = CONFIG.game;
    const dt = this.lastMs ? Math.min((now - this.lastMs) / 1000, 0.2) : 0;
    this.lastMs = now;
    if (this.startReq) {
      this.startReq = false;
      if (this.state === 'title' || this.state === 'finished') { this.resetRace(now); this.enter('countdown', now); }
    }
    if (this.useReq) { this.useReq = false; if (this.state === 'racing') this.useItem(now); }

    const v = this.extSpeed ?? (G.simulatedMotion ? G.simSpeedMs : voSpeed);
    this.speed += 0.3 * (v - this.speed);

    if (G.simulatedMotion) this.move({ c: 1, s: 0, bx: 0, bz: -G.simSpeedMs * dt, angle: 0, apply(e) { e.z += this.bz; } });
    else if (motion) {
      if (motion.valid) this.move(motion);
      else this.move({ c: 1, s: 0, bx: 0, bz: -this.speed * motion.dt, angle: 0, apply(e) { e.z += this.bz; } });   // estime
    }

    if (this.state === 'countdown' && now - this.stateStart >= G.countdownMs) this.enter('racing', now);
    if (this.state === 'racing') {
      this.spawn(ground, cam, now);
      if (now - this.stateStart >= G.raceMs) this.enter('finished', now);
    }
    if (this.roulette && now - this.rouletteStart >= G.rouletteMs) {
      this.roulette = false;
      this.held = POWERUPS[this.spawner.rng.next() % POWERUPS.length];
      this.say(POWERUP_NAMES[this.held], C.cyan, C.blue, 900, now);
    }
    for (const e of this.ents) {
      if (!e.active) continue;
      const p = cam.groundToImage(e.x, e.z);
      const on = p && ground.pixelIsGround(p.u, p.v);
      e.vis += 0.25 * ((on ? 1 : 0.15) - e.vis);
    }
    this.updateEntities(now);

    let kmh = this.speed * 3.6 * G.speedDisplayScale;
    const turbo = this.turboUntil > now;
    if (turbo) kmh *= 1.35;
    let fxI = saturate((kmh - G.speedFxStartKmh) / (G.speedFxFullKmh - G.speedFxStartKmh));
    if (turbo) fxI = Math.max(fxI, 0.9);
    this.fx?.setBase('speed', this.state === 'racing' ? fxI : 0);
    this.kmh = kmh;
    this.popups = this.popups.filter((p) => now - p.start < 900);
    if (this.banner && now - this.banner.start > this.banner.dur) this.banner = null;
  }

  move(m) {
    const da = m.angle;
    for (const e of this.ents) if (e.active) { m.apply(e); e.rot += da; }
  }

  spawn(ground, cam, now) {
    const active = this.ents.filter((e) => e.active).length;
    if (!this.spawner.due(now, active)) return;
    const d = this.spawner.pickDef(), def = SPAWN_TABLE[d];
    const g = this.spawner.findPoint(ground, cam, this.ents, def.sizeM);
    if (!g) return;
    const slot = this.ents.find((e) => !e.active);
    if (!slot) return;
    Object.assign(slot, { active: true, def: d, state: 'appearing', x: g.x, z: g.z, vis: 0, born: now, stateMs: now,
      rot: def.mode === 'decal' ? this.spawner.rng.uniform(-0.4, 0.4) : 0, animOffset: this.spawner.rng.next() % 1000, sx: 0, sy: 0 });
  }

  updateEntities(now) {
    const G = CONFIG.game;
    for (const e of this.ents) {
      if (!e.active) continue;
      const def = SPAWN_TABLE[e.def], t = now - e.stateMs;
      if (e.state === 'appearing' && t >= APPEAR_MS) { e.state = 'alive'; e.stateMs = now; }
      else if (e.state === 'alive') {
        if (this.state !== 'racing' || now - e.born > def.lifeMs) { e.state = 'vanishing'; e.stateMs = now; }
        else if (e.z > -0.06 && e.z < G.pickupZ && Math.abs(e.x) < G.pickupHalfW + def.sizeM / 2) this.collect(e, now);
      } else if (e.state === 'collected' && t >= COLLECT_MS) e.active = false;
      else if (e.state === 'vanishing' && t >= VANISH_MS) e.active = false;
      if (e.state !== 'collected' && (e.z < -0.15 || e.z > 4.5 || Math.abs(e.x) > 3)) e.active = false;
    }
  }

  collect(e, now) {
    const G = CONFIG.game, def = SPAWN_TABLE[e.def];
    e.state = 'collected'; e.stateMs = now;
    const shield = this.shieldUntil > now, mega = this.megaUntil > now;
    switch (def.kind) {
      case 'coin': {
        this.combo = now - this.lastCoin < G.comboMs ? this.combo + 1 : 1;
        this.lastCoin = now; this.coins++;
        const pts = def.points * Math.min(this.combo, 5) * (mega ? 2 : 1);
        this.score += pts;
        this.pop(e, `+${pts}`, C.yellow, now);
        if (this.combo >= 3 && this.combo % 3 === 0) this.say(`COMBO X${Math.min(this.combo, 5)}`, C.yellow, C.orange, 800, now);
        break;
      }
      case 'itembox':
        this.score += def.points;
        if (!this.held && !this.roulette) { this.roulette = true; this.rouletteStart = now; }
        this.pop(e, '?', C.cyan, now);
        break;
      case 'hazard':
      case 'glitch':
        if (shield) { this.shieldUntil = now; this.pop(e, 'BLOQUE!', C.cyan, now); break; }
        this.score = Math.max(0, this.score + def.points); this.combo = 0;
        this.pop(e, String(def.points), C.red, now);
        if (def.kind === 'hazard') { this.stunUntil = now + 2500; this.fx?.trigger('wave', 0.9, 2500, 200, 900); this.say('OUCH!', C.red, C.orange, 900, now); }
        else { this.fx?.trigger('glitch', 0.85, 1800, 40, 500); this.say('BUG!', C.green, C.cyan, 900, now); }
        break;
      case 'boost':
        this.score += def.points;
        this.turboUntil = Math.max(this.turboUntil, now + 1500);
        this.fx?.trigger('speed', 1, 1500, 80, 600);
        this.say('TURBO!', C.orange, C.red, 700, now);
        break;
    }
  }

  useItem(now) {
    if (this.held === 'turbo') { this.turboUntil = now + 3000; this.fx?.trigger('speed', 1, 3000, 100, 700); this.say('TURBO!', C.orange, C.red, 800, now); }
    else if (this.held === 'shield') { this.shieldUntil = now + 6000; this.say('BOUCLIER', C.cyan, C.blue, 800, now); }
    else if (this.held === 'mega') { this.megaUntil = now + 8000; this.say('MEGA X2', C.pink, C.purple, 800, now); }
    else return;
    this.held = null;
  }

  pop(e, text, color, now) {
    this.popups.push({ text, color, start: now, x: e.sx, y: e.sy });
    if (this.popups.length > 6) this.popups.shift();
  }
  say(text, top, bottom, dur, now) { this.banner = { text, top, bottom, dur, start: now }; }

  // État figé pour l'interface
  snapshot(now) {
    const left = (t) => Math.max(0, t - now);
    const G = CONFIG.game;
    return {
      state: this.state, elapsed: now - this.stateStart,
      timeLeft: this.state === 'racing' ? Math.max(0, G.raceMs - (now - this.stateStart)) : this.state === 'finished' ? 0 : G.raceMs,
      score: this.score, best: this.best, coins: this.coins, newBest: this.newBest,
      combo: now - this.lastCoin < G.comboMs ? this.combo : 0,
      kmh: this.kmh || 0, speedRatio: saturate((this.kmh || 0) / (G.speedFxFullKmh * 1.25)),
      held: this.held, roulette: this.roulette,
      rouletteShow: POWERUPS[Math.floor((now - this.rouletteStart) / 90) % POWERUPS.length],
      turboLeft: left(this.turboUntil), shieldLeft: left(this.shieldUntil), megaLeft: left(this.megaUntil), stunLeft: left(this.stunUntil),
      popups: this.popups, banner: this.banner,
      entities: this.ents.filter((e) => e.active).length,
    };
  }

  // ------------------------------------------------------------- rendu -----
  drawWorld(ctx, ground, cam, now) {
    const list = this.ents.filter((e) => e.active).sort((a, b) => b.z - a.z);   // peintre : loin → près
    if (!list.length) return;
    const bright = Math.min(1.25, Math.max(0.6, 0.55 + (0.45 * ground.sceneLuma) / 120));
    const W = ctx.canvas.width, H = ctx.canvas.height;
    let decalCtx = null;
    ctx.imageSmoothingEnabled = false;
    for (const e of list) {
      const def = SPAWN_TABLE[e.def], spr = this.sprites[e.def];
      const img = spr.frameAt(now - e.born + e.animOffset);
      let a = e.vis, scale = 1, lift = def.hoverM * (0.5 + 0.5 * Math.sin(now * 0.005 + e.animOffset));
      const t = saturate((now - e.stateMs) / (e.state === 'appearing' ? APPEAR_MS : e.state === 'collected' ? COLLECT_MS : VANISH_MS));
      if (e.state === 'appearing') { scale = Math.max(0.05, ease.outBack(t)); a *= t; }
      else if (e.state === 'collected') { scale = 1 + 0.7 * t; lift += 0.1 * ease.outCubic(t); a *= 1 - t; }
      else if (e.state === 'vanishing') a *= (1 - t) * (Math.floor(now / 70) % 2 ? 1 : 0.35);
      if (a < 0.02) continue;
      const look = { alpha: a, brightness: bright, fogRGB: ground.groundRGB, fog: saturate((e.z - 1.3) / 2.2) * 0.45 };
      let r;
      if (def.mode === 'billboard') {
        if (e.state !== 'collected') SpriteRenderer.shadow(ctx, cam, e.x, e.z, def.sizeM * 0.45, a);
        r = SpriteRenderer.billboard(ctx, cam, spr, img, e.x, e.z, def.sizeM * scale, lift, look);
      } else {
        if (!decalCtx) {   // les décalques vont dans un calque masqué par le sol détecté
          const L = this.decalLayer;
          if (L.width !== W || L.height !== H) { L.width = W; L.height = H; }
          decalCtx = L.getContext('2d'); decalCtx.clearRect(0, 0, W, H); decalCtx.imageSmoothingEnabled = false;
        }
        r = SpriteRenderer.decal(decalCtx, cam, img, e.x, e.z, def.sizeM * scale, e.rot, look);
      }
      if (r) { e.sx = r.x + r.w / 2; e.sy = r.y; }
    }
    if (decalCtx) {
      this.updateMask(ground);
      decalCtx.globalCompositeOperation = 'destination-in';
      decalCtx.imageSmoothingEnabled = true;
      decalCtx.drawImage(this.maskCanvas, 0, 0, W, H);
      decalCtx.globalCompositeOperation = 'source-over';
      ctx.drawImage(this.decalLayer, 0, 0);
    }
  }

  // Masque du sol (80x60) en image : opaque = sol. Agrandi avec lissage.
  updateMask(g) {
    const M = this.maskCanvas;
    if (M.width !== g.W) { M.width = g.W; M.height = g.H; this.maskImg = M.getContext('2d').createImageData(g.W, g.H); }
    const d = this.maskImg.data;
    for (let r = 0; r < g.H; ++r) for (let c = 0; c < g.W; ++c) d[(r * g.W + c) * 4 + 3] = g.cellIsGround(c, r) ? 255 : 0;
    M.getContext('2d').putImageData(this.maskImg, 0, 0);
  }
}
