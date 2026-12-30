# honmaru-vita: Tekken 4 for the PS Vita

The PS Vita port of [honmaru](https://github.com/AngeloGalav/honmaru), the open-source reimplementation of the Tekken 4 engine. It is
native code, not an emulator. **Nothing of the game is in here**: you pack your own disc (NTSC-U, SLUS-20328) on a PC, and the console
reads the result: some 730 MB, where the disc is 2.7 GB.

| | |
| --- | --- |
| ![Yoshimitsu throws Kazuya at the airport](docs/screenshots/airport.jpg) | ![Paul against Marduk on the beach](docs/screenshots/beach.jpg) |
| ![The character select](docs/screenshots/select.jpg) | ![Paul against Marduk, before the fight](docs/screenshots/versus.jpg) |

*The same game on Linux, at 1280 × 720; the console draws it at 960 × 544. Pictures from a console are still to come.*

## State

It is work in progress, and there is no release yet. On a real console the menus, the fights and the films run. The aim is a steady
60 fps everywhere, at the screen's full 960 by 544; it is close, not there.

Fights the console plays against itself, two Xiaoyus in skirts (the dearest pair tried, for their cloth), 2026-12-29, the
fighting alone:

| Stage | Frames a second | Frames that came late |
| --- | --- | --- |
| Beach | 59.8 | 0.2 % |
| Arena | 57.0 | 5 % |
| Jungle | 55.4 | 8 % |

These are of one test fight each, with the fourth core open (below). Other stages and fighters differ.

**Known to be wrong**

- Slowdowns: the arena after strong hits, the Jungle's deep background, the foggy stage when much of its fog is in view.
- The picture stands still for a moment at a round's end.
- Now and then a polygon of a stage was black for one frame; whether that still happens is not known.

[docs/HANDOFF.md](docs/HANDOFF.md) has every measurement and what was tried, the newest first.

## Free space

**Have 1 GB free on the memory card** (`ux0:`). The game's data takes about 730 MB of it:

| In `ux0:data/honmaru` | What it is | Size |
| --- | --- | --- |
| `tekken4.pak` | fighters, stages, menus, music and sound | 457 MB |
| `films/` | the 27 films, made smaller for the console | 232 MB |
| `title.bin`, `title2.bin`, `backdrop.bin` | the moving pictures behind the title and the menus | 41 MB |
| `waves.bin` | a small table for the water | under 1 KB |

The rest is room for the application (its `.vpk` is 3.4 MB) and for what the game writes in the same folder: saves, settings, a log and
the shaders it compiles, all small.

To update, replace the `.vpk`; the data is copied again only when a change to it says so. To remove everything, delete the application
and `ux0:data/honmaru`, **which holds your saves too** (`saves/`).

The PC needs room for the disc's image (2.7 GB), the data, the films while they are converted, and the Docker images (the Vita's
compiler alone is 2.2 GB).

## To play

On a PC with Docker, in a clone with its submodule (`git clone --recursive`):

1. `./pack.sh "<your disc image>"` makes the console's data from your disc.
2. `vita/build.sh` makes `build/vita/vita/honmaru.vpk`.
3. Copy the folder `build/card/honmaru` to `ux0:data/`, so that `ux0:data/honmaru/tekken4.pak` is there, and install the `.vpk`.

The console needs homebrew enabled and `ur0:data/libshacccg.suprx`, Sony's shader compiler. **Optional**: with the CapUnlocker plugin
the game also uses the fourth core, for the fighters' cloth among others. It runs without it, slower.

The game's own options menu has the port's settings too, among them the resolution (544, 448 or 368 lines) and a 30 fps lock that keeps
the game's speed (off by default).

## What is where

| Folder | What it is |
| --- | --- |
| `honmaru/` | the game's core, a submodule at a fixed commit |
| `pack/` | the data file's reader ([docs/PACK.md](docs/PACK.md)) |
| `packer/` | the PC's program that makes the data from the disc |
| `vita/` | what the console gives the game: picture, sound, films, pads, saves |
| `tools/` | the tests, a viewer for the PC and the scripts that reach the console |
| `docs/` | the state and its history, the data's format, what the port asks of the core |

Everything is built in Docker: `docker/host.sh` runs the PC's tools, `docker/vita.sh` the Vita's. What comes from others is in
[THIRD-PARTY-NOTICES.md](THIRD-PARTY-NOTICES.md).

## Licence

[GNU General Public License, version 3](LICENSE), as [honmaru](https://github.com/AngeloGalav/honmaru) itself. It covers this project's
code, not Tekken 4: the game, its characters and its pictures, those in the screenshots too, belong to Bandai Namco.
