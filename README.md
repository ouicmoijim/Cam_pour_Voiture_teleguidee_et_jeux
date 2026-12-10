# 🏎️ RC Kart Cam — Caméra sur voiture téléguidée et jeux

Une voiture téléguidée rapide équipée d'un **ESP32-S3-CAM** :

- 📹 **Vue POV en direct** sur le téléphone, avec la plus faible latence possible
- 🎮 **Pilotage depuis le téléphone** (manette tactile ou inclinaison)
- 👾 **Overlay pixel art** : un kart vu de derrière, dessiné par-dessus la vidéo
- 🪙 **Pièces virtuelles** à ramasser au sol (à venir)

> Le plan complet (architecture, choix techniques, organisation) est dans
> [`docs/plan-projet.html`](docs/plan-projet.html) — à ouvrir dans un navigateur.

## Comment ça marche

```
Caméra ──JPEG──▶ ESP32-S3 ══ Wi-Fi direct (point d'accès) ══▶ Téléphone
                    ▲                                         (navigateur :
ESC + servo ◀─PWM───┘◀════════ commandes binaires 50 Hz ═════  vidéo + overlay + manette)
```

- L'ESP32 crée son propre réseau Wi-Fi : on s'y connecte avec le téléphone et on ouvre
  `http://192.168.4.1`. Aucune application à installer.
- L'ESP32 fait le minimum (capturer, envoyer, piloter les moteurs) ; le téléphone fait
  l'affichage, l'overlay et la logique de jeu.
- **Failsafe** : sans commande pendant 250 ms, la voiture revient au neutre.

## Avancement

| Volet | Branche | État |
|-------|---------|------|
| Flux vidéo faible latence | `camera` | 🚧 en cours (priorité) |
| Overlay pixel art | `overlay` | ⏳ à faire |
| Contrôle depuis le téléphone | `controle` | ⏳ à faire |
| Pièces à ramasser | `jeu-pieces` | 💡 idée |

## Organisation du dépôt

```
firmware/   Code ESP32-S3 (PlatformIO, C++ / Arduino)
app/        Web app du téléphone (HTML / CSS / JavaScript)
assets/     Pixel art (sources .aseprite + exports .png)
docs/       Plan du projet et documentation
hardware/   Brochage, câblage, liste de pièces
tools/      Scripts Python (tests de latence, conversions)
```

## Matériel

- Voiture RC avec ESC et servo de direction standards (signal PWM)
- Carte ESP32-S3 avec caméra (OV2640 / OV3660 / OV5640) et PSRAM
- Téléphone avec un navigateur récent
- *(plus tard)* IMU MPU6050 ou BNO085 pour le jeu

*Modèles exacts à préciser dans [`hardware/`](hardware/).*

## Logiciels (Windows et Linux)

- [VS Code](https://code.visualstudio.com/) + extension [PlatformIO IDE](https://platformio.org/)
- [Git](https://git-scm.com/)
- [Aseprite](https://www.aseprite.org/) ou [LibreSprite](https://libresprite.github.io/) pour le pixel art
- Python 3 (outils)

**Sous Linux**, pour accéder au port série de l'ESP32 :

```bash
sudo usermod -aG dialout $USER   # puis se déconnecter / reconnecter
curl -fsSL https://raw.githubusercontent.com/platformio/platformio-core/develop/platformio/assets/system/99-platformio-udev.rules | sudo tee /etc/udev/rules.d/99-platformio-udev.rules
sudo udevadm control --reload-rules && sudo udevadm trigger
```

## Démarrer

```bash
git clone https://github.com/ouicmoijim/Cam_pour_Voiture_teleguidee_et_jeux.git
cd Cam_pour_Voiture_teleguidee_et_jeux
git checkout camera
# Ouvrir le dossier firmware/ dans VS Code avec PlatformIO, puis Build ▶ Upload
```

## Méthode de travail

- `main` reste toujours fonctionnel ; chaque volet vit dans sa branche.
- `git pull` en arrivant sur un ordinateur, `git push` en partant.
- Une branche qui fonctionne est fusionnée dans `main`.
