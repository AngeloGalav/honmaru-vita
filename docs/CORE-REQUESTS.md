# What this side needs from honmaru's core

The core belongs to the agent on `speed/core` (Angelo, 2026-12-24). What is wanted of it is written here, and nothing of it is changed from this side.

## 1. Memory that only grows (it crashes the Vita) - open, 2026-12-24

**Seen**: two crashes on the console, both `std::bad_alloc` as a film starts, after 215 s and after 836 s. The heap's use went from 84 to 154 MB in 830 s, by some MB at each new fight.

**Reproduced on a PC (verified)**, core `64530df`, without this renderer: the demos by themselves,

    MALLOC_ARENA_MAX=1 build/host/play <data> --meshes --quiet --every 1000 --frames 200000

go from 43 MB at frame 1,000 to 77 at 9,000, 106 at 25,000, 128 at 43,000 and 141 at 55,000, and had not stopped when the run was cut off.

**Who holds it** (`valgrind --tool=massif`, 14,000 frames; MB at the first and at the last snapshot): `gs::Baker::run` 0 to 8.9, `Images::material`'s texels 0 to 6.7, `gs::stage_model` 0 to 4.9, `Images::put_one` 0 to 4.6. The rest stays as it is.

**Where they are kept (read in the source; that these are all is inferred)**: by an address of the game's RAM, and an entry goes only when the same address is met with something else:
- `Geometry::known_` (`gs/geometry.h`): nothing empties it;
- `GamePicture::Models::Set::known` (`game/picture.h`): nothing empties it; `textures_anew()` clears the images alone;
- `Images::known_`, `textures_`, `colours_`, `materials_`: emptied over 4,096 entries, whatever their bytes.

**Wanted**: what was not drawn for some seconds goes, or all of it as a fight's or a screen's data is loaded anew; or a limit in bytes. The renderer keeps nothing of a mesh but its id, so a mesh may go at any time between frames and come again with a new id.
A number to test against: the run above stays under some 80 MB however long it is.
