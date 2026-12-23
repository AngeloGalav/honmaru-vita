# Handoff

## 2026-12-23: the first package for a console

**Nothing here has run on a real Vita yet.** What was seen on a PC and in an emulator is marked so.

| Part | State |
| --- | --- |
| Data | `./pack.sh <disc image>` makes `build/card/honmaru` (658 MB): `tekken4.pak` (457 MB, nothing compressed, compared with the disc: no difference) and 27 films (slot 12 is empty on the disc) |
| Picture | the console's own drawing seen on a PC with OpenGL ES (`tools/view`): menus, select, a story fight, 4:3, half textures, 368 lines |
| Start, menus, sound thread | ran in Vita3K up to the character select. There a chunk of the pack, then compressed, failed to unpack; the console's zstd library unpacks all 8,762 of them under qemu, so the emulator is suspected, not proven |
| Films | `vita/source/film.cpp`, Sony's player. Compiled, **never run**; the file format is one that played on a console in another port |
| Speed on a console | unknown. The log has the numbers every five seconds |

- Not done: fewer props in a scene, a steady 30 pictures a second, smaller music, `tools/console.sh`.
- Rear touch, upper half: L2 left, R2 right.
- The alpha test: 70 of 668 draws of a fight frame have it (the game asks for it on most; it is dropped where a texture's alphas can't fail it). To measure what
  is left, put a file `alphatest.txt` in `ux0:data/honmaru`: every five seconds the test goes off and on, and the log has the chip's time for both.
- `ux0:data/honmaru/honmaru.log` has what happened. After a crash, `vita/where.sh honmaru.log` names the places (it needs the build that wrote it).
- `ux0:data/honmaru/pad.txt` presses buttons by itself, for tests (`230:cross`): there must be none for playing.
