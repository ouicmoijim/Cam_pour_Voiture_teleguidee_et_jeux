// =============================================================================
//  Controls — entrées du joueur, téléphone (boutons tactiles) et PC (clavier).
//   Entrée / START     : démarrer / rejouer
//   Espace / OBJET     : utiliser l'objet
//   1, 2, 3            : tester glitch, vague, vitesse (en attendant le provocateur)
//   D                  : vue debug du sol      F : plein écran
//  Les gaz / direction de la voiture arriveront dans le volet "controle".
// =============================================================================
export class Controls {
  constructor(actions) {
    this.actions = actions;
    window.addEventListener('keydown', (e) => {
      if (e.target.tagName === 'INPUT' || e.target.tagName === 'SELECT') return;
      const map = { Enter: 'start', ' ': 'item', '1': 'fxGlitch', '2': 'fxWave', '3': 'fxSpeed', d: 'debug', D: 'debug', f: 'fullscreen', F: 'fullscreen' };
      const a = map[e.key];
      if (a) { e.preventDefault(); this.fire(a); }
    });
    document.querySelectorAll('[data-action]').forEach((b) => {
      b.addEventListener('pointerdown', (e) => { e.preventDefault(); this.fire(b.dataset.action); });
    });
  }
  fire(a) { this.actions[a]?.(); }
}

export function toggleFullscreen() {
  const el = document.documentElement;
  if (!document.fullscreenElement) {
    (el.requestFullscreen || el.webkitRequestFullscreen)?.call(el)?.catch?.(() => {});
    screen.orientation?.lock?.('landscape').catch(() => {});
  } else document.exitFullscreen?.();
}
