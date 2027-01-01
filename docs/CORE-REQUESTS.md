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

## 2. The stage's and the fighters' textures before the fight's first picture

- **Now**: the renderer learns of a texture when something is first drawn with it. On the console 112 came in a fight's first picture (97 ms) and 61 in one some seconds later, with a new view (37 ms); measured with `6894d119`, core `64530df`.
- **Asked for**: once the stage and the fighters are loaded, and before their first picture, a call to the painter with each texture and its palette that their materials will use, as `DrawState::tex` and `pal` will have them later (the same objects, or the same
  ids). Some at a time would be best, while the VS screen is up. A painter that doesn't want it does nothing.
- **Besides**: the game's thread stands still for up to 224 ms in a fight's first frame, where the meshes and materials are made at once. The same call's place would be one for that work too.
- The renderer has a way around the worst of it (HANDOFF.md, "a new view's textures without the pause"), so this is not urgent.

**Answered by `c4d2e9f`, and timed on the console** (HANDOFF.md, "the VS screen's textures on the console"). What is left:
- **More models a frame**: the disc's reads end later on the console, and `kPreparedAFrame` = 4 is not through when the VS screen is over: 112 of some 250 textures are told. On the PC with late reads (`LOADS=5 LOADS_FROM=765`, story, `--pad 230:cross,560:cross,760:start`) 4 a frame
  tell 110, 8 a frame all 255 (with 16 frames to spare or so), 16 a frame all of them even with `LOADS=10`. Eight or more, or as many as fit in some milliseconds, please. The VS screen has room on the console: the game's thread needs 9.9 ms a frame on average.
- The game's thread still takes 170 ms in a fight's first frame.
- **`65e1aaa` on the console**: 291 and 263 calls, 8 textures left, the first frame's game thread 170 to 75 ms. Done by frame 113 to 130 of 195; the frames with preparation in them take 7 ms of it on average, 29 at worst, and some 8 more fields are over 18 ms than before. A little less a frame, spread to the
  end, would hide it. Not urgent.

## 3. `Game::step` doubles between the two fighters' entrances

- **Measured** (console, build `e94611be`, core `64530df`, a story fight, a line a second): the game's routines 13.0 to 13.5 ms a frame in the first entrance, 27.7 to 28.0 in the second, 31 to 34 in the fight. The drawing: 10 to 10.5, then 13 to 14. A second fight: 16, then 25 to 27.
  The fighters are not in the log.
- **With `17c0930`** (Kazuya against Yoshimitsu, `run-helper-light`): 9.1 to 10.6 ms in the first seconds of the fight's pictures, 13 to 14 after. Another fight, maybe other fighters: not to be compared with the one above.
- Counted on the PC (core `64530df`, the same two fighters), the ARM instructions of a frame do **not** double: 7.3 to 7.8 M in Kazuya's entrance, 6.5 to 7.1 in Yoshimitsu's, 8.6 to 8.8 in the fight. So either other fighters cost far more, or it is time not spent on instructions (the memory: a guess).
- **Asked for**: what the second entrance does that the first doesn't, if it is known.
- **Answered**: it is the cloth (HANDOFF.md, "`8ad94ece` on the console"). The files are **56 (first) and 28 (second), stage 0**, story; also 57 and 30 on stage 0, 57 and 5 on stage 5. With `17c0930` and the helper the routines go from 10.5 to 11.3 ms in the first entrance to 15.9 in the second and 19 to 24 in the fight.
  On a PC, without a helper, the cloth is 40 to 50 % of `Game::step` with 56 and 28: `play --files 56,28 --pad 230:cross,560:cross,760:start`.

## 4. The cloth waited for later, and a second helper

