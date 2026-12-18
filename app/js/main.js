// =============================================================================
//  main.js — chef d'orchestre. Pipeline à chaque image :
//
//   source (ESP32 | webcam | démo)
//     → FrameSampler 160x120 → GroundDetection → VisualOdometry
//     → GameManager.update (déplacement, apparition, ramassage)
//     → canvas "monde" (vidéo + objets au sol + debug)    [résolution vidéo]
//     → EffectManager WebGL (vague → vitesse → glitch)    [plein écran]
//     → canvas HUD (surimpressions des effets + interface)[résolution écran]
//
//  Choix de la source : ?src=esp|webcam|demo  (&esp=192.168.4.1)
//  Par défaut : esp si la page est servie par l'ESP32, sinon démo.
// =============================================================================
import { CONFIG } from './config.js';
import { CameraModel } from './vision/CameraModel.js';
import { FrameSampler } from './vision/FrameSampler.js';
import { GroundDetection } from './vision/GroundDetection.js';
import { VisualOdometry, Motion } from './vision/VisualOdometry.js';
import { GifManager } from './sprites/GifManager.js';
import { GameManager } from './game/GameManager.js';
import { EffectManager } from './effects/EffectManager.js';
import { GameUI } from './ui/GameUI.js';
import { Controls, toggleFullscreen } from './ui/Controls.js';
import { EspSource, WebcamSource, DemoSource } from './net/Sources.js';

const $ = (id) => document.getElementById(id);
const fxCanvas = $('fx'), hudCanvas = $('hud'), hud = hudCanvas.getContext('2d');
const world = document.createElement('canvas'), wctx = world.getContext('2d');

const cam = new CameraModel();
const G = CONFIG.ground;
const sampler = new FrameSampler(G.sampleW, G.sampleH);
const ground = new GroundDetection();
const vo = new VisualOdometry(G.sampleW, G.sampleH);
const gifs = new GifManager('sprites/');
const fx = new EffectManager(fxCanvas);
const ui = new GameUI();
let game = null;

// ------------------------------------------------------------ source vidéo --
const params = new URLSearchParams(location.search);
const servedByEsp = /^192\.168\.4\.\d+$/.test(location.hostname) || params.has('esp');
const srcName = params.get('src') || (servedByEsp ? 'esp' : 'demo');
const espHost = params.get('esp') || location.host || '192.168.4.1';
let source = null, frame = null, frameMeta = null, newFrame = false;
const motionAcc = new Motion();
let haveMotion = false;
const perf = { visionMs: 0, frames: 0, fps: 0, t: performance.now() };

function makeSource(name) {
  if (name === 'esp') return new EspSource(espHost);
  if (name === 'webcam') return new WebcamSource();
  return new DemoSource();
}

async function useSource(name) {
  source?.stop();
  source = makeSource(name);
  source.onFrame = (img, meta) => { frame = img; frameMeta = meta; newFrame = true; };
  $('src').value = name;
  try { await source.start(); } catch (e) {
    console.warn('[source]', e);
    toast(`Source "${name}" indisponible : ${e.message || e}`);
    if (name !== 'demo') useSource('demo');
  }
}

// ------------------------------------------------------------- traitement --
function processFrame(now) {
  const w = frame.width || frameMeta.w, h = frame.height || frameMeta.h;
  if (w !== cam.w || h !== cam.h) {
    const c = CONFIG.camera;
    cam.configure(c.hfovDeg, c.heightM, c.pitchDeg, w, h, c.yawDeg);
    ground.configure(cam);
    world.width = w; world.height = h;
  }
  const t0 = performance.now();
  sampler.sample(frame);
  ground.process(sampler);
  const m = vo.process(sampler.luma, ground.result, cam, now);
  if (m.dt > 0) { motionAcc.compose(m); haveMotion = true; }
  perf.visionMs = perf.visionMs * 0.8 + (performance.now() - t0) * 0.2;
  perf.frames++;
}

function drawWorld(now) {
  wctx.imageSmoothingEnabled = false;
  wctx.drawImage(frame, 0, 0, world.width, world.height);
  if (ui.showDebug) drawGroundDebug();
  game.drawWorld(wctx, ground.result, cam, now);
}

function drawGroundDebug() {
  const g = ground.result, cw = g.cellW, ch = g.cellH;
  wctx.fillStyle = 'rgba(60,220,60,0.28)';
  for (let r = 0; r < g.H; ++r) for (let c = 0; c < g.W; ++c) if (g.cellIsGround(c, r)) wctx.fillRect(c * cw, r * ch, cw + 0.5, ch + 0.5);
  wctx.strokeStyle = '#ffdc00'; wctx.lineWidth = 1.5; wctx.beginPath();
  for (let c = 0; c < g.W; ++c) wctx.lineTo((c + 0.5) * cw, g.top[c] * ch);
  wctx.stroke();
  wctx.strokeStyle = '#ff50c8'; wctx.setLineDash([4, 4]); wctx.beginPath();
  wctx.moveTo(0, cam.horizonV); wctx.lineTo(world.width, cam.horizonV); wctx.stroke(); wctx.setLineDash([]);
  // graine (zone d'apprentissage) et zone de ramassage
  wctx.strokeStyle = '#00dcff';
  const sw = world.width * G.seedHalfWidth * 2, sh = G.seedRows * ch;
  wctx.strokeRect(world.width / 2 - sw / 2, world.height - sh, sw, sh);
  const a = cam.groundToImage(-CONFIG.game.pickupHalfW, CONFIG.game.pickupZ), b = cam.groundToImage(CONFIG.game.pickupHalfW, 0.02);
  if (a && b) { wctx.strokeStyle = '#ff8c00'; wctx.strokeRect(a.u, a.v, b.u - a.u, b.v - a.v); }
}

