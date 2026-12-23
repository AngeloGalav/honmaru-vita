#pragma once

// Buttons by a script, for the tools: "560:cross,700-720:down", by the frame.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <string>

#include "base/bytes.h"

namespace honmaru {

inline u32 button(const std::string& s) {
    static const char* const names[] = {"l1", "l2", "r1", "r2", "triangle", "circle", "cross", "square", "select", "l3", "r3", "start", "up", "right", "down", "left"};
    for (u32 k = 0; k < 16; k++)
        if (s == names[k])
            return 1u << k;
    std::fprintf(stderr, "what button is %s?\n", s.c_str());
    std::exit(2);
}
inline u32 scripted(const std::string& script, int frame) {
    u32 bits = 0;
    for (size_t a = 0; a < script.size();) {
        const size_t end = std::min(script.find(',', a), script.size());
        const std::string item = script.substr(a, end - a);
        a = end + 1;
        int from = 0, to = 0, used = 0;
        if (std::sscanf(item.c_str(), "%d-%d:%n", &from, &to, &used) != 2 || !used) {
            std::sscanf(item.c_str(), "%d:%n", &from, &used);
            to = from;
        }
        if (frame >= from && frame <= to)
            bits |= button(item.substr(size_t(used)));
    }
    return bits;
}

} // namespace honmaru
