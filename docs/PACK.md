# The data

`honmaru-pack <disc image> <folder>/tekken4.pak` writes what the game reads from the disc, at the sectors it had there: the game's core
keeps reading "the disc", and `PackSource` answers from the pack.

- **Kept:** the file system, `SYSTEM.CNF`, the program, every record of `DATA.BIN` but those below.
- **Left out:** the padding between the files; the I/O processor's modules (the sound is the port's own); record 0, 38.9 MB of noise
  (7.9998 bits a byte; inferred to be filling: no read of it was seen, and one would be named in the log); the films, which get files of their own.
- **The films**: `honmaru-films` takes them off the disc and `packer/films.sh` makes `films/NN.mp4`: H.264 High 3.1 at 640 by 448, 29.97 a second, and AAC; only the
  pictures the game shows. 2,105 MB become about 200.
- **`backdrop.bin`**: the film behind the character select, its 75 pictures decoded (`honmaru-backdrop`): 12.7 MB. Without it the console decodes one a field.
- **`title.bin`, `title2.bin`**: the title's film, and the other one for who has everything: 100 pictures of 640 by 448 each, in blocks the graphics chip reads (BC1, `pack/blocks.h`), 14.3 MB each
  in place of 115; 37.6 to 37.9 dB from the original. Without them the console decodes them, 33 of the title's 37 million instructions a frame.
- **`waves.bin`**: where the stages' water starts, a million steps on (`honmaru-waves`): 40 bytes. Without it the console works it out, 3.3 s.
- 64 KB chunks, each kept once (96.5 MB of the records are there twice or more), **as they are on the disc**: the console unpacks nothing
  (Angelo, 2026-12-23), and chunks that follow each other are read in one go. `--small` packs them with zstd (level 19), and the game reads that too.

| | |
| --- | --- |
| On the disc | 2,696 MB of `DATA.BIN`, 2,105 of them films |
| Kept, unpacked | 553.8 MB |
| The pack | **457.4 MB**; with `--small` 276.9 MB, without any loss |

## Checks

- `honmaru-pack --check <disc image> <pack>` reads every kept sector through `PackSource`, whole and in pieces, and compares it with the disc's.
- `tools/play` runs the game without a picture and prints sums of its RAM, of everything it asks to draw and of its sound. From the pack they
  are the disc's (1,500 frames: the menus, the select, the start of a Story fight), and so are the 32-bit ARM build's, made with the Vita's compiler options and run under qemu.
