// =============================================================================
//  Connection — liaison WebSocket avec l'ESP32 (ws://<adresse>/ws).
//  Reçoit les images JPEG (en-tête binaire 16 octets, voir
//  firmware/src/net/Protocol.h), envoie les commandes texte, mesure l'aller-
//  retour (ping), se reconnecte toute seule.
//  Anti-latence : on ne garde que la DERNIÈRE image ; si le décodage est en
//  retard, les images intermédiaires sont jetées (jamais de file d'attente).
// =============================================================================
import { CONFIG } from '../config.js';

export class Connection {
  constructor(host) {
    this.host = host;
    this.ws = null; this.connected = false;
    this.latest = null; this.decoding = false; this.frame = null;
    this.rtt = 0; this.info = null;
    this.stats = { frames: 0, bytes: 0, dropped: 0, fps: 0, kbps: 0, decodeMs: 0 };
    this.onFrame = null;
    this.pingN = 0; this.pingSent = new Map();
    this.timers = [];
    this.statT = performance.now(); this.statF = 0; this.statB = 0;
  }

  get label() { return this.connected ? `ESP32 ${this.host}` : `connexion… ${this.host}`; }

  start() {
    this.open();
    this.timers.push(setInterval(() => this.ping(), CONFIG.net.pingEveryMs));
    this.timers.push(setInterval(() => this.send('info'), CONFIG.net.infoEveryMs));
  }

  stop() { this.timers.forEach(clearInterval); this.timers = []; this.ws?.close(); this.ws = null; }

  open() {
    const ws = new WebSocket(`ws://${this.host}${CONFIG.net.wsPath}`);
    ws.binaryType = 'arraybuffer';
    ws.onopen = () => { this.connected = true; this.send('info'); };
    ws.onclose = () => {
      this.connected = false;
      if (this.ws === ws) setTimeout(() => this.ws === ws && (this.ws = null, this.open()), CONFIG.net.reconnectMs);
    };
    ws.onerror = () => ws.close();
    ws.onmessage = (ev) => (typeof ev.data === 'string' ? this.onText(ev.data) : this.onBinary(ev.data));
    this.ws = ws;
  }

  send(text) { if (this.ws && this.ws.readyState === 1) this.ws.send(text); }
  setCamera(size, quality) { this.send(`cam ${size} ${quality}`); }

  ping() {
    const n = ++this.pingN; this.pingSent.set(n, performance.now()); this.send(`ping ${n}`);
    if (this.pingSent.size > 10) this.pingSent.delete(this.pingSent.keys().next().value);
  }

  onText(t) {
    if (t.startsWith('pong ')) {
      const n = Number(t.slice(5)), t0 = this.pingSent.get(n);
      if (t0) { const r = performance.now() - t0; this.rtt = this.rtt ? this.rtt * 0.7 + r * 0.3 : r; this.pingSent.delete(n); }
    } else if (t.startsWith('info ')) {
      try { this.info = JSON.parse(t.slice(5)); } catch (e) { /* ignoré */ }
    }
  }

  onBinary(buf) {
    if (buf.byteLength < 16) return;
    const v = new DataView(buf);
    if (v.getUint8(0) !== 0x4b || v.getUint8(1) !== 0x43 || v.getUint8(3) !== 1) return;   // 'K' 'C' type JPEG
    this.statF++; this.statB += buf.byteLength;
    const meta = { id: v.getUint32(4, true), captureUs: v.getUint32(8, true), w: v.getUint16(12, true), h: v.getUint16(14, true), rx: performance.now() };
    if (this.latest) this.stats.dropped++;
    this.latest = { blob: new Blob([new Uint8Array(buf, 16)], { type: 'image/jpeg' }), meta };
    this.pump();
    const now = performance.now();
    if (now - this.statT > 1000) {
      const s = (now - this.statT) / 1000;
      this.stats.fps = this.statF / s; this.stats.kbps = (this.statB * 8) / 1000 / s;
      this.statF = 0; this.statB = 0; this.statT = now;
    }
  }

  async pump() {
    if (this.decoding || !this.latest) return;
    const job = this.latest; this.latest = null; this.decoding = true;
    try {
      const bmp = await createImageBitmap(job.blob);
      this.stats.decodeMs = performance.now() - job.meta.rx;
      this.frame?.close?.();
      this.frame = bmp;
      this.stats.frames++;
      this.onFrame?.(bmp, job.meta);
    } catch (e) { /* image corrompue : ignorée */ }
    this.decoding = false;
    if (this.latest) this.pump();
  }
}
