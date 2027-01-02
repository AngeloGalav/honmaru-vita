#include "pad.h"

#include <atomic>
#include <cstring>

#include <psp2/ctrl.h>
#include <psp2/touch.h>

#include "log.h"

namespace t4r {

namespace {
std::atomic<bool> g_back{true};
bool g_several = false; // a PS TV

void log_ports(const u8 (&now)[5]) {
    static u8 before[5] = {255};
    if (std::memcmp(before, now, sizeof now) == 0)
        return;
    std::memcpy(before, now, sizeof now);
    say("controllers by port: %d %d %d %d %d (1 a Vita's own, 2 a PS TV's, 4 a DualShock 3, 8 a DualShock 4)", now[0], now[1], now[2], now[3], now[4]);
}
} // namespace

void pad_open() {
    sceCtrlSetSamplingMode(SCE_CTRL_MODE_ANALOG);
    g_several = sceCtrlIsMultiControllerSupported() > 0;
    say("%s", g_several ? "a console for more than one controller" : "a console with its own buttons only");
    if (!g_several)
        sceTouchSetSamplingState(SCE_TOUCH_PORT_BACK, SCE_TOUCH_SAMPLING_STATE_START);
}

void pad_back(bool on) { g_back = on; }

PadWords pads() {
    PadPort ports[5];
    SceCtrlData d;
    const auto take = [&](int k, int got) {
        if (got > 0)
            ports[k].buttons = d.buttons, ports[k].lx = d.lx, ports[k].ly = d.ly;
        else
            ports[k].type = 0;
    };
    if (g_several) {
        SceCtrlPortInfo info{};
        if (sceCtrlGetControllerPortInfo(&info) < 0)
            info = {};
        u8 types[5];
        for (int k = 0; k < 5; k++)
            types[k] = ports[k].type = info.port[k];
        log_ports(types);
        for (int k = 0; k < 5; k++)
            if (k == 0 || ports[k].type) // on a Vita's own port the other call has L and R where the game expects them
                take(k, k == 0 && ports[0].type == SCE_CTRL_TYPE_PHY ? sceCtrlPeekBufferPositive(0, &d, 1) : sceCtrlPeekBufferPositive2(k, &d, 1));
        return pad_words(ports, true);
    }
    take(0, sceCtrlPeekBufferPositive(0, &d, 1));
    PadWords w = pad_words(ports, false);
    // The buttons the console hasn't: the back's upper half, left and right. (Its lower half is where the hands are.)
    SceTouchData t;
    if (g_back && sceTouchPeek(SCE_TOUCH_PORT_BACK, &t, 1) > 0)
        for (u32 k = 0; k < t.reportNum && k < 8; k++)
            if (t.report[k].y < 545)
                w.first |= t.report[k].x < 960 ? 1u << 1 : 1u << 3;
    return w;
}

} // namespace t4r
