// =============================================================================
//  FrameSampler — réduit chaque image reçue à 160x120 (le navigateur fait la
//  moyenne des pixels pendant le redimensionnement) et en extrait la
//  luminance. C'est la seule lecture de pixels côté CPU : tout le reste de la
//  vision travaille sur ces petits tableaux.
// =============================================================================
export class FrameSampler {
  constructor(w, h) {
    this.w = w; this.h = h;
    this.canvas = document.createElement('canvas');
    this.canvas.width = w; this.canvas.height = h;
    this.ctx = this.canvas.getContext('2d', { willReadFrequently: true });
    this.ctx.imageSmoothingEnabled = true;
    this.ctx.imageSmoothingQuality = 'medium';
    this.luma = new Uint8Array(w * h);
    this.rgba = null;
  }

  sample(image) {
    this.ctx.drawImage(image, 0, 0, this.w, this.h);
    const d = this.ctx.getImageData(0, 0, this.w, this.h).data;
    this.rgba = d;
    const L = this.luma;
    for (let i = 0, p = 0; i < L.length; ++i, p += 4) L[i] = (77 * d[p] + 150 * d[p + 1] + 29 * d[p + 2]) >> 8;
    return this;
  }
}
