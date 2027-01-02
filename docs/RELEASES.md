# Releases

## 1.0.1 (not out yet)

- **The data can be made on Windows**, without Linux, Docker or git: `honmaru-data.exe`, one program with a window. Choose your disc's image
  and press the button. Windows may warn of an unknown publisher, as the program is not signed: More info, Run anyway.
- **Two players on a PS TV (experimental)**: with a second controller connected, VS Battle can be chosen. L1, L2, R1 and R2 are the controller's own.
  It has not been tried on a PS TV, as the author has none. Please tell how it goes, with `ux0:data/honmaru/honmaru.log`.

The data of 1.0.0 stays as it is; only the `.vpk` is new.

## 1.0.0

The first release: Tekken 4 as a native PS Vita game, on [honmaru](https://github.com/AngeloGalav/honmaru), an open-source
reimplementation of its engine. It is not an emulator.

**Nothing of the game is in the download.** You need your own disc (PS2, NTSC-U, `SLUS-20328`) and a Linux PC with Docker to make the
data from it. The [README](../README.md#to-play) has the steps.

**What is in it**

- The fights, the menus, Story Battle, Tekken Force and the game's other modes, with the films, music and voices.
- An almost locked 60 fps at the screen's own 960 × 544, with the game's effects.
- A 16:9 picture that shows more of the stage at the sides, or the original 4:3.
- Saves, and in the options menu settings of the port's own: picture shape, resolution, textures and filter, and a 30 fps lock
  (off at first).
- L2 and R2 on the upper half of the rear touch pad, which can be switched off in the options.

**What you need on the console**

- Homebrew enabled, and 1 GB free on `ux0:`.
- `ur0:data/libshacccg.suprx`.
- The CapUnlocker plugin, recommended: without it the game is slower.

**Known problems**

- The Mall and Shinjuku drop a few frames where the camera sees most of the stage at once.
- The foggy stage can slow down for a moment when thick fog fills the picture.
- The first start is longer, as the console compiles the shaders.
- Not every mode has been played to its end on the console.
- It has been played on one PS Vita. Other models and the PS TV have not been tried.

This is a fan project. It has nothing to do with Bandai Namco, which Tekken 4 and its characters belong to. The code is under the GPL,
version 3.