// ------------------------------------------------------------------ boucle --
function resize() {
  const dpr = Math.min(window.devicePixelRatio || 1, 2);
  for (const c of [fxCanvas, hudCanvas]) {
    const w = Math.round(innerWidth * dpr), h = Math.round(innerHeight * dpr);
    if (c.width !== w || c.height !== h) { c.width = w; c.height = h; }
  }
}

function loop(now) {
  requestAnimationFrame(loop);
  resize();
  if (newFrame && frame) { newFrame = false; processFrame(now); }
  if (!frame || !cam.w) { drawWaiting(); return; }
  game.update(ground.result, cam, haveMotion ? motionAcc : null, vo.speed, now);
  if (haveMotion) { motionAcc.reset(); haveMotion = false; }
  drawWorld(now);
  fx.render(world, now);

  const W = hudCanvas.width, H = hudCanvas.height;
  hud.clearRect(0, 0, W, H);
  fx.drawOverlays(hud, now);
  const r = fx.rect, sx = r.w / world.width, sy = r.h / world.height;
  ui.draw(hud, W, H, game.snapshot(now), now, { toScreen: (x, y) => ({ x: r.x + x * sx, y: r.y + y * sy }) });

  if (now - perf.t > 1000) { perf.fps = perf.frames / ((now - perf.t) / 1000); perf.frames = 0; perf.t = now; updateStatus(); }
}

function drawWaiting() {
  const W = hudCanvas.width, H = hudCanvas.height;
  hud.clearRect(0, 0, W, H);
  hud.fillStyle = '#9aa4b2'; hud.font = `${Math.round(H / 24)}px system-ui`; hud.textAlign = 'center';
  hud.fillText(`En attente de la vidéo — ${source?.label || ''}`, W / 2, H / 2);
}

function updateStatus() {
  const g = ground.result, parts = [source.label, `${perf.fps.toFixed(0)} i/s`, `vision ${perf.visionMs.toFixed(1)} ms`,
    `sol ${(g.coverage * 100).toFixed(0)}% conf ${(g.confidence * 100).toFixed(0)}%`, `odo ${vo.lastPatches} pts ${(vo.speed * 3.6).toFixed(1)} km/h`];
  if (source instanceof EspSource) {
    parts.push(`ping ${source.rtt.toFixed(0)} ms`, `${source.stats.kbps.toFixed(0)} kb/s`, `jetées ${source.stats.dropped}`);
    if (source.info) parts.push(`cam ${source.info.sizeName} q${source.info.quality} esp ${source.info.fps.toFixed(0)} i/s`);
  }
  if (!fx.webgl) parts.push('SANS WebGL');
  $('status').textContent = parts.join('  ·  ');
}

let toastTimer = 0;
function toast(msg) {
  const t = $('toast'); t.textContent = msg; t.hidden = false;
  clearTimeout(toastTimer); toastTimer = setTimeout(() => (t.hidden = true), 4000);
}

// ------------------------------------------------------------- démarrage --
async function boot() {
  await gifs.load();
  game = new GameManager(gifs, fx);
  new Controls({
    start: () => game.requestStart(),
    item: () => game.requestUseItem(),
    fxGlitch: () => fx.trigger('glitch', 0.9, 1800, 40, 500),
    fxWave: () => fx.trigger('wave', 0.9, 2500, 200, 900),
    fxSpeed: () => fx.trigger('speed', 1, 2000, 100, 700),
    debug: () => { ui.showDebug = !ui.showDebug; $('btn-debug').classList.toggle('on', ui.showDebug); },
    fullscreen: toggleFullscreen,
    menu: () => $('panel').classList.toggle('open'),
  });
  $('src').addEventListener('change', (e) => useSource(e.target.value));
  $('cam-apply').addEventListener('click', () => {
    if (source instanceof EspSource) source.setCamera($('cam-size').value, $('cam-q').value);
    else toast('Réglage caméra : seulement avec la source ESP32');
  });
  $('fit').addEventListener('change', (e) => (CONFIG.display.fit = e.target.value));
  $('reset-ground').addEventListener('click', () => ground.resetModel());
  $('sim').addEventListener('change', (e) => (CONFIG.game.simulatedMotion = e.target.checked));
  const calib = ['cam-h', 'cam-p', 'cam-f', 'cam-y'];
  const saved = JSON.parse(localStorage.getItem('kartcam.calib') || 'null');
  if (saved) Object.assign(CONFIG.camera, saved);
  calib.forEach((id, i) => {
    $(id).value = [CONFIG.camera.heightM * 100, CONFIG.camera.pitchDeg, CONFIG.camera.hfovDeg, CONFIG.camera.yawDeg][i];
    $(id).addEventListener('change', recalib);
  });
  await useSource(srcName);
  requestAnimationFrame(loop);
}

function recalib() {
  CONFIG.camera.heightM = Number($('cam-h').value) / 100;
  CONFIG.camera.pitchDeg = Number($('cam-p').value);
  CONFIG.camera.hfovDeg = Number($('cam-f').value);
  CONFIG.camera.yawDeg = Number($('cam-y').value);
  localStorage.setItem('kartcam.calib', JSON.stringify(CONFIG.camera));   // gardé d'une session à l'autre
  cam.w = 0;   // force la reconfiguration à la prochaine image
}

boot().catch((e) => { console.error(e); toast('Erreur : ' + e.message); });
