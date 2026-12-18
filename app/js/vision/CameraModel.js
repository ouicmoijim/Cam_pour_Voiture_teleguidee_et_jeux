// =============================================================================
//  CameraModel — géométrie d'une caméra fixe au-dessus d'un sol plat.
//  Repère voiture (m) : x = droite, z = devant, sol en y = 0. Caméra à la
//  hauteur H, inclinée vers le bas de θ, sans roulis → chaque RANGÉE d'image
//  correspond à une distance z constante (homographie sol ↔ image simple).
//  Coordonnées image = pixels de la vidéo reçue.
// =============================================================================
export class CameraModel {
  configure(hfovDeg, heightM, pitchDeg, w, h, yawDeg = 0) {
    this.syaw = Math.sin((yawDeg * Math.PI) / 180);
    this.cyaw = Math.cos((yawDeg * Math.PI) / 180);
    this.w = w; this.h = h;
    this.cx = w / 2; this.cy = h / 2;
    this.fx = this.cx / Math.tan((hfovDeg * Math.PI) / 360);
    this.fy = this.fx;
    this.H = heightM;
    this.sp = Math.sin((pitchDeg * Math.PI) / 180);
    this.cp = Math.cos((pitchDeg * Math.PI) / 180);
    this.horizonV = this.cy - this.fy * (this.sp / this.cp);   // rayons parallèles au sol
  }

  // Sol → image : renvoie {u, v, depth} ou null si derrière la caméra.
  // (le lacet du support est appliqué ici : repère voiture → repère caméra)
  groundToImage(gx, gz) {
    const x = this.cyaw * gx - this.syaw * gz, z = this.syaw * gx + this.cyaw * gz;
    const zc = this.H * this.sp + z * this.cp;
    if (zc < 0.02) return null;
    const yc = this.H * this.cp - z * this.sp;
    return { u: this.cx + (this.fx * x) / zc, v: this.cy + (this.fy * yc) / zc, depth: zc };
  }

  // Rangée v → {z, k} avec x = (u − cx)·k (repère caméra, sans lacet),
  // ou null au-dessus de l'horizon.
  rowToGround(v) {
    const b = (v - this.cy) / this.fy;
    const den = b * this.cp + this.sp;
    if (den < 1e-3) return null;
    const t = this.H / den;
    const z = t * (this.cp - b * this.sp);
    return z > 0 ? { z, k: t / this.fx } : null;
  }

  imageToGround(u, v) {
    const r = this.rowToGround(v);
    if (!r) return null;
    const x = (u - this.cx) * r.k, z = r.z;
    return { x: this.cyaw * x + this.syaw * z, z: -this.syaw * x + this.cyaw * z };
  }
}
