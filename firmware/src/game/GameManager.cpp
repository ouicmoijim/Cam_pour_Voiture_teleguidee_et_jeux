#include "game/GameManager.h"
#include "game/SpawnTable.h"
#include "sprites/GifManager.h"
#include "sprites/SpriteRenderer.h"
#include "effects/EffectManager.h"
#include "vision/CameraModel.h"
#include "vision/GroundDetection.h"
#include "core/Color.h"
#include "core/FastMath.h"
#include <Arduino.h>
#include <Preferences.h>
#include <math.h>
#include <stdio.h>
#include <string.h>

using namespace cfg;
using namespace color;

static Preferences s_prefs;

// Durées des animations d'état des objets (ms)
static constexpr uint32_t APPEAR_MS = 350, COLLECT_MS = 400, VANISH_MS = 450;

void GameManager::begin(GifManager* gifs, EffectManager* fx, const CameraModel* cam) {
  gifs_ = gifs;
  fx_ = fx;
  cam_ = cam;
  spawner_.begin(esp_random(), kSpawnTable, kSpawnCount);
  for (int i = 0; i < kSpawnCount && i < 16; ++i)
    spriteIds_[i] = (int16_t)gifs_->ensure(kSpawnTable[i].sprite, kSpawnTable[i].placeholder, 32);
  s_prefs.begin("kartcam", false);
  best_ = s_prefs.getInt("best", 0);
  enterState(RaceState::Title, millis());
}

void GameManager::resetRace(uint32_t now) {
  for (auto& e : ents_) e.active = false;
  for (auto& p : popups_) p.active = false;
  banner_.active = false;
  score_ = 0;
  coins_ = 0;
  combo_ = 0;
  newBest_ = false;
  held_ = PowerUp::None;
  roulette_ = false;
  turboUntil_ = shieldUntil_ = megaUntil_ = stunUntil_ = now;
  fx_->stopAll();
}

void GameManager::enterState(RaceState s, uint32_t now) {
  state_ = s;
  stateStart_ = now;
  switch (s) {
    case RaceState::Racing:
      spawner_.reset(now);
      banner("GO!", pal::GREEN, pal::YELLOW, 900, now);
      break;
    case RaceState::Finished:
      if (score_ > best_) {
        best_ = score_;
        newBest_ = true;
        s_prefs.putInt("best", best_);
      }
      fx_->stopAll();
      break;
    default:
      break;
  }
}

// ----------------------------------------------------------------- Update ---
void GameManager::update(const GroundResult& g, const MotionEstimate& motion, float voSpeed, uint32_t now) {
  float dt = lastMs_ ? fm::minv((now - lastMs_) * 0.001f, 0.2f) : 0.f;
  lastMs_ = now;

  if (startReq_) {
    startReq_ = false;
    if (state_ == RaceState::Title || state_ == RaceState::Finished) {
      resetRace(now);
      enterState(RaceState::Countdown, now);
    }
  }
  if (useReq_) {
    useReq_ = false;
    if (state_ == RaceState::Racing) useItem(now);
  }

  // Vitesse : capteur externe (volet "controle") > simulation > odométrie visuelle
  float v = extSpeedValid_ ? (float)extSpeed_ : (GAME_SIMULATED_MOTION ? GAME_SIM_SPEED_MS : voSpeed);
  speedMs_ += 0.3f * (v - speedMs_);

  MotionEstimate m = motion;
  if (GAME_SIMULATED_MOTION) {
    m.reset();
    m.bz = -GAME_SIM_SPEED_MS * dt;
    m.valid = true;
  } else if (!m.valid) {
    // pas de mesure : on prolonge avec la dernière vitesse connue (estime)
    m.reset();
    m.bz = -speedMs_ * dt;
  }
  moveEntities(m, dt);

  switch (state_) {
    case RaceState::Countdown:
      if (now - stateStart_ >= GAME_COUNTDOWN_MS) enterState(RaceState::Racing, now);
      break;
    case RaceState::Racing:
      spawn(g, now);
      if (now - stateStart_ >= GAME_RACE_MS) enterState(RaceState::Finished, now);
      break;
    default:
      break;
  }

  if (roulette_ && now - rouletteStart_ >= GAME_ROULETTE_MS) {
    roulette_ = false;
    held_ = (PowerUp)(1 + spawner_.rng().next() % ((int)PowerUp::Count - 1));
    banner(powerUpName(held_), pal::CYAN, pal::BLUE, 900, now);
  }

  // Visibilité au sol + cycle de vie
  for (auto& e : ents_) {
    if (!e.active) continue;
    float u, vv, d;
    bool onGround = cam_->groundToImage(e.x, e.z, u, vv, d) && g.pixelIsGround((int)u, (int)vv);
    e.visibility += 0.25f * ((onGround ? 1.f : 0.15f) - e.visibility);
  }
  updateEntities(now);

  // L'effet vitesse suit la vitesse affichée (+ turbo)
  float kmh = speedMs_ * 3.6f * SPEED_DISPLAY_SCALE;
  bool turbo = (int32_t)(turboUntil_ - now) > 0;
  if (turbo) kmh *= 1.35f;
  float fxI = fm::saturate((kmh - SPEED_FX_START_KMH) / (SPEED_FX_FULL_KMH - SPEED_FX_START_KMH));
  if (turbo) fxI = fm::maxv(fxI, 0.9f);
  fx_->setBase(FxId::Speed, state_ == RaceState::Racing ? fxI : 0.f);

  buildSnapshot(now);
  snap_.speedKmh = kmh;
  snap_.speedRatio = fm::saturate(kmh / (SPEED_FX_FULL_KMH * 1.25f));
}

