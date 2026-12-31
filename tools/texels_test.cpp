// The console's textures (vita/source/render/texels.h) against the same made the plain way, texel by texel. No disc needed.

#include <algorithm>
#include <array>
#include <chrono>
#include <cstdio>
#include <cstdlib>

#include "render/texels.h"

using namespace t4r;

int main() {
    u32 state = 1, bad = 0, tried = 0;
    const auto any = [&] { return state ^= state << 13, state ^= state >> 17, state ^= state << 5, state; };
    double quick = 0, plain = 0;
    using clock = std::chrono::steady_clock;
    for (int round = 0; round < 400; round++) {
        const int w0 = 8 << any() % 7, h0 = 8 << any() % 7;
        const bool four = any() & 1, half = any() % 4 == 0, smaller = any() % 4 != 0;
        std::vector<u8> level(size_t(w0) * size_t(h0));
        std::array<u32, 256> pal;
        for (u32& c : pal)
            c = any();
        u8 last = 0;
        for (u8& i : level)
            i = last = any() % 3 ? last : u8(any() & (four ? 15 : 255));
        level[0] = four ? 3 : 200;
        const std::vector<u8> idx = level;
        const auto t0 = clock::now();
        Shaper s;
        if (!s.begin(idx.data(), w0, h0, pal.data(), half, smaller))
            return std::printf("a size refused\n"), 1;
        const std::vector<u8>& got = s.make();
        const auto t1 = clock::now();
        int w = w0, h = h0;
        const auto shrink = [&] {
            for (int y = 0; y < h / 2; y++)
                for (int x = 0; x < w / 2; x++) {
                    const u8* const p = &level[size_t(y * 2) * size_t(w) + size_t(x * 2)];
                    const u8 is[4] = {p[0], p[1], p[w], p[w + 1]};
                    int least = 1 << 30;
                    u8 best = 0;
                    for (const u8 i : is) {
                        int off = 0;
                        for (int k = 0; k < 4; k++) {
                            int sum = 0;
                            for (const u8 j : is)
                                sum += pal[j] >> (8 * k) & 255;
                            off += std::abs(int(pal[i] >> (8 * k) & 255) * 4 - sum);
                        }
                        if (off < least)
                            least = off, best = i;
                    }
                    level[size_t(y) * size_t(w / 2) + size_t(x)] = best;
                }
            w /= 2, h /= 2;
        };
        if (half && w >= 16 && h >= 16)
            shrink();
        int levels = 1;
        while (smaller && std::min(w, h) >> levels >= 8)
            levels++;
        std::vector<u8> want;
        for (int l = 0;; shrink()) {
            const u32 side = u32(std::min(w, h));
            std::vector<u8> to(size_t(w) * size_t(h));
            for (u32 y = 0; y < u32(h); y++)
                for (u32 x = 0; x < u32(w); x++) {
                    u32 at = (w > h ? x / side : y / side) * side * side;
                    for (u32 b = 0; b < 10; b++)
                        at |= ((y & (side - 1)) >> b & 1) << (2 * b) | ((x & (side - 1)) >> b & 1) << (2 * b + 1);
                    to[at] = level[y * u32(w) + x];
                }
            for (size_t k = 0; k < to.size(); k += four ? 2 : 1)
                want.push_back(four ? u8(to[k] | to[k + 1] << 4) : to[k]);
            if (++l == levels)
                break;
        }
        const auto t2 = clock::now();
        quick += std::chrono::duration<double, std::milli>(t1 - t0).count(), plain += std::chrono::duration<double, std::milli>(t2 - t1).count();
        bad += s.four != four || s.levels != levels || s.w != w << (levels - 1) || s.h != h << (levels - 1) || got != want, tried++;
    }
    for (int w = 4; w <= 1024; w *= 2) // packed ones: each block's place, y in the lower bit, squares of the shorter side one after the other
        for (int h = 4; h <= 1024; h *= 2) {
            const u32 bw = u32(w) / 4, bh = u32(h) / 4, side = std::min(bw, bh);
            std::vector<u64> from(size_t(bw) * bh * 2), want(from.size()), got(from.size() + 2, 0xA5);
            for (u64& v : from)
                v = u64(any()) << 32 | any();
            for (u32 y = 0; y < bh; y++)
                for (u32 x = 0; x < bw; x++) {
                    size_t at = size_t(bw > bh ? x / side : y / side) * side * side;
                    for (u32 b = 0; b < 10; b++)
                        at |= size_t((y & (side - 1)) >> b & 1) << (2 * b) | size_t((x & (side - 1)) >> b & 1) << (2 * b + 1);
                    want[at * 2] = from[(size_t(y) * bw + x) * 2], want[at * 2 + 1] = from[(size_t(y) * bw + x) * 2 + 1];
                }
            in_chips_order(from.data(), w, h, got.data());
            bad += !std::equal(want.begin(), want.end(), got.begin()) || got[want.size()] != 0xA5 || got[want.size() + 1] != 0xA5, tried++; // nothing past its end
        }
    std::printf("%u textures, %u differ; %.1f ms, the plain way %.1f\n", tried, bad, quick, plain);
    return bad != 0;
}
