#include "pad.h"

#include <atomic>

#include <psp2/ctrl.h>
#include <psp2/touch.h>

namespace t4r {

namespace {
// The game's bits, from the lowest: L1 L2 R1 R2 triangle circle cross square select L3 R3 start up right down left.
enum : u32 { kL1 = 1 << 0, kL2 = 1 << 1, kR1 = 1 << 2, kR2 = 1 << 3, kUp = 1 << 12, kRight = 1 << 13, kDown = 1 << 14, kLeft = 1 << 15 };
constexpr struct {
    u32 vita, game;
} kButtons[] = {{SCE_CTRL_LTRIGGER, kL1}, {SCE_CTRL_RTRIGGER, kR1}, {SCE_CTRL_TRIANGLE, 1 << 4}, {SCE_CTRL_CIRCLE, 1 << 5}, {SCE_CTRL_CROSS, 1 << 6}, {SCE_CTRL_SQUARE, 1 << 7},
                {SCE_CTRL_SELECT, 1 << 8}, {SCE_CTRL_START, 1 << 11}, {SCE_CTRL_UP, kUp}, {SCE_CTRL_RIGHT, kRight}, {SCE_CTRL_DOWN, kDown}, {SCE_CTRL_LEFT, kLeft}};
constexpr int kDead = 48; // of 128
std::atomic<bool> g_back{true};
} // namespace

void pad_open() {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
}

void pad_back(bool on) { g_back = on; }

u32 pad_word() {
    u32 bits = 0;
    SceCtrlData d;
    if (sceCtrlPeekBufferPositive(0, &d, 1) < 1)
        return 0;
    for (const auto& b : kButtons)
        if (d.buttons & b.vita)
            bits |= b.game;
    const int x = int(d.lx) - 128, y = int(d.ly) - 128;
    bits |= (x < -kDead ? kLeft : 0u) | (x > kDead ? kRight : 0u) | (y < -kDead ? kUp : 0u) | (y > kDead ? kDown : 0u);
    // The buttons the console hasn't: the back's upper half, left and right. (Its lower half is where the hands are.)
    SceTouchData t;
    if (g_back && sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) > 0)
        for (u32 k = 0; k < t.reportNum && k < 8; k++)
            if (t.report[k].y < 545)
                bits |= t.report[k].x < 960 ? kL2 : kR2;
    return bits;
}

} // namespace t4r
