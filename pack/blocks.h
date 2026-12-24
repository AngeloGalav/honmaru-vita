#pragma once

// 4 by 4 pixels in 8 bytes, as graphics chips read them (BC1, "DXT1"): two colours of 16 bits, and for each pixel which of them or of the
// two between. For films that are too big to keep whole.

#include <algorithm>
#include <cmath>

#include "base/bytes.h"

namespace honmaru {
using t4r::u8, t4r::u16, t4r::u32, t4r::u64;

namespace blocks {
inline u16 pack565(const float* c) {
    const auto q = [](float v, int top) { return u16(std::clamp(int(std::lround(v * float(top) / 255)), 0, top)); };
    return u16(q(c[0], 31) << 11 | q(c[1], 63) << 5 | q(c[2], 31));
}
inline void open565(u16 v, int* c) {
    const int r = v >> 11, g = v >> 5 & 63, b = v & 31;
    c[0] = r << 3 | r >> 2, c[1] = g << 2 | g >> 4, c[2] = b << 3 | b >> 2;
}
// The best choice for each pixel between two colours; how far off that is.
inline int choose(const int (*px)[3], u16 a, u16 b, u32& picks) {
    int p[4][3];
    open565(a, p[0]), open565(b, p[1]);
    for (int k = 0; k < 3; k++)
        p[2][k] = (2 * p[0][k] + p[1][k]) / 3, p[3][k] = (p[0][k] + 2 * p[1][k]) / 3;
    int off = 0;
    picks = 0;
    for (int i = 0; i < 16; i++) {
        int best = 1 << 30, at = 0;
        for (int j = 0; j < 4; j++) {
            int d = 0;
            for (int k = 0; k < 3; k++)
                d += (px[i][k] - p[j][k]) * (px[i][k] - p[j][k]);
            if (d < best)
                best = d, at = j;
        }
        off += best, picks |= u32(at) << 2 * i;
    }
    return off;
}
} // namespace blocks

inline u64 pack_block(const int (*px)[3]) {
    float mid[3]{}, way[3] = {1, 1, 1}, spread[3][3]{};
    for (int i = 0; i < 16; i++)
        for (int k = 0; k < 3; k++)
            mid[k] += float(px[i][k]) / 16;
    for (int i = 0; i < 16; i++)
        for (int j = 0; j < 3; j++)
            for (int k = 0; k < 3; k++)
                spread[j][k] += (float(px[i][j]) - mid[j]) * (float(px[i][k]) - mid[k]);
    for (int n = 0; n < 12; n++) { // the way they are spread the most
        float to[3]{}, most = 1e-6f;
        for (int j = 0; j < 3; j++) {
            for (int k = 0; k < 3; k++)
                to[j] += spread[j][k] * way[k];
            most = std::max(most, std::abs(to[j]));
        }
        for (int k = 0; k < 3; k++)
            way[k] = to[k] / most;
    }
    const float length = way[0] * way[0] + way[1] * way[1] + way[2] * way[2] + 1e-9f;
    float low = 0, high = 0;
    for (int i = 0; i < 16; i++) {
        float d = 0;
        for (int k = 0; k < 3; k++)
            d += (float(px[i][k]) - mid[k]) * way[k];
        low = std::min(low, d / length), high = std::max(high, d / length);
    }
    float a[3], b[3];
    for (int k = 0; k < 3; k++)
        a[k] = mid[k] + way[k] * high, b[k] = mid[k] + way[k] * low;
    u16 ca = blocks::pack565(a), cb = blocks::pack565(b);
    u32 picks = 0;
    int off = blocks::choose(px, ca, cb, picks);
    const auto attempt = [&](u16 x, u16 y) {
        u32 p = 0;
        const int o = blocks::choose(px, x, y, p);
        return o < off ? (off = o, ca = x, cb = y, picks = p, true) : false;
    };
    for (int n = 0; n < 4; n++) { // the two colours that suit these choices best
        float aa = 0, ab = 0, bb = 0, ax[3]{}, bx[3]{};
        for (int i = 0; i < 16; i++) {
            static constexpr float kShare[4] = {1, 0, 2.0f / 3, 1.0f / 3};
            const float s = kShare[picks >> 2 * i & 3], t = 1 - s;
            aa += s * s, ab += s * t, bb += t * t;
            for (int k = 0; k < 3; k++)
                ax[k] += s * float(px[i][k]), bx[k] += t * float(px[i][k]);
        }
        const float det = aa * bb - ab * ab;
        if (std::abs(det) < 1e-4f)
            break;
        for (int k = 0; k < 3; k++)
            a[k] = (ax[k] * bb - bx[k] * ab) / det, b[k] = (bx[k] * aa - ax[k] * ab) / det;
        if (!attempt(blocks::pack565(a), blocks::pack565(b)))
            break;
    }
    for (bool better = true; better;) { // and a step to every side
        better = false;
        for (const int step : {1 << 11, -(1 << 11), 1 << 5, -(1 << 5), 1, -1}) {
            const auto moved = [step](u16 c) {
                int was[3], is[3];
                blocks::open565(c, was), blocks::open565(u16(c + step), is);
                return std::abs(was[0] - is[0]) + std::abs(was[1] - is[1]) + std::abs(was[2] - is[2]) < 12 ? u16(c + step) : c; // not over the edge
            };
            better |= attempt(moved(ca), cb), better |= attempt(ca, moved(cb)), better |= attempt(moved(ca), moved(cb));
        }
    }
    if (ca < cb) // the greater first, or the block means something else
        std::swap(ca, cb), picks ^= 0x55555555;
    if (ca == cb)
        picks = 0;
    return u64(ca) | u64(cb) << 16 | u64(picks) << 32;
}

inline void open_block(u64 v, u32 out[16]) {
    int p[4][3];
    blocks::open565(u16(v), p[0]), blocks::open565(u16(v >> 16), p[1]);
    for (int k = 0; k < 3; k++)
        p[2][k] = (2 * p[0][k] + p[1][k]) / 3, p[3][k] = (p[0][k] + 2 * p[1][k]) / 3;
    for (int i = 0; i < 16; i++) {
        const int* const c = p[v >> (32 + 2 * i) & 3];
        out[i] = u32(c[0]) | u32(c[1]) << 8 | u32(c[2]) << 16 | 0xFF000000;
    }
}

} // namespace honmaru
