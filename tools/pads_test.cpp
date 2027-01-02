// Which controller is whose (vita/source/pad_ports.h), for a Vita, a PS TV with none to three, and a Vita with a plugin for more.

#include <cstdio>

#include "pad_ports.h"

using namespace t4r;

int main() {
    int wrong = 0;
    const auto is = [&](const char* what, const PadWords& w, u32 first, std::optional<u32> second) {
        const bool ok = w.first == first && w.second == second;
        std::printf("%s: %s\n", what, ok ? "right" : "WRONG");
        wrong += !ok;
    };
    constexpr u32 L1 = 1, L2 = 2, R1 = 4, R2 = 8, kCircle = 32, kCross = 64, kL3 = 512, kUp = 1 << 12, kRight = 1 << 13, kLeft = 1 << 15;
    const PadPort none, vita{1, 0x100 | 0x4000}, cross{8, 0x4000}, circle{4, 0x2000}, all{8, 0x100 | 0x200 | 0x400 | 0x800 | 0x2}, tv{2, 0x4000};
    is("a Vita: L is L1", pad_words({vita, none, none, none, none}, false), L1 | kCross, {});
    is("a Vita's R is R1", pad_words({{1, 0x200}, none, none, none, none}, false), R1, {});
    is("a PS TV without any", pad_words({{2}, none, none, none, none}, true), 0, {});
    is("a PS TV with one: 0 and 1 are the same", pad_words({tv, cross, none, none, none}, true), kCross, {});
    is("one that only port 0 tells of", pad_words({tv, none, none, none, none}, true), kCross, {});
    is("a PS TV with two", pad_words({tv, cross, circle, none, none}, true), kCross, kCircle);
    is("the second there, nothing pressed", pad_words({tv, cross, {8}, none, none}, true), kCross, 0u);
    is("port 2 left out", pad_words({tv, cross, none, circle, none}, true), kCross, kCircle);
    is("three: the third does not play", pad_words({tv, cross, circle, all, none}, true), kCross, kCircle);
    is("the first one gone", pad_words({{0}, none, circle, none, none}, true), 0, kCircle);
    is("a DualShock's four", pad_words({{2}, all, none, none, none}, true), L1 | L2 | R1 | R2 | kL3, {});
    is("sticks", pad_words({{2}, {8, 0, 0, 128}, {8, 0, 255, 0}, none, none}, true), kLeft, kRight | kUp);
    is("a Vita with a plugin: its own and the first for player one", pad_words({vita, circle, cross, none, none}, true), L1 | kCross | kCircle, kCross);
    return wrong != 0;
}
