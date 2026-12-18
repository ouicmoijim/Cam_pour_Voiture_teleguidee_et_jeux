// =============================================================================
//  Sources vidéo interchangeables (même interface : start/stop, onFrame, label)
//   • EspSource    : la vraie voiture (WebSocket, voir Connection.js)
//   • WebcamSource : webcam / caméra du téléphone (tests sans ESP32 ; https
//                    ou localhost requis par les navigateurs)
//   • DemoSource   : sol à damier synthétique qui défile (tests sans matériel)
// =============================================================================
import { Connection } from './Connection.js';
import { CONFIG } from '../config.js';
import { CameraModel } from '../vision/CameraModel.js';

export class EspSource extends Connection {}

export class WebcamSource {
  constructor() { this.onFrame = null; this.video = document.createElement('video'); this.video.muted = true; this.video.playsInline = true; this.running = false; }
  get label() { return 'webcam'; }
  async start() {
    const stream = await navigator.mediaDevices.getUserMedia({ video: { facingMode: 'environment', width: { ideal: 640 }, height: { ideal: 480 } }, audio: false });
    this.video.srcObject = stream; await this.video.play();
    this.running = true;
    const tick = () => {
      if (!this.running) return;
      if (this.video.readyState >= 2) this.onFrame?.(this.video, { w: this.video.videoWidth, h: this.video.videoHeight });
      if (this.video.requestVideoFrameCallback) this.video.requestVideoFrameCallback(tick); else requestAnimationFrame(tick);
    };
    tick();
  }
  stop() { this.running = false; this.video.srcObject?.getTracks().forEach((t) => t.stop()); }
}

export class DemoSource {
  constructor() {
    const { width: W, height: H } = CONFIG.demo;
    this.canvas = document.createElement('canvas'); this.canvas.width = W; this.canvas.height = H;
    this.ctx = this.canvas.getContext('2d');
    this.img = this.ctx.createImageData(W, H);
    this.cam = new CameraModel();
    const c = CONFIG.camera; this.cam.configure(c.hfovDeg, c.heightM, c.pitchDeg, W, H);
    this.onFrame = null; this.pos = 0; this.yaw = 0; this.timer = 0; this.last = 0;
  }
  get label() { return 'démo (sol synthétique)'; }
  start() {
    this.last = performance.now();
    this.timer = setInterval(() => this.render(), 1000 / 25);   // 25 i/s comme la vraie caméra
  }
  stop() { clearInterval(this.timer); }

  // Voiture "vélo" : avance selon son cap, tourne autour de l'essieu arrière
  // (à pivotBehindM derrière la caméra), jamais de glissement latéral.
  render() {
    const now = performance.now(), dt = Math.min((now - this.last) / 1000, 0.1); this.last = now;
    this.t = (this.t || 0) + dt;
    const v = CONFIG.demo.speedMs * (0.7 + 0.3 * Math.sin(this.t / 2.3));
    // virages en S + "pilote" qui ramène la voiture au milieu de la piste
    this.yaw += (0.45 * Math.sin(this.t / 3.1) - 0.8 * (this.px || 0) - 1.2 * this.yaw) * dt;
    this.px = (this.px || 0) + Math.sin(this.yaw) * v * dt;
    this.pos += Math.cos(this.yaw) * v * dt;
    this.dist = (this.dist || 0) + v * dt;
    const L = CONFIG.vo.pivotBehindM, camX = this.px + L * Math.sin(this.yaw), camZ = this.pos + L * Math.cos(this.yaw);
    const { w: W, h: H } = this.cam, d = this.img.data;
    const cy = Math.cos(this.yaw), sy = Math.sin(this.yaw);
    for (let v = 0; v < H; ++v) {
      const g = this.cam.rowToGround(v + 0.5);
      for (let u = 0; u < W; ++u) {
        const p = (v * W + u) * 4;
        if (!g || g.z > 6) {      // mur / ciel : dégradé clair et lisse
          const t = v / H; d[p] = 170 + 40 * t; d[p + 1] = 160 + 30 * t; d[p + 2] = 140; d[p + 3] = 255; continue;
        }
        const x = (u + 0.5 - this.cam.cx) * g.k, z = g.z;
        const wx = camX + cy * x + sy * z, wz = camZ - sy * x + cy * z;
        // parquet : lattes + grain, bande hors piste sur les côtés
        const plank = Math.floor(wx / 0.12), off = plank * 0.37;
        const grain = Math.sin((wz + off) * 60 + Math.sin(wx * 90) * 0.6) * 12 + ((Math.floor((wz + off) / 0.6) + plank) & 1) * 14;
        const seam = (wx / 0.12 - plank) < 0.06 || ((wz + off) / 0.6 % 1 + 1) % 1 < 0.015 ? -40 : 0;
        const fog = Math.min(1, z / 6);
        let r = 150 + grain + seam, gg = 100 + grain * 0.8 + seam, b = 60 + grain * 0.5 + seam;
        if (Math.abs(wx) > 1.4) { r = 60; gg = 70; b = 160; }     // tapis bleu = pas du sol
        d[p] = r + (190 - r) * fog * 0.5; d[p + 1] = gg + (175 - gg) * fog * 0.5; d[p + 2] = b + (140 - b) * fog * 0.5; d[p + 3] = 255;
      }
    }
    this.ctx.putImageData(this.img, 0, 0);
    this.onFrame?.(this.canvas, { w: W, h: H });
  }
}
