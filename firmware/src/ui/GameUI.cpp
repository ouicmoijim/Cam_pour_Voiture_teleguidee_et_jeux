#include "ui/GameUI.h"
#include "vision/GroundDetection.h"
#include "vision/CameraModel.h"
#include "core/Color.h"
#include "core/FastMath.h"
#include "Config.h"
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace color;
using gfx::Align;
using gfx::TextStyle;

static TextStyle style(float scale, uint16_t top, uint16_t bottom, int outline = 2, int shadow = 1) {
  TextStyle s;
  s.scale = scale;
  s.top = top;
  s.bottom = bottom;
  s.outline = pal::INK;
  s.outlineW = outline;
  s.shadow = shadow;
  return s;
}

// ----------------------------------------------------------------- Icônes ---
void GameUI::drawCoinIcon(Canvas& c, int cx, int cy, int r, uint32_t now) {
  float k = 0.65f + 0.35f * fabsf(cosf(now * 0.004f));   // petite rotation
  int rx = fm::maxv(2, (int)(r * k));
  gfx::fillEllipse(c, cx, cy, rx + 2, r + 2, pal::INK);
  gfx::fillEllipse(c, cx, cy, rx, r, pal::GOLD);
  gfx::fillEllipse(c, cx - rx / 4, cy - r / 4, rx / 2, r / 2, pal::YELLOW);
  gfx::fillRect(c, cx - 1, cy - r / 2, 2, r, pal::ORANGE);
}

void GameUI::drawPowerIcon(Canvas& c, int cx, int cy, int sz, PowerUp p, uint32_t now) {
  const float h = sz * 0.5f;
  switch (p) {
    case PowerUp::Turbo: {          // flamme + flèche
      float f = 1.f + 0.08f * sinf(now * 0.03f);
      gfx::fillTriangle(c, cx - h * 0.7f, cy + h * 0.6f, cx + h * 0.7f, cy + h * 0.6f, cx, cy - h * f, pal::INK);
      gfx::fillTriangle(c, cx - h * 0.5f, cy + h * 0.45f, cx + h * 0.5f, cy + h * 0.45f, cx, cy - h * 0.75f * f, pal::ORANGE);
      gfx::fillTriangle(c, cx - h * 0.25f, cy + h * 0.4f, cx + h * 0.25f, cy + h * 0.4f, cx, cy - h * 0.3f * f, pal::YELLOW);
      break;
    }
    case PowerUp::Shield: {         // bulle protectrice
      int r = (int)(h * 0.85f);
      gfx::fillCircle(c, cx, cy, r + 2, pal::INK);
      gfx::fillCircle(c, cx, cy, r, pal::CYAN);
      gfx::ring(c, cx, cy, r - 2, r - 4, pal::WHITE, 20);
      gfx::fillCircle(c, cx - r / 3, cy - r / 3, fm::maxv(2, r / 4), pal::WHITE);
      break;
    }
    case PowerUp::Mega: {           // étoile x2
      float rot = now * 0.12f;
      gfx::star(c, cx, cy, h * 0.95f + 2, h * 0.45f + 1, 5, rot, pal::INK);
      gfx::star(c, cx, cy, h * 0.95f, h * 0.45f, 5, rot, pal::GOLD);
      TextStyle ts = style(1.f, pal::WHITE, pal::WHITE, 1, 0);
      gfx::text(c, cx, cy - 3, "X2", ts, Align::Center);
      break;
    }
    default:
      break;
  }
}

// Texte dont chaque lettre ondule (titres).
void GameUI::wavyText(Canvas& c, int cx, int y, const char* s, const TextStyle& st, float t, float amp) {
  int w = gfx::textWidth(s, st.scale, st.spacing);
  float x = cx - w * 0.5f;
  char one[2] = {0, 0};
  for (int i = 0; s[i]; ++i) {
    one[0] = s[i];
    int dy = (int)(sinf(t + i * 0.55f) * amp);
    gfx::text(c, (int)x, y + dy, one, st, Align::Left);
    x += (6.f + st.spacing) * st.scale;
  }
}

