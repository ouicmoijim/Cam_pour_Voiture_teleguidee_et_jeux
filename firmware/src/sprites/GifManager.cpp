#include "sprites/GifManager.h"
#include "storage/Storage.h"
#include "core/Gfx.h"
#include "core/Color.h"
#include <Arduino.h>
#include <FS.h>
#include <esp_heap_caps.h>
#include <string.h>
#include <math.h>

using namespace color;

// ----------------------------------------------------------- Animation -----
int AnimatedSprite::frameAt(uint32_t t) const {
  if (frameCount <= 1 || totalMs == 0) return 0;
  if (!(flags & FLAG_LOOP) && t >= totalMs) return frameCount - 1;
  t %= totalMs;
  if (flags & FLAG_PINGPONG) {
    // séquence 0,1,..,n-1,n-2,..,1
    for (int i = 0; i < frameCount; ++i) {
      if (t < durations[i]) return i;
      t -= durations[i];
    }
    for (int i = frameCount - 2; i >= 1; --i) {
      if (t < durations[i]) return i;
      t -= durations[i];
    }
    return 0;
  }
  for (int i = 0; i < frameCount; ++i) {
    if (t < durations[i]) return i;
    t -= durations[i];
  }
  return frameCount - 1;
}

SpriteFrameView AnimatedSprite::frame(int i) const {
  SpriteFrameView v;
  if (!color || frameCount == 0) return v;
  if (i < 0) i = 0;
  if (i >= frameCount) i = frameCount - 1;
  size_t n = (size_t)w * h;
  v.color = color + n * i;
  v.alpha = alpha + n * i;
  v.w = w;
  v.h = h;
  return v;
}

static void computeTotal(AnimatedSprite& s) {
  s.totalMs = 0;
  for (int i = 0; i < s.frameCount; ++i) s.totalMs += s.durations[i];
  if (s.flags & AnimatedSprite::FLAG_PINGPONG)
    for (int i = s.frameCount - 2; i >= 1; --i) s.totalMs += s.durations[i];
}

// ------------------------------------------------------------- Chargement ---
int GifManager::allocSlot(const char* name, int w, int h, int frames) {
  if (count_ >= cfg::SPR_MAX_SPRITES) { Serial.println("[GIF] trop de sprites"); return -1; }
  size_t n = (size_t)w * h * frames;
  size_t bytes = n * 3;
  if (used_ + bytes > cfg::SPR_MEM_BUDGET) { Serial.printf("[GIF] budget mémoire dépassé (%s)\n", name); return -1; }
  AnimatedSprite& s = sprites_[count_];
  s = AnimatedSprite();
  s.color = (uint16_t*)heap_caps_malloc(n * 2, MALLOC_CAP_SPIRAM);
  s.alpha = (uint8_t*)heap_caps_malloc(n, MALLOC_CAP_SPIRAM);
  if (!s.color || !s.alpha) {
    if (s.color) heap_caps_free(s.color);
    if (s.alpha) heap_caps_free(s.alpha);
    s = AnimatedSprite();
    return -1;
  }
  strncpy(s.name, name, sizeof(s.name) - 1);
  s.w = (uint16_t)w;
  s.h = (uint16_t)h;
  s.frameCount = (uint16_t)frames;
  used_ += bytes;
  return count_++;
}

static uint16_t rd16(const uint8_t* p) { return (uint16_t)(p[0] | (p[1] << 8)); }

int GifManager::loadFile(void* fsPtr, const char* path) {
  fs::FS& vfs = *static_cast<fs::FS*>(fsPtr);
  File f = vfs.open(path, "r");
  if (!f) return -1;
  uint8_t hdr[32];
  if (f.read(hdr, 32) != 32 || memcmp(hdr, "KSPR", 4) != 0 || rd16(hdr + 4) != 1) {
    Serial.printf("[GIF] %s : en-tête invalide\n", path);
    return -1;
  }
  int w = rd16(hdr + 6), h = rd16(hdr + 8), frames = rd16(hdr + 10);
  if (w <= 0 || h <= 0 || w > cfg::SPR_MAX_DIM || h > cfg::SPR_MAX_DIM || frames <= 0 ||
      frames > cfg::SPR_MAX_FRAMES) {
    Serial.printf("[GIF] %s : dimensions refusées %dx%d x%d\n", path, w, h, frames);
    return -1;
  }
  // nom = fichier sans dossier ni extension
  const char* base = strrchr(path, '/');
  base = base ? base + 1 : path;
  char name[20] = {0};
  strncpy(name, base, sizeof(name) - 1);
  char* dot = strrchr(name, '.');
  if (dot) *dot = 0;
  if (find(name) >= 0) return find(name);   // la SD (lue en premier) a priorité

  uint8_t dur[2 * cfg::SPR_MAX_FRAMES];
  if (f.read(dur, 2 * frames) != (size_t)(2 * frames)) return -1;

  int id = allocSlot(name, w, h, frames);
  if (id < 0) return -1;
  AnimatedSprite& s = sprites_[id];
  s.flags = rd16(hdr + 12);
  s.anchorX = rd16(hdr + 14);
  s.anchorY = rd16(hdr + 16);
  for (int i = 0; i < frames; ++i) {
    uint16_t d = rd16(dur + 2 * i);
    s.durations[i] = d < 16 ? 16 : d;      // une image = au moins 16 ms
  }
  computeTotal(s);
  size_t n = (size_t)w * h;
  for (int i = 0; i < frames; ++i) {
    if (f.read((uint8_t*)(s.color + n * i), n * 2) != n * 2 || f.read(s.alpha + n * i, n) != n) {
      Serial.printf("[GIF] %s : fichier tronqué\n", path);
      break;
    }
  }
  Serial.printf("[GIF] chargé '%s' %dx%d, %d images, %u ms\n", name, w, h, frames, (unsigned)s.totalMs);
  return id;
}

