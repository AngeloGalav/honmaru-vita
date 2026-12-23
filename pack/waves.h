#pragma once

// The stages' water starts a million steps on, always the same: the packer works out where, on the PC, and the console reads it
// (waves.bin, beside the pack). Without the file, or one of another game's numbers, the console works it out itself.

#include <cstring>

#include "fight/round_begin.h"

namespace honmaru {

constexpr t4r::u32 kWavesMagic = 0x56573454; // "T4WV"

inline bool read_waves(t4r::ByteSpan file) {
    t4r::u32 head[2];
    if (file.size() < sizeof head)
        return false;
    std::memcpy(head, file.data(), sizeof head);
    if (head[0] != kWavesMagic || head[1] > 64 || file.size() != sizeof head + head[1] * sizeof(t4r::fight::FlowPlace))
        return false;
    std::vector<t4r::fight::FlowPlace> places(head[1]);
    std::memcpy(places.data(), file.data() + sizeof head, file.size() - sizeof head);
    t4r::fight::flow_know(places);
    return true;
}

} // namespace honmaru
