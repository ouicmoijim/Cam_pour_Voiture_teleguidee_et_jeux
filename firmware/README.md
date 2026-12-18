# Firmware KartCam AR (ESP32-S3 + OV5640)

## Compiler / téléverser
```
cd firmware
pio run -t upload        # firmware
pio run -t uploadfs      # (optionnel) sprites dans la flash : firmware/data/sprites/*.spr
pio device monitor
```
Téléphone : Wi-Fi `KartCam` (mdp `kartcam123`) → http://192.168.4.1

## Où est quoi
| Dossier | Module | Rôle |
|---|---|---|
| `include/Config.h` | — | **tous les réglages** |
| `include/BoardPins.h` | — | brochage caméra + SD |
| `src/app/` | `App` | assemblage + pipeline 2 cœurs |
| `src/camera/` | `CameraManager` | capture RGB565 QVGA |
| `src/vision/` | `GroundDetection`, `VisualOdometry`, `CameraModel` | sol, vitesse, géométrie |
| `src/sprites/` | `GifManager`, `SpriteRenderer` | animations .spr, rendu en perspective |
| `src/game/` | `GameManager`, `RandomSpawner`, `SpawnTable` | règles, apparitions, catalogue d'objets |
| `src/effects/` | `EffectManager`, `GlitchEffect`, `WaveEffect`, `SpeedEffect` | effets plein écran |
| `src/ui/` | `GameUI` | HUD cartoon |
| `src/net/` | `NetworkManager`, `StreamServer`, `FrameStore` | Wi-Fi, page, API, MJPEG |
| `src/storage/` | `Storage` | SD (SPI) + LittleFS |
| `src/core/` | `Gfx`, `Color`, `Font5x7`, `FastMath`, `ParallelRunner` | outils de base |

## Sprites attendus (à dessiner)
`coin`, `itembox`, `hazard`, `glitchbug`, `boostpad` — 3-4 PNG chacun, convertis avec :
```
python tools/png2spr.py assets/export/coin_*.png -o firmware/data/sprites/coin.spr --ms 120
```
(`boostpad` est posé à plat au sol : `--anchor center`). Sans fichier, un placeholder est généré.
Ajouter un objet = une ligne dans `src/game/SpawnTable.cpp`.

## API
`/api/start` · `/api/use` · `/api/effect?name=glitch|wave|speed&i=0.8&ms=2000` · `/api/stop` ·
`/api/debug` (vue du sol) · `/api/perf` · `/api/status`
