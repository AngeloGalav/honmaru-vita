# honmaru for the PS Vita

The PS Vita port of [honmaru](https://github.com/AngeloGalav/honmaru), the open-source reimplementation of the Tekken 4 engine. It is
native code, not an emulator. **Nothing of the game is in here**: you pack your own disc (NTSC-U, SLUS-20328) on a PC, and the console
reads the result, a fraction of the disc's size.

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

## To play

On a PC with Docker, in a clone with its submodule (`git clone --recursive`):

1. `./pack.sh "<your disc image>"` makes the console's data from your disc.
2. `vita/build.sh` makes `build/vita/vita/honmaru.vpk`.
3. Copy the folder `build/card/honmaru` to `ux0:data/` and install the `.vpk`.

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