// ------------------------------------------------------------ Éléments HUD --
void GameUI::drawScore(Canvas& c, const GameSnapshot& s, uint32_t now) {
  // le score affiché "roule" vers la vraie valeur ; petit rebond quand il change
  if (s.score != lastScore_) { scoreBumpMs_ = now; lastScore_ = s.score; }
  int32_t diff = s.score - shownScore_;
  if (diff) shownScore_ += diff / 4 + (diff > 0 ? 1 : -1);
  if ((diff > 0 && shownScore_ > s.score) || (diff < 0 && shownScore_ < s.score)) shownScore_ = s.score;

  gfx::panel(c, 4, 4, 100, 40, 8, pal::BLUE, pal::NAVY, pal::INK, 2);
  TextStyle lbl = style(1.f, pal::YELLOW, pal::GOLD, 1, 0);
  gfx::text(c, 12, 9, "SCORE", lbl);
  float bump = fm::saturate((now - scoreBumpMs_) / 250.f);
  float sc = 2.5f + 0.6f * (1.f - fm::easeOutCubic(bump));
  char buf[12];
  snprintf(buf, sizeof(buf), "%ld", (long)shownScore_);
  gfx::text(c, 98, 40 - gfx::textHeight(sc) - 1, buf, style(sc, pal::WHITE, pal::YELLOW, 2, 1), Align::Right);

  // pièces
  gfx::panel(c, 4, 47, 66, 22, 7, pal::GOLD, pal::ORANGE, pal::INK, 2);
  drawCoinIcon(c, 17, 58, 6, now);
  snprintf(buf, sizeof(buf), "X%d", s.coins);
  gfx::text(c, 28, 52, buf, style(1.6f, pal::WHITE, pal::WHITE, 1, 0));

  if (s.combo >= 2) {
    snprintf(buf, sizeof(buf), "COMBO X%d", fm::minv<int>(s.combo, 5));
    float p = 1.f + 0.15f * sinf(now * 0.02f);
    gfx::text(c, 8, 74, buf, style(1.3f * p, pal::YELLOW, pal::ORANGE, 1, 1));
  }
}

void GameUI::drawTimer(Canvas& c, const GameSnapshot& s, uint32_t now) {
  uint32_t t = s.timeLeftMs;
  bool hurry = s.state == RaceState::Racing && t < 10000;
  uint16_t top = hurry ? pal::RED : pal::PURPLE, bot = hurry ? pal::ORANGE : pal::NAVY;
  gfx::panel(c, 240, 4, 76, 30, 8, top, bot, pal::INK, 2);
  char buf[8];
  snprintf(buf, sizeof(buf), "%u:%02u", (unsigned)(t / 60000), (unsigned)((t / 1000) % 60));
  float sc = 2.4f;
  if (hurry) sc += 0.4f * (1.f - fm::saturate((t % 1000) / 300.f));   // bat chaque seconde
  gfx::text(c, 278, 19 - gfx::textHeight(sc) / 2, buf, style(sc, pal::WHITE, pal::YELLOW), Align::Center);
}

void GameUI::drawItemSlot(Canvas& c, const GameSnapshot& s, uint32_t now) {
  const int x = 138, y = 4, sz = 44;
  gfx::fillRoundRect(c, x - 2, y - 2, sz + 4, sz + 4, 10, pal::INK);
  gfx::fillRoundRect(c, x, y, sz, sz, 9, pal::WHITE);
  gfx::fillRoundRect(c, x + 3, y + 3, sz - 6, sz - 6, 7, pal::NAVY);
  gfx::fillRoundRect(c, x + 5, y + 5, sz - 10, (sz - 10) / 2, 5, pal::WHITE, 6);
  const int cx = x + sz / 2, cy = y + sz / 2;
  if (s.rouletteActive) {
    if ((now / 60) & 1) gfx::fillRoundRect(c, x + 3, y + 3, sz - 6, sz - 6, 7, pal::BLUE);
    drawPowerIcon(c, cx, cy, 28, s.rouletteShow, now);
  } else if (s.held != PowerUp::None) {
    int bob = (int)(2.f * sinf(now * 0.008f));
    drawPowerIcon(c, cx, cy + bob, 30, s.held, now);
  }
}

