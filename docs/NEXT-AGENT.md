# For the next agent

Written 2026-12-23, 18:30. Read this, then the first entries of [HANDOFF.md](HANDOFF.md) (measurements, newest first) and [PACK.md](PACK.md).
Where this file and a later entry of HANDOFF.md disagree, the later one wins.

## Where things are

| What | Where |
| --- | --- |
| The Vita port (this repository, branch `main`) | `/mnt/DATA2_LINUX/big_projects/honmaru-vita` |
| The game's core, work goes here (branch `integrate/qwen`) | `/mnt/DATA2_LINUX/big_projects/tekken4-decomp-integrate` |
| The core's main checkout; follows by fast-forward | `/mnt/DATA2_LINUX/big_projects/tekken4-decomp`, its `CLAUDE.md` has the rules for both repositories |
| The core as this port builds it | the submodule `honmaru`, at `b50b301` |
| Other ports to read | `sh2-vita` with its `useful_resources/`, `Jet2` (GPL: ideas only); in the main checkout's `external-tools/`: `kh1-vita` (MIT: with a notice), `PS2RC-Vita` (ideas only), `coregs` (not looked at) |

Everything is committed and pushed. `assets/` here is untracked on purpose: Angelo commits it. Add files by name, never `git add -A`.

## State

**The newest build is on the console, played the same night** (HANDOFF.md, 23:55: read it first, it corrects what is below on the GS's time and the models): `eboot.bin` sha256 `a35847f3...` (`build/ready`, the same as `build/vita/vita`), copied on
2026-12-23 at 23:36 with Angelo's yes. It has everything of the older `build/waiting`, which is no longer needed. The program before it, of
5fe901e, is in `build/console/before-a35847f3/`. "The waiting build" below means what the new one has too.

What Angelo reported of 5fe901e, and where each stands:

| Report | State |
| --- | --- |
| "the bug is clearly a verex explosion/offset" (models) | A likely fix is in the waiting build: vitaGL with `SAFE_DRAW=1`, bones' numbers as 0 to 1. **Unproven.** The data given to the chip is right (compared, ARM and PC) |
| "background music stopped playing" | Fix in the waiting build: the reader's priority 170 -> 80. **Unproven** |
| "culling is still there" | Two kinds are there, both the original's (read in the source): the game leaves out a stage object whose sphere is out of view (`stage_object_update`), and the chip leaves out triangles turned away, but for two-sided ones (`Draw::away`, `leave_out` in `screen.cpp`). None of our own is added. Missing pieces are perhaps the models' bug: **inferred** |
| Fights at 6 to 10 pictures a second | **Open**, see below |
| Films stutter, with their sound | Changed after the waiting build (HANDOFF.md, 20:45). **Unproven** |
| See-through select screen, line at the right, long wait before a fight | Fixed, confirmed by Angelo |

A fight's frame on the console, from the log of 5fe901e (the aim is 16.7 ms for each):

| Thread | ms |
| --- | --- |
| Game, core 0: routines 14 to 24, display lists 20 to 24 | 36 to 48 |
| GS, core 2 | 99 to 171 |
| Picture, core 1: 690 to 1,000 draws, 5 to 12 scenes | 11 to 17 |
| Chip | not measured with this build; 105 to 156 in an earlier one |

## What to do next

1. **The fighters are torn on the console and on no PC**; the stage is whole. `build/ready` (`04e51052...`) has the bones' numbers whole, the likely cause, and a check that says which step goes wrong if it is not that
   (HANDOFF.md, 2026-12-24, later, and how to read it under "morning"). It is on the console, with `fight.txt`: read the log's `check:` lines and `check0.rgba` once Angelo has started it.
2. **Models still wrong?** MODELS in the display options says which part: MESHES, STAGE ONLY, FIGHTERS ONLY, STRIPS (the old way).
   - Only the stage: the clipping. At frame 1100, 121 of its triangles cross the camera's plane and 540 are behind it, none of the fighters'. The GS's
     depth is reversed, so that plane is at the clip space's far side (z = +w); a chip that cuts only at the near side would not cut them. To try: turn
     the depth round (z, the clear value, the comparisons), or cut or drop those triangles beforehand.
   - Only the fighters: how the bones are addressed, `bone[int(...)]` in `Screen::program`; `kh1-vita` does it another way.
   - Both: vitaGL's buffers and attributes, `Screen`'s drawing of meshes.
3. **The GS's time.** Read the log's "the GS's frame N" lines first, and how much of each the sound took: that is the suspect (HANDOFF.md, 22:00). The models took 24 us a block, and neither instructions nor cache misses explain
   it. If "meshes made" is there in every frame, blocks are converted again and again (`Geometry::block`, keyed by address and a sum): a bug, and the
   first thing to mend. If not, the largest unexplained part says where. Do not expect much from the pack alone: a mesh should be made only once.
4. **Then the game's core** (36 to 48 ms), which alone holds a fight under 28 pictures a second. `tools/arm_cost.sh` counts the ARM build's
   instructions by function (`tools/cost.sh` the PC's, which mislead),
   `tools/cache.sh` the waits for memory.
5. **Models and textures converted by the packer**, as Angelo ordered ("can't it be done offline?"), with what the console makes only as a fallback.
   The switch of textures' order is in `vita/source/render/texels.*`, the meshes' conversion in the core's `gs/mesh.cpp`.
6. **Films**: by real time and on a thread of their own, done, to be tried on the console after the waiting build. Then, if the log asks for it, the decoder's picture
   straight as a texture.
7. **The freeze when a fight begins** (some 2 s): the fighters' first poses from the packer (HANDOFF.md, 22:00). Counted: this, not the models or
   the textures, is most of it.
8. Later: an option for fewer props, smaller music.

Angelo was told "about an hour" and "20 to 25" for a faster build. **Both were taken back**: do not repeat them, and give no number without a log.

## Angelo's rules, in short

- **Never install, start or stop anything on the Vita without a written yes, each time.** Reading our own log and files is fine. `console.sh install`,
  `run` and `stop` close or start things.
- A stable 60 is the target. No culling. No console emulator. Conversions belong on the PC. Say what an install really contains.
- Every tool in Docker, nothing installed on the host. No game data, no original code, no decompiler output in git. The hook must pass; no
  `--no-verify`, no force-push, no releases. No subagents.
- Commits end with `Co-Authored-By: Claude Opus 5.6 <noreply@anthropic.com>` when Claude makes them (the core's `CLAUDE.md` names Qwen: that is for
  the Qwen agent). Small commits, pushed; HANDOFF.md kept up to date.
- Leave alone: the worktrees `tekken4-decomp-fmv` and `tekken4-decomp-qwen`, the stash on the core's `main`, `opencode` and `flash_serve`, other
  containers and images, the saves in `~/.local/share/t4r`.

## Commands

```sh
export T4R_DISC="/mnt/DATA2_LINUX/big_projects/tekken4-decomp/game/SLUS-20328 (1.00).iso"

# The package, from the submodule (HONMARU unset). With HONMARU=<checkout> from that one: only to work on both.
vita/build.sh > build/vb.log 2>&1

# Host tools go through docker/host.sh. Four ways of drawing the models, pictures in build/cmp/m0 to m3 (a minute; build/t is not in git)
HONMARU=/mnt/DATA2_LINUX/big_projects/tekken4-decomp-integrate docker/host.sh sh build/t/mod.sh

# In the core's worktree: this first, or the hook fails with "git ls-files ... status 128"
cd /mnt/DATA2_LINUX/big_projects/tekken4-decomp-integrate && . build/scratch/env.sh
# every differential test, long: in the background. v26.txt holds the times it orders the jobs by
docker/dev.sh sh -c "PREV=build/scratch/v26.txt sh build/scratch/verify.sh build/scratch/h40 build/scratch/v41 18"
```

- A change in the core: commit there, push, fast-forward and push its `main`, move the submodule, build, commit here.
- Of the 1,593 differential jobs two fail and are known: `record_scan`, `mode4_challenger`. `h40` is the test program of `28b952d`: copy a new
  `build/dev/t4r_diffharness` over a new name before a run that is to say something of new code.
- `build/vita` keeps CMake's options: a changed default does nothing there. vitaGL is built again when its flags in `vita/build.sh` change.
- Compiled shaders are kept on the console by the sum of their text: a changed one is compiled again at the next start, which is then longer.
- A PC's picture does not prove the console's: broken models looked right on the PC.
