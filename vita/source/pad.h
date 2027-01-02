#pragma once

#include "pad_ports.h"

namespace t4r {
void pad_open();
void pad_back(bool on); // whether the rear touch pad is L2 and R2
PadWords pads();        // as Game::frame() takes them
inline u32 any_pad() {
    const PadWords w = pads();
    return w.first | w.second.value_or(0);
}
} // namespace t4r
