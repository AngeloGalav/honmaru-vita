#include "render/texels.h"

#include <algorithm>
#include <cstdlib>
#include <cstring>

#ifdef __ARM_NEON
#include <arm_neon.h>
#endif

namespace t4r {

bool Shaper::begin(const u8* idx, int from_w, int from_h, const u32* pal, bool half, bool smaller) {
    w = from_w, h = from_h;
    if (w < 8 || h < 8 || w > 1024 || h > 1024 || (w & (w - 1)) || (h & (h - 1)))
        return false;
    const size_t n = size_t(w) * size_t(h);
    level_.assign(idx, idx + n);
    u8 any = 0;
    for (const u8 i : level_)
        any |= i;
    four = any < 16, pal_ = pal, lw_ = w, lh_ = h;
    if (four)
        known_.assign(65536, 255);
    if (half && w >= 16 && h >= 16)
        shrink();
    w = lw_, h = lh_;
    levels = 1;
    while (smaller && std::min(w, h) >> levels >= 8)
        levels++;
    return true;
}

u8 Shaper::nearest(u32 a, u32 b, u32 c, u32 d) const {
#ifdef __ARM_NEON
    // The same as below: four colours of four bytes, their sum, and how far four times each is from it.
    const uint32x2_t ab = vld1_lane_u32(pal_ + b, vld1_dup_u32(pal_ + a), 1), cd = vld1_lane_u32(pal_ + d, vld1_dup_u32(pal_ + c), 1);
    const uint16x8_t p = vshll_n_u8(vreinterpret_u8_u32(ab), 2), q = vshll_n_u8(vreinterpret_u8_u32(cd), 2);
    const uint16x8_t both = vaddq_u16(p, q); // 2040 at most each
    const uint16x4_t sum = vshr_n_u16(vadd_u16(vget_low_u16(both), vget_high_u16(both)), 2);
    const uint16x8_t of = vcombine_u16(sum, sum), x = vabdq_u16(p, of), y = vabdq_u16(q, of);
    const uint16x4_t off = vpadd_u16(vpadd_u16(vget_low_u16(x), vget_high_u16(x)), vpadd_u16(vget_low_u16(y), vget_high_u16(y)));
    // The first of the least: its number under it, two bits. 4,080 at most, so there is room.
    static constexpr u16 kNumber[4] = {0, 1, 2, 3};
    uint16x4_t least = vorr_u16(vshl_n_u16(off, 2), vld1_u16(kNumber));
    least = vpmin_u16(least, least), least = vpmin_u16(least, least);
    const u32 all = a | b << 8 | c << 16 | d << 24;
    return u8(all >> (8 * (vget_lane_u16(least, 0) & 3)));
#else
    const u32 is[4] = {a, b, c, d};
    int sum[4] = {}, least = 1 << 30;
    for (const u32 i : is)
        for (int k = 0; k < 4; k++)
            sum[k] += pal_[i] >> (8 * k) & 255;
    u8 best = u8(a);
    for (const u32 i : is) {
        int off = 0;
        for (int k = 0; k < 4; k++)
            off += std::abs(int(pal_[i] >> (8 * k) & 255) * 4 - sum[k]);
        if (off < least)
            least = off, best = u8(i);
    }
    return best;
#endif
}

void in_chips_order(const u64* blocks, int w, int h, u64* to) {
    const auto odd = [](u32 v) { v &= 0x55555555, v = (v | v >> 1) & 0x33333333, v = (v | v >> 2) & 0x0F0F0F0F, v = (v | v >> 4) & 0x00FF00FF; return (v | v >> 8) & 0xFFFF; };
    const u32 across = u32(w) / 4, down = u32(h) / 4, side = std::min(across, down), squares = std::max(across, down) / side;
    for (u32 s = 0; s < squares; s++) {
        const u64* const from = blocks + (across > down ? s * side : size_t(s) * side * across) * 2;
        for (u32 n = 0; n < side * side; n++, to += 2)
            std::memcpy(to, from + (size_t(odd(n)) * across + odd(n >> 1)) * 2, 16);
    }
}

void Shaper::shrink() {
    const int hw = lw_ / 2, hh = lh_ / 2;
    u8* to = level_.data();
    for (int y = 0; y < hh; y++) {
        const u8 *p = level_.data() + size_t(y) * 2 * size_t(lw_), *q = p + lw_;
        for (int x = 0; x < hw; x++, p += 2, q += 2) {
            const u32 a = p[0], b = p[1], c = q[0], d = q[1];
            if (a == b && a == c && a == d) {
                *to++ = u8(a);
            } else if (four) {
                u8& k = known_[a | b << 4 | c << 8 | d << 12];
                if (k == 255)
                    k = nearest(a, b, c, d);
                *to++ = k;
            } else {
                *to++ = nearest(a, b, c, d);
            }
        }
    }
    lw_ = hw, lh_ = hh;
}

const std::vector<u8>& Shaper::make(bool first) {
    out_.clear();
    for (int l = 0;;) {
        const u32 side = u32(std::min(lw_, lh_)), squares = u32(std::max(lw_, lh_)) / side;
        const size_t at = out_.size();
        out_.resize(at + size_t(side) * side * squares / (four ? 2 : 1));
        u8* to = out_.data() + at;
        // Four by four at a time, in the squares' order: the places' bits taken apart once for each.
        for (u32 s = 0; s < squares; s++) {
            const u8* const from = level_.data() + (lw_ > lh_ ? s * side : size_t(s) * side * size_t(lw_));
            for (u32 n = 0; n < side * side / 16; n++) {
                const auto odd = [](u32 v) { v &= 0x55555555, v = (v | v >> 1) & 0x33333333, v = (v | v >> 2) & 0x0F0F0F0F, v = (v | v >> 4) & 0x00FF00FF; return (v | v >> 8) & 0xFFFF; };
                const u8 *r0 = from + size_t(odd(n)) * 4 * size_t(lw_) + odd(n >> 1) * 4, *r1 = r0 + lw_, *r2 = r1 + lw_, *r3 = r2 + lw_;
                const u8 t[16] = {r0[0], r1[0], r0[1], r1[1], r2[0], r3[0], r2[1], r3[1], r0[2], r1[2], r0[3], r1[3], r2[2], r3[2], r2[3], r3[3]};
                if (four)
                    for (u32 k = 0; k < 16; k += 2)
                        *to++ = u8(t[k] | t[k + 1] << 4);
                else
                    std::memcpy(to, t, 16), to += 16;
            }
        }
        if (++l == levels || first)
            return out_;
        shrink();
    }
}

} // namespace t4r
