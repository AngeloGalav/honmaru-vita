#pragma once

// A texture of 16 or 256 colours in the order the graphics chip keeps near what is near (y in the lower bit of a place's number, squares of
// the shorter side one after the other), with smaller ones after it for what is far: each of their texels is the one of the four under it
// that is nearest to their mean. tools/texels_test.cpp compares it with the same thing done the plain way.

#include <vector>

#include "base/bytes.h"

namespace t4r {

// A level of a packed texture, `w` by `h` texels, powers of two and 4 at the least: its blocks of 16 bytes, row by row, in the chip's order.
void in_chips_order(const u64* blocks, int w, int h, u64* to);

class Shaper {
public:
    // False: not a size there is for that. `half`: from its half size on; `smaller`: with the smaller ones.
    bool begin(const u8* idx, int w, int h, const u32* pal, bool half, bool smaller);
    const std::vector<u8>& make(bool first = false); // all the levels, two texels to a byte when `four`; or the first alone, a small part of the work
    int w = 0, h = 0, levels = 1;  // of what make() gives
    bool four = false;

private:
    void shrink();
    u8 nearest(u32 a, u32 b, u32 c, u32 d) const;
    const u32* pal_ = nullptr;
    std::vector<u8> level_, out_;
    std::vector<u8> known_; // for 16 colours, the choice for each four of them met so far, in a byte; 255: not yet
    int lw_ = 0, lh_ = 0;
};

} // namespace t4r