void GameUI::drawSpeedometer(Canvas& c, const GameSnapshot& s, uint32_t now) {
  const int cx = 272, cy = 226, R = 42;
  // socle
  gfx::fillCircle(c, cx, cy, R + 4, pal::INK);
  gfx::fillCircle(c, cx, cy, R + 1, pal::DARK);
  // graduations colorées (vert → jaune → rouge), allumées jusqu'à la vitesse
  const float a0 = 180.f, span = 180.f;
  const int segs = 12;
  for (int i = 0; i < segs; ++i) {
    float f0 = (float)i / segs, f1 = (float)(i + 1) / segs;
    uint16_t col = f0 < 0.5f ? pal::GREEN : (f0 < 0.8f ? pal::YELLOW : pal::RED);
    bool lit = f0 < s.speedRatio;
    gfx::arc(c, cx, cy, R - 9, R - 2, a0 + span * f0 + 1.5f, a0 + span * f1 - 1.5f, lit ? col : pal::GREY, lit ? 32 : 12);
  }
  // aiguille (tremble un peu à haute vitesse)
  float jitter = s.speedRatio > 0.8f ? 2.f * sinf(now * 0.09f) : 0.f;
  float ang = (a0 + span * fm::saturate(s.speedRatio) + jitter) * 0.0174533f;
  float nx = cx + cosf(ang) * (R - 6), ny = cy + sinf(ang) * (R - 6);
  gfx::thickLine(c, (float)cx, (float)cy, nx, ny, 4.f, pal::INK);
  gfx::thickLine(c, (float)cx, (float)cy, nx, ny, 2.f, pal::RED);
  gfx::fillCircle(c, cx, cy, 5, pal::INK);
  gfx::fillCircle(c, cx, cy, 3, pal::WHITE);
  // valeur numérique
  char buf[8];
  snprintf(buf, sizeof(buf), "%d", (int)lrintf(s.speedKmh));
  gfx::text(c, cx, cy - 30, buf, style(2.f, pal::WHITE, pal::CYAN, 2, 0), Align::Center);
  gfx::text(c, cx, cy - 13, "KM/H", style(1.f, pal::YELLOW, pal::YELLOW, 1, 0), Align::Center);
}

void GameUI::drawPowerBars(Canvas& c, const GameSnapshot& s, uint32_t now) {
  struct Bar { uint32_t left, total; const char* name; uint16_t col; };
  const Bar bars[3] = {{s.turboLeftMs, 3000, "TURBO", pal::ORANGE},
                       {s.shieldLeftMs, 6000, "BOUCLIER", pal::CYAN},
                       {s.megaLeftMs, 8000, "MEGA X2", pal::PINK}};
  int y = 200;
  for (const Bar& b : bars) {
    if (!b.left) continue;
    float f = fm::saturate((float)b.left / (float)b.total);
    gfx::fillRoundRect(c, 4, y, 92, 14, 5, pal::INK);
    gfx::fillRoundRect(c, 6, y + 2, (int)(88 * f), 10, 4, b.col);
    gfx::text(c, 10, y + 4, b.name, style(1.f, pal::WHITE, pal::WHITE, 1, 0));
    y -= 18;
  }
  // bulle du bouclier : bord d'écran cyan qui pulse
  if (s.shieldLeftMs) {
    uint8_t a = (uint8_t)(8 + 6 * sinf(now * 0.01f));
    gfx::rect(c, 0, 0, c.w, c.h, 3, pal::CYAN);
    gfx::fillRect(c, 3, 3, c.w - 6, 3, pal::CYAN, a);
    gfx::fillRect(c, 3, c.h - 6, c.w - 6, 3, pal::CYAN, a);
  }
}

void GameUI::drawPopups(Canvas& c, const GameSnapshot& s, uint32_t now) {
  for (const Popup& p : s.popups) {
    if (!p.active) continue;
    float t = fm::saturate((now - p.startMs) / 900.f);
    int y = p.y - (int)(28.f * fm::easeOutCubic(t));
    float sc = 1.2f + 1.0f * fm::easeOutBack(fm::saturate(t * 4.f));
    if (t > 0.7f && ((now / 60) & 1)) continue;     // clignote avant de disparaître
    gfx::text(c, p.x, y, p.text, style(sc, pal::WHITE, p.color, 2, 1), Align::Center);
  }
}

void GameUI::drawBanner(Canvas& c, const GameSnapshot& s, uint32_t now) {
  const Banner& b = s.banner;
  if (!b.active) return;
  float t = (now - b.startMs) / (float)fm::maxv<uint32_t>(1, b.durationMs);
  float in = fm::saturate(t * 5.f);
  float out = fm::saturate((t - 0.75f) * 4.f);
  float sc = 1.f + 3.2f * fm::easeOutElastic(in);
  int y = 96 - (int)(40.f * fm::easeInCubic(out));
  uint8_t a = (uint8_t)(18 * (1.f - out));
  gfx::fillRect(c, 0, y - 6, c.w, gfx::textHeight(sc) + 12, pal::INK, a);
  gfx::text(c, c.w / 2, y, b.text, style(sc, b.top, b.bottom, 3, 2), Align::Center);
}