void GifManager::begin(Storage* st) {
  for (int k = 0; st && k < st->fsCount(); ++k) {
    fs::FS* vfs = st->fsAt(k);
    File dir = vfs->open(cfg::SPR_DIR);
    if (!dir || !dir.isDirectory()) continue;
    for (File f = dir.openNextFile(); f; f = dir.openNextFile()) {
      String p = f.path();
      f.close();
      if (p.endsWith(".spr") || p.endsWith(".SPR")) loadFile(vfs, p.c_str());
    }
  }
  Serial.printf("[GIF] %d sprites, %u octets en PSRAM\n", count_, (unsigned)used_);
}

int GifManager::find(const char* name) const {
  for (int i = 0; i < count_; ++i)
    if (strncmp(sprites_[i].name, name, sizeof(sprites_[i].name)) == 0) return i;
  return -1;
}

int GifManager::ensure(const char* name, PlaceholderShape shape, int size) {
  int id = find(name);
  if (id >= 0) return id;
  id = allocSlot(name, size, size, 4);
  if (id < 0) return -1;
  makePlaceholder(sprites_[id], shape);
  Serial.printf("[GIF] '%s' absent → placeholder de test généré\n", name);
  return id;
}

// ----------------------------------------------------------- Placeholders ---
// Formes procédurales SEULEMENT pour tester le code sans tes images.
void GifManager::makePlaceholder(AnimatedSprite& s, PlaceholderShape shape) {
  constexpr uint16_t KEY = rgb(255, 0, 255);  // couleur "transparente" temporaire
  s.placeholder = true;
  s.flags = AnimatedSprite::FLAG_LOOP;
  s.anchorX = s.w / 2;
  s.anchorY = s.h - 1;
  const int w = s.w, h = s.h, cx = w / 2, cy = h / 2, r = w / 2 - 2;
  for (int f = 0; f < s.frameCount; ++f) {
    s.durations[f] = 120;
    Canvas c{s.color + (size_t)w * h * f, w, h};
    gfx::fillRect(c, 0, 0, w, h, KEY);
    switch (shape) {
      case PlaceholderShape::Coin: {        // pièce qui tourne sur elle-même
        float k = fabsf(cosf(f * 3.14159f / 4.f));
        int rx = (int)fmaxf(2.f, r * k);
        gfx::fillEllipse(c, cx, cy, rx + 2, r + 2, pal::INK);
        gfx::fillEllipse(c, cx, cy, rx, r, pal::GOLD);
        gfx::fillEllipse(c, cx - rx / 4, cy - r / 4, rx / 2, r / 2, pal::YELLOW);
        if (rx > 5) gfx::fillRect(c, cx - 1, cy - r / 2, 3, r, pal::ORANGE);
        break;
      }
      case PlaceholderShape::ItemBox: {     // boîte "?" arc-en-ciel
        const uint16_t cols[4] = {pal::CYAN, pal::PURPLE, pal::PINK, pal::YELLOW};
        gfx::fillRoundRect(c, 1, 1, w - 2, h - 2, 6, pal::INK);
        gfx::fillRoundRect(c, 3, 3, w - 6, h - 6, 5, cols[f & 3]);
        gfx::fillRoundRect(c, 5, 5, w - 10, (h - 10) / 2, 4, pal::WHITE, 12);
        gfx::TextStyle ts;
        ts.scale = w / 12.f;
        ts.outline = pal::INK;
        gfx::text(c, cx, cy - gfx::textHeight(ts.scale) / 2, "?", ts, gfx::Align::Center);
        break;
      }
      case PlaceholderShape::Hazard: {      // étoile piquante qui tourne
        gfx::star(c, cx, cy, r + 1.f, r * 0.5f, 6, f * 15.f, pal::INK);
        gfx::star(c, cx, cy, r - 1.5f, r * 0.4f, 6, f * 15.f, (f & 1) ? pal::RED : pal::ORANGE);
        gfx::fillCircle(c, cx, cy, r / 4, pal::YELLOW);
        break;
      }
      case PlaceholderShape::Boost: {       // chevrons de turbo
        for (int k = 0; k < 3; ++k) {
          float y0 = h * 0.75f - k * h * 0.22f - (f % 2) * 2.f;
          uint16_t col = ((k + f) % 3 == 0) ? pal::YELLOW : pal::ORANGE;
          gfx::thickLine(c, 3, y0 + 8, cx, y0, 6, pal::INK);
          gfx::thickLine(c, cx, y0, w - 4, y0 + 8, 6, pal::INK);
          gfx::thickLine(c, 4, y0 + 8, cx, y0 + 1, 3, col);
          gfx::thickLine(c, cx, y0 + 1, w - 5, y0 + 8, 3, col);
        }
        break;
      }
      case PlaceholderShape::Ring: {
        gfx::ring(c, cx, cy, r, r / 2, pal::INK);
        gfx::ring(c, cx, cy, r - 2, r / 2 + 2, (f & 1) ? pal::CYAN : pal::BLUE);
        break;
      }
    }
    // alpha : tout sauf la couleur clé est opaque
    uint8_t* a = s.alpha + (size_t)w * h * f;
    for (int i = 0; i < w * h; ++i) a[i] = (c.px[i] == KEY) ? 0 : 255;
  }
  computeTotal(s);
}
