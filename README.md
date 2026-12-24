# Star Fox 64 for the Miyoo Mini Plus

*[Deutsche Anleitung](README.de.md)*

A port of [Starship](https://github.com/HarbourMasters/Starship), the PC port of Star Fox 64 / Lylat Wars, to the Miyoo Mini Plus with Onion OS. The handheld has no graphics chip, so this version draws everything with its own software renderer, written for the ARM NEON unit of the Miyoo.

> **No game data included.** You need your own dump of a Star Fox 64 or Lylat Wars cartridge. This repository and its releases contain no ROM, graphics, music or text from the game. Please do not ask for them. (The decompiled C code taken over from Starship includes some tables of numbers and four tiny textures, as in every copy of Starship.) This is a fan project without any connection to Nintendo.

## What you need

- Miyoo Mini **Plus** (tested with Onion 4.3.1-1; the Miyoo Mini without Plus is untested)
- the *Ports* collection, installed with Onion's Package Manager
- one of these ROMs, as `.z64`, `.n64` or `.v64`:

| Version | Languages | SHA-1 of the `.z64` form | Status |
|---|---|---|---|
| USA 1.1 (Rev A) | English | `09f0d105f476b00efa5303a3ebc42e60a7753b7a` | tested |
| Europe 1.0 (Lylat Wars) | German, French, English | `05b307b8804f992af1a1e2fbafbd588501fdf799` | tested |
| USA 1.0 | English | `d8b1088520f7c5f81433292a9258c1184afa1457` | should work, untested |

`.n64` and `.v64` files hold the same data in another byte order. Their checksums differ, and they are converted automatically.

## Installation

1. Download `StarFox64-MiyooMiniPlus-<version>.zip` from [Releases](https://github.com/raph-ael/StarshipMiyooMiniPlus/releases) and unpack it onto the root of the SD card. The folder `Roms` is merged with the one that is already there.
2. Copy your ROM into `Roms/PORTS/Games/StarFox64/`. The file name does not matter.
3. On the Miyoo, open *Ports* and run *~Import ports*. The game then appears under *Platform*.
4. Start it. The first start creates the file `sf64.o2r` from your ROM. **This took less than 2 minutes on the author's device.** Leave the device switched on; later starts skip this step.

After that you may delete the ROM from the card. Keep `sf64.o2r`.

**Updating:** unpack the new ZIP over the old one. Your save is not part of the ZIP and stays. If the release notes ask for it, delete `sf64.o2r` and put the ROM back so that it is created again. `settings.txt` is replaced, so note your changes.

## Controls

| Miyoo | Action |
|---|---|
| D-pad | steer |
| A | laser (hold to charge) |
| B | bomb |
| X | change view |
| Y | answer the radio |
| L1 / R1 | bank left / right, press twice to roll |
| L2 | brake |
| R2 | boost |
| Start | pause |
| Select | N64 L button |
| Menu (short) | quit |

## Language

With the European ROM the texts follow the language set in Onion (German, French, otherwise English). To choose yourself, edit `Roms/PORTS/Games/StarFox64/settings.txt`:

```
LANGUAGE=de       # auto, en, de or fr
VOICES=lylat      # english or lylat
```

As on the original cartridge, the voices are English or the animal language "Lylat". There is no German or French speech. A few words, such as those in the ranking table, are English in every language. The American ROM contains only English.

## Saves

The game saves by itself in `default.sav` in the game folder. Copy that file for a backup.

## Speed

The game logic runs at 30 steps per second, as in the American version, also with the European ROM. On the author's device a normal session drew 28.8 to 30 pictures per second. Busy scenes in Zoness and Solar can drop to about 24; the game then leaves out pictures instead of slowing down.

## Known limits

- Every level has been started and played automatically for a short while. Not every boss, ending and secret path has been checked.
- The multiplayer mode needs several controllers and is not useful on this device.
- Starship's settings menu, mods with new graphics and widescreen are not available or not tested.

## If something does not work

| Problem | Help |
|---|---|
| The game is not in the list | Run *~Import ports*. The path must be `Roms/PORTS/Games/StarFox64/starship.o2r` |
| "No ROM found" | The ROM must be unpacked (no `.zip`) and lie next to `start.sh` |
| "This ROM could not be used" | Compare the SHA-1 with the table; Japanese, Chinese and modified ROMs do not work. Details are in `convert.log` |
| The first start was interrupted | Just start again, an unfinished file is never used |
| The game quits | Open an [issue](https://github.com/raph-ael/StarshipMiyooMiniPlus/issues) and attach `log.txt`. **Never attach your ROM, `sf64.o2r` or save** |

## Building it yourself

Linux with `bash`, `git`, `python3` and a C/C++ compiler (only needed for the PC version). No root rights: the script downloads the compiler (Zig), CMake, Ninja and all libraries into `miyoo/work`.

```bash
git clone https://github.com/raph-ael/StarshipMiyooMiniPlus.git
cd StarshipMiyooMiniPlus
git config core.hooksPath miyoo/hooks   # refuses commits with game data
miyoo/setup.sh arm
miyoo/build.sh arm                      # the game
miyoo/build.sh mkassets-arm             # the ROM converter
miyoo/package.sh 1.0                    # miyoo/out/StarFox64-MiyooMiniPlus-1.0.zip
```

For tests on the PC use `host` instead of `arm`; `miyoo/tools/run.sh` plays without a screen and stores pictures.

| Path | Content |
|---|---|
| `libultraship/src/graphic/Fast3D/` | the graphics library with the software renderer |
| `src/port/Language.cpp` | languages of the European version |
| `assets/yaml/eu/rev0/` | where things are in the European ROM (names, positions and sizes only), created by `miyoo/tools/eu_yaml.py` |
| `tools/Torch/` | ROM converter, changed to get by with the memory of the Miyoo |
| `miyoo/` | build scripts, start script, tools |
| `miyoo/check-no-gamedata.py` | refuses ROMs, extracted data and saves in commits, pushes and releases |

## Credits and licences

Based on Starship commit `cb19785b`, libultraship `45c4f8d6` and Torch `f75facb`. Thanks to HarbourMasters, to the [Star Fox 64 decompilation](https://github.com/sonicdcer/sf64) and to everybody named in [Starship's README](docs/STARSHIP.md). Thanks also to the Onion team.

Starship is published under [CC0](LICENSE.md). The other parts and their licences are listed in [THIRD_PARTY.md](THIRD_PARTY.md). Star Fox and Lylat Wars are trademarks of Nintendo.