void GameUI::drawCountdown(Canvas& c, const GameSnapshot& s, uint32_t now) {
  uint32_t e = s.stateElapsedMs;
  int n = 3 - (int)(e / 1000);
  // feux de départ en haut
  const int lx = c.w / 2 - 45, ly = 56;
  gfx::panel(c, lx - 8, ly - 12, 106, 24, 10, pal::DARK, pal::BLACK, pal::INK, 2);
  for (int i = 0; i < 3; ++i) {
    bool on = (3 - n) > i || n <= 0;
    uint16_t col = n <= 0 ? pal::GREEN : (on ? pal::RED : pal::GREY);
    gfx::fillCircle(c, lx + 15 + i * 30, ly, 8, pal::INK);
    gfx::fillCircle(c, lx + 15 + i * 30, ly, 6, col);
    if (on) gfx::fillCircle(c, lx + 13 + i * 30, ly - 2, 2, pal::WHITE);
  }
  if (n < 1) return;     // "GO!" est affiché par la bannière
  float t = (e % 1000) / 1000.f;
  float sc = 9.f - 3.5f * fm::easeOutBack(fm::saturate(t * 2.5f));
  const uint16_t cols[3][2] = {{pal::YELLOW, pal::ORANGE}, {pal::ORANGE, pal::RED}, {pal::RED, pal::PURPLE}};
  // éclat d'étoile derrière le chiffre
  gfx::star(c, c.w / 2.f, 128.f, 46.f * (1.f - t * 0.3f), 22.f, 10, now * 0.1f, pal::WHITE);
  char buf[2] = {(char)('0' + n), 0};
  gfx::text(c, c.w / 2, 128 - gfx::textHeight(sc) / 2, buf, style(sc, cols[n - 1][0], cols[n - 1][1], 3, 3), Align::Center);
  (void)now;
}

void GameUI::drawTitle(Canvas& c, const GameSnapshot& s, uint32_t now) {
  // bandes damier qui défilent haut et bas
  int off = (int)(now / 30) % 16;
  gfx::checker(c, 0, 0, c.w, 16, 8, off, pal::WHITE, pal::INK);
  gfx::checker(c, 0, c.h - 16, c.w, 16, 8, 16 - off, pal::WHITE, pal::INK);
  float t = now * 0.004f;
  wavyText(c, c.w / 2, 50, "KART CAM", style(5.f, pal::YELLOW, pal::ORANGE, 3, 3), t, 4.f);
  gfx::text(c, c.w / 2, 98, "COURSE EN REALITE AUGMENTEE", style(1.f, pal::WHITE, pal::CYAN, 1, 1), Align::Center);
  if ((now / 500) & 1)
    gfx::text(c, c.w / 2, 150, "APPUIE SUR START", style(2.f, pal::WHITE, pal::YELLOW, 2, 1), Align::Center);
  char buf[24];
  snprintf(buf, sizeof(buf), "RECORD %ld", (long)s.best);
  gfx::panel(c, c.w / 2 - 60, 186, 120, 22, 8, pal::PURPLE, pal::NAVY, pal::INK, 2);
  gfx::text(c, c.w / 2, 193, buf, style(1.2f, pal::WHITE, pal::YELLOW, 1, 0), Align::Center);
}

void GameUI::drawFinish(Canvas& c, const GameSnapshot& s, uint32_t now) {
  uint32_t e = s.stateElapsedMs;
  // drapeau damier qui arrive par la gauche
  float in = fm::easeOutCubic(fm::saturate(e / 500.f));
  int bx = (int)(-c.w + c.w * in);
  gfx::checker(c, bx, 30, c.w, 40, 10, (int)(now / 40) % 20, pal::WHITE, pal::INK);
  gfx::text(c, bx + c.w / 2, 38, "ARRIVEE!", style(3.5f, pal::YELLOW, pal::ORANGE, 3, 2), Align::Center);
  if (e < 600) return;
  float p = fm::easeOutBack(fm::saturate((e - 600) / 400.f));
  int ph = (int)(110 * p);
  gfx::panel(c, 60, 80, 200, ph, 12, pal::BLUE, pal::NAVY, pal::INK, 3);
  if (p < 0.9f) return;
  char buf[24];
  snprintf(buf, sizeof(buf), "SCORE  %ld", (long)s.score);
  gfx::text(c, 160, 92, buf, style(2.f, pal::WHITE, pal::YELLOW), Align::Center);
  snprintf(buf, sizeof(buf), "PIECES %d", s.coins);
  gfx::text(c, 160, 116, buf, style(1.6f, pal::YELLOW, pal::GOLD, 1, 1), Align::Center);
  snprintf(buf, sizeof(buf), "RECORD %ld", (long)s.best);
  gfx::text(c, 160, 136, buf, style(1.6f, pal::CYAN, pal::BLUE, 1, 1), Align::Center);
  if (s.newBest && ((now / 250) & 1))
    gfx::text(c, 160, 158, "NOUVEAU RECORD!", style(1.6f, pal::PINK, pal::RED, 2, 1), Align::Center);
  if (e > 2500 && ((now / 500) & 1))
    gfx::text(c, 160, 200, "START = REJOUER", style(1.5f, pal::WHITE, pal::WHITE, 2, 1), Align::Center);
}

