// =============================================================================
//  SpriteRenderer — dessine les animations "dans" la scène (canvas 2D vidéo) :
//   • billboard : debout sur le sol, taille selon la distance, ombre projetée
//   • decal     : à plat sur le sol, déformé en vraie perspective (maillage de
//                 triangles texturés), caché là où ce n'est pas du sol
//  Intégration : luminosité calée sur la scène, voile de distance vers la
//  couleur du sol, fondu d'apparition / disparition.
// =============================================================================
const scratch = document.createElement('canvas');
const sctx = scratch.getContext('2d');

// Copie teintée : luminosité + voile (fog) vers la couleur du sol.
function tinted(img, brightness, fogRGB, fog) {
  if (Math.abs(brightness - 1) < 0.03 && fog < 0.02) return img;
  if (scratch.width !== img.width || scratch.height !== img.height) { scratch.width = img.width; scratch.height = img.height; }
  sctx.globalCompositeOperation = 'source-over';
  sctx.globalAlpha = 1;
  sctx.clearRect(0, 0, img.width, img.height);
  sctx.drawImage(img, 0, 0);
  sctx.globalCompositeOperation = 'source-atop';
  if (brightness < 1) { sctx.globalAlpha = 1 - brightness; sctx.fillStyle = '#000'; sctx.fillRect(0, 0, img.width, img.height); }
  else if (brightness > 1) { sctx.globalAlpha = Math.min(0.5, brightness - 1); sctx.fillStyle = '#fff'; sctx.fillRect(0, 0, img.width, img.height); }
  if (fog > 0.02) { sctx.globalAlpha = fog; sctx.fillStyle = `rgb(${fogRGB[0]},${fogRGB[1]},${fogRGB[2]})`; sctx.fillRect(0, 0, img.width, img.height); }
  sctx.globalCompositeOperation = 'source-over';
  sctx.globalAlpha = 1;
  return scratch;
}

export const SpriteRenderer = {
  shadow(ctx, cam, x, z, r, alpha) {
    const c = cam.groundToImage(x, z), L = cam.groundToImage(x - r, z), R = cam.groundToImage(x + r, z);
    const N = cam.groundToImage(x, z - r * 0.6), F = cam.groundToImage(x, z + r * 0.6);
    if (!c || !L || !R || !N || !F) return;
    const rx = Math.abs(R.u - L.u) / 2, ry = Math.max(1, Math.abs(N.v - F.v) / 2);
    ctx.fillStyle = `rgba(20,12,40,${alpha * 0.5})`;
    ctx.beginPath(); ctx.ellipse(c.u, c.v, rx, ry, 0, 0, Math.PI * 2); ctx.fill();
    ctx.beginPath(); ctx.ellipse(c.u, c.v, rx * 0.66, ry * 0.66, 0, 0, Math.PI * 2); ctx.fill();
  },

  billboard(ctx, cam, spr, img, x, z, worldH, lift, look) {
    const p = cam.groundToImage(x, z);
    if (!p) return null;
    const ppm = cam.fx / p.depth, sc = (worldH * ppm) / spr.h;
    const dw = spr.w * sc, dh = spr.h * sc;
    if (dh < 2 || dh > cam.h * 3) return null;
    const rx = p.u - spr.anchorX * sc, ry = p.v - lift * ppm - spr.anchorY * sc;
    ctx.globalAlpha = look.alpha;
    ctx.drawImage(tinted(img, look.brightness, look.fogRGB, look.fog), rx, ry, dw, dh);
    ctx.globalAlpha = 1;
    return { x: rx, y: ry, w: dw, h: dh };
  },

  // Maillage N×N : chaque cellule = 2 triangles avec une transformée affine.
  // Assez fin pour que l'erreur de perspective soit invisible.
  decal(ctx, cam, img, X, Z, size, rot, look, N = 6) {
    const cr = Math.cos(rot), sr = Math.sin(rot), hs = size / 2, pts = [];
    for (let j = 0; j <= N; ++j) {
      for (let i = 0; i <= N; ++i) {
        const lx = -hs + (size * i) / N, lz = hs - (size * j) / N;       // haut de l'image = loin
        const p = cam.groundToImage(X + cr * lx - sr * lz, Z + sr * lx + cr * lz);
        if (!p || p.v < cam.horizonV) return null;
        pts.push(p);
      }
    }
    const src = tinted(img, look.brightness, look.fogRGB, look.fog), W = img.width, H = img.height;
    ctx.globalAlpha = look.alpha;
    let minX = 1e9, minY = 1e9, maxX = -1e9, maxY = -1e9;
    for (let j = 0; j < N; ++j) {
      for (let i = 0; i < N; ++i) {
        const a = pts[j * (N + 1) + i], b = pts[j * (N + 1) + i + 1], c = pts[(j + 1) * (N + 1) + i], d = pts[(j + 1) * (N + 1) + i + 1];
        const u0 = (W * i) / N, u1 = (W * (i + 1)) / N, v0 = (H * j) / N, v1 = (H * (j + 1)) / N;
        texTri(ctx, src, a, b, c, u0, v0, u1, v0, u0, v1);
        texTri(ctx, src, b, d, c, u1, v0, u1, v1, u0, v1);
        for (const p of [a, b, c, d]) { minX = Math.min(minX, p.u); maxX = Math.max(maxX, p.u); minY = Math.min(minY, p.v); maxY = Math.max(maxY, p.v); }
      }
    }
    ctx.globalAlpha = 1;
    return { x: minX, y: minY, w: maxX - minX, h: maxY - minY };
  },
};

// Triangle texturé : on résout la transformée affine qui envoie les 3 coins
// de la texture sur les 3 coins écran, puis on dessine l'image découpée.
function texTri(ctx, img, p0, p1, p2, u0, v0, u1, v1, u2, v2) {
  // léger grossissement du triangle pour masquer les joints entre triangles
  const cx = (p0.u + p1.u + p2.u) / 3, cy = (p0.v + p1.v + p2.v) / 3, e = 0.6;
  const g = (p) => { const dx = p.u - cx, dy = p.v - cy, l = Math.hypot(dx, dy) || 1; return [p.u + (dx / l) * e, p.v + (dy / l) * e]; };
  const [x0, y0] = g(p0), [x1, y1] = g(p1), [x2, y2] = g(p2);
  // x = a·u + c·v + e ; y = b·u + d·v + f   (3 équations par coordonnée)
  const du1 = u1 - u0, dv1 = v1 - v0, du2 = u2 - u0, dv2 = v2 - v0;
  const dx1 = x1 - x0, dy1 = y1 - y0, dx2 = x2 - x0, dy2 = y2 - y0;
  const det = du1 * dv2 - du2 * dv1;
  if (Math.abs(det) < 1e-9) return;
  const a = (dx1 * dv2 - dx2 * dv1) / det, c = (dx2 * du1 - dx1 * du2) / det;
  const b = (dy1 * dv2 - dy2 * dv1) / det, d = (dy2 * du1 - dy1 * du2) / det;
  const ee = x0 - a * u0 - c * v0, f = y0 - b * u0 - d * v0;
  ctx.save();
  ctx.beginPath(); ctx.moveTo(x0, y0); ctx.lineTo(x1, y1); ctx.lineTo(x2, y2); ctx.closePath(); ctx.clip();
  ctx.transform(a, b, c, d, ee, f);
  ctx.drawImage(img, 0, 0);
  ctx.restore();
}
