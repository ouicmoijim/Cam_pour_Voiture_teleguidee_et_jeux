# KartCam — Caméra sur voiture téléguidée et jeu en réalité augmentée

Une voiture téléguidée équipée d'un **ESP32-S3 + caméra OV5640** :

- **Vue POV en direct** sur le téléphone (ou un PC), avec la plus faible latence possible
- **Jeu façon kart en réalité augmentée** : pièces, boîtes à objets, pièges et plaques turbo
  posés sur le vrai sol, interface arcade, effets glitch / vague / vitesse
- **Pilotage depuis le téléphone** (à venir, branche `controle`)

> **Présentation complète et à jour** : [`docs/presentation-projet.html`](docs/presentation-projet.html)
> (à ouvrir dans un navigateur, fonctionne hors ligne). Ancien plan : [`docs/plan-projet.html`](docs/plan-projet.html).

## Comment ça marche

```
Caméra OV5640 --JPEG--> ESP32-S3 ==== Wi-Fi direct (KartCam) ====> Navigateur
 (compression                (point d'accès,      WebSocket          téléphone ou PC :
  matérielle)                 192.168.4.1)                           sol, mouvement, jeu,
                                                                     effets WebGL, HUD
```

- L'ESP32 crée son propre Wi-Fi : **pas besoin d'Internet ni de routeur**, on joue n'importe où.
  Se connecter au réseau `KartCam` (mot de passe `kartcam123`), ouvrir `http://192.168.4.1`.
- L'ESP32 ne fait qu'envoyer les images JPEG du capteur, telles quelles (aucune recompression).
- **Tout le jeu tourne dans le navigateur** : même code sur téléphone et PC, rien à installer.
  Pourquoi : dessiner sur l'ESP32 obligerait à recompresser chaque image en logiciel
  (+20 à 40 ms et résolution limitée). Détails dans la présentation, section 2.

## Avancement

| Partie | Branche | État |
|--------|---------|------|
| Flux vidéo + web app de jeu | `camera` | compile, testé avec une source de démo ; pas encore essayé sur la carte |
| Pilotage depuis le téléphone | `controle` | à faire |
| Carte du terrain + pièces placées | `jeu-pieces` | à faire |
| Provocateur (déclenche les effets) | — | idée |

## Organisation du dépôt

```
firmware/   Code ESP32-S3 (PlatformIO, C++ / Arduino) : caméra, Wi-Fi, envoi vidéo, serveur web
app/        Web app (HTML / CSS / JavaScript, sans dépendance) : envoyée dans l'ESP32 (LittleFS)
  js/config.js     tous les réglages du jeu, de la vision et des effets
  sprites/         tes animations PNG + manifest.json
docs/       Présentation du projet (HTML autonome)
```

Carte détaillée des fichiers : [`firmware/README.md`](firmware/README.md) et la présentation, section 7.

## Démarrer

```bash
git clone https://github.com/ouicmoijim/Cam_pour_Voiture_teleguidee_et_jeux.git
cd Cam_pour_Voiture_teleguidee_et_jeux
git checkout camera
cd firmware
pio run -t upload        # le firmware
pio run -t uploadfs      # la web app (dossier app/) dans la mémoire flash
```

**Tester la web app sans la voiture** (PC) :

```bash
python -m http.server 8123 --directory app
# puis ouvrir http://localhost:8123            (sol synthétique de démo)
#            http://localhost:8123/?src=webcam (webcam du PC)
#            http://localhost:8123/?esp=192.168.4.1 (la voiture, depuis le PC)
```

Clavier : Entrée = start, Espace = objet, 1 / 2 / 3 = glitch / vague / vitesse, D = vue du sol, F = plein écran.

## Ajouter une animation

1. Dessiner 3-4 PNG, les mettre dans `app/sprites/<nom>/` (ex. `app/sprites/coin/1.png`…).
2. Dans `app/sprites/manifest.json`, retirer le `_` devant le nom (`"_coin"` devient `"coin"`).
3. Nouvel objet de jeu : une ligne dans `app/js/game/SpawnTable.js`.

Sans PNG, un dessin de test provisoire est affiché.

## Matériel

- ESP32-S3 WROOM N16R8 (16 Mo flash, 8 Mo PSRAM) + caméra OV5640 (brochage : `firmware/include/BoardPins.h`, à vérifier)
- Module micro-SD en SPI (optionnel) : SCK 14, MISO 21, MOSI 47, CS 42
- Voiture RC avec ESC et servo standards (modèle à préciser)

## Logiciels (Windows et Linux)

- VS Code + PlatformIO, Git, Python 3, un navigateur récent
- Aseprite ou LibreSprite pour le pixel art

**Sous Linux**, pour le port série :

```bash
sudo usermod -aG dialout $USER   # puis se déconnecter / reconnecter
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## Méthode de travail

- `main` reste toujours fonctionnel ; chaque volet vit dans sa branche.
- `git pull` en arrivant sur un ordinateur, `git push` en partant.
- Ce README et `docs/presentation-projet.html` sont mis à jour à chaque étape.
