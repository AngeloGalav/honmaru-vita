# Handoff

**New here? [NEXT-AGENT.md](NEXT-AGENT.md) first**: the state, what to do next and the rules.

## 2026-12-28: `89084d88` on the console: the long frames were the log's; the droplets

**Verified** (`build/console/run-89084d88`, one run each, as before; no crash report):

- **The log**: its slowest writes took 56 to 108 ms a stage, now on its own thread. Of the fights' seconds none has a frame of the game's or the GS's thread over 40 ms any more (`build/fighttest/logstall.py`; `5e05712c` had one or two of 80 to 240 in three stages).
- **Averages**: stage 9 48.4 fps (46.6 in `5e05712c`), waiting for the chip 9.4 ms (10.0), slowest second 41 (38); stage 6 51.2 (51.1); stage 3 54.2 (54.1); **stage 5 57.6**, slowest second 49, not timed before. The halved light won the arena little: most of its chip time is something else.
- **The beach's droplets** (Angelo's own finding, and the log's): its three worst seconds, 52.7, 49.1 and 50.7 fps, are peaks of loose corners, 3,672, 1,542 and 3,471 where 350 to 1,200 is usual. In them the game's thread takes 15.3 to 16.9 ms, its longest frame 20 to 25: over one picture's 16.7. The helper's sprites
  take 2.6 to 3.6 ms, 0.8 to 1.3 otherwise. In two of the three there are 7 scenes in place of 4: the droplets go to the small picture (`small_ones`), and the wait for the chip is 5.8 and 7.9 ms. **Unknown** whether the small picture helps or hurts there; to be timed.
- **The Jungle's droplets** (Angelo): the same, at 39 to 42 s of the log in both builds: 47 to 50 fps, 7 scenes.
- **Core `b0306f3` merged** (Angelo passed it on, 2026-12-28), with `leaves_out` on. A part left out is still counted for the steps of depth (`Recorder::left_out`, `step_of`).
  - **Verified on the PC**: 77 pictures of stages 0, 1, 3, 5, 6, 9 and a story fight, with the parts and without, small effects off: 76 the same to the byte, one 48 pixels off. With small effects 9 differ, as what is hidden of an effect no longer counts for whether it is drawn small: at most 1,297 pixels by more than 8. ASan clean.
- **The arena's beams, again**: a lamp's quad of six corners, which leaves a depth, came between the beams of one lamp and those of the next, so some 4 pictures of beams were seven runs, each too small to be halved. Such a piece (under 1 % of the picture) goes before the run now (`Draw::little`, `Look::gathers`).
  - **Verified on the PC**: pixels put out in stage 9, 17 pictures of a fight: the worst 10.67 to 6.54, 10.05 to 6.10, 9.84 to 6.39 screens; those that were at 6 stay. Of 77 pictures 5 differ, all in stage 9, at most 1,660 pixels by more than 8. **Unknown**: what it gives on the console.
