// =============================================================================
//  SpawnTable — catalogue des objets. AJOUTER UN GIF = AJOUTER UNE LIGNE ICI
//  (+ ses PNG et son entrée dans sprites/manifest.json).
//   sprite      : nom dans le manifest      shape : placeholder si absent
//   kind        : comportement au ramassage  mode  : 'billboard' | 'decal'
//   sizeM       : hauteur ou côté (m)        hoverM: flottement (m)
//   lifeMs      : durée de vie               weight: probabilité relative
// =============================================================================
export const SPAWN_TABLE = [
  { sprite: 'coin',      shape: 'coin',      kind: 'coin',     mode: 'billboard', sizeM: 0.07, hoverM: 0.015, lifeMs: 14000, weight: 60, points: 10 },
  { sprite: 'itembox',   shape: 'itembox',   kind: 'itembox',  mode: 'billboard', sizeM: 0.09, hoverM: 0.030, lifeMs: 16000, weight: 14, points: 2 },
  { sprite: 'hazard',    shape: 'hazard',    kind: 'hazard',   mode: 'billboard', sizeM: 0.08, hoverM: 0.000, lifeMs: 16000, weight: 10, points: -20 },
  { sprite: 'glitchbug', shape: 'glitchbug', kind: 'glitch',   mode: 'billboard', sizeM: 0.07, hoverM: 0.040, lifeMs: 12000, weight: 6,  points: -10 },
  { sprite: 'boostpad',  shape: 'boostpad',  kind: 'boost',    mode: 'decal',     sizeM: 0.28, hoverM: 0.000, lifeMs: 16000, weight: 10, points: 5 },
];

export const POWERUPS = ['turbo', 'shield', 'mega'];
export const POWERUP_NAMES = { turbo: 'TURBO', shield: 'BOUCLIER', mega: 'MEGA X2' };
