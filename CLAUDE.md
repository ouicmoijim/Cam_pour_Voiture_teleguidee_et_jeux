# CLAUDE.md — Mémoire du projet « Caméra sur voiture téléguidée + jeu »

> Notes de travail pour Claude (et pour toi). À relire au début de chaque session.
> Langue du projet : **français**. Dépôt : https://github.com/ouicmoijim/Cam_pour_Voiture_teleguidee_et_jeux

## La vision en une phrase
Une voiture RC rapide équipée d'un **ESP32-S3-CAM** qui envoie son POV au **téléphone**,
qu'on pilote **depuis le téléphone**, avec un **overlay pixel art façon kart vu de derrière**
et, plus tard, des **pièces virtuelles à ramasser** sur le sol.

## Les 3 volets (une branche Git chacun)
| # | Volet | Branche | Priorité |
|---|-------|---------|----------|
| 1a | Flux vidéo ESP32-S3 → téléphone, faible latence | `camera` | **EN PREMIER** |
| 1b | Overlay pixel art (kart vu de derrière) sur la vidéo | `overlay` | 2 |
| 2 | Contrôle de la voiture depuis le téléphone, faible latence | `controle` | 3 |
| 3 | Pièces à ramasser (carte + apparition aléatoire) | `jeu-pieces` | 4 (si faisable) |

`main` = toujours stable + documentation. On fusionne une branche dans `main` quand elle marche.

## Décisions techniques (état actuel — à réviser si on apprend du nouveau)
- **Réseau** : l'ESP32 crée son propre Wi-Fi (**mode SoftAP**), le téléphone s'y connecte
  directement → pas de routeur, latence minimale et stable. Canal Wi-Fi fixe, `WIFI_PS_NONE`
  (économie d'énergie désactivée).
- **Vidéo** : le capteur (OV2640/OV3660/OV5640) encode en **JPEG matériellement** → on envoie
  du MJPEG. Point de départ : **QVGA 320×240** ou HVGA, qualité JPEG ~12-20, `fb_count = 2`,
  `CAMERA_GRAB_LATEST` (toujours la dernière image, jamais de retard accumulé), PSRAM activée.
  - Étape 1 : flux HTTP MJPEG (le plus simple, pour valider le matériel).
  - Étape 2 : images JPEG en **WebSocket binaire** (moins de mise en tampon que MJPEG HTTP,
    même canal que le contrôle possible). Mesurer la latence à chaque étape.
  - Option avancée si nécessaire : UDP + app native (le navigateur ne fait pas d'UDP brut).
- **Overlay** : ~~sur le téléphone~~ → **révisé le 2026-12-18 : tout est rendu SUR l'ESP32**
  (demande de l'utilisateur). Pipeline : capture **RGB565** QVGA → détection du sol +
  odométrie visuelle (cœur 0) → sprites + effets + HUD dessinés dans le tampon caméra
  (cœur 1) → réencodage JPEG logiciel (`fmt2jpg_cb`, pas d'encodeur matériel sur le S3)
  → MJPEG port 81. Code : `firmware/` (voir `firmware/README.md` pour la carte des modules).
  Sprites = suites de PNG converties en `.spr` par `tools/png2spr.py` (pas de décodeur PNG
  embarqué). Placeholders procéduraux si un `.spr` manque.
- **App téléphone** : **web app (HTML/JS/Canvas)** servie par l'ESP32 lui-même (LittleFS)
  → on ouvre `http://192.168.4.1` dans le navigateur, rien à installer, marche Android/iPhone.
  Plein écran / PWA. Option future : Flutter si on a besoin d'UDP.
- **Contrôle** : petits paquets **binaires** (ex. 6 octets : n° séquence, gaz, direction,
  boutons) envoyés à ~50 Hz par WebSocket (TCP_NODELAY). **Failsafe obligatoire** : si
  aucune commande reçue depuis ~250 ms → gaz au neutre.
  ESP32 → ESC et servo en **PWM 50 Hz (1000-2000 µs)** via LEDC/MCPWM. Masse commune,
  alimentation 5 V via le BEC de l'ESC (ou régulateur séparé).
- **Pièces / carte** : l'ESP32-S3 est trop faible pour du SLAM visuel. Plan par phases :
  1. **Monde virtuel 2D** + estimation de position par **odométrie** (commandes + IMU
     type MPU6050/BNO085, + encodeur de roue si possible). Le sol est supposé plat et la
     caméra fixe → projection des pièces sur l'image par **homographie constante**
     (pas besoin de « reconnaître » le sol).
  2. Mode « exploration puis jeu » (idée de l'utilisateur) : on roule d'abord, on enregistre
     la trajectoire = zone jouable, puis les pièces apparaissent sur les zones visitées.
  3. Correction de dérive avec des **marqueurs ArUco** au sol/aux murs, détectés côté
     téléphone (OpenCV.js) si la dérive est trop grande.

## Organisation du dépôt (prévue)
```
firmware/      Projet PlatformIO (C++ / framework Arduino) pour l'ESP32-S3
  src/  include/  data/ (fichiers web envoyés en LittleFS)  platformio.ini
app/           Web app téléphone (index.html, js/, css/) — copiée dans firmware/data
assets/        Pixel art : sources .aseprite + exports .png (spritesheets)
docs/          Documentation, plan HTML, mesures de latence, schémas de câblage
hardware/      Câblage, brochage, liste de pièces (BOM)
tools/         Scripts Python (tests de latence, conversion d'assets…)
```

## Environnement (2 ordinateurs : Windows + Linux)
Tout doit être multiplateforme : VS Code + PlatformIO, Git, Python 3, Chrome/Firefox,
Aseprite ou LibreSprite (pixel art). Sous Linux : ajouter l'utilisateur au groupe
`dialout` et installer les règles udev PlatformIO pour accéder au port série.
Fins de ligne normalisées en LF via `.gitattributes`. Toujours `git pull` en arrivant,
`git push` en partant.

## Points d'attention
- Les cartes ESP32-S3-CAM utilisent beaucoup de GPIO pour la caméra → vérifier le
  brochage exact de la carte (modèle à confirmer) avant de choisir les broches PWM.
- Carte : **ESP32-S3-WROOM N16R8** (16 Mo flash, 8 Mo PSRAM octale — l'utilisateur a écrit
  « N16RB », supposé N16R8) + caméra **OV5640**, brochage type Freenove/ESP32-S3-EYE
  (`firmware/include/BoardPins.h`, à vérifier). Module micro-SD en SPI prévu (SCK 14,
  MISO 21, MOSI 47, CS 42). GPIO libres pour servo/ESC/IMU : 1, 2, 41, 48.
  Voiture (ESC/servo) : modèle encore inconnu.
- Ne pas mettre XCLK à 16 MHz : le pilote passerait en EDMA→PSRAM et on dessine dans les
  tampons caméra (problème de cohérence de cache).
- Le code n'a pas encore été compilé (pas de PlatformIO sur le PC Windows au 2026-12-18).
- Sécurité : voiture rapide → failsafe testé roues en l'air avant tout essai au sol.

## Journal
- 2026-12-10 : création du projet, notes initiales, plan d'organisation (docs/plan-projet.html), README.
- 2026-12-18 : firmware AR complet écrit (sol, odométrie, sprites, jeu, 3 effets, HUD,
  stream, API) + `tools/png2spr.py`. Non compilé, non testé sur la carte.
