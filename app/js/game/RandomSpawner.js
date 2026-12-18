// =============================================================================
//  RandomSpawner — choisit QUOI faire apparaître (tirage pondéré) et OÙ :
//  un point aléatoire du sol détecté, dont toute l'empreinte est du sol,
//  à bonne distance de la voiture et des autres objets.
// =============================================================================
import { CONFIG } from '../config.js';
import { Rng } from '../core/util.js';

export class RandomSpawner {
  constructor(table) {
    this.table = table;
    this.rng = new Rng((Math.random() * 4294967295) >>> 0);
    this.total = table.reduce((s, d) => s + d.weight, 0);
    this.nextMs = 0;
  }
  reset(now) { this.nextMs = now; }

  pickDef() {
    let r = this.rng.next() % this.total;
    for (let i = 0; i < this.table.length; ++i) { if (r < this.table[i].weight) return i; r -= this.table[i].weight; }
    return this.table.length - 1;
  }

  due(now, active) {
    const G = CONFIG.game;
    if (active >= G.targetEntities || now < this.nextMs) return false;
    this.nextMs = now + G.spawnIntervalMs / 2 + (this.rng.next() % G.spawnIntervalMs);   // rythme irrégulier
    return true;
  }

  findPoint(ground, cam, ents, sizeM) {
    const G = CONFIG.game;
    if (!ground.valid) return null;
    for (let attempt = 0; attempt < 40; ++attempt) {
      const c = this.rng.range(2, ground.W - 3), top = ground.top[c];
      if (top >= ground.H - 1) continue;
      const k = this.rng.uniform();
      const r = top + Math.floor((ground.H - 1 - top) * k * k);   // biais vers le loin
      const u = (c + 0.5 + this.rng.uniform(-0.4, 0.4)) * ground.cellW;
      const v = (r + 0.5 + this.rng.uniform(-0.4, 0.4)) * ground.cellH;
      const g = cam.imageToGround(u, v);
      if (!g || g.z < G.spawnMinZ || g.z > G.spawnMaxZ || Math.abs(g.x) > G.spawnMaxX) continue;
      const p = cam.groundToImage(g.x, g.z);
      const rpx = Math.max(2, (sizeM * 0.6 * cam.fx) / p.depth);
      if (!ground.footprintIsGround(p.u, p.v, rpx)) continue;
      const S2 = G.spawnSpacingM ** 2;
      if (ents.some((e) => e.active && (e.x - g.x) ** 2 + (e.z - g.z) ** 2 < S2)) continue;
      return g;
    }
    return null;
  }
}
