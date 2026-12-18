# Firmware ESP32-S3 — KartCam

Le firmware fait **le minimum, le plus vite possible** : capturer les images JPEG du capteur,
les envoyer au navigateur, servir la web app. Tout le jeu est dans `../app/` (navigateur).

## Carte des modules

| Fichier | Rôle |
|---------|------|
| `include/Config.h` | **Tous les réglages** : Wi-Fi (SSID, mot de passe, canal), caméra (taille, qualité, XCLK), carte SD |
| `include/BoardPins.h` | Brochage caméra + carte SD (type Freenove / ESP32-S3-EYE, **à vérifier**) |
| `src/main.cpp` | Démarrage : stockage → caméra → Wi-Fi → envoi vidéo → serveur web ; stats toutes les 5 s |
| `src/camera/CameraManager` | Initialise l'OV5640 en JPEG, change taille / qualité en direct |
| `src/net/NetworkManager` | Point d'accès Wi-Fi, économie d'énergie désactivée (`WIFI_PS_NONE`) |
| `src/net/VideoStreamer` | Tâche sur le cœur 1 : dernière image → en-tête 16 octets → WebSocket `/ws` |
| `src/net/WebServer` | Serveur HTTP port 80 : fichiers de LittleFS (ou `/sprites/` depuis la SD) |
| `src/net/Protocol.h` | Format binaire des images + commandes texte (`ping`, `cam`, `info`, réservé `drv`) |
| `src/storage/Storage` | LittleFS (web app) + carte micro-SD en SPI (optionnelle) |

## Protocole (WebSocket `ws://192.168.4.1/ws`)

- ESP32 → navigateur, binaire : `'K' 'C' version type | frameId u32 | captureUs u32 | largeur u16 | hauteur u16 | JPEG…` (petit-boutiste)
- Navigateur → ESP32, texte : `ping <n>` (réponse `pong <n>`), `cam <taille 0-3> <qualité 4-63>`, `info`

## Compiler et téléverser

```bash
pio run                  # compiler
pio run -t upload        # téléverser le firmware
pio run -t uploadfs      # téléverser la web app (data_dir = ../app)
pio device monitor       # voir les stats (images/s, kb/s, durée d'envoi)
```

État au 2026-12-18 : compile (RAM 16 %, flash 13 %), image LittleFS OK. Pas encore testé sur la carte.

## Points d'attention

- Ne pas mettre XCLK à 16 MHz (voir `Config.h`).
- La version « tout sur l'ESP32 » (vision, jeu, effets en C++) est dans l'historique Git :
  commit `0016fc4`, gardée comme référence.