- **The log of a test says more**: `late:`, each second, how many pictures stayed over one refresh, in how many a thread or the chip had over 16.7 ms and which had the most, and the clocks. Trial 5 is trial 3, and once, 900 pictures into the fight, each sort of layer's cost on the chip (the picture stands still for it). `build/fighttest/late.py` sums it up.
- **Clocks**: `main.cpp` asks for 444, 222, 222 and 166 MHz, the highest official ones. That they hold in a fight is what the test's log is to say.
- **Run: `418fd146`** (2026-12-28, 7 fights, no crash; `build/fighttest/run-418fd146`). **Verified**, the same seconds of the demo's fight as in the runs before (`build/fighttest/same.py`):
  - Before, now, fps: against `89084d88`: stage 9 50.0, 48.8; 6 53.3, 53.9; 5 57.8, 57.1; 3 54.7, 55.0. Against `5e05712c`: stage 0 58.9, 59.7; 4 58.5, 59.1; 8 58.7, 59.5. Draws: 12 to 27 % fewer, but for stages 5 and 6.
  - Pictures that stayed longer than one refresh: stage 9 310 of 1,256, 6 231 of 1,425, 3 206 of 1,550, 5 60 of 1,790, 8 11 of 1,975, 0 6 of 1,817, 4 4 of 2,015. The clocks are 444, 222, 222, 166 in every second.
  - **The arena's `gathers` is a loss**: 11 scenes in place of 8, and up to 7 fps less in those seconds (49.8 to 44.8, 52.2 to 45.3). It is off now. The pixels are not what the arena costs: with a corner of the picture only it is 24.1 ms of 28.3 (stage 6: 11.7 of 19.5, stage 3: 13.1 of 27.0).
  - What it costs (one picture, chip and giving together; what is left out, ms saved; they don't add up). Stage 9: small beams 4.0, arena's screens 2.5 (1 draw), thrown shadows 2.2 (2 draws), lit and mirrors 6.9. **Inferred**: changes of target. Stage 6: small fog 3.8, flat over 2.1, tested 3.2. Stage 3: leaves (tested, depth, fog) 7.2, "mesh over fog" 3.2, nothing tested 4.2, each pair as one untested draw 4.6.
  - **The log's "over 16.7 ms" is of no use** at a steady 60: the chip is done now a little sooner, now later, and half were counted (stage 8: 975 of 2,087, with 11 late). It is 18.5 ms now.
- **The arena's shadows go before the picture too** (2026-12-29). `Recorder::shadows_first` gave up on the whole frame when any other target was drawn that it could not move: in stage 9 the arena's screens (0x15B), which show the picture itself. So each fighter's shadow was drawn halfway through the picture, which was written out and read again, colours and depth, for each. Such a target stays where it is now, and the shadows still go first.
  - **Verified on the PC**: 77 pictures of stages 0, 1, 3, 5, 6, 9 and a story fight the same to the byte; in stage 9's frames 960 and 1120 two shadows were each drawn between the picture's draws before. ASan clean. **Unknown**: what it gives on the console.
- **Run: `17e1f557`** (2026-12-29): crashed in its first fight, stage 9 with trial 2, at 17.2 s; the other three were not run. Logs and report in `build/console/run-17e1f557/crash`.
  - **Verified** (`build/fighttest/dump.py`): a data abort in vitaGL's garbage collector's thread, just after trial 2 had changed the shadows' and screens' sizes, for which their targets are made anew; the registers hold what looks like pixels.
  - **Inferred**: vitaGL gives a deleted texture's memory back at once when it was not **read** within some frames (`gpu_free_texture_data`); that it was drawn into does not count, and the chip was still at it. `Screen::drop` waits for the chip first now, and trial 2 leaves those sizes alone. In play they never change in a fight. **Not run yet.**
  - **The seconds there are** (the same of `418fd146`): both with small effects, 14.1 and 15.2 s: 50.1 to 54.6 and 50.2 to 55.0 fps, which is the shadows' going first. With full-size ones, 16.2 and 17.2 s: 50.6 to 46.1 and 49.6 to 40.0 (the last a second of both). So small effects stay on in the arena. Few seconds: to be confirmed.
- **Run: `fad3668f`** (2026-12-29, `9:3 6:6 5:6 3:6`, no crash; `build/console/run-fad3668f`). **Verified**, the same seconds of the same fight as in `89084d88`:
  - **Stage 9: 48.3 to 57.3 fps over 37 s**, the slowest second 41 to 50, waited for the chip 9.7 to 5.1 ms, 9.4 to 7.2 scenes; the game 13.0 to 11.7 ms. Against `418fd146`, the same core: 48.8 to 57.7 over 16 s, which is the port's own (the shadows first, `gathers` off). Late on the screen: 93 of 2,132 pictures.
  - Stage 6 51.6 and 51.6 (slowest 36, 39), stage 5 57.8 and 57.0, stage 3 54.2 and 54.6: no different.
  - Small effects from 1.6 or from 3.2 pictures: no difference beyond what those seconds differ by anyway. It stays at 1.6.
  - **The foggy stage swings with the camera**: 59 to 60 fps in some seconds, 39 to 45 in others, the game at 11 to 14 ms in both. On the PC (`--cover`) 4.0 to 4.7 pictures of pixels in frames 600 to 780, 7.5 to 8.4 in 840 to 960. **Inferred**, by eye along the fight: the slow seconds are those with fog over the picture several times (its estimated area is 10.7 pictures in frame 960).
  - The Jungle has its chip at 8 to 11 ms of waiting nearly all along, with 4 scenes: not its targets, but its layers.
- **The test's fighters are two Xiaoyus in skirts now** (files 28 and 28; Angelo, 2026-12-29), for the cloth: 29, until now, is her tracksuit, and the log's cloth was 0. The attract fight draws nobody twice, so `tools/script.h` lends the next character's place her costume; the names over the bars may be wrong. **Runs before this can't be compared second by second.** `FILES="56 29" tools/fight_test.sh` is the old one. The old fights' 77 pictures are the same to the byte.
- **What multiplies what is under it is one draw** (`Look::lifts`): it was two, one of them only for a depth that the ground has left already. In the Jungle these are the light on the ground, 26 pairs; in one picture on the console (`418fd146`) the two sorts were 2.3 and 2.0 ms of 27.0.
  - **Verified on the PC**: 11 of 77 pictures differ, at most 830 pixels by more than 8 (stage 3, a twig at the ground's edge). Draws 7 % fewer in stage 0, 2 to 3 % in 3 and 5. ASan clean. **Unknown**: the gain, and whether anything flickers on the console.
- **The Jungle's deep background** is what is slow there (Angelo). On the PC, frames 840 to 1380 of the old fight put out 6.6 to 7.3 pictures of pixels in 730 to 850 draws, frames 660 to 780 5.2 to 5.4 in 180 to 215. **Inferred**: the first are those with the deep background.
- **Run: `d221297e`** (2026-12-29, two Xiaoyus in skirts, `3:7 5:7 6:3 9:3 0:3`, no crash; `build/console/run-d221297e`, averages by `build/fighttest/who.py`). **Verified**:
  - Fps, all of the fight: stage 3 38.2, 5 36.9, 6 39.8, 9 40.1, 0 35.3. With files 56 and 29, without a cloth (`fad3668f`): 53.8, 57.3, 51.1, 57.4.
  - The cloth is 19 to 21 ms a field, and the game's thread waits for it in its drawing: 25 to 28 ms in all. The chip is hardly ever waited for. Item 14 of `CORE-REQUESTS.md`.
  - `lifts` on and off: stage 3 40.0 and 37.6 fps, 5 36.6 and 36.8. **It says nothing**: the game's thread was the limit, and the seconds are not the same ones.
  - The log's "the slowest for them the chip" is wrong when the game is slow: that counts the time in which the chip had no picture to draw.
- **A second helper** (`Helper::open(true)`, `Console::second_helper`), on core 1, before the picture's thread (95 against 96), only when the first has the fourth core. The core has always taken two, and the Linux port gives it two.
  - **Verified on the PC** (`HELPER=2 view`): 54 pictures of two skirts in stages 3, 5 and 9 the same to the byte with one and with two; ASan clean with both. **Unknown**: the gain on the console, and what it takes from the picture's thread.
- **Run: `1b527c33`**: it stood still at its start, before the first fight; nothing measured. `Helper::fourth()` waited for a signal that comes once, and was asked twice. It passes the signal on now.
- **Run: `637b1021`** (2026-12-29, two Xiaoyus in skirts, `9:8 5:8 3:8`, no crash; `build/console/run-637b1021`). **Verified**, the second helper on and off in turns, whole seconds of each (7 to 9 a stage), averages:
  - Stage 9: 51.2 and 40.1 fps; 5: 53.1 and 36.9; 3: 51.6 and 37.5. The game's thread 18.2 to 19.1 ms in place of 24.9 to 27.0; it waits for the cloth 0.1 to 0.9 ms in place of 4.3 to 7.5.
  - Its price: the picture's thread in stage 9 takes 13.6 ms in place of 7.0, as it is held up on core 1; still within a field.
  - It stays on. What is left with a cloth: the game's thread (step 7.4 to 9.3, drawing 9.4 to 10.8) and in stages 9 and 3 the GS's (17 to 17.7 ms, some 5 of it the skirts' corners).
- **Core `0056766` merged** (2026-12-29; the user's go): a skirt's cloth in ordinary floats, the arena's lights joined, its screen's copy left out when far, the fighters' meshes ready before the fight, `Painter::moving`.
- **The chip places the skirts' corners** (`Look::moving`, on). The core hands their meshes over (`gs::Mesh::moving`); the recorder copies the corners and normals into a part of `Meshes` of its own, 8,192 for each of four pictures in turn, so the chip never reads what is being written. What does not fit is drawn as before. Their boxes are not kept: a new id each picture pushed the stage's out of the cache.
  - **Verified** on a PC, two Xiaoyus, 27 pictures of stages 3, 5 and 9 with it on and off: in the 12 measured, 56 to 151 of 522,240 pixels differ by more than 8 a channel. ASan clean in stages 0, 3 and 9 with two helpers.
  - **Unknown**: what it gives on the console, and what the core's new cloth gives there.
- **Run: `3488f80d`** (2026-12-29, two Xiaoyus in skirts, `9:9 5:9 3:9`, no crash; `build/console/run-3488f80d`). **Verified**, whole seconds of each way (7 or 8 a stage), averages:

  | Stage | `637b1021`, two helpers | the new core, `moving` off | `moving` on |
  | --- | --- | --- | --- |
  | 9 | 51.2 fps, game 18.2 ms, GS 17.7 | 56.1, 15.7, 16.5 | 57.9, 15.6, 12.0 |
  | 5 | 52.8, 18.9, 12.6 | 57.7, 16.0, 14.9 | 59.8, 14.2, 7.2 |
  | 3 | 51.6, 19.1, 17.0 | 54.9, 16.5, 17.8 | 55.2, 17.3, 13.5 |

  - The helpers' cloth 19 to 20 ms a field before, 5 to 9 now; the game waits for none of it. `moving` stays on.
  - Pictures that stayed longer than one refresh, a second, with `moving` on: 2 of 58, 0 of 59, 4 of 56 (8, 7 and 8 before).
  - Jungle, what is left: the game's thread 17 to 19 ms at 44 to 47 s, and the chip 7 to 9 ms after the threads in other seconds. One picture in second 45 took the game 35.6 ms: **unknown** why.
- **Slowdowns when a hit lands** (the user, on the console, 2026-12-29): **not found yet**. The log has averages of a second only. In stage 5, seconds 44 and 45 (54 and 56 fps) have the game at 18 ms in place of 14 to 16, both its routines (+1.5 ms) and its drawing; whether a hit is there is **unknown**.
  On a PC, one frame of four (`--cover 4`, to frames 888, 852 and 1248 of stages 9, 3 and 5), the flat sprites cover at most 0.6 screens of 3 to 10, so their area alone does not look like the cause (**inferred**).
- **Every picture of a test fight is kept** (`vita/source/frame_times.h`, the test build alone): each thread's time, the chip's, the works given to the helpers, draws that are no mesh's and their corners, new textures, refreshes on the screen, both fighters' health and hit slots in use. It stays in memory and goes to `ux0:data/honmaru/frames.txt` when the fight is over; `tools/fight_test.sh` fetches it next to the log.
  - **Verified** on a PC: the file's columns, also past 8,192 pictures, ASan clean; `console.cpp` compiles without the test too and has nothing of it. Not run on the console yet.
- **Run: `23e7925a`** (2026-12-29, two Xiaoyus in skirts, `9:3 5:3 3:3`, no crash; `build/console/run-23e7925a`, `frames.txt` of each). `build/fighttest/frames2.py` reads them. **Verified**, the fighting alone (from two seconds before the first hit to the round's end, some 30 s each):

  | Stage | Fields a second | Pictures late |
  | --- | --- | --- |
  | 9 | 57.0 | 5.2 % |
  | 5 | 59.8 | 0.2 % |
  | 3 | 55.4 | 8.1 % |

  - **Strong hits** (the user had seen it): some 11 to 22 pictures after one, a burst of effects: 80 to 130 flat draws in place of 30 to 60, for some 12 to 20 pictures. Stage 9: 18 of 77 of those pictures were late, 8 of the 160 before them. Stage 3: 12 of 76, 18 of 200 before. Stage 5: none.
    In stage 9's burst at 1374 the threads were in time (the game 14 ms, the GS 10, the picture's 5) and the chip took 20 to 24 ms a picture, already 21 to 23 just before. So the chip is what is late there.
  - **What the chip has in stage 9** (counted on a PC, `--cover`, 150 pictures): 6 to 10 screens of pixels, of which the added lights (`mesh adds`) 1 to 4.6; the flat effects 0.2 at most, but for single pictures with a flash of 0.9. **Inferred**: the lights fill the chip's time and the effects push it over. The PC's fight is not the console's, so the bursts themselves were not counted.
  - **The 35 ms picture of stage 3** comes again: number 2215, 35.7 ms (2212: 33.0). The core's work `stage` took 16.9 ms of the game's thread and 35.2 of the helpers' in it, some 3 in all usually. **Inferred**: models that are seen for the first time.
  - **The round's end** stands still for 7 to 14 refreshes in all three, with 97 to 188 ms of the game's thread (its drawing) in the next picture and 33 to 61 new textures.
  - The game's drawing has 6.7 to 7.1 ms in stages 9 and 3 that no counted work explains (4.5 in stage 5), and it goes up and down with the helpers' time for the cloth (correlation 0.77 and 0.88; stage 5 0.35). Why is **unknown**.
- **A hit's sparks are one draw** (`Look::bakes`, on; 2026-12-29). Each had its strength as a number of the blend's (`Draw::times`), another for each, so some 45 sparks of one texture, one after the other and with next to no pixels, were 45 draws. The strength goes into their corners' colours now (`Recorder::write`), where nothing would be cut at one before it counts.
  - **Verified** on a PC, two Xiaoyus: up to 68 draws fewer in stage 9 (773 to 705, frame 1020), 58 in 5, 18 in 3. 14 pictures of stage 9, 12 of 5 and 12 of 6 the same to the byte; 9 of 11 of stage 3 differ, by 3 of 255 at most. ASan clean in stages 0, 3 and 9 with two helpers.
  - A hint that such draws are dear by themselves: in `418fd146`, stage 9, 12 of them were 1.9 of 28.3 ms. **Unknown**: what it gives on the console.
- **Why stage 9's lights are not drawn small**: the lamp's quad between them, as found on 2026-12-28 (`Look::gathers`), and gathering them was slower then. That was before the shadows went first; trial 10 has it in turns, to be sure. What was said above of the lights filling the chip's time is a guess: on 2026-12-28 the pixels were some 4 of 28 ms there.
- `frames.txt` has the trial's way of each picture too.
- **Run: `38a38f75`** (2026-12-29, two Xiaoyus in skirts, `9:3 5:3 3:3 9:10`, no crash; `build/console/run-38a38f75`). `build/fighttest/pair.py` compares two runs picture by picture. **Verified**:
  - **The test's fight is the same each time**: the same hits, the same number of pictures apart, in stages 9, 5 and 3. So pictures of two runs can be compared one by one, counted from the first hit.
  - **One draw for the sparks gives nothing to be measured**: stages 9, 5 and 3 as before, 57.0, 59.8 and 55.4 fps. In the bursts' own pictures 18 of 77 late before and 16 now (stage 9), 12 of 82 and 13 (stage 3), with 47 to 66 draws fewer. It stays on, as it costs nothing and looks the same.
  - **`gathers` gives nothing either** now: 39 of 913 pictures late with it, 39 of the same ones without. It stays off.
- **The foggy stage's see-through walls** (the user had seen it, for the arena too). When the camera is behind a wall its pieces are drawn see-through, some solid with a depth and some tested, in turns with the fog, so the fog's runs are cut up and some are too small to be halved. **Counted** on a PC: 1.8 to 1.9 screens of fog at full size in frames 1296 and 1312, 1.0 in 1440. What it costs the chip is not known, and pixels have misled twice; so it is measured first. In the arena: not found yet.
- **Trial 11**: the fight stands still at two pictures and each sort of layer's cost on the chip is taken (`costs_now`, `Screen::cost`): by their number after the first hit, or where the chip is slow (over 21.5 ms a picture for some).
- **Run: `be281c09`** (2026-12-29, two Xiaoyus in skirts, `9:11,493,963 3:11,1172,1526 6:11`, no crash; `build/console/run-be281c09`). **Verified**, one picture each, chip and giving together, ms (what is left out, ms saved; they don't add up):

  | Picture after the first hit | All | What is drawn small | of it dust, spray and fog (`small flat over`) | A corner of the picture only |
  | --- | --- | --- | --- | --- |
  | Stage 9, 493 (a hit's burst) | 26.5 | 7.7 | 4.3 | 14.2 |
  | Stage 9, 963 | 30.5 | 8.8 | 5.3 | 13.3 |
  | Stage 3, 1172 | 25.3 | 7.1 | 3.4 | 13.0 |
  | Stage 3, 1526 | 26.1 | 7.0 | 3.5 | 11.7 |
  | Stage 6, 1 | 25.5 | 12.0 | 8.4 | 10.8 |
  | Stage 6, 314 | 24.9 | 11.8 | 5.8 | 10.2 |

  - (The last column: what is saved by it.) **So what comes after a hit and slows the picture down is its dust and spray, not its sparks**: these (`flat adds`) are under 0.3 ms in five of the six, 2.2 in stage 9's 963. At full size the same would cost 1.1 to 9.2 ms more.
  - Next in stage 9: the lights (`mesh adds`) 5.5 and 4.5, the arena's screen 3.1 in 963. Stage 3: the leaves (tested, depth, fog) 6.0 and 3.0. Stage 6: fog that is not drawn small 5.1 and 1.0. The first twentieth of the draws, with the shadows' maps and the sky, is some 6 ms in all of them.
- **The way to the small picture and back is as large as what is drawn there** (`Look::boxes`, on; `Recorder::box_of`, `Draw::box`). It was the whole picture. **Counted** on a PC: a run of dust lies over 0.11 to 0.15 of the picture in stage 9, spray over 0.03 to 0.62 in stage 3, fog over 0.2 to 0.66 in stage 6. Runs with a mesh among them stay whole; small bits of a mesh before or after them are drawn at full size.
  - **Verified** on a PC: stages 9, 3 and 5, 238 pictures: 233 the same to the byte, five off by 1 of 255 in 5 to 256 pixels. Stage 6: 70 of 131 differ; the six looked at in 154 to 175 pixels, by 23 at most: such a bit, sharper. ASan clean in 3, 6 and 9 with two helpers.
  - **Unknown**: what it gives on the console.
- **Tried and left out: clouds cut to the shape of what their image shows** (2026-12-29). The spray's image is clear in 68 % of its texels and the dust's in 45 %, but between its drops. **Counted** on a PC (`SOFT=1` in `tools/view.cpp`), eight sides round what shows, with two texels more for the filter, leave 92 % of the spray's square, 74 % of the dust's (84 % with four texels) and all of the fog's; squares of 4 by 4 texels 85, 76 and 100 %. Little to win for more corners and work on each. A run that is thought smaller for it also falls under `worth` and is drawn at full size, which costs more.
- **Built, off: deep patches drawn small too** (`Look::dense`, `--dense 1` in the viewer; `Draw::dense` marks them either way). Runs under `worth`, from 0.4 pictures of soft sprites, 2.5 layers deep or more over their box: the way there and back is as large as the box now. **Counted** on a PC, every fourth picture: 180 in 261 pictures of stage 6, 12 in 206 of stage 0, 5 in 234 of stage 9, 3 in 126 of stage 5; stage 3 has some of several draws. Clouds' pixels drawn, stage 6: 3.06 to 2.94 screens on average. ASan clean in 0, 3 and 6 with it on. The Jungle's spray gets softer, as its large splashes are already (up to 14,544 pixels off by more than 8). **Unknown** whether the console gains: leaving the target and coming back may cost the same however small the box.
- **The foggy stage's see-through walls**: in pictures 1296 and 1312 of the PC's fight the fog left at full size is four or five single layers (1.76 and 1.88 screens) with walls between them. Drawn small, one layer alone wins next to nothing, so only putting them together would help, and that changes the order in depth. Not done.
- **Core `57d0aa8` merged** (Angelo passed its message on, 2026-12-29): a stage's models and images stay from round to round (item 15 a, b), a helper moves a splash's pieces, the beach's bystanders think on a helper. **Verified** on a PC: 472 pictures of stages 9, 3, 6, 5 and 0, two Xiaoyus, the same to the byte as with `0056766`; ASan clean in 3, 9 and 5 with two helpers; the normal build compiles. **Unknown**: what it gives on the console.
  - `platform/side.h` has eleven works now (`crowd` and `nodes` are new): `frames.txt` has their columns, and `held` at its end.
- **Trial 12** (item 15 c): the game stands still between its step and its drawing until the GS's thread is done with the pictures before; `held` is how long, and is in neither `game` nor `draw`. The call is in the timing copy of the core only (`before_draw`). If the drawing's own part falls to some 5 ms with it, that thread is what makes it long.
- **Licence: GPLv3** (Angelo, 2026-12-29), as the core's. `LICENSE` is the official text, the same file as in `honmaru/`.
- **Run: `9d9dad65`** (2026-12-30, two Xiaoyus, 8 fights, no crash; `build/console/run-9d9dad65`), the same fights picture by picture as `38a38f75`. **Verified**:
  - **Frames a second, before and now**: stage 9 57.0 and 57.2 (late 5.2 and 4.9 %), 5 59.8 and 59.9 (0.2, 0.1), 3 55.4 and 55.3 (8.1, 8.3): the new core and `Look::boxes` change nothing there that can be told from chance.
  - **The round's end is mended** (item 15 b): the screen stood still for 15 and 13 refreshes in stages 3 and 5, now 3 in all three; the drawing after it 183 and 165 ms, now 27 to 33. The Jungle's pictures of over 30 ms in the middle of the fight are gone (a): its slowest is 25.
  - **`Look::boxes`** gains 0.2 to 0.8 ms of a picture in five of six, and loses 0.6 in one: next to nothing. What the small picture costs is not the way there and back. Stays on, it does no harm.
  - **`Look::dense`** gains 0.3 to 1.2 ms in three of six and loses 0.2 to 1.3 in the others: stays off.
  - **Trial 12, the GS's thread does slow the game's**: with it done before, the drawing's own part falls from 6.8 to 5.3 ms (stage 9) and 7.3 to 5.4 (3), all of the drawing from 8.7 to 5.9 and 8.4 to 5.9, the cloth on the helper from 9.3 to 7.1 and 8.9 to 7.0. Waiting itself costs more (3.6 and 4.4 ms; late 7.0 and 16.6 %), so it is no way to play.
  - **That thread's time** (its probes, one picture in 64, ms): stage 9 11.8, stage 3 13.2, stage 5 7.3; `painter` 4.5, 4.3, 2.2 and `whole meshes` 3.8, 3.1, 1.6, for 306, 186 and 97 of them: some 25 us for each mesh in all.
  - **The arena after hard hits is the chip's**: pictures 475 to 500, 935 to 1010 and 1355 to 1385 after the first hit are at 50 fps before and now, the chip some 20 ms, the game under 16.7 on average. There, of 26.4 and 30.2 ms: the lights (`mesh adds`) 5.4 and 3.8, the dust 4.5 and 5.1.
- **The GS's thread asks the memory less** (2026-12-30). Some 25 us a mesh are 11,000 cycles, far more than its instructions: it waits for the memory. `play --record` (new) puts the game through the console's own `Recorder` on a PC, all of it in `gs_thread()`, for callgrind with a cache like the console's.
  - **The order of the meshes that stay is drawn from where it stays** (`Meshes::fixed`): it was copied whole into each picture. Only what is joined out of places that don't follow each other is copied, and the skirts'. All orders are one piece of memory (`Screen::orders_`, 1.2 MB more), `Draw::first` counts from its beginning. **Unknown**: whether the chip minds that a draw's order no longer begins at 32 bytes: look for wrong triangles.
  - **No corner is read back** from the chip's memory, which is not cached (type C208060, in the logs): `write()` has them in `made_` and puts them there when they are whole. A small run's box is made there too (`Draw::box`).
  - **The shadows go before the picture without moving it** (`Draws::before`): some 700 draws of 144 bytes were copied in the arena for the sake of six.
  - **What is known of meshes and soft pieces is in flat tables** (`Table`), and a part's first corner is looked at once (`firsts_`).
  - **Counted** (PC, simulated cache, four pictures from 1100 on, two Xiaoyus), a picture: reads that go to the memory, stage 9 11,200 to 6,200, stage 3 13,200 to 7,500; writes 14,500 to 8,500 and 15,700 to 8,900; instructions the same, 1.7 and 1.9 M.
  - **Verified** on a PC: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte; ASan clean in 3, 9, 6 and 5 with two helpers. **Unknown**: the gain on the console.
- **Run: `24a53daa`** (2026-12-30, `9:3 5:3 3:3`, two Xiaoyus, no crash; `build/console/run-24a53daa`), the same fights as `9d9dad65`. **Verified**, averages of the fighting:
  - **The GS's thread**: stage 9 12.0 to 10.2 ms, 3 14.1 to 11.5, 5 7.4 to 6.9. Over 16.7 ms in 8.3 to 4.4 % of the pictures in stage 9, 28.2 to 11.0 % in stage 3.
  - **The game's thread hardly follows**: its drawing 8.7 to 8.4 ms (9), 8.4 to 8.3 (3), over 16.7 ms in 29 and 47 % of the pictures.
  - **Frames a second**: 57.2 and 57.2 (9), 59.9 and 59.8 (5), 55.3 and 55.5 (3); late 87 and 84, 2 and 3, 151 and 144.
  - Of the late pictures no thread was over in 39 of 84 (9) and 46 of 144 (3): those are the chip's.
- **Core `798f15f` merged** (Angelo passed its message on, 2026-12-30): what is seen through is prepared by a helper (`Side::kLate`, a column `late` in `frames.txt`), the trails go in one go, the bones for the picture are a helper's. **Verified** on a PC: of 472 pictures of stages 9, 3, 6, 5 and 0 69 differ from `57d0aa8`'s, by more than 8 of 255 in five pixels at most; ASan clean in 3, 9, 6 and 5 with two helpers. The normal build compiles with `<algorithm>` put in front of every file (`CMakeLists.txt`; CORE-REQUESTS 16). **Unknown**: the console.
- **The way to the small picture may cost by itself** (**inferred**): how large it is made no difference on the console. To leave the picture, its colours and depth are written to the memory and read again. "the small picture's way alone" (new in the layers' costs) has next to nothing drawn in it.
- **Run: `53801009`** (2026-12-30, two Xiaoyus, 8 fights, no crash; `build/console/run-53801009`), core `798f15f`, the same fights as `24a53daa`. **Verified**, averages of the fighting:
  - **Frames a second**: stage 9 57.2 to 58.8, 3 55.5 to 56.6, 5 59.8 to 59.9; late 84 to 34, 144 to 107, 3 to 0.
  - **The game's drawing** 8.4 to 5.9 ms (9), 8.3 to 6.7 (3), 4.8 to 3.5 (5); its thread over 16.7 ms in 29 to 7 % of the pictures (9) and 47 to 28 % (3). It waits for the helpers 0.9, 0.7 and 0.6 ms (0.5, 0.5, 0.3 before).
  - Of the late pictures no thread was over in 25 of 34 (9) and 44 of 107 (3).
  - **Work the game's thread still does because the helpers are at something else**: `stage` 2.9 ms in 9 and 1.6 in 3; `crowd` 0.7 in 5, where no helper ever took it.
  - **Trial 12 again**: with the GS's thread done first the drawing is 5.2 ms (9), 4.7 (3) in place of 5.9 and 6.7. The waiting is 1.2 and 2.5 ms now, and the fights are no worse for it: 58.9 and 56.9 fps, late 31 and 98. Too near to tell from chance.
  - **The way to the small picture costs 2.6 to 3.0 ms by itself in stages 9 and 3, and 5.5 in stage 6** ("without the small picture's" less "way alone", six pictures), however large it is. What is drawn in it is 4.0 to 6.3 ms more.
- **When each thread begins, in `frames.txt`** (asked for by the core's side, 2026-12-30): `game_at draw_at gs_at picture_at chip_at helper1_at helper2_at`, us of one clock, for the picture of that line. `draw_at` is the drawing's end less what it took. A helper's is the first it was given in that field; 0: nothing, or it was still at the board from before. Both builds compile. **Unknown**: not run on the console yet.
- **Core `abba0cf`** (one more work, `kTidy`, last in `side.h`: a column for it) waits until Angelo says it is on main; `ceb384d` has CORE-REQUESTS 16, and the line in `CMakeLists.txt` goes with it.
- **A target's depth goes to the memory only when somebody asks for it** (2026-12-30). vitaGL is built with `STORE_DEPTH_STENCIL`: at every pass over a target, the screen's too, the chip read its depth from the memory and wrote it back, some 2 MB each way for a whole picture. The renderer now goes through the picture's draws from the last to the first (`Screen::plan`) and says for each pass whether what is there still counts and whether it will (`vgl_depth_reads`, `vgl_depth_keeps`, put into `gxm.c` by `vita/build.sh`).
  - What wipes it: a target that begins black, and a draw that leaves one depth on all of it (`Draw::levels`, the game's own wipe). What the next picture asks for isn't known: the same as this one did; a miss is counted and logged ("ask for a depth that was not kept").
  - **Counted** on a PC, of passes over a target with a depth, two Xiaoyus: a picture without the small one 1 read and 1 written to none; stage 9 1.9 passes a picture, 0.26 read, 0.45 written; stage 3 the same; stage 6 5.2, 1.6 and 2.1. Before: each read and written.
  - **Verified** on a PC with `view --spoils 1` (what is not read is made the nearest there is, so that what asks for it is gone): 472 pictures of stages 9, 3, 6, 5 and 0 and 180 of 1, 2, 4, 7, 8 and 10 to 14 the same to the byte, none missed; ASan clean in 3, 9, 6 and 5. The normal build compiles. **Unknown**: the console, and its menus, which `view` doesn't draw.
- **Run: `6445450f`** (2026-12-30, two Xiaoyus, 6 fights, no crash; `build/console/run-6445450f`), the same fights and the same core as `53801009`. **Verified**, averages of the fighting:
  - **Frames a second**: stage 9 58.8 to 59.4, 3 56.6 to 57.9, 5 59.9 and 59.9; late 34 to 15, 107 to 63, 0 and 0. Stage 6: 51.1, late 303 of 1,751, of which no thread was over in 271.
  - **After hard hits**: stage 9 51.9, 51.2 and 50.2 to 57.7, 54.9 and 58.1 fps, the chip 19.7 to 19.9 ms to 17.4 to 18.1; stage 3 49.5 to 53.2 and 55.9 as before.
  - **The chip by itself**, the same picture both ways ("every depth read and kept" less "everything"): 2.1 and 3.8 ms in stage 9, 1.9 and 2.1 in stage 6. The way to the small picture alone: 1.8 to 2.0 ms in stage 9 (2.9 to 3.0 before), 4.2 to 4.8 in stage 6 (5.5 to 5.6).
  - "Ask for a depth that was not kept": never in the fights as they were played. 20 times in the layers' costs, whose copies are all "picture 1", as they leave out the draw that wipes the depth.
  - **The GS's thread runs on into the game's next drawing** by 2.1 ms a picture in stage 3, 1.8 in 6, 0.8 in 9 and none in 5 (from the new columns). The second helper begins 6 to 7 ms after the game's thread, the first after some 1.
- **Core `3e7abf2` merged** (Angelo passed its message on, 2026-12-30): the drawing no longer waits for the stage at its beginning, a helper empties the lists of pictures that are done (`Side::kTidy`, a column `tidy` in `frames.txt`), and `<algorithm>` is there (CORE-REQUESTS 16; the line in `CMakeLists.txt` is gone). **Verified** on a PC: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte as with `798f15f`; ASan clean in 3, 9, 6 and 5 with two helpers; the normal build compiles. **Unknown**: the console.
- **Run: `46b7f423`** (2026-12-30, `9:3 5:3 3:3`, two Xiaoyus, no crash; `build/console/run-46b7f423`), core `3e7abf2`, all else as in `6445450f`. **Verified**, averages of the fighting:
  - **Frames a second**: stage 3 57.9 to 58.3, 9 59.4 and 59.5, 5 59.9 both; late 63 to 52, 15 and 13, 0 and 0. In 9 and 5 that is too near to tell from chance.
  - **The stage on the game's thread** 2.8 to 1.5 ms (9), 1.6 to 0.1 (3), 0.1 to 0.0 (5). **No new waiting for it or the cloth**: `stage_wait` 0.22 both (9), 0.04 and 0.03 (3); `cloth_wait` 0.01 everywhere.
  - **The drawing** 5.7 to 5.1 ms (9), 6.5 to 6.0 (3), 3.6 to 3.4 (5): less than the stage's gain, as the game's thread does more of others now: `rigs` 0.0 to 0.7 (9) and 0.1 to 0.3 (3); in 3 also `flocks` 0.1 to 0.6 and 0.2 more waiting, `late` and `sprites` 0.2 more each.
  - **The GS's thread runs into the next drawing** as before: 0.8 ms (9), 2.0 (3), none (5).
  - Of the late pictures no thread was over in 7 of 13 (9) and 18 of 52 (3).
- **What the droplets cost** (2026-12-30; Angelo saw the slowdowns come from them and from the effect of the two-handed move, in the Jungle and the arena; most droplets when a fighter falls into the water). **Verified** in `run-46b7f423`:
  - Stage 9: 10 of the 13 late pictures are within 40 of a hit; those are 618 of the 1,783. Stage 3: 24 of 52 in 612 of 1,816; of the fifth of the pictures with the most corners of sprites (2,100 to 5,100) 6.1 % come late, of the others 1.1 to 4.1 %.
  - The GS's thread, from its probes: "the rest at the end" is `Gs::sync`, which hands the last run of sprites to `Recorder::paint`. In stage 3 it takes 0.3 ms with 400 corners and 2.5 to 2.9 with 4,000 (some 660 sprites); "shapes" (`Gs::flat` and before) 0.2 and 1.5. Some 6 us a sprite, two thirds of them in the renderer.
  - The game's drawing goes with how long the GS's thread is still at the picture before: 0.5 to 0.6 ms for each ms (least squares, stages 3, 9 and 6).
- **A sprite's sides from a table** (`Recorder::snap`): `floorf`, a call on the A9, was asked for four times a sprite, and the box round a run took six comparisons of floats a corner, each of which holds the A9 up. The sides hang on the GS's pixel and the picture's size alone. Where the part of the texture is the sprite's before, it is not looked at again; six corners of one colour are made once. **Verified** on a PC: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte, ASan clean in 3, 9, 6 and 5, the normal build compiles. On a PC it is **not measurably faster** (130 to 190 cycles a sprite either way). **Unknown**: the console, which it is made for.
- **Run: `80e81a7f`** (2026-12-30, `9:3 5:3 3:3 6:3`, two Xiaoyus, no crash; `build/console/run-80e81a7f`), the same core as `46b7f423`. **Verified**, averages of the fighting:
  - **A sprite in "the rest at the end"**, by least squares over the probes: stage 3 4.4 to 2.9 us, 9 4.1 to 3.7, 6 2.0 to 1.6 (an older core). "Shapes", the core's, as before: 2.1 to 4.1.
  - **Frames a second**: stage 3 58.3 to 58.8, late 52 to 34; 9 59.5 and 59.6, 13 and 9; 5 59.9, none; 6 51.1 as before, late 304, of which no thread was over in 286.
- **One late picture puts the threads out of step, and that keeps itself up** (Angelo saw it after Xiaoyu's two-handed move, where the other one stands and then goes down). **Verified** from the threads' beginnings in `run-80e81a7f`:
  - Stage 9, picture 492 after the first hit and 494: the same 290 meshes, 1,920 and 1,866 corners, but the GS's thread 8.1 and 14.4 ms, and from 495 on the drawing 10.8 (4.9 before) and the cloth 15.8 (7.0), for some 8 pictures.
  - From 492 to 496 the chip needs 18 to 20 ms, so the GS's thread waits for a free `Frame` and begins 12.8, 13.3, 16.6, 18.7 and 20.8 ms after the game's in place of 11.1: it runs on beside the next step and drawing.
  - Over all: where that thread is less than 0.3 ms beside the next drawing it takes 8.4 ms (stage 9) and 8.7 (3), the drawing 4.8 and 4.9, late 0.2 and 0.6 %. Where it is over 3 ms (219 and 316 pictures) 13.2 and 16.5, 7.4 and 8.9, late 2.3 and 7.6 %. Part of that is more to draw: 606 meshes to 471, and 578 to 364.
  - **Inferred**: they hold each other up at the memory.
- **A fourth `Frame`** (`Console::kFrames`): the GS's thread has one to begin with while the chip is behind. The rest allowed for four already (`Meshes::kPictures`, the parts of the meshes). 2.2 MB more. Where the chip is always behind, as in stage 6, what is pressed shows up to a picture later. Both builds compile. **Unknown**: the console.
- **The fog at a quarter** (`Screen::small_shift` 2; not switched on, Angelo decides): on a PC eight pictures of stage 6 between 600 and 961 differ from those at half by 0.2 to 0.5 of 255 on average, by more than 8 in 0.006 to 0.04 % of the pixels, by 160 at most, at the fighters' edges. Trial 13 is trial 3 with it.
- **Run: `f73d90e9`** (2026-12-30, `9:3 5:3 3:3 6:3 6:13 3:12`, two Xiaoyus, no crash; `build/console/run-f73d90e9`). **Verified**, averages of the fighting:
  - **The fog at a quarter (6:13)**: stage 6 51.1 to 59.9 fps, late 302 to 1, the chip 19.6 to 16.7 ms.
  - **The fourth `Frame`**: stage 9 59.6 and 59.7 fps, late 9 and 8, pictures with the GS's thread over 3 ms beside the drawing 219 to 111; stage 3 58.8 both, late 34 both, 316 and 343 of those. From the game's beginning with a picture until the chip has it: 62 to 67 ms (9), 56 to 57 (3), 46 to 57 (5), 85 to 104 (6). **Taken out again**: what is pressed would show later for next to nothing.
  - **The game waits for the GS's thread before it draws (3:12)**, beside 3:3 of the same run: 59.1 to 58.8 fps, late 26 to 34, the two never beside each other, the wait 1.1 ms on average, the drawing and that thread shorter. One fight each.
- **The spray at a quarter** on a PC: pictures of stage 3 from 1032 to 1096 differ from those at half by 0.6 to 2.0 of 255 on average, by more than 8 in 0.08 to 0.48 % of the pixels: the droplets are softer, to be seen in a close look. Stage 9 up to 0.16 and 0.03 %.
- **The small picture is a quarter as wide and high from now on** (Angelo, 2026-12-30: "yes on the fog and the droplets", no difference seen in `f73d90e9`'s fifth fight): `Screen::small_shift` 2 by default, in the game too. Trial 13 is the half as before; there is no build in between that ran (`7b5bc72f` was never installed). **PC**: of 472 pictures the 166 of stages 5 and 0 are the same to the byte as at half, 48 of 80 of stage 9, 52 of 95 of stage 3, none of 131 of stage 6.
- **The port's card** (Angelo: as in his other ports, before Namco's logo): `Console::introduce`, `title_card` (`vita/source/title_card.cpp`): the game's own fonts 7 and 6, by the core's `TextPrinter`, read from the player's data as it opens (`tools/title_card.cpp` draws it on a PC). `de0a9ce4`, the build of the next test, still has an earlier one in another font. Five seconds or until a button; the game is made ready meanwhile and its first field waits for the end. In the fight test too. Both builds compile. **Not seen on the console yet.**
- **The black polygons may be the thrown shadows'** (Angelo's idea). **Verified (PC)**: with every silhouette made dark all over, whole pieces of the airport's floor and buildings are darker (three pictures, with `--tight 0`; with the limits on, a rectangle on the floor), and the Jungle's pictures show nothing: where Angelo sees them and where not. **Inferred, not proven**: that the console's come from there; what would spoil a silhouette for one picture is **unknown**. Trial 14 is trial 3 without thrown shadows (`Look::throws`, `view --throws 0`).
- **Run: `de0a9ce4`** (2026-12-30, `3:3 3:12 9:3 6:3 0:3 0:14`, two Xiaoyus, no crash; `build/console/run-de0a9ce4`). **Verified**, averages of the fighting, beside `f73d90e9`:
  - **Stage 6 59.9 fps**, late 1 (302 at half): as trial 13 had it there. Stage 9 59.7 as before, late 8 to 7. **Stage 3 gains nothing by the smaller spray**: 58.8 both, late 34 and 36, the chip 17.0 ms both.
  - **The game waits for the GS's thread (3:12)**: 59.3 fps to 58.8, late 21 to 36; the run before 59.1 to 58.8, 26 to 34. Twice the same way: worth having, needs CORE-REQUESTS 19.
  - **The airport**: 59.2 fps with thrown shadows, late 23; 59.1 without, late 26. Whether the black polygons were there is for Angelo to say.
  - **The port's card** ran each time, 5.3 s. The game was ready at 3.4 s and waited for it until 7.8: some 4.3 s more to start.
- **The black polygons are not the thrown shadows'** (Angelo saw them in `0:14` too, where none are drawn). **Ruled out as well (PC, airport)**: vitaGL's ring for the programs' numbers, 2 MB, which doesn't look whether the chip is done: 278 KB a picture at most, so some seven pictures. Solid triangles exactly on one another: 440 in each of stages 0, 1, 3 and 9, none of another program: not the airport's own.
- **`Screen::watch`** keeps each picture small (120 by 68); trial 15 is trial 3 with it, `watch.bin` on the card; `view --watch` makes a PC's; `tools/watch.py` tells where the console's are darker than the PC's of the same moment, or than the one before and after. **Verified (PC)**: three black shapes put in by hand are found, nothing else. Whether a console's fight and a PC's are the same picture for picture is **not known yet**.
- **The airport's late pictures** (`de0a9ce4`, `0:3`): all 23 in the first 640 of 1,866, where 700 to 800 draws are asked for: the game 13 to 17 ms, the GS's thread 11 to 15, the chip 17 to 18. After that 260 to 490 draws and none late. Angelo: when the plane is in sight. The airport is one of the regular stages from now on.
- **Run: `3a2ede12`** (2026-12-30, `0:15 0:15,1 0:12`, two Xiaoyus, no crash; `build/console/run-3a2ede12`). **Verified**:
  - **The airport with the game waiting (0:12)**: 59.4 fps, late 18; without, 59.2 and 23 in the run before (59.3 and 59.1, 21 and 25 with trial 15, which costs a little). The third stage and run it helps in.
  - **The card in the game's letters**: made in 0.22 s. Pressed away in one of the three (2.4 s in place of 5.3).
  - **The console's own fight comes out the same each time**: 1,126 pictures of both fights, 1,054 the same to the bit, 72 but for the blinking line at the top. A PC's fight goes another way after the first minute or so of pictures, so it is of no use to compare.
  - **No black polygon in what is drawn**: looked at the darkest things there for one picture, all of them fighters, bars and what lies behind them. So they are drawn the same each time and are smaller than 12 of 8,160 places, or come in after the picture is done, or were not there: **unknown**. **Put off by Angelo** again (2026-12-30: "let's forget about the black polygons then").
- **Core `c16622d` is in** (2026-12-30, Angelo passed the core agent's message on). The full suite is the core's: all but `record_scan` and `mode4_challenger`, as before.
  - **Item 18, `Recorder::flats`**: droplets, dust and sparks straight from the scene's corners; `paint()` and it share one body (`Recorder::shapes`). What lies outside the scissor or has no area is left out here. `Look::flats`, `view --flats 0`.
  - **Item 19, `Console::before_draw`**: the game waits there until the GS's thread is done with the pictures before; in the game too now, not only in the test. The timing copy of the core (`build/timed/honmaru`) has no `before_draw` of its own any more; `held` in `frames.txt` is the core's.
  - **Verified (PC)**: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte as with core `3e7abf2`, as many draws; ASan clean in 3, 9, 6 and 5; in every eighth of 1,200 pictures 21,707 shapes went this way in stage 3, 11,024 in 9, 16,662 in 5. Both builds compile. **Unknown**: the console's times.
- **Run: `63c159a4`** (2026-12-30, eight fights, two Xiaoyus, core `bdac5bc`, no crash; `build/console/run-63c159a4`, `build/fighttest/all.py`). **Verified**:

  | Stage, trial | fps | late | step | draw | GS's thread, a tenth over | picture | draws, at most |
  |---|---|---|---|---|---|---|---|
  | 3:3, twice, no wait | 58.5, 58.6 | 45, 44 | 8.4 | 5.99, 5.92 | 10.33, 16.4 | 8.2 | 775 |
  | 3:12, twice, the wait | 59.4, 59.5 | **17, 16** | 8.1 | 4.82, 4.75 | 9.5, 12.8 | 8.6 | 775 |
  | 0:3, twice, no wait | 59.7, 59.8 | 10, 7 | 10.4 | 3.36 | 8.85, 11.7 | 8.7 | 697 |
  | 9:3, no wait | 59.9 | 4 | 7.1 | 4.92 | 8.51, 10.2 | 9.3 | 713 |
  | 2:3, no wait, its first time | 58.7 | 35 | 9.6 | 4.06 | 8.25, 16.1 | 7.2 | 1,132 |

  - **The wait before all of the drawing is worth it** (CORE-REQUESTS 20): on in the game (`waits_`, trial 3); 17 is without. No picture of the GS's thread runs beside the drawing any more (402 and 380 for over 3 ms without). The 16 and 17 left: the chip alone 7 each, the game and the chip 9 and 7. **Unknown**: stages 0, 9 and 2 with it in this place.
  - **The joining**: stage 0 25 (`b3c854bc`) and 23 (`de0a9ce4`) late to 10 and 7, its GS's thread 9.29 to 8.85, 802 draws to 697; stage 9 8.94 to 8.51, late 6 to 4, 736 to 713; stage 3 838 to 775 draws, but no less time nor fewer late pictures (3:17 had 9.90 and 27: one run).
  - **The VS screen**, fields lost: stage 3 0.70 to 0.88 s (longest frame 113 to 143 ms), the same in all runs; stage 9 0.58 to 0.51; stage 0 1.10 to 0.96 (172 to 148 ms); stage 2 1.55 (167 ms), nothing to compare it with.
  - **Stage 2**: 34 of its 35 late pictures are in the first 230 of 1,644, with up to 1,132 draws: the GS's thread 19.9 ms and the picture's 18.2 in the late ones. One late picture after that.
  - The programs' numbers: 180 to 321 KB a picture at most, of the ring's 12 MB.
- **Core `18059fd` is in** (2026-12-30, Angelo passed the message on): the Mall's fountain, some 200 drops with a strength each, in one list. **Verified (PC)**, against `bdac5bc`: stage 2 from frame 480 to 1,100, every eighth looked at: the draws at most 1,165 to 1,024, on average 500 to 470; 20 of 78 pictures differ, by 465 pixels at most, none by more than 16 of 255. Stages 7 and 12 the same to the byte. ASan clean in 0, 2, 3 and 9. Both builds compile. **Unknown**: the console's times.
  - **How much a run of sprites covers** (`Recorder::write`): 16 triangles of a list stood for all, and the core's lists are longer now. In the Jungle, up to 1,048 triangles in one, the sum was up to 1.9 pictures off, where 1.6 decides what goes to the small picture; frame 1144 of stage 3 drew its splashes in full size for it (110,103 pixels differ). With 128, each of another sprite, none of 1,191 pictures of stages 0, 2, 3, 6 and 9 is on the wrong side of the limit (4 of stage 3's 280 before). Three of the foggy stage's 131 pictures choose otherwise than before: two now without the way to the small picture, one with it. The other stages' differences to `bdac5bc` are 92 pixels at most.
- **Run: `89733e18`** (2026-12-30, eight fights, two Xiaoyus, core `18059fd`, no crash; `build/console/run-89733e18`). **Verified**, one fight each but where two are given:

  | Stage, trial | fps | late | draw | GS's thread | draws, at most | before (`63c159a4`) |
  |---|---|---|---|---|---|---|
  | 2:17, no wait | 59.3 | 19 | 3.60 | 7.71 | 923 | 58.7, late 35, GS 8.25, 1,132 draws |
  | 2:3, twice, the wait | 59.0, 59.0 | 27, 29 | 3.25, 3.29 | 7.6 | 923 | |
  | 0:3, twice, the wait | 59.6, 59.7 | 11, 8 | 3.2 | 8.8 | 697 | no wait: 59.7, 59.8, late 10, 7 |
  | 9:3, the wait | 60.0 | 0 | 4.75 | 8.17 | 703 | no wait: 59.9, late 4 |
  | 3:3, the wait | 59.8 | 7 | 4.65 | 8.91 | 775 | the wait: 59.4, 59.5, late 17, 16 |
  | 6:3, the wait | 59.9 | 2 | 4.67 | 6.55 | 331 | |

  - The fountain in one list: 35 to 19 late in stage 2. **The wait seems to cost there** (19 without, 27 and 29 with it) and gives nothing in stage 0; it helps in 3. To be looked at.
  - **Late pictures come one by one now** in stage 3: of those within five of another, 6 without the wait, none with it (`63c159a4` and this run); in stage 2 it is the other way (5, 13). Angelo finds the picture less choppy below 60; that this is why is **inferred**.
- **The dark patches on the airport's floor** (Angelo's black polygons; he: like a shadow, not black). **Verified**: they are in `run-3a2ede12/watch-2-whole.bin`, pictures 850 and 880, one picture each, 107 and 330 places of 8,160, the same to the bit in the other fight of that run (`build/count/patch.py`; the search before looked for black). So not a matter of time or of memory overwritten.
  - In the patch the road lacks some 10 to 23 of 255, as much of red as of green and blue; a thrown shadow takes 0.24 of each instead. Angelo sees the patches in almost all stages, not in the Jungle.
  - **Not a corner in the eye's own plane** (run `19e199b3`, 2026-12-30, `0:18 0:15 4:18 4:15`, no crash): with such corners put a little before the eye both patches are there as before (pictures 848 and 878 of that count), and four other pictures are darker by 9 of 250. Taken out again (`dd3bff3`).
  - **The sheen on the floor** (**verified on a PC**, `view --blame 942`): over the airport's road lies a layer of two triangles, larger than the picture, that adds some 18 of 255 by the target's alpha. The processor cuts and places it (`cut_before_shade` in the core), the road below is placed by the chip. One of the GS's steps of depth farther and one of the two triangles is gone, a straight-edged piece as in the patches; stage 1's has four steps. Stages 0, 1, 4, 5 and 7 have such layers, 2, 3, 6, 8 and 9 have none in 2,000 frames.
  - **Verified on the console** (run `4eeea1bc`, `0:19,848,878`): in both pictures the sheen draws only 194 and 112 pixels of the row; one step of depth nearer and the other 690 and 722 are lit too, by 33 and 38 of 765. The two depths come out one step apart there.
  - **The change** (`Look::leads`): such layers go four steps nearer. **Verified (PC)**, 1,700 pictures a stage, kept small: stage 3 the same; 0, 1, 4, 5, 7 differ in at most 54 places of 8,160 (the edge of a floor's step, one pixel high). ASan clean in 0, 1, 4 and 9. Both builds compile. **Unknown**: the console.
  - **The test**: `0:19,848,878` draws both pictures again without each of their draws, and with the layers nearer and farther (`render/blame.cpp`, `blame848.txt`); `0:15` and `4:15` keep the pictures with the change, to hold against `run-19e199b3`'s `0:18` and `4:18`.
- **Core `bab35f6`** (2026-12-30; `CORE-REQUESTS.md` 21): a helper makes the next fight's models, and the VS screen stays until they are made. **Verified (PC)**: 472 pictures of the ten stages the same to the byte as with `18059fd`; ASan clean in 0, 2, 3 and 4 with two helpers. **Unknown**: the console. The times have a new work, `prepare`; the second helper shares its core with the picture's thread, so look at that one's times on the VS screen.
  - The VS screen's length now depends on the helper, so the pictures' numbers may move: the hunt for the patches (848, 878) stays with the build before, `build/timed/ready-4ee` = `4eeea1bc`, core `18059fd`.
- **The dark patches are gone in the test** (runs `4eeea1bc` against `19e199b3`, `0:15` and `4:15`, 2,200 pictures each, matched by number): 848 and 878 have 329 and 457 of 8,160 places lighter and are no longer found by `patch.py`; stage 4's 814 was such a patch as well (412 places). No picture has more than 8 places darker by over 12. Not looked at on the console: stages 1, 5 and 7, which have such layers too. Angelo has not seen it yet.
- **Core `bab35f6` on the console** (run `5de2688b`, 6 fights, no crash; one run each, two Xiaoyus; step, draw, GS and picture are ms on average):

  | fight | fps | late | step | draw | GS | picture |
  | --- | --- | --- | --- | --- | --- | --- |
  | 0:3 | 59.6 | 11 | 10.4 | 3.2 | 8.8 | 9.3 |
  | 0:17, no wait | 59.7 | 10 | 10.2 | 3.4 | 9.0 | 9.0 |
  | 3:3 | 59.7 | 9 | 8.3 | 4.7 | 9.0 | 8.7 |
  | 3:17, no wait | 59.5 | 14 | 8.5 | 5.2 | 9.3 | 8.8 |
  | 4:3 | 55.7 | 143 | 10.5 | 3.2 | 12.6 | 14.2 |
  | 4:17, no wait | 57.5 | 81 | 10.6 | 4.5 | 13.1 | 14.4 |

  - **The VS screen**: pictures with the game's thread over 17 ms, stage 0 from 36 (1,547 ms together, longest 148; `89733e18`) to 7 (252, 70); stage 3 34 (1,427, 143) to 6 (215, 58); stage 4 53 (1,876, 109; `4eeea1bc`) to 7 (307, 94). It lasts 3.7 s instead of 4.4 to 4.5, the same 212 pictures. The helper works 1.5 to 1.7 s at it. Left: its first picture (58 ms), two steps at 1.3 to 1.5 s (40 to 94), and the fight's first picture (6 to 8 fields).
  - **Stage 4**: late where there are some 750 to 900 draws. There the picture's thread takes 15 to 18 ms and the GS's 14 to 16; of the late pictures of 4:3, 120 have the first over 16.7 ms, 22 the second, 19 the game's. The log has the picture's thread at work for only some 10.6 of 18 ms there: **unknown** what it waits for. The wait makes it worse (143 against 81), as in stage 2.
- **On the console**: the game `build/game-vs` = `052e3c4e` (installed 2026-12-30, not started from here): core `bab35f6`, the sheen nearer, the shadow masks' edge.
- **The hitches at 60** (2026-12-30; Angelo: "full of hitches"). In `run-5de2688b` nearly all late pictures of the airport and the Jungle stand alone: 12 of 12, 10 of 12, 9 of 11, 13 of 15. **The cause, read in the code and the times**: without the 30 fps lock `Pace` made up for nothing. Each field of 17 to 18 ms put the game that much later for good, and once that had come to a whole refresh a picture was late.
  - **Changed**: the game may make up one field (`Pace::makes_up`). **Verified (PC)**: `pace_test`, 13 ms with every tenth 24 now gives 59.94 fields; after a load no more than one is made up.
  - **A model of the four threads with the console's own times** (`build/fighttest/pace_sim.py`, not in git): with the chip at 35 to 55 % of a refresh it has 13 to 14, 13 to 14, 9 to 11 and 15 to 18 late where the console had 12, 12, 11 and 15; with the change 4 to 5, 4 to 6, 2 to 4 and 2 to 5. A picture comes some 10 to 27 ms later after its buttons. Two or three fields give no more. Stage 4 stays as it is: there the picture's thread is too slow.
  - **On the console** (run `2e18306f`, 8 fights, no crash; late pictures, one run each): the airport 10 (14 with the clock as before), the Jungle 4 (11; two of the 4 are the fight's beginning). From the game's start to the picture done 55 ms (51) and 68 (50), in the middle.
- **Ready, not installed**: the game `build/game-pace2` = `619f693b`, with both. On the console is the fight test `2e18306f`.
  - **`before_draw` waits only as long as the field has time for** (then trial 21, now what is played; 22 is the wait as before): the street (stage 4) 77 late in place of 135, 57.7 fields a second in place of 55.9; the Mall (stage 2) 29 in place of 49, 59.4 and 58.9. **Not timed**: stages 0 and 3 with it.
- **The Mall's fountain and the street's shops** (Angelo: 50 as soon as the camera has them). **Counted on a PC**, two Xiaoyus: the view of the fountain has 994 draws, the hotel's side 160 to 200; the shops' doors 824, away from them some 230; 5 to 7 screens of pixels in either. 227 of the fountain's draws are tested see-through ones of 0.22 screens together.
  - **On the console**, pictures with 700 draws or more: the picture's thread 17.4 to 18.0 ms, the GS's 14.4 to 15.0, the game's 13.8 to 16.3. The first is what is too slow. Of its 18 ms it is at work for some 11: **unknown** what it waits for. Next: find that, and draw the small parts in fewer goes.
  - **The second helper is the suspect (inferred)**: it has core 1 with the picture's thread and goes before it (95 against 96). In `run-2e18306f` it begins in the middle of that thread's work in 296 of 300 heavy pictures of the Mall and 1,054 of 1,071 of the street. The "at work" figure of `Counters` is no proof: a light second has 98 of 3,599 us. The thread's own time has no wait for the chip in it: `vglSwapBuffers` and the fence come after.
  - **To be measured** (fight test `1eece4bf`, not installed): new columns in `frames.txt`: `over` (the second helper at work in the picture's time), `before_draws`, `stall` and `stalls` (more than 0.2 ms between two draws without the helper), and each work's `_second` (needs the timing copy's `side.h`). Trials 23, the picture's thread before the second helper, and 24, no second helper. `build/fighttest/waits.py` reads them.
  - **Verified on the console** (`run-1eece4bf`, `2:3 4:3 2:23 4:23 2:24 4:24`, no crash): the second helper is what holds it up, 7.2 of 18.3 ms in the Mall's heavy pictures and 7.6 of 18.0 on the street; other stops 0.6 and 0.5. Trials 23 and 24 are both worse than what is played (late 100 and 346, 39 and 151; as played 33 and 108). Numbers and what is asked of the core: `CORE-REQUESTS.md` 25. On the console now: this fight test.
- **Release 1.0.1 is published** (Angelo, 2027-01-02: "let's make a quick release"): tag `v1.0.1` at `6c8f7c3`, `honmaru.vpk` of `build/game-101` (`3ba49665`) and `honmaru-data.exe`; both downloaded again and the same. **When it went out** the game had not yet been started on a Vita, two controllers not tried on a PS TV, and the program for Windows only in Wine; the notes say so for the last two. **Since then**: the program for Windows worked well on a real Windows (Angelo, the same day), and the release page no longer says it was tried in Wine only. The game 1.0.1 has started on his Vita: two minutes in the log, no errors, no crash report, "its own buttons only" as it should be there. What he says of the buttons is still to come.
- **Two controllers, for a PS TV** (Angelo, 2027-01-02; experimental, there is no PS TV here; for 1.0.1, with the Windows packer). The core had it all: `Game::frame` takes the second pad, and VS Battle opens when there is one. `vita/source/pad_ports.h` says whose a controller is: player one has port 1 (on a Vita its own buttons, port 0), player two the first from port 2 on. That 0 and 1 are the same controller on a PS TV and the second one is on 2 is **taken from SDL's and RetroArch's drivers, not seen**. L1, L2, R1 and R2 come apart from there, so the rear touch is not asked. A Vita as it is sold takes the old way (`sceCtrlIsMultiControllerSupported` is 0). The log names the controllers by port when they change.
  - **Verified (PC)**: `tools/pads_test`, 13 cases; `view --pad --pad2`: VS Battle can be chosen, two cursors, player two chooses the stage, both fight, and with the second pad gone in the middle (`--pad2-gone`) the fight goes on. **Not tried**: a PS TV, and this build on a Vita. The game `build/game-101` = `3ba49665` (version 01.01) is on the console since 2027-01-02 (Angelo's yes), read back the same, not started; he is to try the buttons. `programs.txt` there is still that of 2026-12-23: the `.vpk` has not been installed from nothing.
  - If player one's controller drops out, player two's stays player two's; what the console does with the ports then is unknown.
- **The data on Windows with one program** (Angelo, 2027-01-02: players find the extraction hard): `honmaru-data.exe`, 5.7 MB, one file with a window; `packer/windows`, `docs/PACK.md`. **Verified in Wine**: all from the disc, compared with `pack.sh`'s (there), and the window worked from outside: a file that is no image, a cut image, no file, the right disc, cancel, again to the end, a folder with accents and Japanese. **Not tried**: a real Windows, its file dialogs, dropping a file on it, a screen with larger text. Not signed, so Windows will warn of an unknown publisher (inferred). Not published yet.
- **Release 1.0.0 is published** (Angelo, 2027-01-01: "everything works, PUSH the release!!"): tag `v1.0.0` at `b9b0f94`, `honmaru.vpk` of `build/game-100` (program `7946fb9e`), the one he played. Downloaded again and compared: the same. His session's log: closed by itself, no errors, no crash report. Both repositories were still private then; he opens them himself. **`pack.sh` as a new user, verified on this PC**: a fresh clone of `v1.0.0`, no image there; the image was built from nothing and all the data made, 100 s in all, exit 0. The game's files are the same to the byte as before, 21 of 27 films too; the other 6 differ a little in size, as before. It ran under Podman (its store on DATA2_LINUX, Docker's disk being full), not Docker itself, with `--userns=keep-id` added and SELinux labels off. **Not done**: a clean install of the `.vpk`.
- **Core `0ae4522` on the console, and the fog** (`run-4a22bf06`, twelve fights in one start, 2027-01-01; no crash, closed by itself; the game `0c735364` is back, not started). The first eight start from the same random numbers as in `run-b19459a2`. Means in ms:

| Fight | fps | Too long on the screen | The same before | Game | Step | Draw | GS | Picture | Draws |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Street C, two Christies | 59.9 | 1 of 2,476 | 1 | 9.9 | 7.8 | 2.0 | 5.1 | 6.9 | 271 |
| Street C | 59.6 | 11 of 2,468 | 22 | 11.4 | 8.1 | 3.2 | 9.7 | 9.3 | 389 |
| Street A, glass | 59.9 | 0 of 2,478 | 1 | 10.3 | 7.4 | 2.9 | 8.5 | 5.4 | 312 |
| Mall B | 59.8 | 7 of 2,471 | 16 | 11.9 | 7.5 | 4.2 | 10.7 | 10.2 | 466 |
| Arena | 59.9 | 0 of 2,476 | 3 | 8.6 | 4.6 | 3.9 | 8.5 | 6.7 | 366 |
| Jungle | 59.8 | 2 of 2,476 | 1 | 9.3 | 4.7 | 4.5 | 7.7 | 5.1 | 403 |
| Beach | 59.9 | 1 of 2,479 | 2 | 10.3 | 7.3 | 2.9 | 7.1 | 6.8 | 254 |
| Airport | 59.7 | 6 of 2,471 | 0 | 10.8 | 7.7 | 2.9 | 8.6 | 7.6 | 377 |

  - **All eight**: 28 late, before 46. The heavy pictures (600 draws or more): the Mall's B 7 of 558 (16 of 557), the picture's thread 15.9 (16.4); the street's C 10 of 368 (20 of 366), 16.8 (17.4). The helpers' stage 2.8 and 3.7 (3.5 and 4.6), rigs 2.2 and 2.5 (2.6 and 2.6). One run each.
  - **Christie's chains**: waited for over 2 ms in 0 of 2,476 pictures (146), 0.8 at most (4.8). Her heavy view did not come up, 566 draws at most.
  - **The fog on one way: not proven.** With it and without, Kazuya 2 and 0 late, two Xiaoyus 1 and 3; the chip over 18.5 ms in 36 and 0, 90 and 78 pictures. But they are not the same fights: Kazuya's sides are swapped, and of the Xiaoyus' 2,700 pictures 53 have as many corners. None had anything like the two slow seconds of Angelo's round (the chip 10 to 11 ms behind); the most was one second with 5.4 without and 2.8 with it. It stays on: fewer passes, and the same picture.
  - **Not the same twice, still**: a fight that comes second in a list may have the sides swapped or go another way after its start.
- **Version 1.0.0 is being prepared** (Angelo, 2027-01-01): `VITA_VERSION` 01.00, `docs/RELEASES.md` has the notes, the README how to install. Nothing is published.
  - **The rear touch pad can be switched off** (Angelo's wish): DISPLAY, REAR TOUCH PAD; `Settings::back`, `pad_back`. The page's lines are in `vita/source/settings.h` now, and `tools/view.cpp` shows the same page. **Verified (PC)**: eleven lines fit, the line switches. **Not tried on the console.** The game `build/game-100` = `7946fb9e` is on the console since 2027-01-01 (Angelo's yes), read back the same, not started; he is to play it. Only `eboot.bin` was replaced: `programs.txt` there is still that of 2026-12-23 (270 bytes, the package's has 985), which a clean install of the `.vpk` mends.
  - **The data made anew from the disc in a clean clone** (`build/fresh/honmaru-vita`, commit `40513b5`): `tekken4.pak`, `backdrop.bin`, `title.bin`, `title2.bin`, `waves.bin` and 20 of 27 films the same to the byte as what is on the console; the other 7 differ a little in size (the encoder works with four threads), with the same pictures, sound and length by `ffprobe`. The PC's tools were copied there, so the making of the Docker image (`docker/host.Dockerfile`) was not tried.
- **Core `0ae4522` is in** (Angelo, 2027-01-01): cheaper stage and rigs on the helpers (`CORE-REQUESTS.md` 38), each fighter's chains in up to four parts (35). **Verified (PC)**: ten stages, seven pictures each, 70 of 70 the same to the byte; the twelve fights of `tools/fights-release.txt` begin as asked. Fight test `4a22bf06` (`build/timed/ready-0ae`), with the one way for the fog.
- **Towards release 1.0.0** (Angelo, 2027-01-01, after playing `0c735364`: "very good, almost locked 60"): the next core is merged first. The Tekken pictures on the home screen stay (Angelo); he makes both repositories public himself. Left to do: the version, the README, a clean install of the package, what he has not confirmed yet.
  - **His session's log**: 12 rounds, 82 of some 22,600 pictures late, no errors, no crash report. The foggy stage has 26 of them in 1,424: for two seconds 52 and 49 fields, the chip behind, 9 passes a picture where the good seconds have 5 to 7.
- **Two runs of fog on one way to the small picture** (`Look::one_trip`, on; `Recorder::one_trip`, `Draw::second`, `Draw::lays`). Fog behind a fighter, the fighter's hair, fog before it: each run left the target and came back. The second is drawn on the first one's way, into a picture of its own (`Screen::more_`), and laid over the hair after it. It does not know the depth the hair leaves. **Verified (PC)**: nine other stages 900 of 900 pictures the same to the byte; the foggy stage 347 of 376, the rest with 86 pixels at most that differ by more than 8 of 255; passes 6.74 to 6.27 in the mean and 7.13 to 6.55. Where pieces of the stage stand between the runs nothing changes.
  - **Not timed.** Ready, not installed: the fight test `39aac8a8` (`build/timed/ready-fog`) with `tools/fights-fog.txt`; trial 35 is without it.
- **Core `e223634` on the console** (`run-b19459a2`, eight fights in one start, 2027-01-01; no crash, closed by itself; the game `0c735364` is there now, not started). Means in ms:

| Fight | fps | Too long on the screen | Game | Step | Draw | GS | Picture | Draws |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Street C, two Christies | 59.9 | 1 of 2,476 | 9.7 | 7.1 | 2.5 | 5.4 | 6.0 | 271 |
| Street C | 59.4 | 22 of 2,457 | 11.9 | 8.2 | 3.6 | 10.0 | 9.9 | 390 |
| Street A, glass | 59.9 | 1 of 2,478 | 10.7 | 7.5 | 3.1 | 8.6 | 5.6 | 312 |
| Mall B | 59.5 | 16 of 2,463 | 12.3 | 7.4 | 4.8 | 10.0 | 9.8 | 466 |
| Arena | 59.9 | 3 of 2,472 | 9.1 | 4.8 | 4.2 | 8.3 | 6.8 | 366 |
| Jungle | 59.9 | 1 of 2,479 | 10.9 | 6.4 | 4.4 | 10.3 | 9.7 | 434 |
| Beach | 59.9 | 2 of 2,478 | 10.3 | 6.8 | 3.4 | 7.1 | 4.1 | 251 |
| Airport | 59.9 | 0 of 2,479 | 11.8 | 7.5 | 4.2 | 9.2 | 8.5 | 379 |

  - **Not the same fights as in `run-ea790162`**: the random numbers were not fixed there. Whole fights of the two are not to be compared; those from here on are.
  - **The falls are mended**: in the ten of the Jungle's fight the step is 8 to 10.4 at the splash, before 12 to 17; the game 17.6 at most, before 25. The drawing waits up to 1.1 for `nodes` and does up to 2.8 of it itself.
  - **Two Christies**: the wait for `pose` is gone (2.35 before, under 0.1 now), 0.27 for `chains` in the mean, 2.1 or more in one picture of twenty, 4.8 at most. This fight had no picture with 600 draws (566 at most), so the heavy view with her is **not timed**.
  - **What is late still is the heavy views, by the picture's thread**: with 600 draws or more 17.4 in the street's C (20 of 366 late) and 16.4 in the Mall's B (16 of 557), 7.4 and 6.7 of it the second helper. With fewer draws 17 of 19,867 are late, the openings with them.
  - **A change of the program is dear (a fit, so inferred)**: over all 18,072 pictures 3.6 us a draw and 9.4 more where the program changes; stage by stage a draw with another program comes to 12 to 23 us, one with the same to less in every stage. The heavy pictures have 444 changes in 678 draws. **Next**: fewer programs, or cheaper changes.
- **Core `e223634` is in** (Angelo, 2027-01-01): both fighters' chains after the poses (item 35), a splash's droplets made by the helpers (37). The list of works is the same. **Verified (PC)**: ten stages, seven pictures each, two Xiaoyus, both helpers on: 70 of 70 the same to the byte, as many draws. **Not timed.** Ready, not installed: the fight test `b19459a2` (`build/timed/ready-e22`), the game `build/game-e22` = `0c735364`.
  - **To be looked at in its times** (`tools/fights.txt`): two Christies in the street's C, `pose_wait` (2.9 in the heavy pictures), `chains` and who waits for it at the drawing's start; the Jungle's falls, `step`, `nodes_wait`, `sprites_wait`.
  - **What a change of the program costs the picture's thread**: unknown; `turns` in the times counts them now, for a fit of `picture` less `over` against `draws` and `turns`. In one picture of the Mall 714 draws had some 372 changes; the solid draws stand in short runs (353 in all, 47 the longest), so to sort those gains little.
  - **A fight of a list comes out the same each time now**: the random numbers start from one place at the launch and at the first picture (`Fights::same`). **Verified (PC)**, the same line twice in one start with another between: the Mall's B 551.4 and 551.7 draws in the mean, no picture of 450 more than 30 apart; two Christies 411.7 and 410.4, 8 of 450.
- **Twelve fights in one start on the console** (`run-ea790162`, core `1f2001f`, 2027-01-01; 45 s each, no crash, closed by itself; the game `2f80ac39` is back, not started). **Verified**: the list is taken, every fight came. Means in ms:

| Fight | fps | Too long on the screen | Game | Step | Draw | GS | Picture | Draws |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Street C, two Christies | 59.4 | 19 of 2,456 | 13.3 | 10.7 | 2.5 | 7.7 | 9.5 | 420 |
| Street C | 59.9 | 1 of 2,477 | 10.7 | 7.4 | 3.2 | 7.4 | 6.2 | 257 |
| Street A, glass | 59.8 | 5 of 2,473 | 12.4 | 9.0 | 3.3 | 10.0 | 9.3 | 384 |
| Mall B | 58.6 | 55 of 2,423 | 12.2 | 7.7 | 4.4 | 11.8 | 12.4 | 587 |
| Arena | 59.9 | 0 of 2,475 | 9.7 | 5.6 | 3.9 | 8.7 | 7.1 | 364 |
| Jungle | 59.8 | 3 of 2,476 | 11.0 | 6.8 | 4.2 | 9.6 | 8.8 | 407 |
| Beach | 59.9 | 1 of 2,479 | 12.2 | 8.8 | 3.2 | 7.4 | 4.7 | 260 |
| Airport | 59.8 | 6 of 2,473 | 11.9 | 8.6 | 3.2 | 9.6 | 8.6 | 430 |

  - **The stage on the first helper alone in heavy views (trials 33, 34): no gain, not taken.** Mall B, pictures of 650 to 750 draws, as played, 33, 34: the picture's thread 16.5, 11.0, 10.2; the game's 14.9, 17.3, 18.1, as it does 1.5 and 1.1 of the stage itself then; late 2.6, 4.7 and 9.0 %. Over 750 draws: 8.7, 9.4, 12.2 %. The two Christies had no picture of 600 draws in either trial, so nothing is known of them there.
  - **A fight is not the same one twice in a list**: Mall B had 587, 524 and 419 draws in the mean. Whole fights of one list are not to be compared, only pictures with as many draws. To do: the same random numbers at each launch.
  - The Jungle's falls are as in `CORE-REQUESTS.md` 37: the step 12 to 17 in place of 8 to 9 for three pictures, in all seven; one of the seven had a late picture.
- **One view of the street and one of the Mall are slow still** (Angelo, 2027-01-01): those with 600 to 900 draws. In `run-a27287d3` and `-chr`, pictures with 650 draws or more: the picture's thread 17.1 (Mall B) and 18.3 ms (street C, two Christies), of which the second helper on its core 6.9 and 8.0, the drawing itself 9.2 and 8.9, 12 to 13 us a draw. In 600 or more with the Christies the first helper works 9.3 ms, the second 7.1: chains 2.8, stage 2.6, rigs 1.3.
  - Swapping the two threads' order, doing without the second helper (`CORE-REQUESTS.md` 25) and the stage on the first one alone (above) are all no better.
- **The Jungle's drops at a hard fall** (Angelo, 2027-01-01): the making of the droplets, 110 to 230 in a picture, puts the game's step from 8 to 12 to 17 ms for three pictures; the droplets themselves cost some 1 ms. `CORE-REQUESTS.md` 37; `tools/splashes.py` finds them in a test's times.
- **The first list on the console was not played** (`run-b1edcb87`, `run-0cdd27de`, 2027-01-01): the console took `fights.txt` only when no fight was set up, and a test build always sets up its own. Each played that one, the Jungle with two Xiaoyus, and closed by itself, no crash. Not by the game's settings either: trial 0, the default then, draws the effects at full size, so its chip times (22.6 ms at the wall of water, 72 late) **say nothing about the game**. On a PC that picture has the same 413 draws, 10 of them small, before and after core `1f2001f`. Mended: the list is taken, trial 3 is the default, and `tools/fights.sh` stops after 25 s when the log does not name the list. **Verified on the console** with `run-ea790162`, above.
- **The fight test plays a list in one start now** (Angelo's wish, 2027-01-01): `tools/fights.sh <test build> <results> [list] [game to put back]` puts the build there once, starts it once and fetches `fights/<name>.txt` of each fight; `tools/fights.txt` has the eight (street C with two Christies and with two Xiaoyus, street A with its glass, Mall B, arena, jungle, beach, airport), 45 s of each; `python3 -I tools/fights.py <results> [others]` makes the table. While it plays, the script only asks for a folder's list, no logs.
  The same list on a PC: `FIGHTS="$(cat tools/fights.txt)" FIGHTS_EACH=420 view ...`. **Verified there**: eight fights in one start, the fighters, the stage and the place as asked in any order, the heap 358 MB at the end and 375 at most. **Not tried on the console**: build `b1edcb87` (`build/timed/ready`). `tools/fight_test.sh` and its trials are as before.
- **Core `1f2001f` on the console** (`run-a27287d3`, `-chr`; 2027-01-01, no crash, each closed by itself; the game `2f80ac39` is there now, not started). Milliseconds, means:

| Fight | fps | Too long on the screen | Game | Step | Draw | GS | Picture | Draws |
| --- | --- | --- | --- | --- | --- | --- | --- | --- |
| Street C, two Christies | 59.3 | 17 of 2,073 | 14.9 | 12.6 | 2.2 | 8.8 | 13.3 | 476 |
| Street C, two Xiaoyus | 59.7 | 2 of 2,091 | 12.2 | 9.1 | 3.0 | 9.7 | 10.1 | 369 |
| Mall B, two Xiaoyus | 59.4 | 15 of 2,083 | 11.4 | 8.0 | 3.2 | 8.1 | 6.7 | 341 |

  - **Christie**: her step is 3.5 ms longer still. The game waits 2.3 ms a picture for the helper's poses (0.35 with two Xiaoyus) and does 0.9 of them itself; `chains` is 2.7 ms on the helper. 12% of the pictures are over 16.7 ms in the game's thread.
  - **A hit** (means of 24 pictures after it and 18 before): game +0.2 ms with Christie, +0.4 with Xiaoyu; draw +0.3 and +0.4; GS +0.6 and +0.7.
  - **Mall B**: 15 too long, 8 in `f77ed06b`: not better. They are where some 700 to 900 draws are in the picture, the picture's thread at 16 to 19 ms.
- **Core `1f2001f` merged** (Angelo passed "ready to merge" on, 2027-01-01): cheaper chains (the first fighter's beside the game), a broken booth, a hit's ribbon without the simulated memory, long rows laid bit by bit, the fountain. Here: `kSideNames` has `chains` and `broken`, and `k.cut` comes from `gs::Texture::cut_out` with a kind for each texel.
  - **Verified on a PC** against `d5c41ae`, 70 pictures of ten stages (Christie with Xiaoyu or Kazuya): at most 17 pixels off by more than 24 of 255 but in the Mall, where the fountain's black holes are gone: 1,250 to 1,693 pixels off the exact drawing there, 4,054 to 5,794 before.
  - **Counted** (practice, 30 fields, millions of instructions): a hit's GS thread 77.7 to 56.4 (Xiaoyu), 62.5 to 46.9 (Christie), `copy_image` none; Christie's `chains` 83.5 to 76.4 on one thread, so the helper has to bring the rest. **Not timed on the console.**
  - **Builds**: fight test `a27287d3` (`build/timed/ready-a27`), game `2f80ac39` (`build/game-1f2`).
- **The log named the wrong stage in practice**: it read the ladder's (`0x36C578`), now the stage in play (`0x357D5C`). So Angelo's long fight of files 33 and 32 "in stage 5" (`play-ecc3`) was most likely in Shinjuku (**inferred**: 730 draws; the beach has some 300 in practice on a PC): the game's thread 16.8 ms when nothing happens, 18 to 20 in the slow seconds, 46 to 55 fields a second.
- **Slow when somebody is hit, in practice** (Angelo, 2026-12-31): on a PC a hit makes the GS's thread some 60% busier, by the sparks' images in the simulated memory (`CORE-REQUESTS.md` 36). **Not timed on the console in practice**: next, a trial of the fight test that plays practice and hits. `tools/script.h` can start it: `--kind 7 --stage 4 --place 2`, the pad as in `build/count/prc.sh` (two choices, START closes the page of help, then walk and hit).
- **Street C is heavy where the booths, the shops and the people are together**: 714 draws against 267 elsewhere, 558 of them the stage's, 63 the people's (PC; `CORE-REQUESTS.md` 33). In the console's automatic fight there 505 draws on average at most and one picture too long, so what Angelo sees in play is **not measured yet**.
- **Christie makes the game slower** (Angelo, 2026-12-31): the core's `chains`, some 90 swinging joints against 16 to 22 of others, four to six times the work; on the console the game's routines took 13.7 ms with her and 10.3 without. `CORE-REQUESTS.md` 35. Nothing of it is the drawing's.
- **Towards a first release** (Angelo wants one, 2026-12-31; nothing published, both repositories are private): game `ecc9f7f7` put on the console, not started, read back the same. `tools/console.sh upload` replaces `eboot.bin` only: the console's own `programs.txt` is one of 53 lines still, and its `programs/list.txt` (156) makes up for it. The package's list lacked 33 of those, each a stop of about a third of a second for a new player: added, 156 now. **Unknown**: a clean install of the `.vpk` with an empty `programs/`.
  Open, Angelo's to decide: making both repositories public (with their history and the commits' address), and the home screen's pictures, which are Tekken's own artwork.
- **The booths' glass on the console** (run `4460d25c`, `4:32,0,100 4:32,1,100`, 2026-12-31, no crash): 59.3 and 59.5 fields a second, 17 and 10 pictures longer than one refresh on the screen (3 and 2 when it broke out of sight). The game's thread goes from 13 to 17 ms before a break to 17 to 18 after it, mostly by its `draw`, 1.5 to 2.0 ms more: the core's, `CORE-REQUESTS.md` 33. The picture's thread has room (7 to 9 ms). Trial 32 is the test for it.
  Game with the fixes of the stairs' light, the glass's sparkles and the panel's number: `ecc9f7f7` (`build/game-3d4`).
- **The Mall and the street in A, B and C on the console** (run `f77ed06b`, 2026-12-31, core `d5c41ae`, two Xiaoyus, six fights, no crash; after the first one no " closed" was read in the log and the script sent a stop). Fields a second: Mall 59.6, 59.6, 59.8; street 59.7, 59.7, 59.7.
  - **Count by `stayed`, not by `at_ms`**: a picture given 21 ms after the one before is mostly still in time, as there are some in hand. The late ones told of before by `at_ms` (25 in stage 15 of `run-d68ab73b`) are far fewer: stayed longer than one refresh, without a fight's first 160 pictures and last 60: Mall 6, 8, 1; street 3, 2, 1, of some 2,300 each; stage 15 of `d68ab73b` 4 of 2,615, of `94e66395` 323 of 2,234.
  - **What is left**: the Mall's B with 709 to 901 draws (all three threads at 14 to 19 ms); and in five of the six the picture near number 750, where the game, the GS and the picture's thread have 26 to 36 ms at once. Cause **unknown** (`CORE-REQUESTS.md` 27).
  - **These say nothing of the glass**: it broke at set times, nearest to the fighter, mostly where the camera did not look (Angelo saw it). Now a thing breaks only once it is in the picture (`Setup::seen`): on a PC three booths in the street's A (629, 729, 829), one in B, none in C. The log tells each.
- **The number on a panel in Tekken Force's stage 12 flickered** (Angelo, 2026-12-31): ours, fixed (`Look::stacks`; verified on a PC, not on the console, and not in `f77ed06b`). It is three models on the very same place, and layers were kept a quarter of a step apart only within one model. A small layer (24 corners or fewer) whose first corner comes out where that of one of the last eight small ones did goes over it now.
  With the console's rounding put in, 546 pixels of picture 3580 changed, 126 now, none of them the number's. Without it 2 of 78 pictures differ, by 145 pixels at most; of 70 pictures of the ten stages 8 differ, by 44 pixels and 32 of 255 at most: nearer to the exact drawing in stages 2 and 6, a little farther in 4 (75 pixels in four pictures).
- **The Mall and the street, A, B and C** (Angelo, 2026-12-31: still slow in them, worse when the phone booths' glass breaks; the light on Mall C's stairs flickers).
  - **The tests had one of the three by chance**: the word `0x3577E0`, which the game draws but in the versus game. Now `--place 0` to `2` (`tools/script.h`), and `--breaks 600/100` breaks what is nearest every 100 frames from 600 on. **Counted (PC, two Xiaoyus, 245 pictures each)**, draws in the middle picture and the most: Mall A 412 and 609, B 206 and 890, C 294 and 678; street A 453 and 733, B 331 and 781, C 284 and 793.
  - **The flicker: ours, fixed** (`Look::beds`; verified on a PC, not on the console). The floor's reflection, cut by the processor, goes four steps nearer (`Look::leads`) and left its depth there too, so the light that lies on it next was behind it. It leaves its own depth now, one and a half steps farther. With the console's rounding put in, the light no longer goes; against the exact drawing 18,841 to 1,812 pixels off by more than 24 in picture 1900 of Mall C.
  - **A booth's glass**: 455 to 592 draws in the street's A. Some 34 are sparkles, one draw each for their strengths of 1.70 to 1.75: one draw now (strength 2, darker corners), by at most 1 of 255 other in 204 pictures of four stages. Some 70 are the pieces of the booth, 3 to 36 corners each: `CORE-REQUESTS.md` 33.
  - **Black holes in the Mall's fountain** (A): in the exact drawing too, so the core's: `CORE-REQUESTS.md` 34.
  - **The fight test's trial 32**: `4:32,0,100` is the street's A with the breaking every 100 frames, `2:32,2` the Mall's C. Built, `f77ed06b` (`build/timed/ready`, core `d5c41ae`), not run yet.
- **Core `d5c41ae` merged** (Angelo, 2026-12-31: the full suite has passed). The same core as the one tried and timed below. Checked after the merge on a PC: Tekken Force played through, no triangles by the strip in any of the four stages. Game built, `402b24fe` (`build/game-d5c`), not on the console yet.
- **Timed on the console: the fix of item 32, core `d5c41ae`**, before its merge (`run-d68ab73b`, trial 31, the core with the side counters, no crash; Angelo said yes to the run). **Tekken Force played through from 12 to 15: 59.7, 59.8, 59.8 and 59.8 fields a second** (`b8fa049` in `run-94e66395`: 59.7, 59.8, 59.8 and 51.3). Stage 15: nothing by the strip (3,346 at most before), the worst second 57.4 (22.7), the GS's thread at most 10.0 ms in a second's mean (43.9), 25 late pictures of 2,614 (380 of 2,234), late being over 20 ms after the one before. The other stages 3 to 7 late, as before. On a PC: none by the strip in the run through, at most 312 pixels off by more than 16 in 16 pictures of stage 15, 52 pictures of stages 12 and 15 begun in them the same. The console has the game `772c46fe` again, with the old core.
- **A fight test that plays Tekken Force through** (Angelo, 2026-12-31): trial 31, `tools/fight_test.sh <build> <out> "12:31"`: the stages 12 to 15 one after the other by itself (`Setup::through`, `tools/script.h`, the same as `view`'s `THROUGH=200 THROUGH_MOST=800`), some twenty seconds of each, 40 s of the last; `frames.txt` keeps the last 8,192 pictures. Verified on a PC: the fortress's enemies go the slow way in it, up to 3,316 triangles by the strip. **Run on the console** (`run-94e66395`, core `b8fa049`, 162 s, no crash; seen by Angelo too): the slowdown is there. Stages 12, 13 and 14 59.7, 59.8 and 59.8 fields a second, no second under 57, nothing by the strip. Stage 15: 14 of its 44 seconds have triangles by the strip, 3,346 at most, 33.7 fields a second in them and 22.7 in the worst, the GS's thread 43.9 ms; 59.5 in the other thirty. The heap 122 to 129 MB at most in each. This is the test for the core's fix.
- **The fortress is still slow when Tekken Force is played through** (Angelo, 2026-12-31, `772c46fe`; 22 fps while enemies are there). **The timed tests below did not show it, as they begin in stage 15.** Not the draws, nor the memory (125 MB of 240): the core takes the enemies' mesh for that of an earlier stage, whose textures lay elsewhere, and draws them by the PS2's programs, 40 ms a picture. Reproduced on a PC, the cause verified, a fix tried in a copy: `CORE-REQUESTS.md` 32. It waits for the core. `tools/view.cpp` has `THROUGH`, `THROUGH_FROM` and `THROUGH_MOST` to play the four stages in a row, and `--heap` tells the triangles by the strip.
- **Timed: core `b8fa049`** (`run-ce311c65`, 2026-12-31, eight fights, one run each, no crash). **Verified**, late pictures in a fight, `6454e36` before: Tekken Force 12 none (176), 13 none (30), 14 none (52), 15 none (97); the Mall (2) 6 (4), the street (4) 1 (4), the arena (9) 1 (1), the airport (0) 1 (1).
  - On the console now: the game `772c46fe`, not started by the agent.
  - The fortress, the 300 heaviest pictures: the picture's thread 8.0 ms (18.3 in the 621 of 700 draws or more before); the most draws in a picture 540 (1,744). A draw takes this thread 14 to 16 us, in pictures of 300 as in those of 1,700.
- **Does Tekken Force run out of memory after four stages?** (Angelo's question, 2026-12-31.) **Not found so, and not seen on the console**: the tests there start afresh in one stage. The log of Angelo's session (`play-5eb48475`) has only its last 150 s: the heap 97 MB at first, 132 after a match, 151 in Tekken Force, of 240. The slow fortress of `6454e36` came in a fresh start too, with 128 MB.
  - On a PC (`view`, `THROUGH=300 --walks 1`, which ends a stage's boss): the fortress alone 268 MB, after stage 14 289, steady for the 2,400 fields after it; the last of stage 14 264. By who holds it (`build/count/who`): textures, models and materials kept, no one thing that grows. A PC's sizes are not the console's. **Unknown**: a step of some 26 MB in a run that stood still in stage 13 for 12,000 fields; all four stages in one go, as the test's player does not get through 13.
- **A game that starts in a Tekken Force stage, to be played** (Angelo, 2026-12-31): `-DHONMARU_STRAIGHT=9,15` (kind, stage), in `build/fort`. The title and the menus are left out; the character select comes, then the stage, and the pad is the player's. Verified on a PC by the same way (`view --kind 9 --stage 15 --at 90`, no `--walks`): Kazuya chosen, the fortress, its first enemies; not on the console.
- **Core `b8fa049` merged** (2026-12-31, Angelo's word: the full suite passed, 1,593 of 1,595, the two known failures): item 31. Its code is that of `50c85f9`, looked at below; only notes differ. The address sanitizer on a PC, all of it clean: the ten stages, 900 frames each, and Tekken Force 12 to 15 with the player walking, 1,000 each. Fight test `ce311c65`, game `772c46fe`; **neither was on the console yet**, so no times.
- **Core `50c85f9` (item 31) looked at, not merged** (2026-12-31): it waits for Angelo's word that the core's full suite has passed. Built with this renderer beside the tree (`build/corefix`), on a PC; nothing on the console.
  - **Draws, verified**: Tekken Force, 600 to 1,700 of a walk, the mean and the most: stage 12 610 to 234 (1,180 to 719), 13 661 to 309 (1,571 to 594), 14 485 to 230 (1,054 to 490), 15 348 to 244 (683 to 470). The core agent's counts are of other moments.
  - **Pictures, verified**: 224 of Tekken Force, at most 249 pixels off by more than 16 of 255. 461 of the ten stages, two Xiaoyus in skirts: at most 366, along seams of the floor; stages 3, 5, 6 and 8 the same to the pixel.
  - **A row's parts with a shade**: nothing to change here, by reading: each row has a number of its own, by which `Recorder::mesh` tells the lights apart, and `MeshPlace::lit` is copied at once.
  - **The arena's light** (stage 9, the usual two fighters, pictures 640 to 664 of every eighth): all of it is drawn small now, 4.74 pictures of pixels in place of 6.01 at 648; some 3,200 to 3,500 pixels off by more than 16, a soft edge of a pixel or two beside the posts and the fighter. Acceptable, as the fog's and the drops' that Angelo agreed to.
- **Timed: core `6454e36`** (`run-3177f2e1`, 2026-12-31, 14 runs, no crash; one run each). **Verified**, late pictures in a fight, `c5593a7` before: the Mall (2) 4 (14), the street (4) 4 (26), stages 3 and 6 none, the airport (0) 1, the arena (9) 1.
  - **The same moments, 700 draws or more, ms** (before, now): stage 4 the game 17.1, 14.8 (step 11.0, 10.2; drawing 6.0, 4.4), `cloth_wait` 1.02, 0.14, the GS's 15.5, 15.0, the picture's 14.5, 16.3 (the second helper at work in it 4.7, 6.4). Stage 2: 17.2, 15.7; 15.2, 14.3; 13.8, 14.9; `cloth_wait` 0.66, 0.10.
  - **The two long steps**: stage 4 31 and 32 to 22 and 23 ms, 2 28 and 31 to 21 and 23; 21 to 22 in the airport, under 18 in 9. The one late picture of the airport and of the arena is that of the second; there the GS's thread has 27 to 36 ms and the picture's 29 to 34 too: **ours, next to look at**.
  - **The VS screen**: 5.9 s in stage 2 (11.1), 6.0 in 4 (9.2), 4.8 in 3 (10.6).
  - **The cloth after all else** (trial 30): late the same, 4 and 4; the picture's thread in stage 4 15.9 in place of 16.4, the game's 15.4 in place of 14.7. The new order stays.
  - **Tekken Force**: late 176 in stage 12, 30 in 13, 52 in 14, 97 in 15, in fights of 885 to 2,358 pictures. It is the number of draws and the picture's thread, not the pixels: at the pixels' peak in 15 (8.5, picture 680) nothing is late. In 15 by draws: under 1,000, 7 of 2,310 pictures late; 1,000 to 1,250, 41 of 182, the thread at 20.3 ms; 1,500 to 1,750, 26 of 37, at 28.0. Nearly all of the draws are the enemies' (`CORE-REQUESTS.md` 31).
  - **The sparks small or not** (trials 28 and 29): in pictures 580 to 800 of stage 15 none is late either way; the picture's thread 5.9 ms as played, 5.6 never small, 6.0 always; the chip 16.7 in all, which is its wait. Left as it is. After picture 1488 the runs go different ways, so their whole fights are not to be compared.
  - On the console now: the game `46bc8013`, read back the same, not started by the agent.
- **Core `6454e36` merged** (Angelo passed its message on, 2026-12-31): items 27, 28, 29 and 30. `Console::cloth_first` answers yes. **Verified on a PC**: 461 pictures of ten stages the same as with `c5593a7` to the pixel; the memory checker clean on all ten and on 15; Yoshimitsu's blade is gone from the other's intro (item 30). **Its full suite** passed on `ebb9c27`; item 30's fix came after it and had shorter checks only (its HANDOFF).
  - **The sparks in the fortress** (stage 15, pictures 580 to 800, the core agent's find): drawn small in 67 of 221, and the way changes 12 times (`Look::worth`, 1.6 pictures of soft pieces). Never small 6.65 pictures' worth of pixels on average, as played 6.24, small from 0.3 on 5.89.
  - **New trials**: 28, soft pieces never small; 29, small from 0.3 on; 30, the cloth after all else.
  - **Ready, not installed**: the fight test `3177f2e1` and the game `build/game-645` = `46bc8013`, in place of `84068977` and `5c6b29bb`. Planned: `15:3 15:28 15:29 14:3 13:3 12:3 2:3 4:3 3:3 2:30 4:30 0:3 9:3 6:3`. To report: stage 15's pictures 600 to 800 one by one (game, GS's, picture's thread, chip), the steps at 149 and 298, the VS screen, `cloth_wait`, the picture's thread with the new order.
- **Angelo played `5eb48475`** (2026-12-31; "almost always locked 60 fps"; no crash report). `build/console/play-5eb48475` has the last start only, two normal fights: each start wrote over the log. From now on the one before is kept as `honmaru.old.log` (`tools/console.sh oldlog`). Three faults:
  - **Things drawn over the enemies' life in Tekken Force: ours, fixed** (verified on a PC, not seen on the console). `Recorder::straight` draws what goes over a fight's picture into the picture itself, where the scene's depth is; the game's copy has an empty one, and these bars are the only thing there that tests it. When something does, the copy's draw now stays as one that wipes the depth. Against the build before: 71 pictures of each of the four stages differ in the bars' boxes alone; four normal stages not at all. The memory checker is clean on 12, 14 and 15.
  - **Yoshimitsu's sword stays in the other fighter's intro**: the core's, `CORE-REQUESTS.md` 30.
  - **The Mishima fortress (stage 15) is slow when enemies come: not settled.** **Counted on a PC** (`--kind 9 --stage 15 --walks 1`): 8.5 pictures' worth of pixels at frame 680, as the first ones break through the doors; the other three stages have 3.5 to 4.7 at most. Its textures are 32 MB. **Unknown** which thread is late, or whether it is the chip: to be timed.
  - **Ready, not installed**: the fight test `84068977` and the game `build/game-bars` = `5c6b29bb`. Planned: `15:3 14:3 13:3 12:3 0:3 9:3 6:3`.
  - The ten second rule for beaten enemies holds on a PC in all four stages (`CORE-REQUESTS.md` 22).
- **Timed: core `c5593a7` with the crash fixed** (`run-e212bca0`, 2026-12-31, 12 fights, no crash; two Xiaoyus; one run each; the fights are the same picture for picture, `build/fighttest/moments.py`). **Verified**: late pictures in a fight: stages 1, 3 and 5 none, 8 one, the Mall (2) 14 (33 with `bab35f6`), the street (4) 26 (108); 60.0, 60.0, 60.0, 59.9, 59.5 and 59.2 fields a second.
  - **The street's same 1,108 moments** (`bab35f6`, now, ms): the picture's thread 18.0, 13.0; the game's 15.7, 16.7; the step 10.9, 11.4; the drawing 4.7, 5.2; the GS's 14.9, 14.6; draws 847, 657. The Mall's 305: 18.3, 13.8; 15.5, 17.1; 10.6, 10.7; 4.8, 6.2; 14.9, 15.0; draws 916, 732.
  - **What is left**: in 34 of those 40 late pictures the GS's thread (the renderer's `Recorder`, ours) is over 16.7 ms: **next**. And the step of 24 to 36 ms at the 149th and the 298th picture of every fight, the core's (`CORE-REQUESTS.md` 27).
  - **The VS screen**: 11.1 s in stage 2, 9.2 in 4, 10.6 in 3, 5.3 in 1, 3.6 in 5 and 8; it was 4.0 and 3.7 in 2 and 4. It is not the packing (stage 3 without it 11.5); without the rows made there (trial 27) stage 4 has 5.9 and stage 1 4.5. The longest picture 5 to 7 fields.
  - **Trials**, late: the second helper takes the cloth too (25): 17 in stage 2, 57 in 4. Without the rows (27): 40 in 4. Without packed textures (26): 1 in 3 and 0 in 5, so no gain seen from them there. Stage 4's memory: heap at most 119,721 KB, 120,397 before; textures 19,175 KB, 18,265 before.
  - On the console now (2026-12-31): the game `5eb48475`, read back the same, not started by the agent. To ask Angelo when it was played: do beaten enemies leave Tekken Force after 10 s, is YOU ARE THE CHAMPION! right (`CORE-REQUESTS.md` 22, 23).
- **The crash of the fight test `53cef1fb`** (2026-12-31, stage 4, on the VS screen, 12 s after the start; `run-53cef1fb`; stage 2 before it ran to its end). **Verified** from the crash report: the picture's thread, in vitaGL's `gpu_alloc_compressed_texture`, in `vgl_realloc`, for a packed texture of 64 by 64 with its smaller levels; the registers hold blocks of a texture (`aaaaaaaa`) where the heap's addresses belong. **Cause (inferred from vitaGL's code)**: each further level makes the texture's place grow, so it may move and the old place is freed, while the chip still copies the level before into it (`sceGxmTransferCopy` comes back at once). In every build since core `511ee9b` (`775d854d`, `de809191`, the games `6de71411` and `e66f62f4`: do not use them).
  - **Fixed** (12 fights on the console, `run-e212bca0`): `Screen::packed` takes the room once, as for a texture of 256 colours, and the processor puts the blocks in the chip's order (`in_chips_order`). `texels_test`: 81 sizes, none differs, nothing past the end. **Ready, not installed**: the fight test `e212bca0`, the game `build/game-pk` = `5eb48475`. The runs planned stay the same.
  - **Stage 2 with `c5593a7`** (one run, against `run-1eece4bf`, core `bab35f6`; 700 draws or more, 281 pictures and 305): the picture's thread 14.0 ms in place of 18.3, over 16.7 ms in 42 in place of 285; the second helper's part of it 4.0 in place of 7.2. But the game's thread 18.4 in place of 15.5, and late in the whole fight 31 in place of 33. The step 11.6, the drawing 6.6; `cloth_wait` 0.57. **Unknown** why the game's thread takes longer: trial 25 is to show whether it is the cloth's helper.
  - **The VS screen takes 10.5 s in place of 4.0** (626 pictures, 3 late, the longest 7 fields as before): the helper's `prepare` 8.6 s in place of 2.0. **Inferred**: the packing of textures; trials 26 and 27 are to show it.
- **Core `c5593a7` merged** (Angelo passed its message on, 2026-12-31; its full suite passed). The step and the stage's objects are cheaper in the heavy views, the last part of item 24; nothing to change here. **Verified on a PC**: 461 pictures of ten stages the same as with `16f839e` to the pixel, the draws too; the memory checker is clean on all ten.
  - **Not timed**: all of it. **Ready, not installed**: the fight test `53cef1fb` (`HONMARU_PAD=OFF` this time) and the game `build/game-c55` = `e66f62f4`. Planned: `2:3 4:3 8:3 3:3 1:3 5:3 2:25 4:25 3:26 5:26 1:27 4:27`. To report to the core: the step, the drawing, the picture's thread and the second helper's stage work in 2 and 4 (700 draws or more, or the same moments of `run-1eece4bf`), single long steps in 8 (its crowd prepares poses in the round), then what `16f839e` asked for: the VS screen, stage 4's memory. These two replace `de809191` and `6de71411`.
  - **The start of `de809191` that wrote nothing**: the program's first act is its log (`main.cpp`), so it did not get that far (inferred); its layout is like that of builds that ran. Still unknown why.
- **Core `16f839e` merged** (Angelo passed its message on, 2026-12-30; its full suite passed, items 24, 25 and 26). `Look::rows` answers `Painter::rows()`; trial 27: without the rows made on the VS screen. **Verified on a PC**: draws on average, `bab35f6`, `511ee9b`, `16f839e`: stage 4 528, 484, 370 (most 995, 876, 770); 2 558, 490, 462; 3 525, 465, 444; 0 390, 384, 356; 9 557, 547, 531. The memory checker is clean on 0 to 5 and 9. Item 26's two pictures are right. Textures in stage 4 at most 32.2, 27.4 and 30.3 MB, in stage 2 32.5, 27.1, 28.0.
  - **Unknown**: the console: the times, the VS screen's length and longest picture, the memory left. **Ready, not installed**: the fight test `de809191`, the game `build/game-16f` = `6de71411` (built with `HONMARU_PAD=ON`, or the linker's tables have no room). **Tried on 2026-12-31**: installed (read back, the same), told to start, and it wrote no log and left no crash report; not known why, the console's Wi-Fi was weak and what its screen showed was not seen. No fight ran; the game is not installed. Planned: `2:3 4:3 3:3 1:3 5:3 2:25 4:25 3:26 5:26 1:27 4:27`; `run-1eece4bf` has 2:3 and 4:3 with `bab35f6`.
- **Core `511ee9b` merged** (Angelo passed its message on, 2026-12-30). The second helper leaves the cloth alone (`Console::second_takes`; trial 25: takes all), `beaten_most = 600`, and the renderer takes packed textures (`Look::packs`, BC3 with their smaller levels; trial 26: without). **Verified on a PC** (ten stages, `build/count/mg.sh`; the memory checker on 0, 2, 3, 4, 5, 9 clean): draws on average in stage 2 558 to 490, 3 525 to 465, 4 528 to 484, 0 390 to 384. The letters GAME OVER are fainter (item 23); elsewhere at most 127 pixels over 16 off, but for the row that grows (`CORE-REQUESTS.md` 26). Packed: at most 224 pixels of a picture.
  - **Unknown**: all of it on the console. The fight test `775d854d` was not installed; the newer one has its trials. The core's change for item 25 has had its shorter checks only, not the full suite. Joining parts further (item 24) is still the core's.
- **Angelo played it** (2026-12-30, 12 minutes, an arcade run to its end and Tekken Force's first stage; `build/console/play-052e3c4e`, no crash report): **the dark patches are gone**. The fights have 59.5 fields a second on average, the slowest second 40; Tekken Force 58.1 and 41.3. Three faults:
  - beaten enemies that stay in Tekken Force, and the champion's screen too bright: both are the core's, `CORE-REQUESTS.md` 22 and 23.
  - "The windy stuff on the floor" of the airport moves with the camera: **not settled**. On a PC the one layer there that does is the road's sheen (texture 460), a mirror's picture placed by the eye (`stage_vertex_pipeline.md`, texgen 1, verified), so it is meant to; since the change of today all of it is seen. The only parts whose texture moves by itself (475) are lights far off, 33 pixels at most. To ask: a screenshot.
  - **Ruled out**: the depth of one layer over another with its sum in another order (10,800 pictures of stages 0, 9, 2: none differ).
- **The shadow masks' edge** (found on the way): at half the size the limits 1 to 254 were rounded outwards, so that the outermost points, which the ground beyond reads, were not kept empty. Now inwards (`Screen::draw`). **Verified (PC)**: 1 of 472 pictures differs, by 12 pixels; no patch in 10,200 pictures either way, so this is not known to have been seen by anybody. ASan clean in 0, 2, 3 and 9.
- **The VS screen's stops** (Angelo wants it smooth, if longer): the core's own preparation of the stage, at least eight models a picture however long they take: CORE-REQUESTS 21.
- **Core `bdac5bc` is in** (2026-12-30, Angelo passed the message on): more of a stage's parts joined, turned models too. **Verified (PC)**, against `0ce75b0`: pictures that differ, and the most pixels of 522,240 in one (by more than 16 of 255): stage 9 80 of 80, 749 (17); 3 29 of 95, 55 (9); 0 57 of 103, 14 (5); 6 1 of 131, 17 (0); 5 none of 63; 2 1 of 39, 4 (1); 7 10 of 39, 18 (7); Tekken Force's 12 31 of 38, 42 (18). All of a picture's draws, on average and at most: stage 0 522 to 477, 814 to 704; 9 468 to 443, 766 to 732; 3 471 to 460, 842 to 786; 7 364 to 347, 688 to 654; 2 496 and 1,161 at most, as before. ASan clean in 0, 2, 3 and 9. Both builds compile.
- **Tekken Force's white and torn models** (Angelo, playing `01a55764` on 2026-12-30: white textures for some 5 s, coloured polygons for some 3, then well again; `build/console/play-01a55764`). **Verified**: vitaGL's ring for the programs' own numbers had 2 MB and does not look whether the chip is done; a picture of a fight takes 244 KB of it at most (stages 0, 3, 9), one of Tekken Force up to 3,064 KB (PC, `view --kind 9 --walks 1`, `Screen::Stats::numbers`; stages 12, 13, 14, 15: 3,064, 2,394, 2,856, 856). The console's log has 1,177 to 1,573 draws a picture from 844 to 852 s, twice what is there otherwise, no texture made, none lost. **Inferred**: that this is what Angelo saw. **Unknown**: whether it is gone.
  - The ring has 12 MB now (`vita/build.sh`; the library is made anew) and vitaGL's own memory 10 MB more; the log's line for each second has the most a picture took.
  - **Next there**: a draw of a jointed model gives all of its 2.2 KB again for each change of any one number, so 3 MB a picture written to slow memory, at 43 fps and 20 to 23 ms of the picture's thread. The bones on their own (a uniform buffer) would be given once.
- **Angelo's session with `01a55764`** (15 minutes, no crash): ten fights at 58.1 to 59.7 fps, their beginnings with the loads included; Tekken Force 56.8, 43 where it is full. Two stops: 248 ms for a program made in a fight (298 s), 99 ms of unknown cause (891 s).
- **Core `0ce75b0` is in** (2026-12-30, Angelo passed the message on; CORE-REQUESTS 20): `before_draw` comes before all of the drawing, as in trial 12. **Verified (PC)**: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte, ASan clean in 3, 9, 6 and 5, the select and the VS screen in 16:9 and 4:3 the same as with `df57eef`. Both builds compile. `waits_` stays off in the game until the test below.
- **Core `df57eef` is in** (2026-12-30, Angelo: in place of `c16622d`): one commit more, the fighters' cards of the select and the VS screen in a wide picture; no fight code, so `run-b3c854bc` below holds for it. **Verified (PC)**: 472 pictures of stages 9, 3, 6, 5 and 0 the same to the byte, ASan clean in 3, 9, 6 and 5, both screens looked at in 16:9. Both builds compile.
- **A game build for Angelo to play** (asked for on 2026-12-30): `build/game-df5` = `01a55764`, the normal game, as trial 3 but without the wait in `before_draw`. **On the console** since 2026-12-30 (read back the same), not started from here.
- **Run: `b3c854bc`** (2026-12-30, ten fights, two Xiaoyus, no crash; `build/console/run-b3c854bc`). **Verified**, averages of the fighting, one fight each, so differences of a few late pictures say little (stage 3 without the wait had 34, 36 and 40 in three runs):

  | Stage, trial | fps | late | held | draw | GS's thread | waited for the helpers |
  |---|---|---|---|---|---|---|
  | 3:16, the merge alone | 58.6 | 40 | 0 | 5.88 | 10.59 | 0.85 |
  | 3:17, `flats` | 59.1 | 27 | 0 | 5.64 | 9.90 | 0.78 |
  | 3:3, and the wait | 58.4 | 48 | 0.85 | 5.32 | 9.95 | 0.77 |
  | 9:16 | 59.8 | 5 | 0 | 5.27 | 8.96 | 0.46 |
  | 9:17 | 59.7 | 6 | 0 | 5.20 | 8.94 | 1.41 |
  | 9:3 | 59.7 | 8 | 0.35 | 4.74 | 8.69 | 1.57 |
  | 5:16, 5:17, 5:3 | 59.9 | 0 | 0.01 | 3.35, 3.34, 3.75 | 6.52, 6.42, 6.42 | 0.73, 0.28, 0.76 |
  | 0:3 | 59.1 | 25 | 0.34 | 3.37 | 9.29 | 0.53 |

  - **`flats` stays**: 0.7 ms less for the GS's thread in stage 3, 0.1 in 5, nothing in 9.
  - **The wait where the core has it now does not do what trial 12 did** (late 26 and 21 there, with the wait before all of the drawing). In the 460 pictures of stage 3 that waited, 2.4 ms of the drawing came before the wait, over 3 ms in 182 of them, beside the GS's thread; before all of it in trial 12: none. **Off in the game until it can come first** (`waits_`; trial 12 has it on): CORE-REQUESTS 20.
- **Next after it**: the small picture, and what comes after it, laid while the picture goes to the screen, with no way back to it: stage 6 first. To mind: the picture before shown once more (`Recorder::end`, `last_again`) and the fade. Then the arena's lights (`mesh adds` 5.6 to 5.7 ms).
- **Fog at a quarter of the size** (`Screen::small_shift` 2, `view --mist-size 2`): made, **off**, to be decided by Angelo. On the PC in stage 6 the worst pictures go from 8.48 to 6.39 and from 8.12 to 5.38 screens of pixels. The fog looks the same; the fighters' edges in it are jagged, in steps of four pixels.
- **Since**: `Recorder::texture`'s key could be the same for two textures (found by the core's agent on a PC); now never on the console. 67 pictures the same. **Not known** whether the black polygons came from it. Not on the console yet.

## 2026-12-28: single long frames, and the arena's light

Angelo sees hitches in the arena (stage 9), the foggy stage and at the beach's splashes.

- **Long frames of one thread** in the fights of `5e05712c`: the GS thread 80 ms and the game 91 ms in stage 9, the game 164 ms in stage 4, the GS thread 240 ms in stage 15. **Verified**: each time that thread wrote a line of the log in that second.
  **Inferred**: it is the card; nearly every second has such lines, so the count proves nothing. The game's threads wrote to the card themselves and waited for it, in the normal build too.
- **The log has a thread of its own** (`log.cpp`, after everything else on core 1); a line only goes to memory. The second's lines say how long the slowest write took, which will settle it. When the program gives up, what there is is written first.
- **Counted (PC)**: `view --cover N`, new: the pixels each sort of draw puts out after the depth's test, in screens. The arena's beams were 2.5 to 3.8 screens and never drawn at half the size: their area counted as nothing, since a triangle that goes past the eye
  was left out, and since the pieces were known by their order, which changes as the view turns, so that the last ones had no turn. Now they are cut at the picture's edges, and known by their mesh (`Recorder::area_of`, `shows`).
- **What the arena's screens show** (target 15B) is kept at half the size: 0.9 screens less 0.7.
- The arena, frames 800 and 960: 8.8 and 8.5 screens before, 6.4 and 6.2 now. The Jungle and the foggy stage: nearly as before. The beach is not changed: its water blends by the picture's own alpha and leaves depth in turns, so it can't go to the small picture.
- 67 pictures: 11 differ, in stages 3, 6 and 9; looked at side by side, no difference seen. AddressSanitizer: nothing in five stages.
- **Next test**: `build/timed/ready` = `89084d88`, `9:3 6:3 5:3 3:3`. Run: above.

## 2026-12-28: core `6ec18f6` on the console

**Verified (`5e05712c`, `build/console/run-5e05712c`, one run each, small effects on, no fast math, no lock; no crash report)**, averages of all seconds with over 200 draws, ms:

| Stage | fps | slowest second | step | drawing | GS | picture | chip | helper | waited for the helper | draws |
| --- | --- | --- | --- | --- | --- | --- | --- | --- | --- | --- |
| 0 | 58.9 | 57 | 9.7 | 3.7 | 9.7 | 7.7 | 0.0 | 7.5 | 0.5 | 719 |
| 3 | 54.1 | 47 | 7.4 | 4.8 | 10.7 | 7.7 | 5.6 | 7.3 | 0.8 | 824 |
| 4 | 58.5 | 51 | 9.0 | 3.3 | 9.8 | 7.8 | 0.0 | 7.3 | 0.6 | 714 |
| 6 | 51.1 | 36 | 7.6 | 5.1 | 7.6 | 4.5 | 8.8 | 5.2 | 0.3 | 352 |
| 8 | 58.4 | 52 | 10.6 | 3.5 | 6.9 | 5.1 | 0.0 | 5.9 | 0.5 | 363 |
| 9 | 46.6 | 38 | 6.5 | 6.3 | 10.6 | 9.2 | 10.0 | 7.1 | 0.5 | 826 |
| 14 | 58.6 | 50 | 9.6 | 4.5 | 7.0 | 7.3 | 0.0 | 3.6 | 0.2 | 622 |
| 15 | 58.1 | 46 | 9.4 | 4.6 | 9.5 | 8.0 | 0.0 | 4.5 | 0.2 | 681 |

- **Against core `169e995`** (`a50822b8`), the same seconds of the fight, old and new (`build/fighttest/pair.py`): stage 0 57.1 and 59.1 fps, picture thread 11.7 and 7.6 ms, 972 and 708 draws; the Jungle 52.7 and 55.4, 10.2 and 7.6 ms;
  stage 6 51.4 and 51.0, 6.7 and 4.4 ms; stage 9 47.4 and 46.4, 11.6 and 8.2 ms. Where the chip is the limit (3, 6, 9) the time won on the processor does not show, or little.
- **What is left is the chip's, in stages 3, 6 and 9.**
- **Memory**: the heap's most is 2.3 to 3.9 MB higher in those four stages. The least video memory free: 12.5 MB, in stage 14.
- **The VS screen** is longer: 4.6 to 5.1 s, 4.4 to 4.8, 4.3 to 4.8 and, stage 9, 4.3 to 6.4; its longest frames 95 to 149 ms (stages 0, 3, 6 and 9 had 66 to 111 before). One run each; the reason is not looked for yet.
- In stage 15 the player got on by itself on the console, and there were up to 1,340 draws: not the empty room of the PC.

## 2026-12-28: core `6ec18f6`, and Tekken Force in the test

- **Merged** (passed on by Angelo; the message's version was cut off to `f6`, `6ec18f6` is `speed/core`'s newest and the one that says all it names). It has `975935f` in it. Nothing had to change: the port does not call `gs::Images`.
- **Compared (PC)** with `975935f`: the 67 pictures, and 33 more of stage 9, the same to the byte. Tekken Force, stages 12 to 15, 21 pictures each: 53 of 84 differ, none by more than 8 of 255 in over 8 pixels (the enemies' bones are in ordinary
  floats now). AddressSanitizer: nothing in stages 12, 14 and 15. No wrong or old texture seen in stages 9 and 15; a moving model whose materials are held was not looked for.
- **Tekken Force plays by itself** in the test (`fight.txt` kind 9, stages 12 to 15; `view --kind 9 --stage 14 --walks 1`): a press a second on the character select, then the player walks as in the core's `tools/fight_diff/script.h`. Stage 14 goes to
  its end; in stage 15 a door stops it after the first enemies, so most of that test is a nearly empty room.
- **Next test**: `build/timed/ready` = `5e05712c`, `3:3 0:3 4:3 6:3 8:3 9:3 14:3 15:3`. Run: above. It takes the place of `b8f62304`, which was never run.

## 2026-12-27: core `975935f`: fewer draws

- **Merged** (passed on by Angelo). Nothing had to change; `Recorder::joins()` says yes (`Look::joins`; `tools/view --joins 0`: as the game has them).
- **Counted (PC)**, draws a picture, averages of ten, without and with joining: the airport 705 and 517, stage 1 534 and 326, the Jungle 648 and 528, stage 5 380 and 225, stage 6 401 and 254, stage 9 702 and 565, the story's fight 811 and 563. The corners kept for the chip are at most 1,500 more.
- **Compared (PC, 67 pictures)**: without joining 9 differ from core `169e995`, in the airport and the story, where people stand behind the fight: mostly by 1 or 2 of 255 (the core poses them in ordinary floats now, its `docs/dev/PICTURE_FLOATS.md`). With joining, up to 303 pixels of the ten pictures measured by more than 8: far surfaces at nearly the same depth (the worst one looked at: a window).
- **Next test**: `build/timed/ready` = `b8f62304`, trial 3 (all as it is played, nothing in turns), stages 0, 3, 4, 6, 8, 9. Never run: the newer core took its place, above.

## 2026-12-27: small effects no longer cost anything

- **Verified (console, `a50822b8`, `build/console/run-a50822b8`, core `169e995`, solids, no fast math, no lock; no crash report)**. Small effects on and off, pictures a second: stage 6 51.4 and 38.0 (waiting for the chip 8.3 and 17.4 ms); the Jungle 49.7 and 46.8 (7.3, 8.3); the airport 55.4 and 55.5; stage 9 46.2 and 45.8. The GS thread takes 0.4 to 1.4 ms more with them where over 800 draws are made (3 to 7 before), and no more in stage 6.
- They stay on. The one to two pictures in the Jungle and stage 9 are within what the seconds differ by among themselves.
- Stage 6 is still the chip's: single seconds from 41 to 59 with them. Counted on a PC, up to nine pictures' worth of fog and six of light before any halving. **Not known**: what the chip's time there is made of now.

## 2026-12-27: twelve fights on the console: the new core, solids, half-size fog

**Verified (console; `build/console/run-a66b9fda`, `run-1809a647`, `run-fce4bd0c`; no crash report, all closed by themselves).** Averages of the seconds with over 800 draws (stage 6: over 250), four to ten a line, so a frame or two a second is noise. Lock off.

| Core, small effects off, fast math off | airport fps, step, drawing, GS thread (sound), stage waited for | Jungle, the same |
|---|---|---|
| `93bed48` | 49.1; 11.2, 8.2, 18.3 (3.0), 3.72 ms | 47.6; 8.4, 6.6, 16.5 (2.8), 1.25 ms |
| `07aaafa` | 50.0; 11.2, 6.2, 18.1 (2.9), 0.24 ms | 50.0; 8.1, 5.5, 16.1 (2.7), 0.17 ms |
| `169e995` | 57.3; 11.7, 4.5, 16.7 (1.1), 0.02 ms | 49.2; 8.2, 4.9, 14.5 (1.0), 0.05 ms |

- **Neither, solids, solids and fast math** (`169e995`): the airport 55.0, 57.0, 59.0 pictures a second, step 11.5, 11.3, 7.8 ms, GS thread 16.6, 15.3, 16.3, picture thread 14.3, 13.2, 14.3; the Jungle 42.6, 47.9, 50.1, step 8.1, 8.5, 5.5, GS thread 14.3, 15.5, 14.2, picture thread 10.9, 11.3, 11.0, then waiting for the chip 11.4, 8.6, 7.7.
- **The VS screen** is no longer with solids: 4.5 to 4.8 s in the ten runs of the airport and the Jungle but one, which was without solids (5.7).
- **`Screen::lean`**: the picture thread 10.9 ms with it and 12.3 without in the Jungle, 14.3 and 15.2 in the airport.
- **Half-size fog**: stage 6 51.2 pictures a second with it, 38.0 without; waiting for the chip 8.2 and 17.7 ms. **But everywhere else it was slower**: the Jungle 44.2 and 49.2, the airport 50.4 and 57.3, stage 9 43.8 and 44.5. The GS thread took 3 to 7 ms more: the area of every soft piece was measured anew in each picture.
- **Changed since**: a model's soft piece keeps its area, at most 24 are measured in a picture and each every sixteenth; what is cut out of its texture is not asked at all. PC: 67 pictures, 4 differ (a run near the limit is halved or not); five fights under AddressSanitizer without a finding. **Not timed on the console.**
- **Next test**: `build/timed/ready` = `a50822b8`, `3:2 0:2 6:2 9:2`. Run: above.

## 2026-12-27: core `169e995`

- **Merged** (passed on by Angelo): the stage's objects begun while the hits are worked out, cheaper sound, a model's place worked out once, a clash of threads in the second fighter's motion put right.
- `Game::ram()` is not to be asked for between the step and the drawing: the port never does (read through: `Game::frame` does both, all its calls lie before or after it).
- **Verified (PC)**: 67 pictures of seven fights the same as with `07aaafa`.
- **Next test**: `build/timed/ready` = `a66b9fda` (core `169e995`), stages and trials `3:0 3:1 3:2 0:0 0:1 0:2 6:2 9:2`; then `build/timed/ready-07` = `1809a647` (`07aaafa`) and `build/timed/ready-93` = `fce4bd0c` (`93bed48`), `3:2 0:2` each, to compare the cores. The last run on an older core is `84570c57` (`5ff68ad`). Run: above.

## 2026-12-26: core `07aaafa`

- **Merged** (Angelo's yes, passed on with the core agent's message): the game's thread shares the stage's and the fighters' preparation with the helper and does other drawing work while it waits. The port needed no change.
- **Verified (PC)**: 67 pictures of seven fights the same as with `93bed48`.
- The timing copy's counters give the other work done during a wait to "by the game" of that work, not to "waited for"; as they were it would have been hidden.
- **Next test**: `build/timed/ready` = `1809a647` (core `07aaafa`), stages and trials `3:0 3:1 3:2 0:0 0:1 0:2 6:2 9:2`; and `build/timed/ready-93` = `fce4bd0c` (core `93bed48`), `3:2 0:2`, to compare the two cores without fast math. **Not run yet.**

## 2026-12-26: core `93bed48`; fog, light and shadows with half the pixels each way

- **Merged**: core `93bed48` (Angelo's yes, passed on with the core agent's message). FIGHT ACCURACY is `Platform::fast_math()`, kept in the port's settings, off at first. `Recorder::solids()` says yes, and the depth step treats `DrawState::layer` as blended in its three places.
- **The port's own split of solid triangles is gone** (`Recorder::split`, below): the core's is made once, when a model is first seen, and costs the picture nothing.
- **Small effects** (Angelo: half the resolution of some effects). `Look::small_shadows`: the silhouettes' target has half the pixels each way. `Look::small_mists` (`Recorder::small_ones`): a run of soft draws that leave no depth (added light, fog) and cover 1.6 pictures or more goes into a picture of half the size, whose depth is made of the target's (the farthest of each four), and is laid over the target once. Not what is cut out of its texture, as stage 9's wire: it was gone. Not before a draw that blends by the target's own alpha.
- **Counted (PC)**, pictures' worth of pixels in such a run: stage 6's fog 8.8, 4.9 and 4.0; stage 9's light 1.7 to 5.6; the Jungle 2.4 and 2.1 at two of three places looked at, 0.8 at the third; the airport, stages 1 and 5: none long enough.
- **Verified (PC)**: with all of it off, 67 pictures of seven fights are those from before the merge. With all of it on they differ where they should: looked at in stages 6 and 9, sizes taken in some others (up to 573 pixels of a picture, at the edges of shadows and light). Five fights under AddressSanitizer without a finding.
- **The two splits compared (PC)**, only the core's is in now. Draws a picture, averages of ten: the Jungle 640.7 with none, 648.7 the port's, 648.1 the core's (14 more at most); the airport 703.5, 705.0, 705.0; two or fewer more elsewhere. Blended pictures' worth of pixels in the Jungle at 480, 640, 800: 5.66, 6.18, 7.34 with none; 5.57, 6.00, 6.32 the port's; 5.58, 6.03, 6.38 the core's. In the airport and stage 5 neither takes out anything to speak of. The core's changes up to 310 pixels of the pictures measured, by 36 of 255 at most, on a beam's edge (looked at).
- **For core `65518b6`** (not ready; shares the stage's preparation between the two threads): "stage … waited for" is to be looked at. Before it, on the console, `84570c57`, all on the screen, ms a field: airport 18 lines: by the game 0.29, waited for 3.53, by the helper 3.62 ms; jungle 27 lines: by the game 0.01, waited for 1.30, by the helper 2.42 ms.
- **Only the console can tell**: whether a pixel program's own depth and `vglTexImageDepthBuffer` do there what they do on a PC. vitaGL takes the depth's rows for as long as the picture is wide; `Screen::begin_small` puts that right (whole tiles).
- **The entry below was wrong**: the test build `224349a6` had `Screen::lean` always on, so its two ways were the same. It was never run.
- **Next test**: `build/timed/ready` = `fce4bd0c`, never fast math but where the core agent asked for it. `fight.txt` has a fifth number, the trial (`g_trial` in `console.cpp`), and `tools/fight_test.sh` takes `stage:trial`. 0: nothing of this, `lean` on and off; 1: solids, fast math off and on; 2: solids, small effects on and off; each two seconds in turns. The log says when the fight is on the screen: the VS screen's length. **Not run yet.**

## 2026-12-26: giving the draws, with fewer calls

- **Asked for by Angelo**: the port's own work around each draw. **`Screen::lean`** (on): the layout of a corner is told piece by piece and only where it is another; blending and the depth's test are switched only when they change; the last programs are found in a small table; a mesh's place (four rows and `lit`) goes in one call where the compiled program has the five one after the other, which is looked up in it. The log's line "programs made beforehand" says for how many it has. The draws to come are fetched ahead from the memory.
- **Counted (PC, near picture 800)**: calls of GL a picture 15,815 to 11,986 in the airport, 8,349 to 7,419 in the Jungle. The one call for a place is not in it: a PC gives five.
- **Verified (PC)**: 67 pictures of seven fights the same with it and without it as before the change; four fights under AddressSanitizer without a finding.
- **Not done, counted**: putting solid draws of one program next to each other: 865 changes of program would be 709 in the airport, 433 would be 387 in the Jungle.
- **What it gains on the console is not known yet.** Next test: `build/timed/ready` = `224349a6`, core `5ff68ad`, the Jungle and the airport: way 0 with it, way 1 without, every two seconds; the split of solid pieces, with its lighter look, is on in both. **Not run yet.** It takes the place of `9adb7af4`, never run.

## 2026-12-26: the split on the console: the Jungle gains, the thread that prepares pays; the leaves are not worth cutting

- **Verified (console, `84570c57`, `build/console/run-84570c57`)**: both fights closed by themselves, no crash report. The Jungle with everything on screen 47.3 pictures a second split and 44.8 not (seven lines and six); waiting for the chip 7.3 and 9.5 ms. The GS thread 18.0 and 15.3 ms, more than was meant. The airport 48.7 and 50.6 (four and five lines, which differ by more among themselves): no gain, perhaps a small loss.
- **Why the thread pays (counted, PC)**: some 400 pieces a picture looked up in the Jungle for the 8 to 24 that gain. Now only parts of 20 triangles and more are looked at, and textures solid all over are not gone through. The ten pictures that changed by it were held against the way without the split; see `Recorder::split`. Its time on the console is **not known yet**.
- **Leaves (counted, PC)**: cut into 16, 32 and 64 tiles along a side, 0.07 to 0.33 screens of the 2 to 3 they cover in the Jungle would be solid: not worth the triangles. Wholly clear would be 0.4 to 1.1. Those cut out of their texture are one draw already (`Look::cuts`), not two as the entry below has it.
- **Next test**: `build/timed/ready` = `9adb7af4`, the same test. **Not run yet.**

## 2026-12-26: what is solid of a blended piece is drawn once, as a plain draw

- **`Recorder::split`** (`Look::solid`, on): of a part blended by its own alpha, the triangles whose corners are all of alpha 128 and that touch nothing but texels of 128 go first, without blending, test or second pass; the rest as before. Every triangle is still drawn. Worked out once for each part and texture and kept, a little in each picture.
- **What it is for (counted on a PC, stages alone)**: pieces blended and tested in two passes cover 2.5 to 3.6 screens in the Jungle, 0.2 to 1.0 in the airport. The large solid ones are layers of the ground that fade out by their corners' alphas (0.25 to 0.29 of a screen each). **The leaves are not helped**: two triangles with a whole leaf on them, none of which is solid all over; they would have to be cut into tiles first (1.1 to 2.3 screens in the Jungle, twice).
- **Verified (PC)**: 67 pictures of seven fights: 32 differ. Ten of those looked into: at most 290 pixels of a picture, by 3 of 255 at most. Four fights under AddressSanitizer without a finding, after one that it showed: parts were told apart by their place in the mesh's list, which they are not always from. The picture at 800 of the Jungle: 931 draws, 923 before.
- The fight test has no stop for measuring any more, and no fast math.
- **Next test**: `build/timed/ready` = `84570c57`, core `5ff68ad`, the Jungle and the airport: way 0 split, way 1 not, every two seconds. Run: above.

## 2026-12-26: fast math takes a third off the step; the Jungle waits for the chip, and not for its textures

- **Verified (console, `2a24c812`, `build/console/run-2a24c812`)**: the Jungle and the airport closed by themselves, no crash report.
- **Fast math** (core `58b2ce8`, not merged): the step 8.0 to about 5.3 ms in the Jungle, 11.4 to 7.6 in the airport. The airport 49.1 to 53.3 pictures a second with everything on screen (six lines and five, without the one with the measurement in it); the Jungle some 43 either way.
- **`Screen::keeps`**: to give a Jungle picture 14.3 to 12.0 ms (1,231 draws, 567 changes of program), the whole 39.7 to 37.4; a lighter airport picture (777 draws) 10.4 to 9.4. No pixel differs, old and new. The Jungle's rate did not move.
- **Textures a level smaller**: nothing gained in the Jungle (43.6 pictures a second and 43.9; thread and chip together 22.2 ms and 22.1), about 50.2 and 49.1 in the airport, within what lines differ by. So 3 ms with one 8x8 texture were an upper limit that a quarter of the texels does not come near. That the blur was seen on the console is **not confirmed**.
- **Fast math is an option and no more** (Angelo's decision, 2026-12-26): in the menu, off by default, and the tests are run without it.
- **What is left in the Jungle is the chip's own work**, some 23 ms a picture: pixels blended and tested over each other. First: the pieces drawn in two passes for their soft edges, most of whose triangles touch solid texels alone (counted by the core's agent, its HANDOFF of 2026-12-26). Without those pairs a picture took 11.4 ms less (`2bbab95a`), the upper limit.

## 2026-12-26: a change of program tells the chip what is new alone; fast math and smaller textures to be timed

- **`Screen::keeps`** (on): some 570 times a picture the program changes, and each time all of the state, the corners' layout and the program's numbers were given again. Now the state goes by the draw before (`told`), a program's own numbers by its last draw in the same picture (`Program::last`). Fog and alphas too are given only when they are others. **Verified (PC)**: 67 pictures of seven fights the same. Not timed yet.
- vitaGL needs nothing for its vertex programs: it keeps those made and knows the last one again.
- **Textures** (Angelo: 3 ms of a Jungle picture are worth having): they are of 4 and 8 bits, swizzled, with smaller levels. `Screen::smaller_by` makes the chip take the next smaller level of each: what half their size would give, without making any anew. For measuring only.
- **Next test**: `build/timed/ready-fast` = `2a24c812`, on core `58b2ce8` from a throwaway copy (not merged), the Jungle and the airport: way 0 nothing, 1 fast math, 2 textures a level smaller, two seconds each; after 28 s one picture with `keeps` off and on, timed and compared. Run: above.

## 2026-12-26: the layers' table gave 3 ms; it is not the memory; back to vitaGL alone; fast math to be timed

- **libGXM is out** (Angelo's decision, 2026-12-26): vitaGL draws everything. The code is in the history, `a25d35d` to `5240178`. **What slowed it, inferred**: `Screen::draw` asked the clock at each of its draws, for the log alone; vitaGL's way does not. So the tests never showed what libGXM can do.
- **Verified (console, `7a71e533`, `build/console/run-7a71e533/stage3` and `stage0`)**: both fights closed by themselves, no crash report.
- **`Recorder::layer_on`, the flat table**: against `858b4282`, the same seconds of the same fights, vitaGL's lines: the GS thread 19 to 15.6 ms a picture in the Jungle, about 21 to 18 in the airport. The airport 45.9 to 49.2 pictures a second (seconds 16 to 32); the Jungle the same 42 to 46, as it waits for the chip.
- **It is not the memory** (Angelo's question). One small texture for all: 3.0 ms less of 39.0 in the Jungle, 0.9 of 29.2 in the airport, the most smaller ones could give. Models, Jungle: with every corner read from one place, and so nothing to be seen of them, 7.5 ms are left beside the giving; with a corner of the picture and the corners fetched as always, 7.7 (`2bbab95a`, vitaGL). So fetching them is next to nothing (**inferred** from two runs). The "corner of the picture" lines of this run are worthless: the clip was put on the wrong target.
- **Where the giving goes** (libGXM's, by parts, with the clock's own cost): 10.8 of 20.5 ms in the Jungle, 12.5 of 23.7 in the airport, before libGXM is asked for anything: `Screen::draw`'s own choices for each draw, vitaGL's state among them, and the clock above. vitaGL's way has most of it too: **the next thing to make cheaper**, as in the airport the picture thread (19 ms) is what is full.
- **Fast math** (core `58b2ce8`, **not merged**: its agent has not said it is ready): a test build from a throwaway copy of that core, `build/timed/honmaru-fast`: `build/timed/ready-fast` = `4e86a5ce`, vitaGL alone, no measurement in the middle, 45 s of the Jungle and of the airport, fast math on (way 1) and off (way 0) every two seconds. 67 pictures of seven fights are the same on a PC without libGXM's parts. Never run: `2a24c812` above has it.

## 2026-12-26: libGXM draws the same picture to the last bit, still slower to give; the airport; is it the memory?

- **Verified (console, `858b4282`, `build/console/run-858b4282/stage3` and `stage0`)**: both fights closed by themselves, no crash report. One picture of each, 1,231 and 1,326 draws, all by libGXM: 0 of 522,240 pixels differ from vitaGL's.
- One picture, the whole and the part to give it: Jungle 42.2 and 17.3 ms by libGXM, 39.5 and 14.0 by vitaGL; airport 30.8 and 19.5, 28.3 and 16.8. The numbers in one piece took 1 ms off libGXM's (18.3 before). What the other 3 are is **unknown**: it asks less of the library than vitaGL does.
- **The airport** (pictures a second with everything on screen, without the lines with the measurement's stop): 46.2 by libGXM, 45.7 by vitaGL. The chip is never waited for: the GS thread (some 20.5 ms a picture) and the picture thread (18.4 to 21.6) are full. The game's step 11.4 ms there, 8.3 in the Jungle.
- **Is it the memory?** (Angelo's question.) Textures: they are 4 and 8 bits a pixel already. With one of 8x8 in place of all, a Jungle picture went from 39.2 to 36.5 ms (`2bbab95a`): 2.7 is the most that smaller ones can give there. Models: 21.7 ms with only a corner of the picture drawn, 14.0 of them to give it, so some 7.7 are for corners, fetched and worked out together. How much is fetching: the next test.
- **Next test**: `build/timed/ready` = `7a71e533`, both stages. It adds: libGXM's giving by parts and without tiles ("both ways: libGXM by parts"); "memory:" lines, with one small texture, with a corner of the picture, and the same with every corner of a model read from one place (`Quick::still`). `Recorder::layer_on`: a flat table for the layers on a surface in place of `unordered_map`; 67 pictures of seven fights the same on a PC, its gain not measured. Run: above.

## 2026-12-26: libGXM's first run: right but for the shadows, and slower to give; both changed; the airport joins the test

- **Verified (console, `b675d604`, `build/console/run-b675d604`)**: all 1,228 draws of the compared picture went by libGXM, no crash, closed by itself. vitaGL twice: no pixel differs. libGXM against it: 12,578 of 522,240 pixels by more than 8, all of them the two fighters' shadows on the ground, looked at; the rest is the same.
- **Why**: vitaGL turns only the screen itself over, not its other targets; the shadows' tiles were counted from the wrong end.
- **Slower**: one picture 42.2 ms by libGXM, 39.2 by vitaGL; to give it 18.3 and 14.3, though the chip's own part shrank by about 1. In the fight no clear difference: 43.6 pictures a second with it; vitaGL's lines have the measurement's stop in them (43.8 without that line). The step 8.19 ms (30 s).
- **Changed for both, not run**: the tiles from the right end; a program's numbers are kept in common memory and go to the chip's in one piece, in place of 8 and more calls of `sceGxmSetUniformDataF` a draw. That those calls were the slow part is **inferred**.
- **The airport is stage 0** (record 994). `tools/fight_test.sh` now puts the build there once and starts it once a stage ("3 0" by itself), 45 s of fight each; `fight.txt` says which and is taken away at the end.
- **FIGHT ACCURACY** (core `58b2ce8`, not to be merged yet): `Console::fast_math` and `set_fast_math` are there and `settings.txt` keeps them; nothing asks for them until that core is in. Its agent wants the demo fight timed with it off and on then; no lock-on numbers any more.
- **Next test**: `build/timed/ready` = `858b4282`: libGXM and vitaGL every two seconds, and one picture both ways, in the Jungle and the airport. Run: above.

## 2026-12-26: a picture's draws by libGXM itself; what LTO and the limits gave

- **Verified (console, `2bbab95a`, `build/console/run-2bbab95a`)**: the shadows' limits by boxes: 43.3 pictures a second against 42.2 without (7 lines each); the GS's thread 19.5 ms against 18.5. **LTO gave next to nothing**: a step 8.65 ms (30 s), 8.72 before. It closed by itself, no crash report. The only stop in the fight was the costs' measurement: 6.1 s; no other picture took over 0.08 s.
- **Where the GS's thread's time goes (its probes)**: of some 20 ms in a heavy frame, 15 to 17 are whole meshes, 10 to 13 of those the `Recorder`'s: about 11 us for each of 1,050 calls. That is the next thing to look into on the processor's side, before any NEON.
- **New, not run yet**: `render/quick.cpp` gives the draws to the chip by libGXM. vitaGL keeps the targets, the clears, the depth, the sides and the scissor (`render/inside.c` reaches into it, with its own headers); the programs' patched forms, the corners' layout, the numbers, the textures and the draws are ours, each found once a program and not once a draw. What can't be made falls back to vitaGL, draw by draw. A shadow's limits are the chip's tiles there (`Draw::within`), without vitaGL's shape over the whole picture. `Screen::quick` turns it off. The PC has none of it: its 67 pictures are the same as before.
- **Next test**: `b675d604`: 28 s into the fight one picture is drawn by vitaGL twice and by libGXM, timed and compared pixel by pixel ("both ways" lines; `ux0:data/honmaru/gl.rgba` and `quick.rgba` to look at); libGXM on and off every two seconds. Run: above.

## 2026-12-26: the shadows' limits cost what they gained; boxes in place of corners; the whole program optimised as one

- **Verified (console, `56618350`, `build/console/run-56618350`)**: the limits cut the wait for the chip from 9.4 to 4.8 ms, but the GS's thread went from 18.7 to 23.2 ms and held the picture: 41.4 pictures a second without them, 42.1 with (7 and 8 lines). It closed by itself, no crash report.
- **Changed**: boxes round each eight triangles of the ground and round each bone's corners, made once a mesh (`Recorder::boxes`); only what they let through is cut. **Verified on a PC**: the 67 pictures the same to the byte; of some 450 triangles a draw 8 are cut; the silhouettes' part takes a twelfth of the time, the ground's 40 %, in the PC's cycles. On the console: not measured.
- **LTO** (`-DHONMARU_LTO=ON`, off by default; `last_words.cpp` and `log.cpp` stay out for the linker's `--wrap`). **Verified under qemu**: three fights of 900 fields with the same sums of RAM and sound; 5.35 to 5.15 million instructions a field (3.7 %), without the port's own drawing.
- **NEON (the user asked)**: the core's `gs/` functions are few of those instructions, the sound some 0.6 million of the 5.3, and both have NEON already. On the console the GS's thread takes 15.5 ms a picture for the geometry, so most of it is the port's `Recorder` or waits for memory: **not known which**. The next run's probes tell (`HONMARU_PROBES=ON`, "the GS's frame" lines).
- **libGXM (the user asked, agreed)**: next. Giving one picture's 1,216 draws to vitaGL takes 13.9 ms of the 39.3 a picture that is waited for. First the fight's own draws, with vitaGL for the rest, to compare in one run.
- **Next test**: `build/timed/ready` = `2bbab95a`: run, above. Its step compares with 8.4 to 8.7 ms before (the probes time one frame of 64).

## 2026-12-26: a thrown shadow asks only the pixels it can fall on

- **Found (PC, Jungle, field 840, what each draw covers)**: a fighter's shadow asked its silhouette's picture for all of the ground it is thrown at: 243,000 and 230,000 pixels, of which 13,300 and 25 changed. That is likely the dearer of the two costly groups of the console's picture (draws 719 to 778 of 1,198; 687 to 743 of 1,146 on the PC): **inferred**. The other one is not looked into.
- **Changed**: `Recorder::cast` takes the place of the silhouettes on their picture from their corners, `Recorder::reach` the part of the ground that lies under it, seen, and the draw gets that as its scissor. Every triangle is still given to the chip: it is no culling. Where the silhouette is not known, or touches its picture's edge, that side stays open. `Look::tight`, `view --tight 0` for the old way.
- **Verified on a PC**: 67 pictures of seven fights the same to the byte. The limits at field 840: 71,000 and 37,000 pixels (215,000 and 235,000 by the whole silhouette's picture, the first try); a stage's average from 480 on 9,000 to 67,000. A few draws keep the whole screen. What the sums cost the console's processor is not measured.
- **Next test**: `56618350`: run, above.

## 2026-12-26: a shadow drawn once and sums in halves: 36.1 to 41.5 fps; the test closes cleanly

- **Verified (console, `950032c9`, `build/console/run-950032c9`, no lock)**: the heavy seconds of the Jungle, the second line of each two seconds. Neither: 36.1 pictures a second (5 lines); the unseen draws left out: 40.3 (4); the sums in halves: 38.4 (3); **both: 41.5 (3)**. Few lines, and the scenes differ between them, so the shares of the two are rough. Both are on in every build.
- The step 8.69 ms (33 s), the helper idle 0.81 ms at its start: as in the run before.
- **The end**: the log says "closed", and there is no new crash report: ending the threads in order was the cure (one run).
- **One picture's cost** (1,198 draws, both on): 43.4 ms, 13.5 to give it. Without the fog 4.8 less, lit and mirrors 5.6, no meshes 8.9, copies and sources 5.1; in a corner 21.9 less. Two groups of 60 draws cost most: 360 to 419 (5.9 ms) and 719 to 778 (6.5 ms).
- How the halves look on the console: nobody has said yet.

## 2026-12-26: core `5ff68ad` timed; the second draw of a shadow; the pixels' sums in halves

- **Verified (console, `ee8b0438`, `build/console/run-ee8b0438`, the demo's fight, no lock)**, the heavy seconds of the fight, 37 of them, against 47 of `465386dd` on `db73ee2`: a step **8.36 ms, 9.17 before** (8.8 % less); the helper idle at its start **0.88 ms, 5.88 before**; the helper works 8.28 ms a field, 6.56 before. It was free for the second fighter's motion at 1,777 of 1,777 calls; the game waits some 0.07 ms a field for it, 2.0 at most.
- `direct` (one copy less): 35.1 pictures a second against 34.1 (the second line of each two seconds, 18 to 56 s, seven of each): small, near what the scenes differ by.
- **One picture's cost now** (1,218 draws): 45.0 ms, 13.5 of them to give it. It was 56.7 in the other run, of another moment. Without the fog 5.3 less, lit and mirrors 5.7, no meshes 9.1, copies and sources 5.8, no tests 10.0; in a corner 22.9 less: **the pixels are most of it**. Two groups of 61 draws take 5.8 and 6.3 ms; what is in them is not known.
- **Changed, not measured on the console**: (1) the second draw of a pair goes where it can change nothing (what is clear, blended by its own alpha): every thrown shadow was drawn twice over all the ground it could fall on. (2) The pixel programs' sums on colours in halves in place of floats. **Verified on a PC**: 67 pictures of seven fights the same to the byte (a PC has no halves, so this proves (1), and that (2) has no slip in its text). `view --unseen 1`, `--halves 0`: the old ways.
- **Next test**: `build/timed/ready` = `950032c9`: the four ways of those two, two seconds each, and the costs again. Its start takes longer once: the pixel programs are compiled anew. Run: above.
- **Both fight tests so far crashed as they closed themselves** (crash reports of 13:09 and 13:34 on the card, after the last line of the log; the measurements are whole). The program ended in the middle of the other threads' and the chip's work: that this is the cause is **inferred**. Now the threads end first, the chip is waited for, and the log says "closed"; `tools/fight_test.sh` looks for new crash reports after each run.

## 2026-12-26: the first fight test by itself: 29.1 to 34.1 fps in the Jungle; core `5ff68ad`; one copy of the picture less

- **Verified (console, `465386dd`, `build/console/run-465386dd`)**: the test plays and closes itself. What is cut out drawn once (`cuts`): **29.1 to 34.1 pictures a second** (the second line of each two seconds, 18 to 56 s, ten of each), some 1,500 draws to 1,130. All targets in the video memory. The chip still limits it: 14.5 ms to give the picture, then 15 more until the chip is done with the one before.
- **Core `5ff68ad`** is in, in place of `db73ee2` (the user passed its agent's message on): the second fighter's motion on the helper. **Verified on a PC**: 60 pictures of six fights, with the helper and without: all the same.
- **One copy less** (`Recorder::straight`, `Look::direct`, `view --direct 0` for the old way): a fight was drawn into a buffer, copied whole to the screen's, and the bars and names went over that. They go into the buffer now, and it is shown, when it was all made anew in this frame and nobody reads it later. Not on stage 9, or not in the frames looked at.
  The copy also took each pixel from half a pixel beside, smoothed: **the picture is sharper now**, looked at; the bars are the same. **The gain on the console is not measured.**
- **Next test**: `build/timed/ready` = `ee8b0438`: `direct` on and off every two seconds; `cost:` lines once, 28 s into the fight; the helper's works, how often it is free for the second fighter's motion, and the game's wait for it, from a core copy with counters (`build/timed/honmaru`, `-DHONMARU_SIDE_TIMES=ON`). `build/fighttest/an.py <log>` reads it. No lock in it: the user's rule. **Not run yet.**
- **Seen in the last costs, to be tried**: without the fog 5.9 ms less (its sums are done in whole floats), lit and mirrors 6.1, the 16 draws that are no meshes 10.0 (the picture's clear and that copy among them). Then libGXM for the draws.

## 2026-12-26: the timing run: surfaces drawn twice are most of the Jungle's chip time; the fight test runs by itself now

**The user's rules for the console from now on**: only the automatic fight test, with a timer, without the 30 fps lock; **the normal build is not installed or tested there any more**. Each run still needs a written yes.

One run of `44f05b4a` (`build/console/run-thirteenth-demo`). **Verified**, from its log; one picture of the Jungle, drawn again and again, 1,577 draws, the chip waited for:

| | ms |
| --- | --- |
| everything | 56.7, of which **20.4 are the processor's, to give the draws to vitaGL** (0.3 with no draws) |
| without the pairs (a surface with soft edges is two draws) | 17.9 |
| of the pairs, the solid draw alone | 35.0 |
| one draw for each pair, without a test | 31.0 |
| colour first, then depth | 52.7 |
| no alpha tests at all | 40.9 |
| all in a corner of 32 by 32 | 30.5 |
| one small texture for all | 56.4 |

- **libGXM is worth it**: some 13 us a draw go in our draw loop and vitaGL (which of the two: unknown), more than a picture's whole 16.7 ms at 60.
- **Done**: what is cut out of its texture (at least a quarter clear, or some clear and 70 % solid) is one draw, which leaves out only what is wholly clear; soft layers stay two. `Recorder::Look::cuts`, `view --cuts 0` for the old way. Stage 3, frame 860 on a PC: 1,456 draws to 1,193, program changes 923 to 495. **Not the same picture**: 0.7 to 1.7 % of stage 3's pixels differ by more than 8, up to 1.3 % on stage 9, 0.2 or less on 0, 1, 5 and 6: thin edges, looked at. The first try, all pairs in one, broke the beach's wet sand. **Its gain on the console is not measured yet.**
- **The profile (PGO) gives nothing**: the demo at 31.2 and 31.6 pictures a second against 30.3 and 29.5 without it, routines 9.4 and 8.9 ms against 9.2 and 8.9. Dropped.
- **The helper at a step's start**: idle for some 5.3 to 6.2 ms in the fight, of a step of 9 to 10.5, the same with the lock and without, after a drawn field or an undrawn one; work left over from the field before: next to none.
- **The targets of this fight are all in the video memory** (type 9408060). The opening film before a fight was not tried.
- **Open**: the sums of the RAM are not the PC's (field 1000: C5A2CF51, there D05428C6). That run had the lock on for some of its fields, the PC's had not; whether that is all of it is unknown.
- **The fight test**: `-DHONMARU_FIGHT_TEST=ON` (`build/fighttest/ready` = `465386dd`): the demo's fight with the settings as they come and no lock, 66 s of it (80 since), `cuts` on and off every two seconds, then it closes itself (after three minutes at the latest). `tools/fight_test.sh <build> <folder>` puts it there, starts it, waits and fetches the log.

## 2026-12-26: surfaces drawn twice; the user's list of ideas; libGXM

The user sent a list of optimizations (many from JSRF-Vita) and suggests libGXM in place of vitaGL.

- **Already so here**: the clocks (vitaGL's source sets none), Thumb-2 and the processor's flags, threads with pinned cores, three buffers, repeated state left out, static meshes, whole textures as they are, programs compiled once and kept, targets made at the start, no test where a texture can't fail it. **Not used**: culling (the user's rule).
- **Counted (PC, frames 560 to 960, six stages, `build/count`)**: draws that write depth alone: none, so turning the pixel program off for them gives nothing.
- **A surface with soft edges is two draws of the same corners**, both with an alpha test: what is solid (alpha 128) and leaves its depth, then the rest. Stage 3, frame 960: 361 such pairs. In layers a pixel, 1.3 to 1.6 of the first at frames 860 and 960 (0.6 at 560 to 760), 1.6 to 2.4 of the second, of which 0.4 to 1.4 are wholly transparent and change nothing; as each pair's pixels go through the chip's program twice, some 6 of the stage's rounds.
  Pairs are far fewer on stages 0, 1, 5 and 6: under 1 layer in all; stage 9 has 0.5 to 1.6.
- **What that costs the chip is unknown.** `chip.txt` now measures it four ways: without pairs, the solid part alone, one draw without a test, and colour first then depth. The last two are not the same picture at soft edges; an exact way would be to split the triangles by whether their part of the texture is all solid, all clear or mixed (not tried).
- **libGXM**: the picture's thread took 12 to 21 ms a picture for 830 to 1,470 draws in the demo's fight (console, `791c737a`; waits may be in it): too long for 60 pictures a second there. Worth doing for the draw path, not proven how much it gives. It does not by itself make the chip's own 34 ms shorter, so the pairs' cost is measured first.

## 2026-12-26: the log shows how long the helper stands idle at a field's start

The core agent asked for it, lock off and on, to decide what to move to the helper next (it won't build the drawing beside the next step, `CORE-REQUESTS.md` item 8, for now).

- **In every build**, on the log's "of the game" line: the helper's work a field; from the field's start until its first new work is given, how long the helper has nothing to do; before that, how long it was still at the field before's work. Once for fields after a drawn one, once for those after an undrawn one (the lock). In brackets: the fields, and how many gave it no work at all (their whole length counts as idle).
- **Verified on a PC** with made-up work: right to 0.1 ms. **Not yet on the console.**
- Builds: `build/fifteenth/ready` = `51719a2d` (normal: the video memory's fix and this; it takes the place of `4fc3ee2f`), `build/thirteenth/ready` = `44f05b4a` (timing, with the demo's profile; it takes the place of `b0f6b327`). `build/thirteenth/run.sh` plays the demo once, with the lock off and on, and leaves the normal build started. Each needs the user's yes.
- 56/28 and 57/64 come from the user's own play. The log of `3a9658b3` is of no use for that: the video memory was full.

## 2026-12-25: 24 fps on the beach: the fight's targets were in the main memory

The user played `3a9658b3` and saw 24 fps where there had been 40 (`build/console/run-3a9658b3`: 13/56 and 5/72 on stage 0, 29/5 on stage 5).

- **Verified**, from the log: as the first fight loaded, 97 KB of the video memory were free, so the fight's picture (target 0) and its shadows (1DB) went to the main memory, and stayed there for every fight after. The chip then needs some 38 to 48 ms a picture on each stage; the game's thread was no slower. With the lock the same two fights had 40 to 50 steps a second.
- **Not new**: it hangs on how full the textures (44 MB were allowed) were before the first fight. Here the opening film ran to its end first. Older logs had 1.6 to 6 MB free at that moment, and some had shadows or the screen's targets outside too. The timing fights start at once, with 33 MB free, and never show it.
- **Fixed in the source**: the recorder declares a fight's targets in the first picture (and again after a change of the resolution); textures are kept up to 33 MB; a target that is outside all the same is made anew when there is room. 248 pictures of six fights are the same on a PC. Six fights there use 11.4 MB of textures at most within 60 pictures, so 33 are enough.
- `build/tenth/ready` = `4fc3ee2f` has it, with the log's clock fixed. **Not yet on the console**: to be tried with the opening film first, then some fights; `picture: target` lines must all say type 9408060.

## 2026-12-25: `db73ee2` and the new lock on the console, in the demo's fight: the chip is what limits the Jungle

One run of `791c737a` (`build/console/run-eleventh-demo`), 56 and 29 on stage 3; the normal build `3a9658b3` is installed and started. **Verified**, from the stamps in the log; the averages are of the fight's seconds, without its entrances:

| | without the lock | with it |
| --- | --- | --- |
| steps a second, and the worst second | 29.2, 26.5 | **57.7** (96.3 %), 50.4 (84 %) |
| pictures a second | 29.2 | 28.8 |

- **With the lock**: two steps and a drawing take 26.3 ms on average, 45.6 at worst, 26 of 482 more than 33.4, all in two seconds of one move (field 1912 to 2024). 442 of 474 pictures stayed for two refreshes, 31 for more, 1 for one. An undrawn field is 11.5 ms.
- **The game's thread is not the limit here**: it takes some 15 ms a field without the lock and stands idle for more than half of the time. The picture's thread needs 20 ms, then waits 14 for the chip: **a picture takes the chip some 34 ms**, just over the lock's 33.4. That is why the first of the two stretches has 95 % and no slow step.
  On a PC, a pixel of this stage is drawn 10 times, 6.2 of them with an alpha test (2026-12-24). Which part costs the time is **unknown**; `chip.txt` tells it in the next run.
- **Routines** 9 ms a field, drawing 6.5. Not to be compared with 56/28 or the beach. The helper pinned or free to move: the waits are shorter when it moves (poses 0.3 to 0.1 ms, fighters 0.3 to 0.1), but each way had other moments of the fight; no difference in speed was shown.
- **The log said some 2 to 4 % too much**: the time of writing the log's own lines was left out of each second, in all builds up to `3a9658b3`. Older numbers here have it too (1.025 s from line to line in the runs of `3a58837`); compared with each other they hold. Fixed in the source.
- **Memory** in this fight: 98 of the heap's 240 MB in use, 71 MB nobody's.
- **Next**: `build/thirteenth/ready` = `b0f6b327`, the timing build with a profile of this same fight, counted on the console (`build/console/run-twelfth-demo/gcda.bin`; `build/thirteenth/use.sh`). It also measures the chip's work (`chip.txt`) and logs a sum of the RAM at fields 1000, 1500, 2000 and 2500, to be compared with the PC's `build/thirteenth/pc.sums`. **Not yet on the console.**

## 2026-12-25: the 30 fps lock draws exactly one field of two, and shows each picture for two refreshes

The user wants a steady 30 pictures a second at the game's normal speed, none left out beyond that. Still an option, **off by default**.

- `Pace::kSkips` = 1: one of two is always drawn, however late the game is. When two steps and a drawing take more than 33.4 ms, the game now slows down instead of leaving out two of three.
- **Evenly**: a picture that stands for two fields stays on the screen for two refreshes at least (`Shows` in `pace.h`; vitaGL's display callback sets `eglSwapInterval`). When the next picture has been waiting for 30 pictures in a row, one stays for a single refresh, so that the buttons don't lag more and more.
- **The log** (every build, a line a second in a fight with the lock on): the game's speed in %, pictures a second, two steps and a drawing on average and at most, how many were over 33.4 ms, and for how many refreshes the pictures stayed. It is the game's thread with its waits for the helper, without its waits for the GS's thread.
- **Verified on a PC** with made-up times and a made-up screen (`pace_test`): 28 ms, all pictures for two refreshes; a late one now and then costs one longer picture, and at times one shorter to catch up. 248 pictures of six fights are the same as before. **Not yet on the console**: whether the pictures really stay for two refreshes there, and whether the 33.4 ms are met.

## 2026-12-25: core `db73ee2` is in, not timed yet; the fight for timing is now the demo's

The core agent asked for the merge (its suite has passed, by its word) and the user forwarded it. `db73ee2` replaces `7565853`, which was never timed on the console.

- **Verified on a PC**: 62 pictures each of six fights, the same with `7565853` and `db73ee2`, with the helper and without, one frame of two or of three drawn. The toolchain's `CMAKE_SYSTEM_PROCESSOR` is `armv7-a`, so the core's savings for `^arm` are on (`T4R_TRUST_ADDRESSES` is in the fight's compile commands). The program's code is 3.52 MB, 4.50 before, both at `-O3`.
- **The fight's code no longer looks at each address.** A strange crash: build with `-DT4R_CHECK_ADDRESSES=ON` and try again.
- **Automatic runs** (the user, 2026-12-25): one fight a build, the demo's: `fight.txt` = `1 3 56 29` (the computer against itself in the Jungle, files 56 and 29). It repeats exactly on a PC (7,000 frames twice, the same sums of the RAM; core `7565853`). 56/28 and 57/64 are timed from the user's own play only. Vita3K is not used any more.
- Builds, with the new lock below: `build/tenth/ready` = `3a9658b3` (normal), `build/eleventh/ready` = `791c737a` (timing: every 4 seconds of the fight the lock or the helper's place changes; logs the cores' idle time, the helper's works, undrawn fields and free memory), `build/twelfth/ready` = `8c4258a0` (counts branches for a profile, writes `gcda.bin`). `build/eleventh/run.sh` plays the demo on both and leaves the normal build started; `build/eleventh/an.py` reads the log. **None has been on the console.**
- **Next**: that run (needs the user's yes), then a timing build with the profile. `build/pgo` has the scripts of the last one.
- **Memory in a fight** (**verified**, logs of older builds, 20 to 86 s in): some 70 MB are nobody's, and the heap has 122 to 134 of its 240 MB in use. 32 MB for `CORE-REQUESTS.md` item 8 are there.

## 2026-12-25: core `7565853` is in, not timed yet; what the JSRF port on the same console found out

The core agent asked for the merge and the user allowed it (item 7 is fixed, and an undrawn frame's cloth runs on into the next step; the suite has passed, by its word). `Console::run` no longer asks for `Game::ram()` after an undrawn field.

- **Verified on a PC**: 62 pictures each of six fights, the same with `3a58837` and `7565853`, with the helper and without, one frame of two or of three drawn. All three builds below play a fight in Vita3K. **Nothing of it has been on the console.**
- Builds: `build/seventh/ready` = `6e5cbd20` (normal), `build/eighth/ready` = `e4e41227` (for timing), `build/ninth/ready` = `04661fb0` (the same at `-O2`: 3.75 MB of code, 4.51 at `-O3`). The timing builds log what each core and thread did in a second, the length of drawn and undrawn fields, and each kind of the helper's work; `lock.txt` and `roam.txt` on the card. `build/eighth/run.sh <build> <fight>-<free|lock>[-roam] ...` plays them.

**[JSRF-Vita](https://github.com/SonicMastr/JSRF-Vita)** (its notes say 59.9 to 60 fps in fourteen stages, on a development kit with CapUnlocker, at our clocks). The Jet2 it builds on has no licence and it states none of its own: ideas only, no code. These are **its** measurements, not ours:

- **The fourth core is lent.** The system's threads run above ours there; it measured 230 to 340 ms of a normal second, once 825 to 890 for 35 s on end, with one to six fps for a thread pinned there that the frame waits for. Its answer: such a thread is in the common queue (priority 128 or more), on every core but the game's. **Our helper is pinned there and the game waits for it.** `roam.txt` tries the other way.
- **The instruction cache** (32 KB a core): the busy functions side by side in the program gave 0.5 ms a frame of one thread; two builds with the same busy functions differ by 1 to 2 ms by where they lie. `-O2` is our first try.
- **The game thread only records**: the device layer (state, constants, checks) has a thread of its own and is at most a frame behind; another makes the draws' records. Most of the rest is many small things of 0.1 to 1 ms: work whose inputs did not change is kept, data is asked for ahead of its use (`PLD`), and values don't go from NEON to the core's registers one by one.
- Late frames: up to three steps of the game run before the next picture. Our lock does the same.

## 2026-12-24: core `3a58837` and the lock timed on the console: no faster without the lock; the game waits for the wrong thing

Timing build `bf895083`, four fights by themselves, the helper on the fourth core (`build/console/run-sixth-{story,beach}-{free,lock}`; one run each). The normal build `02297b37` is installed and started since. **Verified**; averages of the fight's seconds with its entrances, ms a field:

| | 56 and 28, story | with the lock | 57 and 64, beach | with the lock |
| --- | --- | --- | --- | --- |
| steps a second, and the worst second | 40.0, 30.5 | **47.8**, 42.7 | 41.8, 30.9 | **51.8**, 40.5 |
| pictures a second | 40.0 | 15.8 | 41.8 | 19.5 |
| the game's routines | 13.6 | 12.0 | 12.4 | 10.7 |
| its drawing | 11.3 | 5.6 | 11.2 | 7.0 |
| helper at work | 13.7 | 12.3 | 10.2 | 6.6 |
| the game waits: bones, cloth, sprites, fighters, stage | 0.44, 1.18, 0.05, 0.45, 0.39 | 0.33, 3.46, 0, 0.09, 0.09 | 0.77, 0, **5.51, 2.41**, 0 | 0.63, 0, 3.65, 0.80, 0.01 |
| the helper did: bones, cloth, sprites, fighters, stage, flocks | 1.58, 10.83, 0.01, 0.17, 0.81, 0 | 1.47, 10.40, 0, 0.03, 0.17, 0 | 1.12, 0, 1.58, 1.48, 2.51, 3.23 | 0.94, 0.23, 1.27, 0.45, 1.26, 2.20 |

- **Without the lock nothing is won against `8a71fcf`** (39.5 and 40.1 fps). On the beach the game waits 5.5 ms for sprites that take the helper 1.6: `Side::over` waits for the helper's whole job, not for its part, so for whatever else is on the board too (`CORE-REQUESTS.md` item 7; read in the source, the gain is **unknown**).
- **With the lock** the cloth fight has some 80 % of its speed, 67 without; not full speed. An undrawn field takes about 19 ms (**worked out**: three fields are 62.8 ms, a drawn one 25), more than the 16.7 there are, so leaving out more pictures can't get there. Two of three are left out nearly all the time, for little: one of two would give some 45 to 46 steps and 23 pictures a second instead of 48 and 16 (**worked out**, not run).
- The last 15 seconds of the story run go down to 30 to 33 fps without the lock: helper, GS and picture threads all have more to do there too. Why is **unknown**.

## 2026-12-24: core `3a58837` is in, and a 30 fps lock in the display options; not yet on the console

The core agent asked for the merge (its suite has passed, by its word), and the user allowed it. It has the sprites, the flocks and the fighters' drawing on the helper, and `Game::frame(pad, second, false)`.

- **The lock**: DISPLAY, FRAME RATE, 60 FPS or 30 FPS, off by default (`lock` in `settings.txt`). With it every other frame of a fight and its entrances is not drawn; when the game is more than a field late, two of three are not, never more (`vita/source/pace.h`). It catches up on three fields at most. Where the core draws anyway (menus, films, the VS screen, story scenes) all is as without it.
  A picture's display list is in the game's RAM for one field more, so after an undrawn field the GS's thread must be done before the next step. The fighters' files are read only after a drawn frame, as `Game::ram()` would wait for the cloth.
- **Verified on a PC**: `pace_test` (made-up times: full speed with 24 and 13 ms, and what 30 and 20 ms give); `view`, six fights, 62 pictures each: the same with core `8a71fcf` and `3a58837`, with the helper and without, and with one frame of two or of three drawn (`--draw 2`, `--draw 3`). The page's nine lines fit.
- **In Vita3K**: a fight with the lock off and on, 60 steps a second both, 30 of them drawn with it. Its times say nothing about the console. **Unknown**: whether 56 and 28 keep full speed on the console.
- Builds: `build/fifth/ready` = `02297b37` (normal, with the left line's fix), `build/sixth/ready` = `bf895083` (for timing: each kind of the helper's work, `lock.txt` on the card for the lock; `build/sixth/run.sh` plays 56/28 in story and 57/64 on the beach, lock off and on). **Neither has been on the console.**

## 2026-12-24: the line on the left at 368 lines; a build made with a fight's profile; a 30 fps lock asked for

- **The line** (the user, at 368 lines, 649 columns): the picture's left edge lay on the middle of the first column, and the rounding of 2 / 649 puts it 0.0000025 of a pixel to the right of it: the column is not drawn. At 960 and 791 columns it falls to the left (**worked out**, not seen: a PC doesn't show the line). `4f97c1a` moves everything a sixteenth of a pixel to the left and up at 448 and 368 lines; at 544 the pictures on a PC are the same as before. **Not yet on the console.**
- **Profile-guided build** (not in the repository's build yet; `build/pgo`): the compiler gets the branch counts of four fights played in Vita3K (57/64 on 5, 9/65 on 3, 56/28 in story, 57/30 on 0). The toolchain's libgcov has no files and no value counters, so it is `-fprofile-arcs -fprofile-info-section`, written out by the program itself, and `-fprofile-use -fprofile-partial-training`; `gcov-tool merge` writes nothing unless its folders are there already.
  `build/pgo/ready-u` = `2ab0b9aa` has the profile, `build/pgo/ready-n` = `6af15a85` is the same source without (both with the line's fix). Both run in Vita3K, where they take the same time, which says nothing about the console. **Whether it is faster is unknown until both have run there.** Before it becomes the normal build: the same fight must leave the same RAM in both.
- **A 30 fps lock with the drawing left out** (the user, "just for now", in the options): needs `CORE-REQUESTS.md` item 6. The port's part comes when the core has it.

## 2026-12-24: core `8a71fcf` is in, and timed on the console: 56 and 28 from 31-33 to 40 fps

The user said yes to the merge; both core branches and this port have it. The normal build is `965fedfe` (no second helper), installed and started. The timing build `4eb51f5c` ran four fights by itself (`build/console/run-third-{story,beach}-{one,two}`), the first helper on the fourth core. **Verified**; ms a frame, averages of the fight's seconds:

| | 56 and 28, story | with a second helper on core 1 | 57 and 64, beach | with a second |
| --- | --- | --- | --- | --- |
| fps, and the worst second | **39.5**, 34.0 | 40.2, 35.7 | 40.1, 32.3 | 40.1, 32.5 |
| the game's routines | 14.1 | 14.2 | 13.3 | 13.3 |
| its drawing | 10.9 | 10.3 | 11.4 | 11.3 |
| first helper at work | 13.6 | 13.4 | 4.0 | 4.1 |
| second helper at work | | 2.7 | | 0 |
| the game waits: bones, cloth, stage | 0.41, 0.97, 0.49 | 0.39, 1.61, 0.21 | 0.79, 0, 0.01 | 0.82, 0, 0.01 |
| the game does itself: bones, cloth, stage | 0.13, 0.01, 1.83 | 0.13, 0.01, 0.01 | 0.17, 0, 0.02 | 0.14, 0, 0.02 |

- The same fight (56 and 28, by itself) with `65e1aaa` had 31 to 33 fps and some 23 ms of routines. The second entrance: 40 to 47 fps, 35 before.
- The second helper is worth 0.7 fps at best (one run each), and nothing without cloth. Left out.
- **The beach**: the seconds with splashes still go down to 32 to 37 fps, the drawing up to 13 to 15.7 ms from 10 to 11. The user's own fight had 20 to 25 ms and 25 to 30 fps; the two are not the same fight, so that is no measure of the gain. The highest drawing times don't fall in the seconds with the most flat corners.
- The VS screen: 27 to 33 of its 195 fields over 18 ms, as before.
- The game's thread is still the limit: routines and drawing, 25 ms, where 60 fps leave 16.7.

## 2026-12-24: core `8a71fcf` tried, not merged

The core agent asks for its merge (it replaces `65e1aaa` and `6b971c6`; its suite has passed, by its word). It waits for the user's own yes. Two builds of this port at `760746b` with it and the port's `Recorder::prepare`:

- `build/next/ready` = `965fedfe`: what a merge would give, without a second helper. `build/third/ready` = `4eb51f5c`: for timing; `second.txt` = `1` on the card gives the second helper on core 1. Both run in Vita3K. **Neither has been on the console.**
- **Pictures on a PC** (`view`, against core `17c0930`, with a helper and without): 98 of each. The story fight of 56 and 28, stage 0 and stage 2 (52) are the same. Of stages 3, 5 and 6 (46) 17 differ, by 3 of 255 at the most, in 639 pixels at the most; with and without a helper the same ones. The core's joining of flat things is the likely cause (**inferred**: a longer draw has another range of alpha, so it may be blended another way).
- To be timed on the console: 56 and 28 on stage 0 in story (second entrance, fight), 57 and 64 on stage 5 with splashes, and what the game waits for the helpers.

## 2026-12-24: the beach's sparkles, and the meshes' memory that ran out; a timing build of core `6b971c6`

The user played `1b084bc3` (`build/console/run-1b084bc3`, three fights, the helper on the fourth core).

- **The sparkles** (stage 5) cost the game thread's drawing: 12 to 14 ms become 20 to 25 (**verified**, the log). On a PC it is some 600 sprites, each with its own look at the material and its own flat model: `CORE-REQUESTS.md` item 5. It is the core's.
- **A second at 21 fps with 37,044 flat corners and no meshes** (same log, 123.9 s; the GS's worst frame 150 ms) was ours. The memory of the meshes was never begun again but when it was full, and then everything was drawn triangle by triangle for four pictures. A PC's fights take some 80,000 to 110,000 corners each of its 196,608, so it came every second or third fight.
  Now its three parts are filled in turn: what is still drawn of the next part is copied over, 4,096 corners a frame, and the next is begun again four pictures after the last that drew from it.
  **Verified on a PC**: with parts of 33,000 and 40,000 corners (stage 0) and 24,000 (stage 3), 2 to 11 turns, 27 pictures are the same as without a turn; four runs of 5,001 frames at the real size never have 5,000 triangles outside the meshes (`view --loose 5000`). With parts hardly larger than what one picture draws (some 5,000 to 29,000 corners) it falls back to triangles now and then, and those pictures differ. `MESH_ROOM=n` for `view` makes the parts smaller. **Not yet on the console.**
- **Two programs were compiled during that fight** (266 and 442 ms, the picture stood still). The console's three new ways of drawing are in `vita/programs.txt`.
- One more slow picture at 177.1 s (224 ms, no texture, no program): **unknown**.

**For timing only: core `6b971c6`** (not merged; `65e1aaa` neither, both wait for the core agent's word and the user's yes). The game waits for the cloth at the drawing's end, and there may be two helpers (`Platform::second_helper()`): ours are the fourth core and core 1. `build/second/ready` = `74eaea33`, from this port's `3d60d9c`; `second.txt` = `0` on the card leaves the second out. It runs in Vita3K; its times there mean nothing. **Not yet on the console.**

## 2026-12-24: core `65e1aaa` on the console: a fight's first picture in half the time; the fourth core in the entrances

Build `9692b12a`, the helper on the fourth core (the log says so), one run of each fight (`build/console/run-prep2-light`, `run-prep2-yours`). **Verified**. The fight of `c4d2e9f`'s timing is the first column's:

| ms | 57 and 17: `c4d2e9f`, helper on core 1 | `65e1aaa` | 56 and 28: `65e1aaa` |
| --- | --- | --- | --- |
| calls of `prepare` | 112 | 291 | 263 |
| first picture: textures left | 72 in 22.1 | 8 in 1.0 | 8 in 1.1 |
| first picture: game thread | 170.5 | **75.1** | 80.5 |
| first picture: GS thread | 76.1 | 58.7 | 56.6 |
| first picture: picture thread | 87.2 | 80.8 | 77.1 |
| VS screen, 195 frames: game thread | 9.9, worst 75.6 | 11.3, worst 76.1 | 10.9, worst 76.7 |
| VS screen: fields over 18 ms | 23 | 31 | 29 |
| the core's preparation, all of it | | 375, worst frame 29.7 | 337, worst 28.7 |
| the frames where it takes over 0.3 ms | | 53, of 7.0 | 51, of 6.6 |

- It is through by frame 130 (57 and 17) and 113 (56 and 28) of 195, so it could take less a frame. The VS screen's longest frames (63, 76, 48 ms) are not its doing: they were there before.
- The first picture's 80 ms on the picture thread are not textures any more; what they are is **unknown**.

**The fourth core, files 56 and 28**, against the same fight played with `8ad94ece` (core `17c0930`, helper on core 1), averages of a second:

| | first entrance | second entrance | the fight |
| --- | --- | --- | --- |
| fields a second, core 1 | 46 to 47 | 31 | 31 to 34 |
| fields a second, fourth core | 50 to 56, one second 37.5 | 35 | 31 to 33 |
| picture thread, core 1 | 21.1 to 21.4 | 31.3 to 31.5 | 9 to 17 |
| picture thread, fourth core | 17.7 to 17.8 | 18.1 to 18.3 | 8.4 to 15.5 |
| routines, core 1 | 10.5 to 11.3 | 15.9 | 19.4 to 24.1 |
| routines, fourth core | 9.9 to 11.7 | 18.0 to 18.1 | 21.4 to 23.4 |

- The picture thread is free of the cloth, as expected. **The fight gains nothing**: the game's thread is what takes the time, 31 of 31 ms, and it likely waits for the cloth (**inferred**; `docs/CORE-REQUESTS.md`, 4).
- On the console now: `1b084bc3` (`build/fourth`, core `17c0930`), helper on the fourth core, no test files.

## 2026-12-24: the VS screen's preparation again, core `65e1aaa`

- **Not merged**: the submodule stays at `17c0930`. Timing copy `build/prep2/src`, build `build/prep2/ready` (`9692b12a`), with the helper on the fourth core; as `aaaeccb7` below, and the core's own preparation is timed by the frame.
- **Verified on the PC**: 18 pictures the same with `prepare` and without. **In Vita3K**: 291 calls (story's first fight, which is files 57 and 17) and 263 (56 and 28); 8 textures left for the first picture in both. Its times say nothing of the console's.
- `fight.txt` with `0 -1 56 28` goes to the user's own first fight by itself, so its two entrances can be timed without anyone playing.
- For `tools/play`: `--waves build/card/honmaru/waves.bin`, or a fight's first frame has the sea's 180 M cycles, which the console doesn't (the core's agent).

## 2026-12-24: `8ad94ece` on the console; the cloth is what the second entrance costs; the helper goes to the fourth core

Played by the user (`build/console/run-8ad94ece`), averages of a second in ms; the first fight is files 56 and 28 on stage 0. The build before (`e94611be`, core `64530df`) didn't name its fighters: the user was asked for the same two, and the first pictures have the same 135 textures and 1,180 draws.

| | routines | drawing | picture thread | fields a second |
| --- | --- | --- | --- | --- |
| first entrance, before | 13.0 to 13.5 | 10 to 10.5 | 16.6 | 41 to 43 |
| first entrance, `8ad94ece` | 10.5 to 11.3 | 7.3 | 21.1 to 21.4 | 46 to 47 |
| second entrance, before | 27.7 to 28.0 | 13.3 to 13.8 | 17 to 18 | 24 |
| second entrance, `8ad94ece` | 15.9 | 10.3 to 10.5 | **31.3 to 31.5** | 31 |
| the fight, before | 31 to 34 | 13 to 14 | 9 to 14 | 21 to 23 |
| the fight, `8ad94ece` | 19.4 to 24.1 | 8.0 to 10.0 | 9 to 17 | 31 to 34 |

The second fight, 57 and 30: 20 to 22 in the fight. The third, 57 and 5 on stage 5: 15 to 16, some 41 fields a second.
- **The cloth** (`rig_frame`'s work, timed on the PC without a helper, story, the same files; `build/cloth`, not in git): **verified** there. None in the first entrance; then 360 to 430 of 830 to 950 us of `Game::step` with 56 and 28, 355 to 405 of 790 to 900 with 57 and 30, 202 to 232 of 630 to 720 with 57 and 5, 106 to 120 of 580 to 640 with 9 and 65.
  In all four only the second fighter had any.
- **So the helper crowds the picture thread** on core 1 with such fighters (**inferred**: 17 to 31 ms in the second entrance with as many draws). The timings that found core 1 as good as the fourth core were of fighters with less cloth.
- **Changed, as the user asks**: the helper moves itself to the fourth core when it starts, and stays on core 1, before the picture thread, where that is refused. The log says which. **Verified in Vita3K**: refused, core 1, a fight runs. **Not verified**: on the console. Built as `1b084bc3` in `build/fourth`.
- To the core's agent: `docs/CORE-REQUESTS.md`, 3 and 4.

## 2026-12-24: core `17c0930` is in, with the helper thread

- Angelo's yes for `17c0930`, and for nothing newer (`c4d2e9f`'s VS screen preparation waits for its suite). `integrate/qwen` and `main` were moved forward to it; the submodule is there.
- `Helper` in `vita/source/console.h`: core 1, priority 92, before the picture thread's 96, as measured below. `HELPER=1` gives `tools/play` and `tools/view` one too.
- The log names the fighters' files and the stage when a fight begins (`honmaru::Fighters`, `tools/script.h`), for `docs/CORE-REQUESTS.md`, 3.
- **Verified on the PC**: ten stages, five pictures each, the same with the helper and without. **In Vita3K**: a fight runs, the files 9 and 65 are named as asked for. **Not verified**: this build on the console (its timing copy ran there).
- Built as `8ad94ece` in `build/merged`. On the console: `e94611be`.
- Next: the times of the two entrances with this build, and the files, to the core's agent.

## 2026-12-24: the VS screen's textures on the console: they work, half of them come too late

Build `aaaeccb7` (core `c4d2e9f`, helper on core 1), the light fight, one run each (`build/console/run-prep-on`, `run-prep-off`; off: the renderer passes `prepare` over, the core still makes its meshes). **Verified**:

| | `prepare` on | off | `17c0930`, without any of it |
| --- | --- | --- | --- |
| a fight's first picture, textures | 72 in 22.1 ms | 144 in 43.4 | not logged |
| that picture, picture thread | 87.2 ms | 104.2 | 100.3 (worst of its second) |
| the same, GS thread | 76.1 | 112.5 | 114.2 (as above) |
| the same, game thread | 170.5 | 169.8 | 242.5 (as above) |
| VS screen, 195 frames: picture thread | 1.14 ms, worst 9.8 | 0.69, worst 10.3 | |
| VS screen: game thread | 9.87, worst 75.6 | 9.97, worst 75.8 | |
| VS screen: fields over 18 ms | 23 | 24 | |

- So the textures cost the VS screen nothing that is seen. Its long frames (63, 55, 76 and 48 ms of the game's thread) are there either way.
- **Only 112 calls came, against 246 in Vita3K.** Cause, **verified on the PC** by letting reads end later (`LOADS=5`, 110 calls): the VS screen is over before four models a frame are through; no fighter is passed over. With eight a frame all 255 come, with those late reads too. `docs/CORE-REQUESTS.md`, 2.
- What the other 65 ms of the first picture are is **unknown**.
- On the console now: `e94611be`, without test files.

## 2026-12-24: a fight's textures during the VS screen (`Painter::prepare`, speed/core `c4d2e9f`)

- **Not merged.** The port's own part waits in `build/prep/port.py` (not in git; it changes a tree of this repository): `Recorder::prepare`, which enters a texture as if it were drawn, and the helper on core 1 at priority 92.
- Timing copy `build/prep/src`, build `build/prep/ready` (`aaaeccb7`): the frames of the VS screen and the first pictures of a fight, on the three threads; `prep.txt` with a 0 on the card makes the renderer pass over `prepare`.
- **Verified on the PC**: 18 pictures of the VS screen, the fight's beginning and the fight are the same with `prepare` and without.
- **Verified in Vita3K** (its times say nothing of the console's): 246 calls in the VS screen; the first picture has 24 textures left to make, 144 without.

## 2026-12-24: the fourth core works, and is worth no more than core 1

Build `1f8a42b5` (core `17c0930`), with the user's CapUnlocker plugin; the helper at priority 92 on either core. Averages in ms, **verified**, one run of each fight (`build/console/run-fourth-heavy`, `run-fourth-light`):

| | heavy: none | fourth core | core 1 | light: none | fourth core | core 1 |
| --- | --- | --- | --- | --- | --- | --- |
| whole field | 30.31 | 26.71 | 26.60 | 23.62 | 22.51 | 22.39 |
| `Game::step` | 19.93 | 17.84 | 17.32 | 13.87 | 13.68 | 13.67 |
| `draw_frame` | 8.07 | 6.57 | 6.37 | 6.27 | 5.15 | 4.57 |
| helper, a job | | 3.19 | 2.41 | | 2.61 | 2.18 |
| from asked to begun | | 0.32 | 0.04 | | 0.32 | 0.05 |
| the game waits, a field | | 1.22 | 0.35 | | 0.74 | 0.19 |
| picture thread, giving | 13.91 | 13.40 | 15.87 | 16.43 | 16.41 | 18.52 |

- On the fourth core a job begins later (up to 3.8 ms) and takes longer; why is **unknown** (the system's own threads are there: a guess). In return the picture thread is left alone. In the whole field the two are the same.
- **So**: the helper goes to core 1, above the picture thread, which needs no plugin. The fourth core is for a second helper, if the core has more work to give; without the plugin the change of core is refused and can be seen.
- Not merged; the submodule waits for the core's agent.

**The textures' build `e94611be`, played by the user** (`build/console/run-e94611be`): a fight's first picture 135 textures in 41 ms and 266 in 47 (112 in 97 ms before, `6894d119`); no other picture over 60 ms in two fights.
**The two intros**: the game's routines go from 13 to 28 ms a frame between them, the drawing from 10 to 13: `docs/CORE-REQUESTS.md`, 3.

## 2026-12-24: the core's helper thread, timed on the console: above the picture thread

Build `3276b8c6` (core `17c0930`, helper on core 1). Averages in ms; logs `build/console/run-helper-heavy` and `run-helper-light`. **Verified**, one run of each fight:

| | heavy: none | below | above | light: none | below | above |
| --- | --- | --- | --- | --- | --- | --- |
| whole field | 30.36 | 30.26 | **26.60** | 23.39 | 23.66 | **22.92** |
| `Game::step` | 19.89 | 20.08 | 17.35 | 13.40 | 13.24 | 13.50 |
| `draw_frame` | 8.10 | 7.98 | 6.36 | 6.06 | 6.66 | 4.87 |
| helper, a job (two a field in the heavy fight, one in the light) | | 4.28 | 2.42 | | 1.13 | 2.00 |
| from asked to begun | | 3.47 | 0.04 | | 8.29 | 0.05 |
| the game waits, a field | | 3.27 | 0.36 | | 0.70 | 0.18 |
| picture thread, giving | 13.77 | 12.95 | 15.77 | 14.15 | 14.05 | 16.17 |

- **Below is no use**: the picture thread holds the helper up in the middle of a part, and the game waits 5 to 13 ms when that happens. Above, the picture thread gives up some 2 ms, which it has.
- The light fight has no cloth for the helper, so `Game::step` gains nothing there.
- Core 3 is idle for 23 of 30 ms (heavy) and 18 of 23 (light). The user has the CapUnlocker plugin, said to open it to games. Build `1f8a42b5` (`build/helper/ready4`) compares none, the fourth core and above. In Vita3K, without the plugin, the system refuses
  the core (0x80028025) and the helper stays on core 1: so a port can try it and fall back. **Not verified**: the fourth core on the console.
- On the console now: `e94611be` (the textures' build), without test files.

## 2026-12-24: a build that times the core's helper thread (speed/core `17c0930`)

- **Not merged**: the submodule stays at `64530df` until the core's agent says so. The timing copy is `build/helper/src` (not in git), its build `build/helper/ready`.
- **`Platform::helper()`**: a thread of its own on core 1, 256 KB of stack, priority 100 (below the picture thread's 96) or 92 (above it). The card's reader can't serve: it may be at a read.
- **The timing**: one fight, by turns of 60 fields without a helper, with it below, with it above, 8 or 9 turns of each, so that the three see the same fight. `Game::step`, `draw_frame`, the helper's jobs, how late they begin, the game's waits, by job (stage, cloth).
- **Verified on the PC**: nine pictures of the heavy fight and eight of the light one the same with a helper thread and without; the thread sanitizer finds no race in either, with `T4R_ONE_GAME` (one state for all threads, as on the console).
- **Verified in Vita3K**: both fights run to the end and write their tables. In the light fight only the stage's job comes, no cloth. Its times say nothing of the console's.

## 2026-12-24: a new view's textures without the pause

- **What is seen of the pause**: a fight's first five pictures are black (PC, story's fight, frames 976 to 980), so the 112 textures of the first hardly show. The 61 some seconds later, with a new view, do.
- **Changed**: a texture is drawn at once with its first level alone; the smaller ones, which I take to be most of the work (**inferred** from the code), follow, for 3 ms a picture at most (`Screen::smaller`).
  For some pictures a new texture can sparkle in the distance. The choice of the smaller levels' texels goes through the vector unit (`Shaper::nearest`).
- **Verified**: 400 textures the same as the plain way's, on x86 and with the vector unit on ARM (`tools/texels_test.cpp`). In Vita3K a fight and the rankings ran 75 s, no picture over 60 ms, textures whole in the two pictures looked at. **Not verified**: the time on the console.
- Loading them before the fight needs the core: `docs/CORE-REQUESTS.md`, 2.
- The log has a line a second in fights now, to see the intros.
- Built as `e94611be` in `build/textures`. Not on the console.

## 2026-12-24: 6894d119 on the console: the chip is waited for no more

- Installed and started with Angelo's yes; the log has 50 s (`build/console/run-6894d119`). Shadows and the sword's speed are fine (Angelo).
- **The wait for the chip is 0.0 ms** in all six samples of the fight, 28 to 38 fields a second, 930 to 1,140 draws, 960x544. In e512dda5's fights it was 0.3 to 25 ms. Not the same fights, but none of those had it at nothing.
  That the shadows' new place did it is inferred from the time.
- **The game's thread is the limit alone**: 33 to 36 ms, routines 21 to 23, drawing 11 to 13, waiting for nobody. The picture's thread has 16 to 17 ms, the GS's 17 to 20 with the sound in it.
- **So the split of the drawing's preparation is worth more than the timing entry below says**: the picture's thread had 34 ms then and 16 now. What `draw_frame` loses, a frame can gain, until some 20 ms.
- **CPU load at 100 %** (Angelo, in fights): fits core 0, 5 % idle in the timing run. Under 60 fields a second the game's thread never rests. Cores 1 and 2 had 51 and 40 % idle then.
- **The pause as a fight begins, this side's part**: the textures. 112 of them took 97 ms of a picture's 150, 61 took 37 of 79; programs: none.
- **The player's intro at up to 45 fields a second, the opponent's at some 25** (Angelo): **unexplained**. Counted on ARM (story's fight, frames 1020 to 1300): 7.3 to 7.8 M instructions a frame in Kazuya's intro, 6.5 to 7.1 in Yoshimitsu's, 8.6 to 8.8 in the fight.
  So it isn't more instructions; waits for memory are the next suspect. The log's samples of 5 s are too long to show it.

## 2026-12-24: the shadows go before the picture

- **Before**: each fighter's shadow is drawn into a buffer of its own in the middle of the picture; the chip works by tiles, so to leave the picture and come back writes all of it to memory and reads it again. Twice a frame.
- **Changed** (`Recorder::shadows_first`): what fills a target of its own, all of it anew and from no other target, goes first; the first of two shadows gets another target (384 by 622, 0.9 MB more of video memory).
- **Verified (PC)**: 50 pictures of ten stages, frames 500 to 900, the same to the byte; the picture is entered once, not three times (7 scenes a frame are 5, 5 are 4).
- **Not verified**: the gain on the console. Without shadows at all the chip took 9.7 to 11.5 ms less there; how much of that were the ways out and back is not known.
- **The pause as a fight begins**: on a PC one picture has 1.4 million new texels and the new programs all at once. The game's thread also takes up to 224 ms at once then (the core's), the GS's up to 96. The log now has a line for each picture over 60 ms
  ("picture: a slow one"), with the time for textures and for programs apart.
- 16 programs that the console had met are in `vita/programs.txt` now.
- Angelo on e512dda5: all but the black polygons works.
- Built as `6894d119` in `build/shadow`; on the console since then (the entry above).

## 2026-12-24: e512dda5 on the console: no collapse, the game's thread is the limit

- Installed and started with Angelo's yes, all test files deleted; played by hand, three fights in 220 s (`build/console/run-e512dda5`). No crash.
- **The collapse did not come back**: 20 to 33 fields a second inside the fights, 5 to 7 scenes in every sample (one each 5 s). Which fighters played isn't in the log, so that the sword was among them is not verified.
- **Black polygons: still there** (Angelo). So the depth's rounding was not the cause, or not all of it. **Put off by Angelo**: "for now let's just ignore them".
- **The limit** (core `64530df`): the game's thread, 35 to 49 ms in most of the fights, of it routines 20 to 25 and drawing 15 to 18; it waited 0 to 7 ms for the others. The picture's thread with its wait for the chip came to 24 to 41 ms,
  the GS's to 17 to 40. All three are over 16.7.
- As fights begin single pictures still take 100 to 379 ms, in the second and third fight too: **unexplained**, and not only programs made for the first time.
- The heap grew from 126 to 148 MB over the three fights (`docs/CORE-REQUESTS.md`, 1; the core of `7d22a5d` has a cure).

## 2026-12-24: Yoshimitsu's sword brought a fight to 0.3 pictures a second

- **Angelo's report** (console, the timing build of the entry below, a story's fight against Yoshimitsu, played by hand): slower and slower, then 1 picture a second; "related to yoshimitsu sword". The log (`build/console/run-timing-light/one-fps.log`):
  208 to 544 scenes a picture where there are 5 to 7, some 5 ms each.
- **The cause (verified, PC)**: the sword's trail has the picture behind it for a texture. All its pieces see the picture from before the first (the core gives them one texture), but this renderer copied the whole screen again for each piece: 592 scenes at frame 1800
  of that fight, with the core of `64530df` and of `7d22a5d` alike. Not the core's fault, and older than the timing build.
- **Changed**: one copy for all that has the same texture (`Draw::again`), and such pieces go on in one draw. 592 scenes are 9 now.
- **Verified (PC)**: the places that changed are nearer to the exact picture than before in each of the four frames where there were any (1880 to 2000); ten stages without a sword are the same to the byte. Built for the Vita: `e512dda5...` in `build/sword`,
  with the core of `64530df` and the depth of two entries below. **Not verified**: the console.
- That log also has pictures that took 527 to 768 ms from 60 to 79 s, as the fight began: **unexplained**; programs made for the first time are the likely reason (inferred).
- From 80 to 89 s, in the same fight without the trail: 27.4 to 27.7 fields a second, the game's thread 25 ms.

## 2026-12-24: the core of `7d22a5d` timed on the console

For the core's agent, asked for and allowed by Angelo. A throwaway build (`bc4ac461...`, in `build/timing`, not in git): this repository at `c94e641`, the core at `7d22a5d` of `speed/core` with timers around three calls. Nothing is merged.
**Nothing here had to be adapted** for it to build and run.

- **Settings**: processor 444, its bus 222, chip 222, its bus 166; 960x544, wide, whole textures, MODELS on meshes (`models 0`), no `profile.txt`, `chip.txt` or `flash.txt`, `HONMARU_PROBES` off.
- **The heavy fight**: started in mode 2, kind 1 at field 230, stage 0, files 9 and 65, cross held. Fields 800 to 1800, 1,000 of them, mode 4 all the while; log in `build/console/run-timing-heavy`. ms a field:

| | average | worst (field) |
| --- | --- | --- |
| 1. `Game::step` | 21.84 | 25.42 (1360) |
| 2. `fight::draw_frame` | 9.23 | 12.45 (923) |
| 3. `chain`, both lists, on the GS thread | 15.96 | 32.12 (828) |
| 4. GS thread, all, 3 in it | 17.64 | 33.52 (828) |
| 4. the same without the sound that interrupts it | 15.00 | 28.80 (828) |
| 5. Sound | 5.31 | 7.81 (830) |
| Picture thread, giving the draws | 15.79 | 26.21 (1082) |
| Picture thread, waiting for the chip | 18.62 | 25.16 (1553) |
| 6. Game thread at work, 1 and 2 in it | 33.50 | 42.12 (1379) |
| 6. Game thread waiting for the others | 1.68 | 13.58 (829) |
| 6. Whole field | 35.28 | 49.28 (830) |

- 28.34 fields a second. 3 may have some of the sound's time in it, as it runs on the same core. By 200 fields: step 21.3 to 22.8, `draw_frame` 10.5 falling to 7.9, `chain` 21.0 falling to 11.1.
- **Threads**: the game on core 0; the picture and the readers on core 1; the GS and the sound on core 2, the sound first.
- **Memory**: heap in use 122,603 KB at field 800, 125,448 at 1800; 71,680 KB nobody's at both. No block of sound late, no crash. How the picture looked on the console: nobody has said yet.
- **Not comparable with the log of `5fe901e`**: another fight, and another renderer. Nor with 4233ae4a's: played by hand, with `flash.txt` on.
- **Free time** (the kernel's idle clock, the same 1,000 fields): core 0 5 %, **core 1 51 % (18.3 ms a field)**, core 2 40 % (14.4 ms), core 3 76 %, but that one is the system's.
  For a small worker core 1 is the place, behind the picture thread (its priority is 96: a larger number). Where in the field the free time lies was not measured.
- **What it would bring (inferred)**: at best some 4.6 ms of the game thread, half of `draw_frame`. But the picture thread with its wait for the chip takes 34.4 ms of the field's 35.3: until that is shorter, a faster game thread gives about one ms.
  `Game::step` alone is over the 16.7 ms of 60 a second.
- **The light fight** (a story's): not measured. The buttons from `pad.txt` came at the wrong moment and the game stood in the character select: 59.8 fields a second there, the game's thread 7.8 ms.

## 2026-12-24: 4233ae4a on the console; depth without its rounding

- **Black polygons** (Angelo): still in the airport with 4233ae4a, none in the jungle. So the scissor was not the cause. `flash.txt` kept two pictures (pictures 6904 and 7886), 14 places each: neither shows one, they look like moving fighters.
  No texture was made or dropped in either. The cause is **unknown**.
- **Counted (PC, a grid of 120 by 68 places)**: the airport has 4 to 221 places a picture where two solid surfaces are less than 2 of the GS's depth steps apart, the jungle 0 to 5. **Calculated**: our depth was off by 0.4 steps on average and
  2.0 at most, as it went through OpenGL's -1 to 1. That the console's polygons come of this is **inferred**.
- **Changed**: z over w is the depth itself (`Screen::plain_depth`): off by 0.006 to 0.26 steps on average, by how near it is. **PC**: as near to the exact picture as before (stages 0, 1 and 5), ten stages differ in 108 pixels at most.
  A PC never showed the black polygons, so it can't show them cured. In the timing build of the entry above; whether the polygons are gone there is not known yet.
- **The chip's time on the console** (4233ae4a, "cost:"): the airport 40.4 ms with 849 draws, nothing drawn 4.6; a second fight 54.4 ms with 941. The run before had 72.7 with 868, in another scene: the scissor's gain can't be read from these exactly.
  In the second one all in a small corner takes 17.8 less and nothing tested 11.1 less. One group of 43 to 47 draws takes 15.5 and 16.5 ms: the one with the shadow maps, 9.7 to 11.5 without them. That is the next thing to look at.
- The fights ran at 17 to 21 pictures a second with `flash.txt` on, which waits for the chip each time: not a speed to compare.

## 2026-12-24: where the chip's time goes: a scissor nobody asked for

- **Measured on the console** (c3d8920d, `chip.txt`, one fight, 868 draws, 960x544): the picture takes 72.7 ms when the chip is waited for. One small texture in place of all: 0.8 less. All of it in a corner of 32 by 32: 4.4 less. Nothing drawn: 8.8.
  It goes by the draws, some 85 us each, but 43 of the same kind take 0.5 ms together.
- **The cause (read in vitaGL's source; that it is most of the time is inferred)**: `glDisable(GL_SCISSOR_TEST)` was called after each change of program. vitaGL takes every such call for a change and draws a shape over the whole target.
- **Changed**: the scissor is set when it is another. **Counted (PC, ten stages, frame 800)**: 7 to 9 times a frame; the program changes 254 to 1,161 times, and it was set at each of them. **The pictures are the same to the byte** (ten stages, frames 500 and 800).
- **Not measured yet**: the gain on the console. In that fight the game's thread took 45 ms too (its routines 31, its drawing 14) and nobody waited for the chip: there the pictures a second will not rise by this alone. In the fight before (bb15fee0) the game had waited 9 to 18 ms a frame.
- **An epilogue plays on the console** with the larger heap: films 21, 22 and 5 in that run, after a fight.
- **Black shapes for one frame** (Angelo, the airport most, on the console): not on a PC in 222 pictures in a row of stage 0 (frames 330 to 440 and 560 to 670). Cause **unknown**. `flash.txt` on the card keeps such a picture (`flash<n>.rgba`, eight at most) and
  logs what was drawn and which textures were new (`Screen::flashes`). That it catches them is not tested: there was none in Vita3K. It waits for the chip at each picture and reads it, so times taken with it do not count.
- Built as `4233ae4a` in `build/clip`; on the console since then (the entry above).

## 2026-12-24: the memory grows in the core; a tool for the chip's time

- **A second crash of bb15fee0** (console, the intro after the demos, 836 s): the same `std::bad_alloc` as a film starts, 174,598 KB of the heap in use. **The larger heap of the entry below only puts it off**: the heap grew all the way, 84 to 154 MB.
- **Verified (PC, no renderer)**: the core's meshes and images stay for good, 43 to 141 MB in 55,000 frames of demos. Written down for the core's agent in `docs/CORE-REQUESTS.md`, 1.
- **`chip.txt` on the card** (`render/chip.cpp`, `Screen::cost`): 200 pictures into each fight one picture is drawn again and again, each time with something left out, and by the first so many of its draws; the times are in the log ("cost:"). The picture stands
  still for that long. `tools/view --cost N` is the same on a PC. **Verified** to run through in Vita3K, the fight going on after it. **Its numbers from the console are not there yet**; nothing of the chip's work is changed before them.
- **The pauses** of up to 200 ms in the entry below: 60 to 165 s, in the character select (mode 6), a fight (4), the main menu (2) and the options (3). The times at 649x368 there were taken during them.
- **Later (Angelo)**: the films smaller still.

## 2026-12-24: bb15fee0 on the console: faster, and out of memory at an epilogue

- **Angelo's test**: the select and the VS screen are much smoother; fights at 22 to 25 fields a second, some 7 more at a lower resolution.
- **The crash** (console, `film 2` after 215 s; from the crash dump): `std::bad_alloc` in `CardFilm::take_picture`, 1.1 MB asked for, 25,662 KB free in the heap but in smaller pieces. The picture thread's fault in `sceGxmEndScene`, which the dump names, came of the
  program giving up. The heap was at 162 MB of 176 just before. That the title's films (28 MB, in it since this build) brought it there is inferred.
- **Changed**: the heap has 240 MB in place of 176 (the console had 161 MB outside it before the graphics took 24; the log now says what is left). A film without memory for a picture ends, and the game goes on.
- **Verified (Vita3K)**: the first film plays with the new heap, 95 MB left over; with the failure forced at its 90th picture the film ends and the game reaches a fight. **Not verified**: an epilogue on the console with it.
- **What limits a fight now** (console, 960x544, its last 70 seconds): the picture 13 ms, then the chip 29 to 33: some 45 ms, against 27 to 35 for the game and 14 to 15 for the GS. At 649x368 the chip has 4 to 11 ms left and the game is the limit.
- **Unknown**: from 60 to 165 s of that log all threads stood still for up to 200 ms at a time, in the menus too; it stopped by itself. Whether the heap goes on growing over a long session.
- The core's full suite at `64530df`: 1,592 of 1,594 pass, and the two known ones fail.

## 2026-12-24: who does what; the title, the fight's start, the fog

- **Angelo's decision**: all of `core/` belongs to the agent on `speed/core` now; this side keeps honmaru-vita, its renderer, the packer and the title's film. Wishes for the core go to that agent; what this renderer relies on is in
  its `docs/dev/PAINTER_CONTRACT.md`. `speed/core` is merged only after its OK. The submodule is at `64530df`.
- **The title**: its film comes decoded from the packer (`title.bin`, `docs/PACK.md`), 36.6 to 1.5 million ARM instructions a frame (counted). **Vita3K**: 59 fields a second, 23 to 41 before. **The files have to be copied to the card too.**
- **The fight's start**: the core works out the first poses when they are read: that frame has 80 million ARM instructions, about 670 before (counted). Vita3K, on a busy machine: 1,413 to 752 ms at most.
- **What a pixel costs, by stage** (PC, frame 800, a build that counts in place of colours): drawn 15.5 times on stage 6, 10.0 on 3, 9.9 on 9, 9.6 on 1, 4.2 on 0. Stage 6 has 12.6 see-through and 0.36 with an alpha test: ten layers are the fog's clouds, 129 sprites in two draws.
  Stage 3 has 6.2 with an alpha test, 1 has 4.0, 5 and 9 have 3.1 to 3.2.
- **Two draws in one**: a tested surface was drawn for what passes and again for what fails; where both put out the same and leave no other depth it is one draw without a test now. Tested draws: stage 1, 92 to 62; 3, 792 to 754; 5, 368 to 312; 9, 146 to 102.
- **Clouds and sparks with a whole picture each** have no limits for their texels any more, so the chip can fetch them before the program runs.
- **Verified (PC)**: ten stages, frames 500 and 800: the same to the byte but for 12 pixels of stage 0, up to 80 of stage 6 (by 1) and 398 of stage 2, whose spray is nearer to the exact drawing now. Stages 1 and 6 run in Vita3K without an error.
- Built as `bb15fee0`; on the console since the same day.
- **Unknown**: the chip's time for all this on a real Vita. There is no log of stage 6 from it.
- **Left**: the fog at a lower resolution, if a log says that it needs it; surfaces whose tested part alone leaves its depth (stage 3) are still two draws with a test.

## 2026-12-24: the game's reads go on beside it

- `CardReader` (`vita/source/console.h`): the game's own reads of the card on a thread of core 1, in pieces of 128 KB. The core with it: `J9: let a port read the disc beside the game`, and `speed/core`'s cheaper maths.
- Why: on the character select every move of the cursor reads 1.35 to 1.6 MB; the log of `06a7edcf` has frames of 150 to 280 ms of the game thread's there. The VS screen loads through the same routine (Angelo: a big drop there too).
- `PackSource` holds its lock only for pieces that are packed or kept: the music's reads don't wait for a whole load. **Verified (PC)**: four threads, 1,600 reads, no byte wrong, nothing from the thread sanitizer.
- `LOADS=n` (with `LOADS_FROM=frame`) makes `view` and `play` get their reads n polls late; `play --slow <us>` names the frames that took longer. What came of it is in the core's HANDOFF.
- **Vita3K**: select with constant moves, VS screen and fight run through. No gain shown there: the PC's disc is fast. **Unknown**: the gain on the console.
- Built as `fee0ca41...` in `build/ready`. **Not on the console**: it needs Angelo's yes.
- The long frame as the fight starts (1.4 s in Vita3K, 2.1 s on the console before) is calculation, not reading: the entry above.

## 2026-12-24: the chip lights, mirrors and throws the parts too

- Programs for what is lit (light 2), mirrors (looks 1, 2, 3 and 7), thrown shadows and silhouettes; normals in the corners' spare words, `Frame::lamps` for the rows. Still by the processor: the moving lit ones and parts cut near the eye.
- **Verified (PC)**: the fight of stage 0, frames 800 to 820: 26.0 to 22.2 million ARM instructions; corners placed by the processor in frame 900: 5,847 to 492. `check`: 48 of 48 clean.
- **Compare with `view --no-meshes` (the exact drawing), not with the build before**: stage 9's floor slots were dark in `06a7edcf...` and ought to shine; stage 0's runway had white dots. Pixels more than 24 off at frame 800, stage 9: 4,258 to 1,047.
- **Verified (PC)**: a count of layers up to three left two of stage 9's at the very same depth; with a console's rounding put in, 2,516 pixels changed, 4 now that repeats of one surface are counted by themselves. Layers closer than a step (0.25) broke stage 4.
- 44 programs more: the first start has to compile them. **Unknown**: whether the Vita's compiler takes them all, and what they cost the chip.
- **Shadows** (ztst 3) are thrown twice on the same ground and count on the second one failing there: always the same step, or they come out too dark (the exact drawing told; `3a10379e...` had it wrong).
- **Vita3K** (Angelo, 2026-12-24: "you can use vita3k for now"; stages 0, 3, 4, 9 and 11, in folders of their own): all 99 programs compile, the check finds 0 wrong, the pictures are right. Its times say nothing about the console's.
  `profile.txt`'s pictures: every second one is black, in the builds before too; it is how they are read (**inferred**).
- **The freeze two seconds into the first fight** was the models' check (5.5 s on the console, 3.5 in Vita3K): only with `check.txt` on the card now. **Verified (Vita3K)**: no check in the log. Left there: one frame of 0.87 s of the game thread's as the fight is loaded.
- Built as `8e6c9600...` in `build/ready` (`f8d86463...` is the same with the check). **Not on the console**: it needs Angelo's yes.

## 2026-12-24: where the GS's time was, and the first of it gone to the chip

- **Verified (console, `d721ecb4...`, started with Angelo's yes; it runs)**, a fight on stage 0: of the GS thread's 59 to 63 ms, some 40 are 180 parts **placed by the processor**, 15 to 19 the 950 whole meshes. The sound takes 12 of all that in between.
  100,000 reads in the second cache take 10 ms, 100,000 counts shared by threads 11.
- What is placed there (**verified**, PC, a frame's mean): stage 0: fighters' things of two bones, 2,100 of some 3,050 triangles. Stage 3: mirrors, 3,750. Stage 9: mirrors, 174 parts and 1,250.
- **Things of two bones are drawn by the chip now**: 64 bytes a corner as they are (`gs::MeshPair`), a program with 126 rows. **Verified (PC)**: six stages, seven pictures each: at most 174 pixels clearly others, none where there are no such things.
  The same fight, frames 800 to 820: 29.1 to 26.0 million ARM instructions.
- **Next**: the mirrors (looks 1 and 7), the lit parts of stages, the silhouettes.
- **On the console** (`06a7edcf...`, copied and started with Angelo's yes, `build/console/run-06a7edcf/`), the same fight: the GS thread 42 to 44 ms where it took 57 to 60; what is placed by the processor 21 to 24 where it took 37 to 42 (**verified**, the log).
  Still 15.7 to 17.2 fields a second: the game thread's 58 to 63 ms hold it (routines 34, drawing 24 to 28). How the fighters look there: not yet said by Angelo.

## 2026-12-24: asking the console where its time goes

- **Crash, the agent's fault** (`a3f4b54e...`, started with Angelo's yes): ScePerf, the processor's own counters. The dump has the game thread at address 0, called from the counters' first use (**verified**): its calls lead nowhere on
  this console, and whether the module had loaded was not looked at. ScePerf is out again.
- **Verified (console)**, before that: the processor is at 444 MHz; a read from the far memory takes 0.28 us (some 120 cycles), one in 16 KB 0.016; 4 MB are written in 7.6 ms.
- `vita/source/counters.h` now: each thread's time at work against the clock, by `sceKernelGetThreadInfo`, a line every 60 frames. At the start also the second cache's reads and what a count shared by threads costs.
- The core's timers cover the models' way through the GS, where some 45 of 57 ms were in no part.
- Built as `d721ecb4...` in `build/ready`, without ScePerf in it (**verified**, its symbols). On the console since, with Angelo's yes. `46a0720b...`, the one that ran, is in `build/ready-46a0720b`.

## 2026-12-24: the models are whole, and why the stages flickered

- **The bones' numbers whole: the fighters are right on the console** (Angelo, `04e51052...`). The console's own check in `build/console/run-04e51052/`: 28 draws, 1 pixel off.
- **The flicker** (Angelo: only where stages are drawn as meshes). The console's picture of a moment and Vita3K's of the same differ in whole layers: the sky's clouds and a lit window were missing on the console (**verified**).
  All of the sky is at depth 0 and see-through layers lie at one depth; the chip's rounding, another for each program, lets one or the other win (**inferred**).
- **Verified (PC)**: with such a rounding put in (`build/t/noise.sh`, six stages, seven pictures each), up to 265,741 pixels of a picture were wrong; now at most 958. Without it, at most 1,772 differ from before.
- **The change**: the sky leaves no depth and lies half a step before nothing; a see-through layer over one that has left its depth goes a quarter of a step nearer.
- **On the console** (`46a0720b...`, copied and started with Angelo's yes, 2026-12-24): "flicker is fixed" (Angelo). The program before is in `build/console/before-46a0720b/`.
- **The console's times** (`04e51052`, stage 0): 15.7 to 17.2 fields a second; the game 58 to 63 ms (routines 33 to 37, drawing 23 to 28), the GS 33 to 58 (almost all of it "geometry"), the picture 12 to 23. 16.1 million instructions a frame
  don't explain that by themselves.
- **Vita3K** only when Angelo says so; allowed "for now" since 2026-12-24, after a stop the same day.
- **Another agent** works on the core's speed in `../tekken4-decomp-speed`, branch `speed/core`. The GS and mesh side stays here.

## 2026-12-24, later: only the fighters are torn; the bones' numbers

`3b5f9310...` was put on the console and started with Angelo's yes (for that time only). Its check stopped at once, for want of memory (its own fault), but kept the picture: `build/console/run-3b5f9310/check0.png`.

- **Seen there** (**verified**, one picture of one fight): the stage, the people behind and the 2D are whole. Of the fighters some pieces are whole, others long upright strips, one fighter is missing. 358 pixels of
  522,240 are others when the chip is waited for after each draw: not something that still changes.
- **Inferred cause**: the bones' numbers in the program. They came as fractions (`* 765 + 0.5`), 3.5 for the second bone, to be cut to 3 by `int()`; the console's compiler is asked for quick whole numbers, and a chip
  that rounds takes the next row for some bones and not for others. `sh2-vita` (same vitaGL, same compiler options, whole characters on the console) gives them as whole numbers. Now so here: `GL_FALSE`, `* 3.0`.
- **The check** uses what the meshes' and the order's memory leave free, so it needs none. **Verified** on the PC as before; pictures of the four MODELS the same as before.
- **The program the console had compiled**, read back with Vita3K's `-s` (**verified**): the bone's number is multiplied, a half is added, and it is packed to 16 bits with nothing cut off before. What the chip's packing does
  with 3.5 is **inferred**: Vita3K cuts, so it can't show the fault.
- **Vita3K** (Angelo asked for it, 2026-12-24; `build/t/v3k.sh`, not in git, a folder of its own): the program runs, 59.9 fields a second. Both the old bones and the new are right there, 28 draws each, no pixel off.
- **Straight into a fight**: `fight.txt` on the card, "kind stage file file" (`1 0 9 65`: the computer against itself). Take it away for the game to begin as always.
- **On the console** since 2026-12-24: `04e51052...` (the bones whole, the check, `fight.txt`), after Angelo's yes for this copy; both read back the same. Not started by the agent. The program before is in `build/console/before-04e51052/`.

## 2026-12-24, morning: still torn; the console is to say why

Angelo played `6078c7be...`: "definitely an improvement, but the meshes are all still broken". The log (`build/console/run-6078c7be/`), MODELS at MESHES at the end:

| A fight, by five seconds | Pictures a second | The game's thread | The GS's | The picture's | Then the chip |
| --- | --- | --- | --- | --- | --- |
| MESHES (14,100 to 21,400 triangles of meshes) | 27.7, 23.3, then 14.6 to 15.6 | 35 to 53 ms | 24 to 68 ms | 11 to 23 ms | 12 to 18 ms |
| the first fight, 5,700 to 9,000 of meshes, the mode not known | 10.8 to 17.2 | 36 to 78 ms | 58 to 93 ms | 11 to 15 ms | 0 to 5 ms |

No crash dump is newer than the program (the last is of 2026-12-23, 23:04).

- **Not the cause** (**verified** as far as said): `-pthread`, the lists at 32 bytes, vitaGL's pool at 64 and `SAFE_DRAW` were all in it. The pack: the same size on the card, and STRIPS draws right from it.
  The programs the console compiled (126, fetched): every input and constant where vitaGL looks for it (`build/t/gxp.py`). vitaGL's indexed draw, attributes and constants, read through: nothing found.
- **Tried and taken back**: the depth turned round (nearest at z = -w). On the PC up to 12,193 wrong pixels on stage 9 instead of 3,863: far layers fall together.
- **New: `Screen::check`** (`render/check.cpp`). Once a start, 40 pictures into a fight with fighters and a stage as meshes, the console draws up to 14 of each one at a time, reads them back and compares them with
  the place the processor finds; then the same in order, without depth, with the depth turned, with the bones by the processor, all by the processor. The log's `check:` lines have the counts; `check0.rgba` and `check1.rgba`
  the whole picture as always and with the chip waited for after every draw, `wrong0` to `wrong5` (240 by 136) the first wrong ones: right in blue, the chip's in red.
  **Verified** on the PC (`view --check <frame>`): no pixel off in stages 0, 3, 6 and 9; with the bones broken on purpose, and with the stage's w broken, it says so and "by the processor" is right.
- **How to read it**: right one by one but torn in `check0`: the chip gets something while it still changes. "In order" mends it: the reading of the shared corners. "Without depth" or "turned" does: the cutting.
  "Bones by the processor" does: the bones in the program. Only "all by the processor" does: the division by w.
- Built as `3b5f9310...` in `build/ready` (`6078c7be...` in `build/ready-6078c7be`), core `b50b301`. **Not on the console.** It draws as the one before.

## 2026-12-24, 03:00: the core with native drawing

Built, `eboot.bin` `6078c7be...` in `build/ready`, with the core's `b50b301`. **On the console** since 2026-12-24, 02:51, with `backdrop.bin`, after Angelo's written yes (for this copy only); both read back the same,
nothing started or closed. **Not played yet.** The program before it (`a35847f3...`), its log and settings are in `build/console/before-6078c7be/`. It takes the place of `fdfa3c5a...` (now in `build/ready-fdfa3c5a`), and
needs `backdrop.bin` too. The pack stays as it is.

- **What is new**: a fight's stages, fighters, cloth, people, shadows, effects and fog come from the core as meshes and triangles with materials; no display lists' geometry, VU1 or GS memory for them
  (the core's `docs/specs/native_scene.md`). Everything of the two entries below is in it as well, none of it seen on a console: `-pthread`, the lists at 32 bytes, vitaGL's pool at 64, the select's film.
- **Instructions of a fight's frame** (**verified**, ARM build under qemu, the whole game, frames 1100 to 1120 of the story fight): MESHES 18.3 to 16.1 million. STRIPS, now every model placed by the processor,
  35.4 (1.7 of it the test's own). Instructions are not times: the console's log says those.
- **MODELS' STRIPS** no longer goes through VU1: it is the native way, placed by the processor.
- **Pictures** (PC, stages 0, 6, 9, five frames each, pixels of 522,240 off by more than 24 from the old core's STRIPS): STRIPS at most 20, 12 and 289; MESHES 1,255, 304 and 3,863.
- **The ARM build** gives the PC's sums of RAM, picture and sound in three games (24 points each).
- **Threads**: the thread checker runs now (`play --beside`) and has no report in seven games, after two mended in the core. It covers the game's and the drawing's threads as `play` has them, not the picture's, the sound's
  or the films' on the console.
- `play --measure` with `--stage` ran every frame twice (98f35d5 only); mended in a55a488.
- **Where the instructions are now** (millions a frame): `ee::v4::rows` 2.8 (the game's matrices), `place_part` 1.2, the reverb 0.7, `place_posed` 0.6. **Next**, whatever the console says: the story's painting sent every
  frame (276 KB), the fight's meshes and textures made in its first frame.

## 2026-12-24: native steps for the PS2's, one at a time; the first: all of the fighters

**Angelo's plan** (2026-12-24): the PS2's steps go one by one, each checked against the way it is now; the fight's results stay exact.
Graphics first: models and stages made ready on the PC, a frame sends only bones, camera and lights; textures in the chip's format; each material's state
worked out once; menus and text without PS2 commands; odd effects stay until each has its own. Then what never changes to the PC (the fighters' first
poses next), the sound (samples decoded beforehand; **a simpler reverb is Angelo's to decide**, it could sound different), the fight's maths
(exact, several numbers at once; what is only picture may use the Vita's own). Order: torn models, stages, fighters, textures, effects, each timed on the Vita.

Built, `eboot.bin` `fdfa3c5a...` in `build/ready`, with the core's `604ffd2`. **Not on the console**; it takes the place of `99eaf46a...` below, and needs `backdrop.bin` too.

- **What was in the last log**: with MESHES, 565 of a frame's 1,074 VU1 programs still sent packets: 43 to 68 ms of the GS's 109 to 124.
- **Fighters**: none of their blocks goes through VU1 now (the core's HANDOFF.md). **Verified** (four fights, a PC). 6 to 11 % fewer ARM instructions a frame, the whole game counted.
- **The side turned away** is left out by the chip (`Draw::away`), as VU1 does: not the culling Angelo refused, the PS2 never drew it. vitaGL turns
  front and back round for targets as OpenGL has it (read in its source); **not seen on the console**: if models are inside out there, it is this.
- **Verified** (PC, 12 frames of three fights, MESHES against STRIPS): pixels off by more than 24 fell in 7 frames, by half or more in 5; the same in 1; up in 4 (by 27 to
  188). At most 1,159 of 522,240. STRIPS the same bytes as before.
- **Next**: two bones and silhouettes (60 to 170 calls a frame), then the lit stage parts (up to 137), then reflections and thrown pictures.

## 2026-12-24, 00:15: two crashes explained, new tries for the torn models, the select's film from the packer

Built, `eboot.bin` `99eaf46a...` in `build/ready`, with the core's `01028f2`. **Not on the console.** It needs `backdrop.bin` beside the pack (12.7 MB).

- **What Angelo saw with MODELS** (build `a35847f3...`): STRIPS right but slow; STAGE ONLY: the fighters right, the stage torn; FIGHTERS ONLY: the stage
  right, the fighters torn, faster. So whatever is drawn as a mesh is torn. That **clears the camera's plane**: no fighter's triangle crosses it.
- **The crashes** (two core files, in `build/console/run2/`; `build/t/core.py` reads them): both inside `malloc`'s own lists (`mallinfo` on the game's
  thread, `free` on the GS's): the heap was written over. **Verified** in the program's code: libstdc++ asks whether pthread is linked, it was not, so
  `shared_ptr`'s counts were not atomic and `std::mutex` did nothing, with five threads. Now linked with `-pthread`; **verified** in the new program's code
  that the counts take the atomic way. That this was the crashes' cause is **inferred**.
- **The torn models: two differences between meshes and strips taken away, neither proven to be it.** (1) A draw's list of corners began at any even
  address; now each at 32 bytes, in a list of the frame's own (`Frame::order`). (2) vitaGL's pool for the programs' numbers put them one after the other, so
  a fragment's 8 bytes moved the next draw's matrices off their 16; now each at 64 (`vita/build.sh` changes that line of vitaGL's).
  If they are still torn: what is left is w other than one, the size of the programs' numbers, and the corners' memory.
- The meshes' corners are in the main memory now: the video memory had 3 KB to 4 MB free and pictures ended up outside it.
- **The character select**: 9.1 to 3.2 million instructions a frame, its film from the packer. Next there: `PictureCache::get` (0.9, it sums the pictures' memory every frame).
- **Verified** (PC): eight pictures of the four MODELS the same bytes as before; fight, films and the ARM build's sums the same.
- **The select's film** (PC, **verified**): 700 frames with and without `backdrop.bin`, RAM, picture and sound sums the same in 11 checkpoints; 9 pictures of
  the select the same bytes. The full original-against-port suite says nothing about it: its program has no film code and is the same file as for `7c88f69`.
- **Room** (from the last logs): the heap was at most 106 of 176 MB, the film adds 12.7; corners and lists take 12.4 of the 24 MB pool. Not seen on the console.

## 2026-12-23, 23:55: the lighter build, played; what does not tear the models

Angelo played `a35847f3...`: films smooth with their sound, the change of stage at 60, the same fight scene from 5 to 7 pictures a second to 12 to 15.
**Still wrong**: the models are torn, much flickers, the character select is slow. The log is in `build/console/run-a35847f3/`.

- **Verified** (that log): a fight runs 9.6 to 17.9 fields a second. The GS's thread takes 42 to 103 ms a frame, the game's 37 to 82, the picture's 13 to 26.
  **Two threads are each far over 16.7 ms**: mending the GS's alone would not give 30.
- **The sound is not the GS's main cost**: 18 to 21 % of its frames, some 3 ms a field. The suspect of 22:00 is mostly cleared. The rest of a frame of 72 to 131 ms:
  the VU1 programs 13 to 49 (their packets 7 to 26 of it), the models 14 to 43 (these parts are timed one inside the other: do not add them up).
- **Films**: the first was left after 363 pictures, 95 of them passed over, 13.4 ms to make one, the sound never ran out.
- **The character select** (mode 6): 23 to 29 fields a second, the game's thread 31 to 41 ms, the GS's 1.3. **Verified** (`tools/arm_cost.sh`, FROM=500 N=40
  PAD=230:cross): 9.1 million instructions a frame, 4.6 of them `idec_decode`, the film behind the screen (`core/scene/backdrop.cpp`), and 0.9 `PictureCache::get`.
  The film never changes: next, its pictures from the packer.
- **The torn models: open.** `SAFE_DRAW` did not mend them. Ruled out:
  - vitaGL's pool for the programs' numbers (2 MB, begun again without waiting for the chip): a frame needs 0.31 to 0.44 MB (counted on a PC, frames 980 to 1500);
  - `vglBufferData` freeing our memory, the vertex programs' cache, how attributes are bound, 16 streams at most, memory the processor caches (read in vitaGL's source and the SDK's header);
  - the pictures' memory used again too early: the thread waits for the chip's count of the picture before.
  - **Weakened, not ruled out**: triangles through the camera's plane, which is at z = +w here. kh1-vita has the same depth and says the console's chip cuts there.
- **To know next**: MODELS in the display options, on the console: STRIPS, STAGE ONLY, FIGHTERS ONLY. No new build is needed for it.

## 2026-12-23, 23:36: the lighter build is on the console, not tried yet

- **Verified**: `eboot.bin` `a35847f3...` copied with `tools/console.sh upload build/ready` after Angelo's written yes, and read back the same.
  Nothing was closed or started. **Unknown** until Angelo plays: everything it does there.
- The program that was there (`0e4da47b...`, of 5fe901e) and its last log are kept in `build/console/before-a35847f3/`.
- The new file is 0.6 MB smaller: the code for reads out of bounds is there once now, not in every function (compared by section and function).
- That yes was for this copy only. The next one needs its own.

## 2026-12-23, 22:00: fewer instructions, and a suspect for the GS's time

Nothing here has run on a console. All of it is in the core, but for the log and the tools.

- **`tools/arm_cost.sh`** (new) counts the ARM build's instructions for a fight frame (1100 to 1120, game, sound and GS together), by function,
  under a qemu built once by `tools/arm/qemu.sh`. The PC's counts misled: no division by hand there. It counts, it does not time: no waits for memory.
- **Verified** (that count): 25.76 million instructions a frame before, 18.33 now. The largest cuts: the sound's reverb and voices, PS2 divisions
  and comparisons, divisions in look-ups, transfers to the GS's memory that a later one covers.
- **Inferred, the suspect**: the sound's processor is worked out on core 2 before everything else there, the GS's thread too. Before today it took
  some 5 million instructions a sixtieth of a second, a large part of what that core has. That would slow the GS's frame without showing in any of its parts, and
  would keep the music's reader waiting. It is about 1.2 million now.
- **To read in the next log**: "sound N us" in the five-second line (a field's worth, of 16,683), and "N us, M of them the sound's" in "the GS's frame".
  If M is small, the suspect is cleared.
- **Verified** the same as before (PC): 1,500 frames of a fight and 600 with made-up films, RAM, picture and sound; the sound's old and new code
  side by side on random voices, reverbs, keys and watched blocks, on the PC and on ARM: 0 differences; four numbers at a time on ARM: 3,000,000
  rounds, 0 differ.
- **Verified**: the full original-against-port suite on the core's `7c88f69`: 1,591 of 1,593 jobs, the two known ones fail; `view`'s pictures in all four
  ways of MODELS are the same bytes as with the core before.
- **Built, not on the console**: `build/vita/vita`, `eboot.bin` `a35847f3...`, with this and the films' change. Angelo was asked about `build/waiting`
  and said (2026-12-23) no: the other tasks and optimizations first. Ask again, once, when a batch is done.
- **The freeze when a fight begins** (**verified**, the same count with `--waves`): one frame, 976 of the usual script, takes 925 million instructions.
  Making the models' meshes is some 3 million of them, textures and transfers some 110: converting those on the PC would hardly shorten it. Most of the rest
  goes into 3,809 poses of the fighters' moves, 0x170 bytes each, some 1.4 MB, that the game works out once a match (`first_poses_cache`,
  `core/fight/round_start.cpp`). **Inferred** from the code: they depend on the characters' motions only, so the packer could bring them, as it does the water.
- **Found, harmless**: ARM and PC pictures differ from frame 977 on, in the last bit of some texture coordinates; RAM and sound are the same. It was so
  before today's change. It does not explain the torn models.

## 2026-12-23, 20:45: films by the time; the tests' sums looked past the textures

Nothing here has run on a console.

- **Films** (built, `7e9cfb4d...`): a thread of the film's own (core 2, before the GS's) takes the sound and the pictures from Sony's player as they
  are due, keeps some 60 ms of sound ahead, and turns the pictures into colours. The game only takes the newest picture, and the captions go by its
  number, so a late field no longer holds the sound back. Two copies of the picture a field in the game and one at the chip are gone.
  At its end the log says "film: over after N pictures, M passed over, U us to make one; the sound ran out K times" (one of K can be the end itself).
- **Not known**: the player's own clock (its pictures are taken to follow the sound that is taken from it: inferred), speed, and whether it plays at all.
  The decoder's picture straight as a texture is not done: the player may write over it while the chip still reads.
- **A bug in `tools/play`**: its picture sum left out what is in the textures (a comma where an assignment was meant). Every "same picture" that
  rested on it said less than it seemed. Mended, and **verified** again over 1,500 frames, 150 sums each: `--late`, `--beside` and `--waves` are
  the same as the plain run, RAM, picture and sound; so is the core before and after today's change.
- `play --films N` puts made-up films where the disc's are: 600 frames from the start are the same with the old core and the new; `--films-by-time` ends as it should.
- **Verified** (PC): the four ways of MODELS give the same bytes at frames 1000 and 1100 as before.
- **Verified** (PC, callgrind, frames 1100 to 1105): two meshes at most are made in six frames. Meshes made again and again are not the cause there;
  the console's log has still to say it ("meshes made").
- **Two builds wait**: `build/waiting` (`d59f8257...`, `df78db0`, without the films' change; the one Angelo was asked about) and `build/vita/vita`
  (with it). The first goes first: the game begins with a film, and a fault there would hide the fight. `tools/console.sh upload build/waiting`.

## 2026-12-23, 18:20: what the GS's thread does with its time

- **Verified** (console, an earlier build's log of parts): in a fight the models take 63 ms a frame for some 2,660 blocks, 24 us each; the parts
  that were timed inside leave some 37 ms of it unexplained.
- **Verified** (PC, callgrind with caches like a Cortex-A9's, frames 1100 to 1105): that work is few instructions, and some 79,000 reads a frame of
  the whole game miss the second level. **Inferred**: together well under half of what the console takes. The rest is **unknown**.
- So the program now times one frame in 64 by itself, no file needed (`HONMARU_PROBES`, on; a cached build directory keeps its old value). The log
  has a line "the GS's frame N: ... us; meshes ...; finding them ...; their states kept ...; meshes made ...". Read it before the next change there.
- **Verified**: the pictures of frames 1000 and 1100 are the same bytes as before it. Nothing of this has run on a console.
- The core's changes to floats and vectors of today: 1,591 of 1,593 jobs against the original pass; `record_scan` and `mode4_challenger` fail, as before.

## 2026-12-23, 18:10: the three-core build on the console

Angelo played it (build of 5fe901e): the models' triangles are drawn out over the screen, the music stops, one picture a second more.

- **Verified, from its log**: in a fight the GS's thread takes 99 to 171 ms, the game's 36 to 48, the picture's 11 to 17. The GS's work moved to
  another core, it did not get less: it is what holds the pictures back.
- **The music**: its reader (priority 170) was on the GS's core (97), which was hardly ever idle. It is before it now (80). Inferred; not heard yet.
- **The models: open.** The 65,536 corners of a part were not the cause: a fight has 28,932. **Verified**: the ARM's build under qemu-arm writes
  the same corners, order, places, bones and draws as the PC's at frame 1100, all 30,130 lines; the compiled programs' parameters (read from the
  card) are where vitaGL puts them. So it is in vitaGL or the chip.
- **The change to try**: vitaGL built with `SAFE_DRAW=1`, as kh1-vita does after drawn-out triangles on a console without it (they had the layout
  cache on as well, which we do not: strong, not proof). And the bones' numbers go as 0 to 1, times 255 in the program, as theirs do.
- **MODELS** in the display options, for the test: MESHES, STAGE ONLY, FIGHTERS ONLY, STRIPS (the old way). **Verified on a PC**: against STRIPS at
  frames 1000 and 1100 the others differ in at most 178 of 522,240 pixels.
- Also considered: 121 triangles of the stage cross the camera's plane, none of the fighters'. If only the stage is wrong, look at the clipping.

## 2026-12-23, night: three cores, less to work out on the console; none of it has been on one

**The target (Angelo, 2026-12-23): a stable 60 pictures a second, always.** That is 16.7 ms for each core and for the chip.

| What | Before, on the console | Now |
| --- | --- | --- |
| The GS and VU1 (geometry) | 80 to 95 ms on the game's core, after 40 to 48 of the game's own | a thread on core 2, while the game is at its next frame |
| The chip | began when the picture was given to it and was waited for: 15 + 123 ms | draws one picture while the next is given to it |
| The water's million steps | 3.3 s of core 2 at every start | `waves.bin`, 40 bytes made by `pack.sh` on the PC |
| New ways of drawing | compiled in the middle of a fight | 52 of them made before the first picture (`vita/programs.txt`); the first start after a change is longer |
| Matrices | one number at a time | four at a time in NEON, bit for bit the same |

- **Verified on a PC**: the game's RAM, picture and sound sums are the same in 141 checkpoints with the picture a frame late and with it on
  a thread of its own; the same with `waves.bin`; `texels_test`, 400 textures, no difference from the plain way.
- **Unknown**: every time on the console. By the PC's count of instructions the game's core is **not** within 16.7 ms yet.
- Still made on the console: the models' meshes (some 0.2 s a fight, estimated) and the textures' order and smaller sizes. Next: both by the packer.
- Ideas read in `kh1-vita` (MIT) and `PS2RC-Vita` (its licence asks the same of what uses it: nothing taken). From the first's measurements on
  a console: vitaGL sleeps up to four seconds when the video memory is full, some 7 us a draw go in vitaGL, a glFinish a frame costs a lot.
- `vita/build.sh` tries again with 8 KB more when `vita-elf-create` finds no room between the segments: it depends on the program's size.

## 2026-12-23, evening: why fights are slow, from the console's logs; the fixes are not on it yet

**Nothing is installed or started on Angelo's Vita without a written yes, each time.** The fixes below are built and looked at on a PC only.

| Found on the console | Cause | Done |
| --- | --- | --- |
| The chip took 105 to 156 ms a frame, however simple the pixels: without textures 139, at a 16th of the size 160 | The video memory was full (3 KB of 64 MB free) when a fight loaded: its picture and shadows were made in the main memory. A turn to such a target took 20 to 30 ms; in the video memory, 2 | vitaGL took 32 MB for a pool that is hardly used: now 2 MB |
| Textures of 4 and 8 bits were made 32 | mine | the chip gets them as they are, in its own order, with smaller sizes for what is far |
| Models broken | vitaGL keeps where a vertex's number begins in 16 bits: meshes past the first 2 MB were drawn with the first ones' corners. OpenGL on a PC does not | a buffer for each 2 MB |
| Geometry 80 to 95 ms: the same registers, palettes and states worked out again every frame | nothing was remembered | honmaru's `Gs::remember`, `Recorder::noted` |

- The stage's plain and scrolling models and the fighters are drawn as meshes, placed, skinned and lit by the chip. No culling: it only broke pictures.
- **Not known until it runs on the console**: whether the broken models are whole again, the textures' new order (no PC draws them that way), and the speed.
- Still slow, not touched: the game's routines (16 to 22 ms), the display lists (24 ms). Next: geometry on another core, then those two; then films.
- `cmake -DHONMARU_PROBES=ON` and a file `profile.txt` on the card: the time of each part of a frame, and every 15 seconds one picture timed on the chip, group by group, and kept as `shot<n>.rgba`.

## 2026-12-23, later: the first measurements on a real Vita

`tools/console.sh` installs a build and fetches the log over vitacompanion. It runs without crashing. Times are of a story fight, verified
from the console's log:

| Part of a fight's frame | Time |
| --- | --- |
| The game's routines (CPU) | 15 to 27 ms |
| Building the display lists (CPU) | 25 ms |
| Geometry: display lists to triangles (CPU) | 118 ms with timers inside it that take some 20 of them; 97 before the strips' path, in another moment of the fight |
| Drawing calls (CPU, the picture's thread) | 9 ms |
| The graphics chip | 67 ms |

- **Fights still run at 5 to 6 pictures a second.** Both the processor and the chip are too slow by themselves.
- The geometry's time goes on some 3,000 strips of three or four triangles each, set up one by one every frame, of models that never
  change. **Next: bake the models' meshes when packing, and let the chip place and light them.** Then the chip's own 67 ms: not yet
  known what they go on.
- The water of a stage was run a million steps ahead before a fight (3.2 s on the console). It is now done on another thread after the
  start; to be put in the pack. Frames of up to 2.4 s are still there when a fight loads.
- The select screen was see-through because texture alphas over 128 were cut, and a column at the right edge was missing because vitaGL
  draws a scissor as a shape. Both fixes, and the shorter wait before a fight, are **confirmed by Angelo on the console**.
- Films still fall behind when a field takes too long: not changed yet.

## 2026-12-23: the first package for a console

**Nothing here had run on a real Vita then.** What was seen on a PC and in an emulator is marked so.

| Part | State |
| --- | --- |
| Data | `./pack.sh <disc image>` makes `build/card/honmaru` (658 MB): `tekken4.pak` (457 MB, nothing compressed, compared with the disc: no difference) and 27 films (slot 12 is empty on the disc) |
| Picture | the console's own drawing seen on a PC with OpenGL ES (`tools/view`): menus, select, a story fight, 4:3, half textures, 368 lines |
| Start, menus, sound thread | ran in Vita3K up to the character select. There a chunk of the pack, then compressed, failed to unpack; the console's zstd library unpacks all 8,762 of them under qemu, so the emulator is suspected, not proven |
| Films | `vita/source/film.cpp`, Sony's player. Compiled, **never run**; the file format is one that played on a console in another port |
| Speed on a console | unknown. The log has the numbers every five seconds |

- Not done: fewer props in a scene, a steady 30 pictures a second, smaller music.
- Rear touch, upper half: L2 left, R2 right.
- The alpha test: 70 of 668 draws of a fight frame have it (the game asks for it on most; it is dropped where a texture's alphas can't fail it).
- `ux0:data/honmaru/honmaru.log` has what happened. After a crash, `vita/where.sh honmaru.log` names the places (it needs the build that wrote it).
- `ux0:data/honmaru/pad.txt` presses buttons by itself, for tests (`230:cross`): there must be none for playing.