// ------------------------------------------------------------- Principal ----
void GameUI::draw(Canvas& c, const GameSnapshot& s, uint32_t now) {
  switch (s.state) {
    case RaceState::Title:
      drawTitle(c, s, now);
      return;
    case RaceState::Countdown:
      drawScore(c, s, now);
      drawTimer(c, s, now);
      drawItemSlot(c, s, now);
      drawSpeedometer(c, s, now);
      drawCountdown(c, s, now);
      break;
    case RaceState::Racing:
      drawPopups(c, s, now);
      drawScore(c, s, now);
      drawTimer(c, s, now);
      drawItemSlot(c, s, now);
      drawSpeedometer(c, s, now);
      drawPowerBars(c, s, now);
      break;
    case RaceState::Finished:
      drawFinish(c, s, now);
      break;
  }
  drawBanner(c, s, now);
}

// ---------------------------------------------------------------- Débogage --
void GameUI::drawGroundDebug(Canvas& c, const GroundResult& g, const CameraModel& cam, int mode) {
  const int C = cfg::GD_CELL;
  for (int r = 0; r < GroundResult::H; ++r) {
    for (int k = 0; k < GroundResult::W; ++k) {
      int i = r * GroundResult::W + k;
      if (mode == 2) {
        uint8_t p = g.prob[i];
        gfx::fillRect(c, k * C, r * C, C, C, rgb(255 - p, p, 40), 18);
      } else if (g.cellIsGround(k, r)) {
        gfx::fillRect(c, k * C, r * C, C, C, pal::GREEN, 10);
      }
    }
  }
  // frontière du sol
  for (int k = 0; k + 1 < GroundResult::W; ++k) {
    int y0 = g.top[k] * C, y1 = g.top[k + 1] * C;
    if (g.top[k] < GroundResult::H && g.top[k + 1] < GroundResult::H)
      gfx::line(c, k * C + C / 2, y0, (k + 1) * C + C / 2, y1, pal::YELLOW);
  }
  // horizon géométrique et graine d'apprentissage
  int hv = (int)cam.horizonV();
  if (hv >= 0 && hv < c.h) gfx::hline(c, 0, c.w - 1, hv, pal::CYAN, 20);
  int sx0 = (int)(GroundResult::W * (0.5f - cfg::GD_SEED_HALF_WIDTH)) * C;
  int sx1 = (int)(GroundResult::W * (0.5f + cfg::GD_SEED_HALF_WIDTH)) * C;
  int sy0 = (GroundResult::H - cfg::GD_SEED_ROWS) * C;
  gfx::rect(c, sx0, sy0, sx1 - sx0, c.h - sy0, 1, pal::PINK);
  char buf[40];
  snprintf(buf, sizeof(buf), "SOL %d%% CONF %d%%", (int)(g.coverage * 100), (int)(g.confidence * 100));
  gfx::text(c, 4, c.h - 22, buf, style(1.f, pal::WHITE, pal::WHITE, 1, 0));
}

void GameUI::drawPerf(Canvas& c, const PerfStats& p) {
  char buf[48];
  snprintf(buf, sizeof(buf), "%.1fFPS V%u R%u FX%u J%u %uK", p.fps, (unsigned)(p.visionUs / 1000),
           (unsigned)(p.renderUs / 1000), (unsigned)(p.fxUs / 1000), (unsigned)(p.jpegUs / 1000),
           (unsigned)(p.jpegBytes / 1024));
  gfx::fillRect(c, 0, 0, gfx::textWidth(buf, 1.f) + 4, 10, pal::BLACK, 20);
  gfx::text(c, 2, 1, buf, style(1.f, pal::GREEN, pal::GREEN, 0, 0));
}