void GameManager::moveEntities(const MotionEstimate& m, float dt) {
  (void)dt;
  const float dRot = atan2f(m.s, m.c);
  for (auto& e : ents_) {
    if (!e.active) continue;
    m.apply(e.x, e.z);
    e.rot += dRot;
  }
}

void GameManager::spawn(const GroundResult& g, uint32_t now) {
  int active = 0;
  for (auto& e : ents_) active += e.active;
  if (!spawner_.due(now, active)) return;
  int d = spawner_.pickDef();
  float x, z;
  if (!spawner_.findSpawnPoint(g, *cam_, ents_, GAME_MAX_ENTITIES, kSpawnTable[d].sizeM, x, z)) return;
  for (auto& e : ents_) {
    if (e.active) continue;
    e = Entity();
    e.active = true;
    e.def = (uint8_t)d;
    e.sprite = spriteIds_[d];
    e.state = EntityState::Appearing;
    e.x = x;
    e.z = z;
    e.rot = kSpawnTable[d].mode == RenderMode::Decal ? spawner_.rng().uniform(-0.4f, 0.4f) : 0.f;
    e.bornMs = e.stateMs = now;
    e.animOffset = (uint16_t)(spawner_.rng().next() % 1000);
    e.visibility = 0.f;
    return;
  }
}

void GameManager::updateEntities(uint32_t now) {
  for (auto& e : ents_) {
    if (!e.active) continue;
    const SpawnDef& def = kSpawnTable[e.def];
    uint32_t inState = now - e.stateMs;
    switch (e.state) {
      case EntityState::Appearing:
        if (inState >= APPEAR_MS) { e.state = EntityState::Alive; e.stateMs = now; }
        break;
      case EntityState::Alive:
        if (state_ != RaceState::Racing || now - e.bornMs > def.lifetimeMs) {
          e.state = EntityState::Vanishing;
          e.stateMs = now;
        } else if (e.z > -0.06f && e.z < GAME_PICKUP_Z && fabsf(e.x) < GAME_PICKUP_HALF_W + def.sizeM * 0.5f) {
          collect(e, now);
        }
        break;
      case EntityState::Collected:
        if (inState >= COLLECT_MS) e.active = false;
        break;
      case EntityState::Vanishing:
        if (inState >= VANISH_MS) e.active = false;
        break;
    }
    // dépassé ou perdu de vue
    if (e.state != EntityState::Collected && (e.z < -0.15f || e.z > 4.5f || fabsf(e.x) > 3.f)) e.active = false;
  }
}

