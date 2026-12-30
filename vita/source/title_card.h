#pragma once

#include <vector>

#include "base/bytes.h"

namespace t4r {
class Disc;
// The port's own card, before the game's first logo, in the game's letters: they come from the player's disc. False: it has none.
constexpr int kCardWidth = 640, kCardHeight = 363; // in the letters' own pixels, as wide as the console's; drawn over the whole screen
bool title_card(Disc& disc, std::vector<u32>& px);
} // namespace t4r
