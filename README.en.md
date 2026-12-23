# Alien Trilogy 360

[PortuguÃªs (Brasil)](README.md) Â· **English** Â· [EspaÃ±ol](README.es.md)

A community port of *Alien Trilogy* to Xbox 360 by Matheus, based on [Alien Trilogy: Enhanced Version](https://github.com/Atlantean98/Alien-Trilogy-Enhanced-Version) by Atlantean / NobleElite. The game logic runs natively and uses data imported from your own US PlayStation disc (SLUS-00007).

## Project status

- Campaign progression, checkpoints, and optional saves during missions.
- Independent sensitivity and dead zone settings for both analog sticks.
- Optional enhanced textures and video. The code supports HD frames for the Facehugger attack and filtering for close-up explosions.
- Automated testing opened 36 maps on Xbox 360 and verified checkpoints across all 35 missions. A full campaign playthrough is still pending.

## Building

Use a Linux environment with Python 3, CMake, Ninja, and an Xbox 360 toolchain compatible with this project.

```sh
python3 tools/import_pc_ps1.py --disc "/path/Alien Trilogy (USA).cue"
bash platform/xbox360/build.sh
bash platform/xbox360/package.sh
```

The build script looks for the SDK in `~/xsdk`. Set `XSDK` to use a different path. The local package is written to `dist/AlienTrilogy`.

The [HD texture guide](platform/xbox360/TEXTURAS-HD.md) covers converting compatible packs. The repository contains source code. Disc data, textures, videos, and game executables are kept outside it.

## Credits and license

Xbox 360 port by Matheus. Base code by Atlantean / NobleElite under the [MIT license](LICENSE). *Alien Trilogy* (1996) was developed by Probe Entertainment and published by Acclaim. This is an independent fan project.

## Channels

[Matherzin](https://www.youtube.com/@matherzin) · [Lil Matt](https://www.youtube.com/@LilMattGaming)

[Installation guide](INSTALL.md)