void GameManager::collect(Entity& e, uint32_t now) {
  const SpawnDef& def = kSpawnTable[e.def];
  e.state = EntityState::Collected;
  e.stateMs = now;
  const bool shield = (int32_t)(shieldUntil_ - now) > 0;
  const bool mega = (int32_t)(megaUntil_ - now) > 0;
  char txt[12];
  switch (def.kind) {
    case EntityKind::Coin: {
      combo_ = (now - lastCoinMs_ < GAME_COMBO_MS) ? combo_ + 1 : 1;
      lastCoinMs_ = now;
      ++coins_;
      int pts = def.points * fm::minv<int>(combo_, 5) * (mega ? 2 : 1);
      score_ += pts;
      snprintf(txt, sizeof(txt), "+%d", pts);
      popup(e.sx, e.sy, txt, pal::YELLOW, now);
      if (combo_ >= 3 && combo_ % 3 == 0) {
        snprintf(txt, sizeof(txt), "COMBO X%d", fm::minv<int>(combo_, 5));
        banner(txt, pal::YELLOW, pal::ORANGE, 800, now);
      }
      break;
    }
    case EntityKind::ItemBox:
      score_ += def.points;
      if (held_ == PowerUp::None && !roulette_) {
        roulette_ = true;
        rouletteStart_ = now;
      }
      popup(e.sx, e.sy, "?", pal::CYAN, now);
      break;
    case EntityKind::Hazard:
    case EntityKind::GlitchTrap:
      if (shield) {
        shieldUntil_ = now;   // le bouclier absorbe un coup
        popup(e.sx, e.sy, "BLOQUE!", pal::CYAN, now);
        break;
      }
      score_ = fm::maxv<int32_t>(0, score_ + def.points);
      combo_ = 0;
      snprintf(txt, sizeof(txt), "%d", def.points);
      popup(e.sx, e.sy, txt, pal::RED, now);
      if (def.kind == EntityKind::Hazard) {
        stunUntil_ = now + 2500;
        fx_->trigger(FxId::Wave, 0.9f, 2500, 200, 900);
        banner("OUCH!", pal::RED, pal::ORANGE, 900, now);
      } else {
        fx_->trigger(FxId::Glitch, 0.85f, 1800, 40, 500);
        banner("BUG!", pal::GREEN, pal::CYAN, 900, now);
      }
      break;
    case EntityKind::BoostPad:
      score_ += def.points;
      turboUntil_ = fm::maxv(turboUntil_, now + 1500);
      fx_->trigger(FxId::Speed, 1.0f, 1500, 80, 600);
      banner("TURBO!", pal::ORANGE, pal::RED, 700, now);
      break;
  }
}

void GameManager::useItem(uint32_t now) {
  switch (held_) {
    case PowerUp::Turbo:
      turboUntil_ = now + 3000;
      fx_->trigger(FxId::Speed, 1.0f, 3000, 100, 700);
      banner("TURBO!", pal::ORANGE, pal::RED, 800, now);
      break;
    case PowerUp::Shield:
      shieldUntil_ = now + 6000;
      banner("BOUCLIER", pal::CYAN, pal::BLUE, 800, now);
      break;
    case PowerUp::Mega:
      megaUntil_ = now + 8000;
      banner("MEGA X2", pal::PINK, pal::PURPLE, 800, now);
      break;
    default:
      return;
  }
  held_ = PowerUp::None;
}

void GameManager::popup(int x, int y, const char* txt, uint16_t col, uint32_t now) {
  Popup* slot = &popups_[0];
  for (auto& p : popups_) {
    if (!p.active) { slot = &p; break; }
    if (p.startMs < slot->startMs) slot = &p;
  }
  slot->active = true;
  strncpy(slot->text, txt, sizeof(slot->text) - 1);
  slot->text[sizeof(slot->text) - 1] = 0;
  slot->x = (int16_t)fm::clamp(x, 20, FRAME_W - 20);
  slot->y = (int16_t)fm::clamp(y, 30, FRAME_H - 20);
  slot->color = col;
  slot->startMs = now;
}

void GameManager::banner(const char* txt, uint16_t top, uint16_t bottom, uint32_t dur, uint32_t now) {
  banner_.active = true;
  strncpy(banner_.text, txt, sizeof(banner_.text) - 1);
  banner_.text[sizeof(banner_.text) - 1] = 0;
  banner_.top = top;
  banner_.bottom = bottom;
  banner_.startMs = now;
  banner_.durationMs = dur;
}

