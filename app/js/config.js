// =============================================================================
//  config.js — TOUS les réglages de la web app, au même endroit.
// =============================================================================
export const CONFIG = {
  // --------------------------------------------------------------- Réseau ---
  net: {
    wsPath: '/ws',
    pingEveryMs: 1000,
    infoEveryMs: 2000,
    reconnectMs: 1000,
  },

  // ------------------------------------------- Modèle de caméra (sol plat) --
  // À CALIBRER sur la voiture (mode debug "Sol" pour vérifier l'horizon).
  // yawDeg : caméra tournée à droite (+) sur son support ; une erreur ici fait
  // "tourner" l'odométrie en ligne droite → corriger avec ce réglage.
  camera: { hfovDeg: 66, heightM: 0.09, pitchDeg: 14, yawDeg: 0 },

  // --------------------------------------------------- Détection du sol -----
  ground: {
    gridW: 80, gridH: 60,          // cellules d'analyse
    sampleW: 160, sampleH: 120,    // image réduite (2x2 px par cellule)
    seedRows: 8, seedHalfWidth: 0.22,
    modelAlpha: 0.06, reinitRatio: 0.25, reinitFrames: 20,
    wLuma: 0.35, wChroma: 1.0, wTexture: 0.6,
    distIn: 6, distOut: 18,
    minVar: [60, 9, 9, 25],        // Y, Cb, Cr, texture
    temporalAlpha: 80 / 256,
    threshOn: 150, threshOff: 100,
    horizonMarginPx: 6,
    topSmooth: 0.35,
  },

  // ------------------------------------------------ Odométrie visuelle ------
  vo: {
    maxPatches: 14, patch: 12, search: 6,
    minContrast: 180, maxZ: 2.2, outlierM: 0.05, minInliers: 4,
    speedSmooth: 0.25,
    pivotBehindM: 0.12,            // distance caméra → essieu arrière (centre de rotation)
  },

  // -------------------------------------------------------------- Jeu -------
  game: {
    maxEntities: 24, targetEntities: 6, spawnIntervalMs: 700,
    spawnMinZ: 0.6, spawnMaxZ: 2.5, spawnMaxX: 0.45, spawnSpacingM: 0.35,
    pickupZ: 0.18, pickupHalfW: 0.12,
    raceMs: 90000, countdownMs: 3600, comboMs: 1500, rouletteMs: 1600,
    speedDisplayScale: 10,          // vitesse affichée = réelle × échelle (1:10)
    speedFxStartKmh: 25, speedFxFullKmh: 80,
    simulatedMotion: false, simSpeedMs: 0.6,   // tests sans odométrie
  },

  // ------------------------------------------------------------ Effets ------
  fx: {
    glitch: { maxShift: 0.12, maxSplit: 0.025, reseedMinMs: 40, reseedMaxMs: 140 },
    wave: { amplitude: 0.11, frequency: 28, speed: 5, swirl: 0.37, pulse: 0.06, wobble: 0.012, ghost: true },
    speed: { bulge: 0.30, blur: 0.035, vignette: 0.55, lines: 22 },
  },

  // -------------------------------------------------------- Affichage -------
  display: {
    fit: 'contain',        // 'contain' = image entière ; 'cover' = remplit l'écran (rogne)
    pixelated: true,       // agrandissement net (pixel art)
  },

  // -------------------------------------------------------- Démo / PC -------
  demo: { width: 320, height: 240, speedMs: 0.7 },
};