- The game waits for the cloth at the end of `fight_frame`. With heavy cloth it is likely still at work then (**inferred**: the routines stay at 19 to 24 ms with 56 and 28, 13 to 14 with Kazuya and Yoshimitsu). `rig_frame.h` says that the cloth reaches nothing but the picture.
- **Asked for**: wait for it only where the fighters are drawn, if nothing before that reads it. The stage's job would then come while the cloth's is still going, so there would have to be two helpers.
- The console can give two: one on the fourth core (with the user's plugin), one on core 1. A second `Platform` call, null where there is none, would do.
- And the cloth itself in less time, if the results can stay the same: 28 and 30 cost some three and a half times what 65 does.
- **Measured since**: with the helper on the fourth core, alone there, the same fight (56 and 28) has 21.4 to 23.4 ms of routines, as on core 1. So a better place for the helper is no help; waiting later, or less cloth to work out, is what is left.

## 5. The beach's water: hundreds of sprites, each drawn alone

- **Seen** (the user, on the console): heavy slowdowns with the water's sparkles on stage 5. In the log of `1b084bc3` (57 against 64) the game's drawing goes from 12 to 14 ms a frame to 20 to 25 in those seconds, the flat corners from about 1,000 to 3,700 to 4,900; 34 to 40 fps become 25 to 30. The routines stay at 13 to 14.5 ms.
- **Measured on a PC** (core `17c0930`, `play --mode 2 --stage 5 --kind 1 --files 57,64 --pad 0-99999:cross --meshes`, the fastest of six runs a frame): with splashes some 600 sprites come through `sprite_or_older`, against 113 in a calm moment. `draw_sprites` is 590 to 700 us instead of 150.
  Of the 656 us of `sprite_or_older`, `Models::add_flat` is 225 (607 calls) and `Images::material` 164 (607 calls), 93 of those in `Images::lies` (1,214 calls); `send` grows from 122 to 186 us. The stage (`draw_stage`) and the flocks stay the same.
- Nearly all of them have the same picture: 596 of 829 triangles of a frame are of one texture. They come in 624 to 647 calls of the painter.
- **Asked for**: look the material up once for sprites of the same words one after the other, and give them on as one run of flat corners in one call, in the same order. The painter takes any number of triangles in a call.

## 6. A frame without its drawing (a 30 fps lock at full speed)

- **The user wants**: an option in the display menu, for now, that draws every other frame of a fight, so that the game keeps its speed where the console can't draw 60. Now a fight at 40 fps runs at two thirds of its speed.
- The console's part (the option, the pace, what is sent on to the chip) is the port's. But `Game::frame` always steps and draws, and the drawing also empties lists, takes flags away (`0x2D6C40`, the story scene's) and maybe moves things on in the RAM (the flocks, the effects): only the core can say what of it has to happen in a frame nobody sees.
- **Asked for**: a way to say that a frame is not to be drawn, for example `Game::frame(pad, second, false)`. It steps the game, does whatever of the drawing the game itself needs, and gives nothing to the painter; `Shown` says so. **The RAM after it must be what it would have been with the drawing**, or as near as makes no difference to the fight, so that recorded fights and the computer's play stay the same.
- It may refuse (and draw) wherever that is simpler: films, menus, the VS screen, story scenes, a change of mode. A fight with its entrances is what matters.
- What it can give (**inferred** from item 5's and the last console run's averages): a step is some 14 ms and a drawing 11, so two steps and a drawing are 39 ms where 33.3 would be full speed: some 85 % of the speed instead of 67. With two frames of three undrawn, 53 of 50 ms. So every ms off the step counts double here.
- **Answered by `3a58837`** and used: DISPLAY, FRAME RATE (HANDOFF.md). Timed: 56 and 28 go from 40 to 48 steps a second, not to 60 (HANDOFF.md).

## 7. The game waits for all of the helper's work, not for the part it needs

- **Measured** (console, core `3a58837`, 57 and 64 on stage 5, the fourth core's helper): the game waits 5.51 ms a frame in `over(kSprites)`, though the sprites take the helper 1.58, and 2.41 in `over(kRigs)`, which take it 1.48. The helper's stage and flocks are 2.51 and 3.23 ms.
- **Read in the source** (`core/platform/side.h`): when a helper is in the middle of a part, `Side::over(which)` calls `helper_[h]->wait()`. That comes back when the helper's whole `Board::run` is over, which first takes everything else on the board. So the game stands still for work it does not need yet, and could be doing its own part.
- **Asked for**: wait only until `which` has no busy bit left (the helper clears it after each part). A short spin, or a wake after each part. On the console a spin of up to some 0.1 ms is fine; for longer parts a sleep is better, as the sound's thread may want the core.
- The cloth may be the same: 1.18 ms of waiting with 56 and 28, and 3.46 with the lock, where the next step comes sooner.
- **A step still costs too much for the lock**: an undrawn field of 56 and 28 is about 19 ms with its waits, and full speed needs it and half of a drawing's extra (some 3 ms) below 16.7.
- **Answered by `7565853`** (in `db73ee2` too). Not yet timed on the console.

## 8. Ideas from another port that holds 60 (JSRF-Vita), for the game's thread

Its findings are in HANDOFF.md (2026-12-25). **None of this is measured in our game**; ideas only, its code has no licence.

- **The largest**: the drawing beside the next step instead of after it, a frame behind. Routines are some 13 ms and drawing 11; one after the other they are 24, beside each other the longer one. It needs what the drawing reads to stay as it was: a copy of it, or a list the step's end writes. Is what a fight's drawing reads small enough to copy?
- Waits for memory don't show in instruction counts: where a loop walks through nodes, matrices or vertices that lie apart, ask for the next ones ahead (`__builtin_prefetch`).
- A float that goes from NEON or VFP to the core's registers, or a compare read back through the flags, costs far more than the sum itself: test several at once and move one word.
- The port can try function order and `-O2` by itself; nothing is needed for that.
- **Asked back by the core** (`db73ee2`): it looks possible; the drawing reads 26 to 47 KB a frame of what the step just wrote (its counts), and it needs 32 MB and a thread of its own.
  - **Memory**: enough (HANDOFF.md, 2026-12-25): some 70 MB outside the heap in a fight, and over 100 MB of the heap.
  - **Cores**, 56 and 28 in story at 40 fps (core `3a58837`, console; the threads' own times, the idle time itself is not measured yet): core 0 the game, always busy; core 1 the picture's thread, 14.7 ms a frame, and the readers; core 2 the GS's, 16.7, and the sound, 3.6; the fourth the helper, 13.7, and the system's own threads.
    Core 1 has the most room, some 10 ms of a 25 ms frame. **At 60 fps there would not be room for all of it** (**worked out**): 14.7 + 11 ms on core 1 are more than 16.7, so the picture's or the GS's thread has to get shorter too.
- **Closed for now** by the core (2026-12-26): not built. It asked for the helper's idle time at the start of a step, lock off and on; the log has it from `51719a2d` on, not yet timed on the console.
- **Measured** (console, `44f05b4a`, the demo's fight, 56 and 29 on stage 3): the helper stands idle for the first 5.3 to 6.2 ms of a step of 9 to 10.5, with the lock and without. Work left from the field before: next to none.

## 9. The VS screen: long frames, and longer than it was - not wanted (Angelo, 2026-12-28: half a second of loading does not matter)

- **Measured** (console, `5e05712c`, core `6ec18f6`, one run a stage, Kazuya and Xiaoyu in the demo; the logs are in `build/console/run-5e05712c`): from the fight's mode to its first picture 4.8 to 5.3 s in stages 0, 3, 4, 6 and 8, and 6.4 in stage 9. With core `169e995`
  (`run-a50822b8`) it was 4.6 in stage 0, 4.4 in 3, 4.3 in 6 and 4.3 in 9.
- In its last two seconds the game's thread has frames of 90 to 150 ms and averages of 20 to 42 ms: stage 0 129 and 106 ms, stage 4 91 and 115, stage 8 149 and 95, stage 9 115.
- **Not known**: what they are. The joined meshes are new there; the log's own writes to the card, which the game's thread waited for until 2026-12-28, may be some of it (the build after has them on another thread).
- **Asked for**: what the game's thread does in those frames, and to give it out over more of them or to the helper, or to do less of it.

## 12. The beach's droplets - open, first of all (Angelo), 2026-12-28

- **Measured** (console, `89084d88`, core `6ec18f6`, stage 5, Kazuya and Xiaoyu in the demo, `build/console/run-89084d88/stage5.3`): the seconds with most droplets are its slowest, 49 to 53 fps against 58 to 60. In that of 22.2 s, against the one before it: step 9.9 ms (8.5), drawing 6.8 (5.3), the helper's sprites 3.6 (1.3), waited for 0.5.
  The game's thread is 16.9 ms on average and 25 at most, where a picture has 16.7.
- **The Jungle too** (Angelo; the same build, `stage3.3`, and `5e05712c` alike): 47 to 48 fps in the seconds 39 to 42 s, with up to 5,460 loose corners. There step 8.7 to 9.4 ms, drawing 5.3 to 6.8, the helper's sprites 1.6 to 3.1 (0.1 to 0.7 in most others), waited for up to 1.0. The chip is over its time in this stage as well, there 9.5 to 11.4 ms waited for.
- **Asked for**: fewer milliseconds of the game's thread for droplets, in the step (making and moving them) and the drawing. Item 5 had the drawing halved once; this is what is left.

## 10. The beach's water in fewer layers - open, 2026-12-28

- **Counted** (PC, `view --cover`, stage 5, files 57 and 64, frames 800 to 1120): 6.7 to 9.9 screens of pixels a picture, the most of the stages looked at. Of frame 960 (7.4 screens), draws 146 to 185 are pairs over the same number of pixels: one that adds and leaves no depth, then one that
  blends by the picture's own alpha (source 4, destination 5 or 1) and leaves depth, some 2.9 screens in all.
- They blend by the picture's alpha, so the port can't draw them at half the size as it does fog and light.
- **Asked for**: what the pairs are for, and whether one draw with both textures, or none of the picture's alpha, comes to the same picture. **Not timed** on the console since core `17c0930`; a run with `89084d88` is under way.

## 11. The game's thread where it is the longest - open, 2026-12-28

- **Measured** (as 9), ms a frame, step and drawing: stage 8 10.6 and 3.5, stage 0 9.7 and 3.7, stage 14 9.6 and 4.5, stage 15 9.4 and 4.6, stage 4 9.0 and 3.3, stage 9 6.5 and 6.3. A frame is 16.7. Single seconds are longer: stage 14 12.7 and 4.8 (54.8 fps), stage 8 13.5 and 5.0 (52.5 fps).
- The helper is idle for 1.0 to 1.9 ms at a step's start in the usual stages, 4.5 in Tekken Force, where it works 3.6 to 4.5 ms a frame.
- **Asked for**: the step of stage 8 and of Tekken Force's full moments, and stage 9's drawing.

## Answer: one draw for the beach's mask and foam (2026-12-28)

- **Can one shader read both textures?** Yes. It would work out the mask's alpha itself in place of reading it back from the picture.
- **Needed from the core**, for a pair whose triangles are the very same: one part with both layers' textures, coordinates and scrolls, both blends, and a word that nothing later in the picture reads the mask. Pairs with only partly the same triangles would have to stay two draws.
- **What it could give**: at most the 1.0 to 1.5 screens of 7.4 to 8.9 that "mesh adds" has there (the core counted 1.17 in frame 960). In `89084d88` the beach is held up by the game's thread during splashes. So **not now**; to be asked for again if a log shows the chip as the slow one there.

## 13. A freeze as each fighter first appears - open, 2026-12-28

- **Verified** (`418fd146`, stage 4; `5e05712c` alike): one frame of 180 ms at 13.2 s and one of 204 ms at 16.4 s, on the game's thread, in its drawing. In those two seconds "rigs" has some 160 ms more, waited for or by the game itself; in the others nothing.
- **Inferred**: a fighter's meshes are made when it is first drawn, at each one's introduction.
- **Asked for**: to have them made during the VS screen, whose length does not matter (Angelo).

## 14. The cloth - open, first of all (Angelo), 2026-12-29

- **Measured** (console, `d221297e`, core `b0306f3`, two Xiaoyus in skirts, files 28 and 28, against files 56 and 29 without a cloth in `fad3668f`; logs in `build/console/run-d221297e`, averages by `build/fighttest/who.py`):
  - Fps: stage 3 53.8 to 38.2, 5 57.3 to 36.9, 6 51.1 to 39.8, 9 57.4 to 40.1. No second of any of them is over 59.
  - The cloth is 19.3 to 20.6 ms a field for the two, about 10 ms a skirt. The game's thread waits 3.7 to 7.3 ms for it, besides the 0.1 to 5.1 it does of it itself; its drawing is 17 to 18 ms in place of 4.6 to 6.1.
  - **On the GS's thread too**: "placed here", 5.2 ms in 4 parts, in three frames looked at in stage 9: a mesh of one frame (`Mesh::moving`) is never given to the painter (`Geometry::draw`), so its corners are lit and placed one by one.
- **The port's part**: it gave the core one helper only. A second one (`Platform::second_helper`, on core 1) is in now (`637b1021`), so that the two skirts are worked out at the same time: 51.2, 53.1 and 51.6 fps in stages 9, 5 and 3, against 40.1, 36.9 and 37.5 without it in the same fights. The game's thread waits 0.1 to 0.9 ms for the cloth now, but its drawing is still 9.4 to 10.8 ms, some 4 to 5 more than without a cloth, and the GS's thread is at 17 to 17.7 ms in stages 9 and 3: **so 3 below, and what else the game's thread does in a drawing with a cloth, come first now.**
- **Asked for**:
  1. The cloth itself cheaper: 10 ms for one skirt is some 4 million cycles. What takes them (the links, the collisions, the normals), and what of it can go four at a time (NEON) with the game's own floats.
  2. One skirt in two parts, if its steps allow it, so that a single skirt also uses both helpers.
  3. The skirts' meshes to a painter that asks for it, as those of a fighter are, their corners staying as they are until the picture's end. The port would copy them into a place of its own for each picture; the rest (light, shade) goes the way of the other meshes.

## 15. What the game's thread is late with now - answered by `57d0aa8` and timed, 2026-12-30

From `23e7925a` (core `0056766`, two Xiaoyus in skirts), every picture of three fights:

- **a. Stage 3, a hitch at the same place of the fight each time**: pictures of 33.0 and 35.7 ms. In the second the work `stage` is 16.9 ms on the game's thread and 35.2 on the helpers', some 3 in all usually; in the pictures around it 5 to 38. It looks like models being prepared when they are first seen (**inferred**). Asked for: all of a stage's models prepared before the fight; the loading's length does not matter (Angelo).
- **b. The round's end**: the screen stands still for 7 to 14 refreshes (0.12 to 0.23 s), and the next picture's drawing takes the game's thread 93 to 183 ms, with 33 to 61 new textures. Asked for: what is prepared there done before, or a little in each picture.
- **c. The drawing's own part**: 6.7 to 7.1 ms a field in stages 9 and 3 that no work of `platform/side.h` explains (4.5 in stage 5). It goes with the helpers' time for the cloth (correlation 0.77 and 0.88), though the game does not wait for that. Asked for: what it is, and what of it a helper could do.
- **Answered**: a and b: what is made of a stage stays from round to round. c: no work, but waiting while the GS's thread is late with the picture before (from `frames.txt` of `23e7925a`); trial 12 is to say whether that thread is the cause.
- **Timed** (`9d9dad65`): a and b are mended: the round's end 15 and 13 refreshes to 3, the drawing after it 183 and 165 ms to 27 to 33; no picture of the Jungle's fight over 25 ms. c: with the GS's thread done first the drawing's own part is 5.3 and 5.4 ms, not 6.8 and 7.3: it is that thread. The port makes it shorter; nothing more is asked of the core here.

## 16. `draw_nodes.cpp` has no `#include <algorithm>` - done in core `ceb384d`, 2026-12-30

Core `798f15f`: `stage_late_draw` (draw_nodes.cpp:1138) calls `std::find`, and the file includes nothing that has it with the Vita's compiler (GCC 15.2): the console's build stops there. Asked for: the include. Until then `CMakeLists.txt` here puts it in front of every file.

## 17. Which works the helpers get to first - the stage done in core `61f1719` (timed in `46b7f423`: HANDOFF.md); the crowd stays, 2026-12-30

From `53801009` (core `798f15f`, two Xiaoyus in skirts), ms a field on the game's thread for want of a free helper: `stage` 2.9 in stage 9 and 1.6 in stage 3; `crowd` 0.7 in stage 5 (never taken by a helper). The cloth has one helper for 7.3, 8.5 and 5.2 ms a field.

## 18. Sprites straight to the painter - done in core `8eb5736`, taken in (`Recorder::flats`): the GS's thread 10.59 to 9.90 ms in stage 3 (`run-b3c854bc`), 2026-12-30

When a fighter falls into the water there are some 660 droplets in a picture, and the GS's thread needs some 6 us for each (`run-46b7f423`, stage 3): 1.5 ms in `Geometry::draw`'s "shapes" probe and 2.5 to 2.9 in `Gs::sync`, for 0.5 in all in a quiet picture. `Gs::flat` makes a `Prim` of three `Vertex` (some 110 bytes) of each two `FlatCorner`, which wait in `fill_->prims` for `submit()`; the painter then reads them all again. Asked for: a call of the painter's that takes them as they are, as `strip()` does for strips, for example

    // `n` of `corners` make a shape: 2 a sprite, 3 a triangle; ox, oy: XYOFFSET. False: it is wanted by paint().
    virtual bool flats(const DrawState& state, u32 type, bool flat, s32 ox, s32 oy, std::span<const FlatCorner> corners) { return false; }

with what is queued handed over before it, so that the order stays; the painter leaves out what is off the picture. The renderer's side is then ours to write.

## 19. A place to wait between the step and the drawing - done in core `6af6624`, taken in (`Console::before_draw`), but it comes too late to help: 20, 2026-12-30

`run-80e81a7f`: where the GS's thread is still at the picture before for over 3 ms of the game's drawing, both are slower (stage 3: 16.5 ms to 8.7 and 8.9 to 4.9, some of it for more to draw) and 7.6 % of the pictures late, to 0.6 % elsewhere; one late picture is enough to begin it. With trial 12, the game waiting before its drawing until that thread is done, they never meet: stage 3 59.1 fps to 58.8, late 26 to 34, for 1.1 ms of waiting (`run-f73d90e9`, one fight each). It hangs on a call that only our timing copy of the core has (`before_draw`, in `Game::frame` between the two). Asked for: such a call for good, of the platform's or set by the port, empty where nobody sets it. If the helpers had work to do meanwhile (the cloth, the stage's pieces), the wait would cost less.

Again in `run-de0a9ce4`: late 21 with the wait, 36 without; 59.3 and 58.8 fps; 1.0 ms of waiting.
The airport too, `run-3a2ede12`: 59.4 fps, late 18, with the wait; 59.2 and 23 without (`run-de0a9ce4`).

## 20. The wait before all of the drawing - done in core `0ce75b0`: 45 and 44 late pictures in stage 3 to 17 and 16 (`run-63c159a4`), 2026-12-30

`run-b3c854bc`, stage 3: with `before_draw` where it is (after `draw_sprites_start` and `draw_rigs_start`) 48 pictures late, without it 27. In the throwaway place of trial 12, between the step and the drawing, 26 and 21 were late, where 34 and 36 were without. In the 460 pictures that waited, 2.4 ms of the drawing came before the wait on average, and over 3 ms in 182: those two starts run beside the GS's thread, which is what the wait is to keep apart. Asked for: the call before them, as the first thing of the drawing. The helpers have the cloth, the stage's pieces and the see-through things from the step, which is enough for them meanwhile.

## 21. The VS screen without stops - done (`bab35f6`), timed 2026-12-30

Angelo: smooth, even if the loading takes a bit longer. `run-89733e18` and `run-63c159a4`: nearly all of the VS screen's long pictures are the game's thread in the drawing, with 16 draws to show: stage 2 29 pictures, 1,737 ms together, the longest 167; stage 0 22, 1,139, 148; stage 3 20, 1,026, 143; stage 6 12, 585, 83; stage 9 13, 525, 82. **Inferred**: `GamePicture::prepare`, which goes on while fewer than `kPreparedAFrame` = 8 models are made *or* 3 ms are not over, so eight are made however long they take (the joining of parts came on top of it). Asked for:

- no more than some 4 ms a picture on the game's thread, one model at the least;
- the long ones (a big model read and joined) in pieces, or by a helper: the two are idle on the VS screen;
- the VS screen staying until all is made, rather than the rest in one go at the fight's first picture (`prepare(ram, cv, true)`). One to two seconds more are fine.

**Timed** (`run-5de2688b`): long pictures of the game's thread 36 to 7 in stage 0, 34 to 6 in stage 3, 53 to 7 in stage 4; together 1,547 to 252, 1,427 to 215 and 1,876 to 307 ms; the screen lasts 3.7 s, not 4.5. What is left is the step's two long ones, 43 to 64 and 12 to 61 ms, and the fight's first picture, 31 to 40.

Also seen there: the game's step takes 43 to 60 ms once at some 1.3 to 1.5 s, and 32 to 39 in the picture before the fight.

## 22. Tekken Force: the beaten enemies leave after 10 seconds - done (`511ee9b`), verified on a PC 2026-12-31

Angelo, playing `052e3c4e`: they sometimes do not disappear; "10s is enough for the ps vita". **Verified on a PC** (`view --kind 9 --stage 12..15 --walks 1`, 9,000 frames each): most leave, but in stage 15 the enemy `0x1138F80`, beaten and out since frame 901, is still there at frame 8,700, its count at +0x1C full at 1,800 since long.

- **Why**: `beaten_leave` (`core/fight/force_draw.cpp`) goes on to the next one while the body's word +0 is 0 and its +0xC is not, before it looks at the time and the distance. That one has 0 and 1 all the while, 3,200 units from the player, though none of its bones is in the picture (+0x10 is 0). The rule is the original's as far as the spec says; it was not run against the original here.
- **Also**: the first of the waiting list is never looked at, so the first one beaten can stay when no other waits before it.
- **Asked for**: an option of the port's, off in every test (as `fight::vs_held`): a beaten enemy leaves 600 frames after it is beaten (181 of them pass before it is on the list), in the picture or not, the list's first too. The points for a hit on one that lies there may stay as they are.

**Verified on a PC** with `c5593a7` (`LIE=20 view --kind 9 --walks 1 --stage 12..15 --frames 6000 --beaten 600`, 39 enemies): the longest one waits 380 to 400 frames on the list, after the 181 before it; without the rule 1,940, 1,760, 520 and 5,060 in stages 12 to 15.

## 23. YOU ARE THE CHAMPION! is too bright - merged (`511ee9b`), not seen on the console yet, 2026-12-30

Angelo, on the console. **Seen on a PC** (`view --mode 9`, with and without `--software`): the Vita's renderer and the core's own drawing show the same, YOU ARE THE CHAMPION! in pale yellow, nearly white, so it is not the renderer's.

- **Inferred**: `TextPrinter::draw` adds fonts 2 to 5 onto the picture with the alpha · 64 / 128. These lines ask for 0xFF (`ending.md`), which adds the letters nearly twice; 0x80 is once. The time's 0xC0 is one and a half times.
- **Asked for**: what the original's printer does with an alpha above 0x80 (held at 0x80 or not), from the program, and the same here.

## 24. Fewer draws at the Mall's fountain and the street's shops - done (`16f839e`, `c5593a7`), timed 2026-12-31: late 33 to 14 in stage 2, 108 to 26 in 4

Angelo: 50 as soon as the camera has the fountain (stage 2) or the shops (stage 4), 60 elsewhere. These are the times your note on joining by where the camera can be was waiting for ("worth it only if the draws at the start of stages 2 and 4 still make pictures late"): **they do**.

- **On the console** (`run-2e18306f`, core `bab35f6`, two Xiaoyus, 700 draws or more, the middle one, with the shorter wait before the drawing): stage 2, 305 pictures, 29 late: step 11.0 ms, drawing 5.0, the game's thread 16.3, the GS's 15.0, the picture's 17.8. Stage 4, 1,076 pictures, 75 late: 10.5, 4.5, 15.5, 14.7, 17.4. All three threads are near or over the 16.7 ms, the picture's the most. In stage 4 it is so through much of the fight, not at its start alone.
- **Counted on a PC**: the fountain's view 994 draws (frame 760), the hotel's side 160 to 200; the shops' doors 824 (frame 760), away from them some 230. At the fountain 292 solid with depth, 227 see-through tested with depth (0.22 screens together), 61 tested without, 54 over, 46 solid, 43 adding; on the street 263, 121, 92 and 72 of the first four.
- **Asked for**, in this order: the joining by where the camera can be, if its 94 to 98 draws at the most (your count) can be had with a safe check; whatever else joins the small tested see-through parts, which are many and cover next to nothing; then the game's step and drawing in these views, some 1 to 2 ms less.
- **Mine meanwhile**: why the picture's thread is at work for only some 11 of its 18 ms, and what the renderer can join by itself.

## 25. The second helper holds the picture's thread up: the cloth to the first one - done (`511ee9b`), timed 2026-12-31: late 57 to 26 in stage 4

In the heavy views (item 24) the picture's thread stands still for as long as the second helper works: both have core 1, and the helper goes first. **Measured on the console** (`run-1eece4bf`, core `bab35f6`, two Xiaoyus, pictures with 700 draws or more, averages in ms, one run each):

| | Mall (2), 305 pictures | Street (4), 1,075 |
| --- | --- | --- |
| the picture's thread, begin to end | 18.3 | 18.0 |
| of it the second helper at work | 7.2 | 7.6 |
| without that | 11.1 | 10.4 |
| over 16.7 ms; the same less the helper's time | 285; 3 | 991; 3 |
| the second helper: cloth, stage, rigs | 2.9, 2.5, 1.0 | 3.1, 3.3, 0.9 |
| the first helper: all; of it cloth | 9.4; 3.3 | 10.4; 3.6 |
| the game's waits for helpers | 0.4 | 0.8 |

- **The order the other way round is worse** (trial 23, the picture's thread first): it takes 11.1 and 10.5 ms, but the game's 19.7 and 20.4 in place of 15.5 and 15.7; late in the whole fight 100 and 346 in place of 33 and 108. **No second helper** (trial 24): the picture's 11.0 and 10.5, the game's 18.8 and 19.0, the first helper 13.7 and 14.0; late 39 and 151.
- **Asked for**: a way to say which works the second helper may take, and that it leaves the cloth alone while the first one can still have it done in time. The cloth has until the next field, the stage and the rigs have not.
- **Expected (inferred)**: with 3 ms less of the helper, 28 of the Mall's 305 heavy pictures would have the picture's thread over 16.7 ms in place of 285, and 56 of the street's 1,075 in place of 991; with 2 ms less, 99 and 239. The first helper would come to some 12.3 and 13.5 ms on average; its core is shared with the system. The game's thread at 15.5 and the GS's at 14.9 stay near the limit, so item 24 is needed too.

## 26. A row that grows draws the wrong parts for one picture - done (`16f839e`), 2026-12-30

`Runs::at` (`core/gs/runs.h`, core `511ee9b`): `best`, `what.k`, `from` and `to` are found first, then `learn()` may let the same row grow (`make()`: its `ones` are others then, `at` and the mesh too), and `stretch(*what.row, from, to, best)` takes the old places in the new row. That picture shows other parts than it should.

- **Seen on a PC**: stage 9, two Xiaoyus, `tools/view --draw 8`, picture 1128, and `--draw 3`, picture 903: the light boxes on the cage's posts are missing for one picture (2,505 pixels). Not with `--joins 0`.
- **Tried in a throwaway copy**: with nothing found (`best.models = 0`) in a picture in which `make()` has made something, both are right.
- **How often**: a row grew after something was found in it 0 to 254 times in 2,600 pictures, by the stage. With every picture drawn it did not show: 2,600 pictures of ten stages against `bab35f6`, and 2,380 of seven stages against the copy with the change. So it takes a view that jumps: a cut, or pictures left out (the 30 fps lock).
- **Done in `16f839e`, verified on a PC** with the commands below: pixels off by over 16 against `--joins 0`, `511ee9b` and then `16f839e`: 1,246 and 11 (picture 1128), 2,505 and 17 (picture 903).
- **The commands**, in honmaru-vita. `view` is `tools/view` built there (`cmake --build <a PC build> --target view`), with the renderer's own `Recorder` and the core of the submodule at `511ee9b`; `HELPER=2` gives it both helpers. The folder for `--saves` was an empty one each time; whether that matters is not known. The core's own viewer has another painter, which is likely why it did not show there (inferred).

```sh
HELPER=2 view tekken4.pak --stage 9 --kind 1 --files 28,28 --solid 1 --mists 1 --shadows 1 --dense 0 --frames 1137 --draw 8 --shots 1128-1128/1 --saves /tmp/empty1 --out out-1128
HELPER=2 view tekken4.pak --stage 9 --kind 1 --files 28,28 --solid 1 --mists 1 --shadows 1 --dense 0 --frames 904 --draw 3 --shots 903-903/1 --saves /tmp/empty2 --out out-903
# and each once more with --joins 0, to compare
```

## 27. Two long steps in every fight - shorter (`6454e36`): 31 and 32 to 22 and 23 ms in stage 4; open, small, 2026-12-31

`run-e212bca0` (core `c5593a7`): the step takes 24 to 36 ms at the 149th and again at the 298th picture of the fight, in each of the six stages timed: 28 and 31 ms in stage 2, 31 and 32 in 4, 34 and 36 in 8, 25 and 26 in 3 and 5, 24 and 24 in 1. In 2, 4 and 8 the second one stays on the screen for 3 or 4 fields; in 8 it is the only late picture of the fight. Stage 8 has no other step over 20 ms, so its crowd's poses are fine. **Unknown** what the two do. **Asked for**: to spread that work over several pictures.

## 28. The VS screen takes 9 to 11 seconds - done (`6454e36`): 5.9 s in stage 2, 6.0 in 4, 4.8 in 3, 2026-12-31

`run-e212bca0`: 11.1 s in stage 2 and 9.2 in 4, where it was 4.0 and 3.7 with `bab35f6`; 10.6 in 3, 5.3 in 1, 3.6 in 5 and 8. The first helper's `prepare` is 8.6 s of stage 2's and 6.7 of stage 4's. Without packed textures it is as long (stage 3, 11.5); without the rows (`Painter::rows()` no) stage 4 has 5.9 and stage 1 4.5. The rows are worth keeping: late 26 with them in stage 4, 40 without. **Asked for**: the same with less work, or part of it by the second helper, which has next to nothing to do there. Some 5 s would do.

## 29. The game waits for the cloth - done (`6454e36`): 1.02 to 0.14 ms in stage 4, 0.66 to 0.10 in 2, 2026-12-31

`run-e212bca0`: the first helper is not always done: the game waits for the cloth for more than 0.2 ms in 797 of 2,071 pictures of stage 4, 0.76 ms on average and 5.7 at the most; stage 5 1,094 of 1,925, 3 873 of 2,057, 2 205 of 1,949. It is still much better than with the second one taking it. In the heavy views the game's thread is 16.7 to 17.1 ms. **Asked for**, after 27: the cloth begun earlier or before the first helper's other work, if that can be.

## 30. Yoshimitsu's sword stays in the other fighter's intro - done (`6454e36`), verified on a PC, 2026-12-31

Angelo, on the console. **Verified on a PC**, core `c5593a7`, with the core's own exact drawing too (`--software`), so it is not the renderer's: `view <data> --kind 1 --stage 0 --files 16,28 --frames 641 --draw 640 --shots 640-640/1 --software`. Yoshimitsu is not drawn while Xiaoyu has her intro, but his blade hangs in the air at the picture's left edge (frames 600 to 680).

- **Where to look**: `draw_frame.cpp` calls `0x247F80` (`draw_sword_trail`) for both fighters, and that asks only for the sword's own record (`0x1CE3220 + 0xF20 * side`, +0, +4, +8), not whether the fighter is shown. `flow_track_rec_state` leaves the record as it was while the fighter's +0x19B is 0. **Unknown** whether the original does the same.
- **Asked for**: no trail and no shine for a fighter that isn't drawn; if the original has the fault too, as an option of the port's.

## 31. Tekken Force: an enemy takes some 60 to 85 draws - done (`b8fa049`): late 176, 30, 52 and 97 to none in the four stages, 2026-12-31

Angelo: the Mishima fortress (stage 15) is very slow when enemies come. **Timed** (`run-3177f2e1`, core `6454e36`, kind 9): it is the draws and the picture's thread, in all four stages; late pictures 176 in stage 12, 30 in 13, 52 in 14, 97 in 15.

- **Pictures 600 to 800 of stage 15** (the console's number is 111 less), ms: at the pixels' peak (680, 8.5 pictures, 192 draws) the game's thread 7.5, the GS's 5.1, the picture's 3.0, the chip 16.7 (its wait): not late. At the draws' (732, 772 draws) 14.2, 13.0 and 14.7: not late either. No picture of 580 to 800 is late, with the sparks small or not.
- **Later in the same run**: 1,000 to 1,250 draws, 41 of 182 pictures late, the picture's thread at 20.3 ms; 1,500 to 1,744, 26 of 37, at 28.0, while the game's has 13 to 18 and the GS's 14 to 16.
- **What they are, counted on a PC**: the enemies' parts (`MeshJoints`, `add_jointed`). Stage 12, picture 2,400: 1,199 of 1,395 draws, which cover 0.05 of the picture. A fighter, drawn as one skin (`add_rig`), has 19.
- **Asked for**: an enemy as one skin too, or its parts joined by texture and way of drawing with a bone's number in each corner, so that it takes some 5 to 10 draws. The renderer takes what a fighter's skin has as it is; if `MeshJoints` is to hold more bones, say so and I make the programs for it.

## 32. Tekken Force played through: stage 15's enemies go through the PS2's programs - done, `d5c41ae`, merged, 2026-12-31

Angelo, playing `772c46fe` from stage 12 to 15: 22 fps in the fortress for as long as enemies are there, the more of them the slower; 60 in the other three. **Verified in the log** (`play-772c46fe`): 23 to 35 fields a second, the GS's thread 29 to 44 ms, some 2,000 to 3,300 triangles a picture by the strip, 305 programs run in one picture; none by the strip in the stages before.

- **Verified on a PC**: `THROUGH=300 THROUGH_MOST=3000 view --kind 9 --stage 12 --at 90 --walks 1 --heap 300 --frames 14101 --draw 6` (`tools/view.cpp`) plays 12, 13, 14 and 15 one after the other: up to 2,773 triangles by the strip in 15 (3,056 with `--draw 3`), in every run that began at 12. Begun at 13, 14 or 15: none. So the timed tests, which begin in 15, had none.
- **On the console by itself too** (`run-94e66395`, fight test trial 31): 59.7 to 59.8 fields a second in 12, 13 and 14; in 15 33.7 in the 14 seconds with triangles by the strip (22.7 in the worst, the GS's thread 43.9 ms), 59.5 in the others.
- **The cause, verified**: `GamePicture::Models::posed` takes an enemy's mesh for the one it knows by its address and a sum of eight of its words. The mesh at `0xA88A70` (188,496 bytes) is loaded there for an earlier stage too: the same 3,964 corners, but the headers of all its 74 parts differ, as its textures lie elsewhere in the GS's memory. The eight words are the same, so the old mesh stays; its textures are not where its headers say, `Images::material` gives null, `has_posed` false, and `draw_jointed` leaves it to the packets.
- **Tried in a copy of the core**: the sum over all the words: none by the strip in the same run, and 17 pictures of stage 15 with at most 334 pixels off by more than 16 of 255. Too slow as it is for the console, at 188 KB an enemy and picture.
- **Asked for**: that such a mesh is known by its headers too, or that the people's meshes are looked at anew when their images come (`draw_queued`, and the preparation's `rest`). Please see whether `has` and `add_rig`, which go by sums of some words too, can miss the same.
- **Fixed in `d5c41ae`, timed on the console** (`run-d68ab73b`, 12 to 15 played through): 59.8 fields a second in 15 (51.3), nothing by the strip, the GS's thread at most 10.0 ms (43.9). 25 late pictures are left in 15; at picture 8664 the game's thread had 34.0 ms.

## 33. The street and the Mall: small pieces drawn one by one - in `1f2001f`, merged, not timed yet, 2027-01-01

- **Timed on the console** (`1f2001f`, 2027-01-01): Mall B step 8.0, draw 3.2, game 11.4, 15 of 2,083 too long on the screen (8 before): the picture's thread, 16 to 19 ms where 700 to 900 draws are. Glass not timed with it yet.
Angelo: the Mall and Shinjuku in A, B and C still slow down, and Shinjuku badly when a phone booth's glass breaks. **Counted on a PC**, not timed on the console yet (trial 32 will).

- **To see it**: `LIST=816 view --stage 4 --place 0 --breaks 600/100 --kind 1 --files 28,28 --at 90 --frames 817 --draw 2 --solid 1` lists the draws of picture 816 (`tools/view.cpp`, `tools/script.h`). `--place` is the stage's A, B or C (`0x3577E0`), `--breaks` breaks the nearest thing.
- **The broken booth**: picture 816 has 506 draws of meshes, picture 798 before it 431. 70 of the 506 differ from the one before in their place alone: runs of 15, 14 and 13 pieces of the same glass (3 or 6 corners each, a mirror), and of 8 and 4 of the frame (18 to 36). Joined once they lie still, they would be about ten.
- **The Mall's B**, picture 604: 872 draws, 530 of them meshes of 36 corners or fewer, 7,257 corners in all. In 121 cases only the texture is another than in the draw before.
- **Timed on the console** (`run-4460d25c`, core `d5c41ae`, two Xiaoyus, six booths and windows breaking in the picture; means of the 30 pictures before and of 48 after): **the game's thread is what is over**, 13.3 to 16.7 ms before, 17.0 to 18.1 after. In five of the six its `draw` grows by 1.5 to 2.0 ms (3.4 to 3.9 before, 5.3 to 5.6 after); in the sixth `step` does, by 1.0. The GS's thread 11.7 to 14.3 before, 11.9 to 14.9 after; the picture's 7 to 9 after. 13 pictures of those 288 stayed longer than one refresh, none of 180 before but one, which is the hitch of item 27. What in `draw` it is: **unknown**.
- **To count it**: the line above with `--breaks 600/100 --frames 2200`: they break only where the camera sees them now (629, 729 and 829 in A).
- **Street C, whole booths** (Angelo, 2026-12-31: slow where people are in the picture; counted on a PC, `LIST=2040 view --stage 4 --place 2 --kind 1 --files 28,28 --at 90 --frames 2041 --draw 6 --solid 1 --mists 1 --shadows 1`; `PEOPLE=1` counts the people's draws in each picture): the people stand where the picture is heaviest, but are not what makes it so.

| Picture | Draws | Stage, solid | Stage, see-through | People | Two fighters | The rest |
| --- | --- | --- | --- | --- | --- | --- |
| 2040, booths and people | 714 | 268 | 290 | 63 | 54 | 39 |
| 1320, neither | 267 | 85 | 84 | 2 | 54 | 42 |

  - Of the stage's 558 draws in 2040, 336 have 36 corners or fewer. They are in 339 places with 177 textures, but only 16 states beside the texture; 183 are in groups of three or more that are alike but for the place (the four booths' parts, eight at a time).
  - The people are 8,026 triangles, nearly the two fighters' 8,500. On the console their own work (`people`) is 0.3 to 0.5 ms a picture in the fifth of a street fight that has the most of it.
- **Asked for**: the game's drawing after a break first; join a broken object's pieces that are drawn alike, and see whether the Mall's small parts can share draws.

## 34. The Mall's fountain has black holes - done (`1f2001f` and `cut_out` here), verified on a PC, 2027-01-01

- **Verified on a PC**, in the exact drawing (`--no-meshes`) and in ours: `view --stage 2 --place 0 --kind 1 --files 28,28 --at 90 --frames 1301 --draw 4 --shots 1000,1300`. Beside the round floor a piece of the water's surface is missing, a black shape with straight edges; in picture 1440 the green of something behind shows through.
- **Unknown**: whether it was there before `18059fd` (the fountain in one list), and whether the original has it.

## 35. Christie: her swinging chains take four to six times another fighter's - in `1f2001f`, merged, not timed yet, 2027-01-01

- **Timed on the console** (`1f2001f`, street C, 2027-01-01): two Christies step 12.6, draw 2.2, game 14.9; two Xiaoyus step 9.1, draw 3.0, game 12.2. With her the game waits 2.32 ms a picture for the helper's `pose` (0.35 without) and does 0.88 of it itself; `chains` is 2.69 on the helper, nothing waited for. 12% of the pictures over 16.7 ms, 17 of 2,073 too long on the screen. **Left**: that wait.
- **Seen** by Angelo in play, as her or against her. **On the console** (game `ecc9f7f7`, core `d5c41ae`, played, one log; medians of a second's): airport, Kazuya against Christie (files 56 and 32): the game 16.9 ms, its routines 13.7, 58.5 fields a second, 94 pictures too long in 47 seconds; Kazuya against Steve (56 and 64): 14.6, 10.3, 59.9, 1 in 14 seconds. Drawing 3.2 and 3.1: the same. Two Christies on the beach (33 and 32): 16.7, 13.5, 59.1, 102 in 73 seconds. Different fights, so only the size of it counts.
- **Counted on a PC** (callgrind, two of the same file in stage 9, the four fields from 1,000 on, no helper; `build/count/chg.sh` here; thousands of instructions a field):

| File | All | `chains` (`0x18E1E0`) | `chain_limits` in it | Calls of `chain_limits` a field |
| --- | --- | --- | --- | --- |
| 32, 33 Christie | 10,195, 10,468 | 2,510, 2,784 | 1,202, 1,269 | 172, 180 |
| 34 Eddy | 8,526 | 379 | 268 | 32 |
| 28, 29 Xiaoyu, in a skirt and not | 11,107, 8,013 | 426, 560 | 231, 329 | 32, 44 |
| 56 Kazuya | 7,774 | 576 | 309 | 40 |

- So she has some 90 joints that swing, others 16 to 22; most likely her braids (**inferred**, not looked at). Of file 33 `chains` is 27% of everything. On a PC the matrix products and `ee::div` are not the console's, so the shares there may differ. Her draws are nothing special: 605 to 611 for two, two Xiaoyus 653.
- **Asked for**: make `chains` cheaper (roots, divisions and `vec_mat` lead in it), or give it to a helper as the cloth is, if nothing in the same field reads its joints before the drawing.

## 36. A hit's sparks go through the simulated GS memory, image by image - in `1f2001f`, merged, not timed yet, 2027-01-01

- **Timed on the console** (`1f2001f`, street C, 2027-01-01): after a hit step 12.7 to 12.7, draw 2.1 to 2.4, GS 9.3 to 9.9 (16 hits, two Christies); step 10.4 to 10.3, draw 3.1 to 3.5, GS 10.8 to 11.5 (11 hits, two Xiaoyus).
- **Seen** by Angelo: in practice in Shinjuku C it is slow only while somebody is hit. That session's log is gone (the console keeps two starts), so **not timed on the console**.
- **Counted on a PC** (callgrind, practice, stage 4, fields 1,192 to 1,221, one player hitting twice against the same with nobody hitting; `build/count/cgh.sh` here; millions of instructions in the 30 fields):

| | Xiaoyu, still | Xiaoyu, hitting | Christie, still | Christie, hitting |
| --- | --- | --- | --- | --- |
| All | 307.7 | 354.0 | 309.8 | 344.8 |
| The GS's thread (`gs_thread`) | 48.1 | 77.7 | 39.0 | 62.5 |
| `gs::Gs::copy_image` in it | 0.0 | 18.3 | 0.0 | 12.8 |
| `Game::frame` | 232.2 | 243.3 | 241.9 | 250.5 |

- 356 and 222 calls of `copy_image` in the 30 fields, none without a hit; most of it comes from `load_clut`. The painter gets 4,096 to 12,288 new texels in most pictures with sparks, none in the others: the animation's 64 x 64 pictures one after the other (**inferred** from their size).
- **Asked for**: the sparks' pictures as materials, as the fighters' and the stage's are, so that neither the simulated memory nor a new image is needed in each field.
- **What speaks against it being all**: in the console's automatic fights a hit made the GS's thread 0.3 ms longer at most (means of 24 pictures after a hit and 18 before, eight fights). In the beach fight Angelo played (files 33 and 32, 130 seconds on end) the game's thread was at 16.8 ms all the time and at 18 to 20 in the slow seconds.

## 37. A hard fall into the water: the droplets' making takes 6 to 9 ms for three pictures - open, 2027-01-01

- **Seen** by Angelo in the Jungle: it drops only when a fighter falls hard on the water; the small splashes are fine.
- **Timed on the console** (`tools/splashes.py` on stage 3 of `run-e212bca0`, `run-3177f2e1` and `run-2e18306f`, two Xiaoyus; 7 to 8 big splashes in each fight): the loose corners go from some 1,500 to 4,000 to 5,100 within four pictures. **In the first three of them the step is 12 to 17 ms in place of 8**, the whole game 16 to 20.5. Picture by picture, step and corners, of the first splash in each:

| | Before | 1st | 2nd | 3rd | 4th | 5th |
| --- | --- | --- | --- | --- | --- | --- |
| `e212bca0` | 7.7, 1,614 | 16.7, 2,964 | 14.1, 3,942 | 11.9, 4,638 | 8.8, 4,818 | 10.0, 4,902 |
| `3177f2e1` | 7.6, 1,464 | 13.8, 2,814 | 14.8, 3,792 | 11.9, 4,488 | 9.7, 4,668 | 9.1, 4,752 |
| `2e18306f` | 7.8, 1,578 | 14.6, 2,928 | 13.5, 3,906 | 11.7, 4,602 | 8.4, 4,782 | 8.1, 4,866 |

- So it is the droplets' **making**, 110 to 230 new ones in such a picture (at six corners each), some 30 us apiece; that they are there costs 1 ms or so a picture afterwards. The drawing does not jump. In these fights nearly all were still in time, as some pictures are in hand; with heavier fighters, or a second splash behind, they are not.
- **Unknown**: the routine, and whether the fall itself has a part in it. Nothing of it was isolated on a PC: `play` and `view` are not at the same moment of the fight at the same frame. To see one: `view --stage 3 --place 0 --kind 1 --files 28,28 --at 90 --frames 900 --draw 4 --shots 880,888,896`.
- **Asked for**: make a droplet for a fraction of it, or let a helper fill them in, as it does their moving.
- **With core `1f2001f`** (`run-ea790162`, 2027-01-01): the same in all seven falls of the Jungle's fight, the step 12 to 17 in place of 8 to 9 for three pictures, the game up to 25; one of the seven had a late picture.

## 38. Time in the two heaviest fights, core `1f2001f` - open, 2027-01-01

- **Two Christies in the street's C**, pictures with 600 draws or more: the game 16.6 ms, of which it **waits 2.9 for the helpers' `pose`** (0.55 with two Xiaoyus), 0.5 for `rigs`; 16 of 216 late. Her `chains` are on the second helper, which holds the picture's thread up for 7.7 of its 17.5 ms.
- **The Mall's B**, 1,485 such pictures: the picture's thread 16.6, the second helper 6.8 of it; the game 14.9; 55 late. Moving the stage off that helper made the game draw 1.5 ms of it itself, and it was no better: both helpers and the game are full there, so only less work helps.
- **Asked for**: `pose` ready sooner with her, or a part of it done by the game while it waits; less helper work in `stage` and `rigs`.
- **With core `e223634`** (`run-b19459a2`, 2027-01-01): item 37 is **done**, the step at a fall 8 to 10.4 in place of 12 to 17; the drawing waits up to 1.1 for `nodes`. Item 35: the wait for `pose` with two Christies is gone; `chains` is waited for 0.27 in the mean, over 2 in one picture of twenty, 4.8 at most. The heavy view with her did not come up in that fight.
- **With core `0ae4522`** (`run-4a22bf06`, 2027-01-01): item 35 is **done**: Christie's `chains` waited for over 2 ms in none of 2,476 pictures (146 before), 0.8 at most (4.8). Item 38: in the heavy pictures `stage` 2.8 (Mall B) and 3.7 (street C) on the helpers, before 3.5 and 4.6, `rigs` 2.2 and 2.5, before 2.6; late 7 and 10, before 16 and 20. Enough for 1.0.0.
