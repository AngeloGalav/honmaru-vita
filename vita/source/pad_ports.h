#pragma once

// Which controller is whose, apart from the console's calls so that a PC can test it (tools/pads_test.cpp).
//
// The console has five ports. 0 is a Vita's own buttons; on a PS TV it is the same controller as 1, and the others are on 2 to 4
// (as SDL and RetroArch have it too). So player one has port 0 or 1, and player two the first controller from port 2 on.

#include <optional>

#include "base/bytes.h"

namespace t4r {

struct PadPort {
    u8 type = 0;         // SceCtrlExternalInputMode: 0 nobody, 1 a Vita's own buttons, 2 what a PS TV has in their place, 4 a DualShock 3, 8 a DualShock 4
    u32 buttons = 0;     // SceCtrlButtons: of port 0 on a Vita L and R are 0x100 and 0x200; from the other ports those are L2 and R2, and L1 and R1 0x400 and 0x800
    u8 lx = 128, ly = 128;
};
struct PadWords {
    u32 first = 0;
    std::optional<u32> second; // nothing: no such controller
};

// The game's bits, from the lowest: L1 L2 R1 R2 triangle circle cross square select L3 R3 start up right down left.
inline u32 pad_bits(const PadPort& p, bool own) {
    constexpr struct {
        u32 console, game;
    } kButtons[] = {{0x1, 8}, {0x2, 9}, {0x4, 10}, {0x8, 11}, {0x10, 12}, {0x20, 13}, {0x40, 14}, {0x80, 15}, {0x400, 0}, {0x800, 2}, {0x1000, 4}, {0x2000, 5}, {0x4000, 6}, {0x8000, 7}};
    constexpr int kDead = 48; // of 128
    u32 bits = 0;
    for (const auto& b : kButtons)
        if (p.buttons & b.console)
            bits |= 1u << b.game;
    bits |= (p.buttons & 0x100 ? (own ? 1u << 0 : 1u << 1) : 0u) | (p.buttons & 0x200 ? (own ? 1u << 2 : 1u << 3) : 0u);
    const int x = int(p.lx) - 128, y = int(p.ly) - 128;
    return bits | (x < -kDead ? 1u << 15 : 0u) | (x > kDead ? 1u << 13 : 0u) | (y < -kDead ? 1u << 12 : 0u) | (y > kDead ? 1u << 14 : 0u);
}

// `several`: the console takes more than one controller (sceCtrlIsMultiControllerSupported).
inline PadWords pad_words(const PadPort (&ports)[5], bool several) {
    PadWords w;
    if (!several)
        return w.first = pad_bits(ports[0], true), w;
    const bool vita = ports[0].type == 1;
    if (vita)
        w.first = pad_bits(ports[0], true);
    if (ports[1].type)
        w.first |= pad_bits(ports[1], false);
    else if (!vita)
        w.first = pad_bits(ports[0], false);
    for (int k = 2; k < 5 && !w.second; k++)
        if (ports[k].type)
            w.second = pad_bits(ports[k], false);
    return w;
}

} // namespace t4r
