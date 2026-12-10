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
- **Overlay** : fait **sur le téléphone** (canvas HTML), PAS sur l'ESP32. L'ESP32 envoie
  juste les images ; le téléphone dessine la vidéo puis les sprites par-dessus.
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
- Le modèle exact de la carte, de la caméra et de la voiture (ESC/servo) n'est pas encore
  connu → à noter ici dès qu'on le sait.
- Sécurité : voiture rapide → failsafe testé roues en l'air avant tout essai au sol.

## Journal
- 2026-12-10 : création du projet, notes initiales, plan d'organisation (docs/plan-projet.html), README.
