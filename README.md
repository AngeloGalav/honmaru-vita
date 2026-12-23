# honmaru for the PS Vita

The PS Vita port of [honmaru](https://github.com/AngeloGalav/honmaru), the open-source reimplementation of the Tekken 4 engine. **Nothing
of the game is in here**: you pack your own disc (NTSC-U, SLUS-20328) on a PC, and the console reads the result, a fraction of the
disc's size.

It is at its beginning: [docs/HANDOFF.md](docs/HANDOFF.md) says what works and what has been tried on a console.

| Folder | What it is |
| --- | --- |
| `honmaru/` | the game's core, a submodule at a fixed commit |
| `pack/` | the data file's reader ([docs/PACK.md](docs/PACK.md)) |
| `packer/` | the PC's program that makes the data from the disc |
| `vita/` | what the console gives the game: picture, sound, films, pads, saves |
| `tools/` | the tests and the script that reaches the console |

**To play**: `./pack.sh "<your disc image>"`, copy `build/card/honmaru` to `ux0:data/`, install `honmaru.vpk` (`vita/build.sh` makes it). The console needs
`ur0:data/libshacccg.suprx`, Sony's shader compiler.

Everything is built in Docker: `docker/host.sh` runs the PC's tools, `docker/vita.sh` the Vita's.