void GameManager::buildSnapshot(uint32_t now) {
  GameSnapshot& s = snap_;
  s.state = state_;
  s.stateElapsedMs = now - stateStart_;
  if (state_ == RaceState::Racing) s.timeLeftMs = GAME_RACE_MS - fm::minv(GAME_RACE_MS, now - stateStart_);
  else if (state_ != RaceState::Finished) s.timeLeftMs = GAME_RACE_MS;
  else s.timeLeftMs = 0;
  s.score = score_;
  s.best = best_;
  s.coins = coins_;
  s.combo = (now - lastCoinMs_ < GAME_COMBO_MS) ? combo_ : 0;
  s.newBest = newBest_;
  s.held = held_;
  s.rouletteActive = roulette_;
  s.rouletteShow = (PowerUp)(1 + ((now - rouletteStart_) / 90) % ((int)PowerUp::Count - 1));
  auto left = [now](uint32_t until) -> uint32_t { return (int32_t)(until - now) > 0 ? until - now : 0; };
  s.turboLeftMs = left(turboUntil_);
  s.shieldLeftMs = left(shieldUntil_);
  s.megaLeftMs = left(megaUntil_);
  s.stunLeftMs = left(stunUntil_);
  int n = 0;
  for (auto& e : ents_) n += e.active;
  s.activeEntities = (uint8_t)n;
  for (int i = 0; i < MAX_POPUPS; ++i) {
    if (popups_[i].active && now - popups_[i].startMs > 900) popups_[i].active = false;
    s.popups[i] = popups_[i];
  }
  if (banner_.active && now - banner_.startMs > banner_.durationMs) banner_.active = false;
  s.banner = banner_;
}

// ------------------------------------------------------------ Rendu monde ---
void GameManager::drawWorld(Canvas& c, const GroundResult& g, uint32_t now) {
  // tri du plus loin au plus proche (algorithme du peintre)
  int order[GAME_MAX_ENTITIES], n = 0;
  for (int i = 0; i < GAME_MAX_ENTITIES; ++i)
    if (ents_[i].active) order[n++] = i;
  for (int a = 1; a < n; ++a) {
    int v = order[a], b = a - 1;
    while (b >= 0 && ents_[order[b]].z < ents_[v].z) { order[b + 1] = order[b]; --b; }
    order[b + 1] = v;
  }

  // éclairage : les sprites suivent la luminosité de la scène
  float bright = fm::clamp(0.55f + 0.45f * g.sceneLuma / 120.f, 0.6f, 1.25f);
  const uint16_t fogCol = rgb(g.groundR, g.groundG, g.groundB);

  for (int k = 0; k < n; ++k) {
    Entity& e = ents_[order[k]];
    const SpawnDef& def = kSpawnTable[e.def];
    const AnimatedSprite* spr = gifs_->get(e.sprite);
    if (!spr) continue;
    int frame = spr->frameAt(now - e.bornMs + e.animOffset);
    float a = e.visibility, scaleMul = 1.f;
    float lift = def.hoverM * (0.5f + 0.5f * sinf(now * 0.005f + e.animOffset));
    float t;
    switch (e.state) {
      case EntityState::Appearing:
        t = fm::saturate((now - e.stateMs) / (float)APPEAR_MS);
        scaleMul = fm::maxv(0.05f, fm::easeOutBack(t));
        a *= t;
        break;
      case EntityState::Collected:
        t = fm::saturate((now - e.stateMs) / (float)COLLECT_MS);
        scaleMul = 1.f + 0.7f * t;
        lift += 0.10f * fm::easeOutCubic(t);
        a *= 1.f - t;
        break;
      case EntityState::Vanishing:
        t = fm::saturate((now - e.stateMs) / (float)VANISH_MS);
        a *= (1.f - t) * (((now / 70) & 1) ? 1.f : 0.35f);
        break;
      default:
        break;
    }
    SpriteLook look;
    look.alpha = (uint8_t)fm::clamp((int)(a * 32.f), 0, 32);
    if (!look.alpha) continue;
    look.brightness = (uint16_t)(bright * 256.f);
    look.fog = (uint8_t)(fm::saturate((e.z - 1.3f) / 2.2f) * 0.45f * 32.f);
    look.fogColor = fogCol;

    ScreenRect r;
    if (def.mode == RenderMode::Billboard) {
      if (e.state != EntityState::Collected)
        SpriteRenderer::drawShadow(c, *cam_, e.x, e.z, def.sizeM * 0.45f, (uint8_t)(16.f * a));
      r = SpriteRenderer::drawBillboard(c, *cam_, *spr, frame, e.x, e.z, def.sizeM * scaleMul, lift, look);
    } else {
      r = SpriteRenderer::drawDecal(c, *cam_, spr->frame(frame), e.x, e.z, def.sizeM * scaleMul, e.rot, look, &g);
    }
    if (r.visible) {
      e.sx = (int16_t)r.cx();
      e.sy = (int16_t)r.y;
    }
  }
}
