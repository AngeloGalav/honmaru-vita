#pragma once

#include "base/bytes.h"

namespace t4r {
void pad_open();
void pad_back(bool on); // whether the rear touch pad is L2 and R2
u32 pad_word(); // as Game::frame() takes it
} // namespace t4r
