#pragma once

// The steps from the player's disc to the Vita's data, for the programs of one step each (pack.sh) and for the one with a window
// that has them all (packer/windows). Each returns what went wrong, in words for the player; nothing: all is well.

#include <functional>
#include <string>

#include "disc/disc.h"

namespace honmaru {

using Tell = std::function<bool(double)>; // how much is done, 0 to 1, from any thread; false: stop
inline const char* const kStopped = "stopped";

std::string pack_data(const t4r::Disc& disc, const std::string& to, bool small, const Tell& tell);
std::string check_data(const t4r::Disc& disc, const std::string& path, const Tell& tell); // against the disc, every sector
std::string make_waves(const t4r::Disc& disc, const std::string& to);
std::string make_backdrops(const t4r::Disc& disc, const std::string& folder);
std::string make_films(const t4r::Disc& disc, const std::string& folder, const Tell& tell); // packer/windows/films.cpp; pack.sh has films.sh

} // namespace honmaru
