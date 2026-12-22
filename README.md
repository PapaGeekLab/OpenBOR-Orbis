# OpenBOR-Orbis

**Français** · [English](#english)

## Français

**OpenBOR-Orbis** (appelée « OpenBOR PS4 » sur la console) fait tourner [OpenBOR](https://github.com/DCurrent/openbor), le moteur libre de jeux de baston à défilement (beat'em up), sur une **PS4 jailbreakée**.
À notre connaissance, c'est le premier portage d'OpenBOR sur PS4.

- Plein écran 1920x1080, son, manette DualShock 4.
- Menu d'OpenBOR pour choisir son module (.pak).
- **Aucun jeu n'est fourni.** Il faut ses propres modules .pak.
- **Jailbreak obligatoire** : l'appli est un paquet homebrew (fPKG), elle ne tourne pas sur une PS4 non modifiée.

### Installation

1. Installer le paquet `OpenBOR-PS4-vX.YY.pkg` (page [Releases](https://github.com/PapaGeekLab/OpenBOR-Orbis/releases)) avec l'installateur de paquets de votre PS4 jailbreakée.
2. Lancer **OpenBOR PS4** une première fois : l'appli crée le dossier `/data/OpenBOR/` et ses sous-dossiers.
3. Copier vos modules `.pak` (par FTP par exemple) dans **`/data/OpenBOR/Paks/`**.
4. Relancer l'appli et choisir le module dans la liste.

Dossiers :

| Dossier | Contenu |
|---|---|
| `/data/OpenBOR/Paks/` | vos modules `.pak` |
| `/data/OpenBOR/Saves/` | sauvegardes et réglages des modules |
| `/data/OpenBOR/Logs/` | journaux d'OpenBOR, `crash.log` en cas de plantage |
| `/data/OpenBOR/ScreenShots/` | captures d'écran |

Si le dossier Paks est vide, l'appli l'indique à l'écran au lieu de planter.

### Boutons

Menu des modules :

| Bouton | Action |
|---|---|
| Croix ou OPTIONS | lancer le module |
| Haut / Bas (croix directionnelle ou stick gauche) | choisir |
| Rond | lecteur de musique d'OpenBOR |
| Carré | voir les journaux |
| Triangle | quitter l'appli |

En jeu (réglage par défaut, modifiable dans les options d'OpenBOR) :

| Bouton | Action |
|---|---|
| Croix directionnelle ou stick gauche | se déplacer |
| Carré | attaque |
| Croix | saut |
| Triangle | spécial |
| Rond | attaque 2 |
| L1 / R1 | attaques 3 / 4 |
| OPTIONS | start / pause |
| R3 | échap (menu d'OpenBOR) |
| **Pavé tactile, deux appuis rapides** | revenir au menu des modules |

### Limites connues

- Les musiques au vieux format **.bor** restent muettes (le moteur OpenBOR actuel ne les lit plus). Les musiques .ogg marchent.
- Les vidéos **WebM** des modules ne sont pas jouées.
- Pas d'accélération graphique (OpenGL) : l'image est calculée par le processeur, ce qui suffit pour ces jeux 2D.

### Compiler soi-même

Voir [build.sh](build.sh). Il faut Linux (ou WSL), la chaîne PacBrew PS4 (OpenOrbis + bibliothèques) dans `/opt/pacbrew/ps4/openorbis`, `git` et `python3`.

```
bash build.sh                              # appli autonome  -> build/autonome/eboot.bin
VARIANTS="autonome lanceur" bash build.sh  # + variante « lanceur » (lancée par une autre appli avec rom=<chemin du .pak>)
```

Le script télécharge OpenBOR au commit `541e59c552` (11/11/2026), applique `patch/apply-patch.py`, compile 99 fichiers et signe l'eboot (fself homebrew). Le paquet PS4 se fabrique ensuite avec les outils OpenOrbis (`param.sfo` : TITLE_ID `OBOR00001`).

Principales adaptations PS4 (détails dans les commentaires de `patch/`) :

- affichage direct par `sceVideoOut` (SDL ne sert qu'au son, à la manette et à l'horloge) ;
- tas mémoire propre en mémoire directe (le `malloc` de la chaîne réserve 2,5 Go au démarrage, la PS4 refuse) ;
- identité homebrew simple (l'identité « système » fait tuer l'appli à l'ouverture de l'écran) ;
- retour des images .gif/.pcx/.bmp (lecteur d'OpenBOR de 2024) ;
- boîte noire : rapport de plantage dans `Logs/crash.log`, journal détaillé si le fichier `/data/OpenBOR/debug.txt` existe.

### Signaler un problème

Ouvrez une [issue](https://github.com/PapaGeekLab/OpenBOR-Orbis/issues) avec le nom du module et le contenu de `Logs/crash.log`. **Ne joignez jamais de module ni de lien vers un module que vous n'avez pas le droit de partager.**

Le journal du projet : [papageeklab.com](https://papageeklab.com).

### Licence

BSD 3-Clause, comme OpenBOR. Voir [LICENSE](LICENSE) et [NOTICE.md](NOTICE.md).

---

## English

**OpenBOR-Orbis** (shown as "OpenBOR PS4" on the console) runs [OpenBOR](https://github.com/DCurrent/openbor), the free side-scrolling beat'em up engine, on a **jailbroken PS4**.
To our knowledge, this is the first port of OpenBOR to the PS4.

- Fullscreen 1920x1080, sound, DualShock 4 controller.
- OpenBOR's own menu to pick a module (.pak).
- **No game is included.** You need your own .pak modules.
- **Jailbreak required**: this is a homebrew package (fPKG); it does not run on an unmodified PS4.

### Installation

1. Install `OpenBOR-PS4-vX.YY.pkg` (see [Releases](https://github.com/PapaGeekLab/OpenBOR-Orbis/releases)) with the package installer of your jailbroken PS4.
2. Start **OpenBOR PS4** once: it creates `/data/OpenBOR/` and its sub-folders.
3. Copy your `.pak` modules (over FTP, for example) to **`/data/OpenBOR/Paks/`**.
4. Start the app again and pick a module from the list.

Folders:

| Folder | Contents |
|---|---|
| `/data/OpenBOR/Paks/` | your `.pak` modules |
| `/data/OpenBOR/Saves/` | module saves and settings |
| `/data/OpenBOR/Logs/` | OpenBOR logs, `crash.log` if something crashes |
| `/data/OpenBOR/ScreenShots/` | screenshots |

If the Paks folder is empty, the app says so on screen instead of crashing.

### Buttons

Module menu:

| Button | Action |
|---|---|
| Cross or OPTIONS | start the module |
| Up / Down (d-pad or left stick) | choose |
| Circle | OpenBOR music player |
| Square | view logs |
| Triangle | quit the app |

In game (default mapping, can be changed in OpenBOR's options):

| Button | Action |
|---|---|
| D-pad or left stick | move |
| Square | attack |
| Cross | jump |
| Triangle | special |
| Circle | attack 2 |
| L1 / R1 | attacks 3 / 4 |
| OPTIONS | start / pause |
| R3 | escape (OpenBOR menu) |
| **Touchpad, two quick presses** | back to the module menu |

### Known limits

- Music in the old **.bor** format stays silent (current OpenBOR no longer plays it). .ogg music works.
- **WebM** videos inside modules are not played.
- No graphics acceleration (OpenGL): frames are drawn by the CPU, which is enough for these 2D games.

### Building

See [build.sh](build.sh). You need Linux (or WSL), the PacBrew PS4 toolchain (OpenOrbis + libraries) in `/opt/pacbrew/ps4/openorbis`, `git` and `python3`.

```
bash build.sh                              # standalone app -> build/autonome/eboot.bin
VARIANTS="autonome lanceur" bash build.sh  # + "launcher" variant (started by another app with rom=<path to .pak>)
```

The script downloads OpenBOR at commit `541e59c552` (2026-11-11), applies `patch/apply-patch.py`, compiles 99 files and signs the eboot (homebrew fself). The PS4 package is then made with the OpenOrbis tools (`param.sfo`: TITLE_ID `OBOR00001`).

Main PS4 changes (details in the comments under `patch/`; comments are in French):

- direct display through `sceVideoOut` (SDL is only used for sound, controller and timer);
- own heap in direct memory (the toolchain's `malloc` reserves 2.5 GB at start-up, which the PS4 refuses);
- plain homebrew identity (the "system" identity gets the app killed when the screen opens);
- .gif/.pcx/.bmp images back (OpenBOR's 2024 image loader);
- black box: crash report in `Logs/crash.log`, detailed log when `/data/OpenBOR/debug.txt` exists.

### Reporting a problem

Open an [issue](https://github.com/PapaGeekLab/OpenBOR-Orbis/issues) with the module name and the content of `Logs/crash.log`. **Never attach or link a module you are not allowed to share.**

Project blog: [papageeklab.com](https://papageeklab.com).

### Licence

BSD 3-Clause, like OpenBOR. See [LICENSE](LICENSE) and [NOTICE.md](NOTICE.md).
