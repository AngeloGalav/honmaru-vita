// Asks the chip what it makes of the models: some draws of a picture, one at a time through Screen::draw itself, read back and compared with
// the place the processor finds for the same triangles; then the same again with one thing changed. On a PC there is nothing to see
// (tools/view --check); on a console the log says which step goes wrong.

#include <algorithm>
#include <cmath>
#include <cstring>

#ifdef __vita__
#include <psp2/kernel/threadmgr.h>
#include <vitaGL.h>
#else
#include <GLES2/gl2.h>
#endif

#include "render/screen.h"

namespace t4r {
void say(const char* format, ...);
namespace {
constexpr int kW = 240, kH = 136;
constexpr u32 kMost = 6144; // corners of a draw that is tried
struct V {
    double x, y, z, w;
};
using Mask = std::vector<u8>;

V placed(const float (&row)[4][4], double x, double y, double z) {
    double p[4];
    for (int k = 0; k < 4; k++)
        p[k] = row[0][k] * x + row[1][k] * y + row[2][k] * z + row[3][k];
    return {p[0], p[1], p[2], p[3]};
}
// What is before the eye and not past the far end, by the pixels' middles.
void fill(Mask& to, const V (&t)[3]) {
    V in[8] = {t[0], t[1], t[2]}, out[8];
    int n = 3;
    for (int plane = 0; plane < 2 && n; plane++) {
        const auto side = [&](const V& v) { return plane ? v.w + v.z : v.w - v.z; };
        int m = 0;
        for (int k = 0; k < n; k++) {
            const V &a = in[k], &b = in[(k + 1) % n];
            const double da = side(a), db = side(b);
            if (da >= 0)
                out[m++] = a;
            if ((da < 0) != (db < 0)) {
                const double s = da / (da - db);
                out[m++] = {a.x + (b.x - a.x) * s, a.y + (b.y - a.y) * s, a.z + (b.z - a.z) * s, a.w + (b.w - a.w) * s};
            }
        }
        n = m;
        std::copy(out, out + n, in);
    }
    double px[8], py[8];
    for (int k = 0; k < n; k++) {
        if (in[k].w <= 1e-9)
            return;
        px[k] = (in[k].x / in[k].w + 1) * kW / 2, py[k] = (in[k].y / in[k].w + 1) * kH / 2;
    }
    for (int k = 2; k < n; k++) {
        const double ax = px[0], ay = py[0], bx = px[k - 1], by = py[k - 1], cx = px[k], cy = py[k];
        const double area = (bx - ax) * (cy - ay) - (by - ay) * (cx - ax);
        if (area == 0 || !std::isfinite(area))
            continue;
        const int x0 = int(std::clamp(std::min({ax, bx, cx}), 0.0, double(kW))), x1 = int(std::clamp(std::max({ax, bx, cx}) + 1, 0.0, double(kW)));
        const int y0 = int(std::clamp(std::min({ay, by, cy}), 0.0, double(kH))), y1 = int(std::clamp(std::max({ay, by, cy}) + 1, 0.0, double(kH)));
        for (int y = y0; y < y1; y++)
            for (int x = x0; x < x1; x++) {
                const double X = x + 0.5, Y = y + 0.5;
                const double u = ((bx - ax) * (Y - ay) - (by - ay) * (X - ax)) / area, v = ((cx - bx) * (Y - by) - (cy - by) * (X - bx)) / area, w = ((ax - cx) * (Y - cy) - (ay - cy) * (X - cx)) / area;
                if (u >= 0 && v >= 0 && w >= 0)
                    to[size_t(y * kW + x)] = 1;
            }
    }
}
// What was drawn, when it is there to be read: Vita3K gives the picture before when asked at once, so it is asked twice.
void read(int w, int h, u32* to) {
    glFinish();
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, to);
#ifdef __vita__
    sceKernelDelayThread(20000);
    glReadPixels(0, 0, w, h, GL_RGBA, GL_UNSIGNED_BYTE, to);
#endif
}
// Pixels of `a` with none of `b` at them or beside them.
u32 beyond(const Mask& a, const Mask& b, bool over) {
    u32 n = 0;
    for (int y = 0; y < kH; y++)
        for (int x = 0; x < kW; x++) {
            if (!a[size_t((over ? kH - 1 - y : y) * kW + x)])
                continue;
            bool near = false;
            for (int v = std::max(y - 1, 0); v <= std::min(y + 1, kH - 1) && !near; v++)
                for (int u = std::max(x - 1, 0); u <= std::min(x + 1, kW - 1) && !near; u++)
                    near = b[size_t((over ? kH - 1 - v : v) * kW + u)];
            n += !near;
        }
    return n;
}
} // namespace

u32 Screen::check(const Frame& f, const std::function<void(const char*, int, int, const u32*)>& keep) {
    if (!meshes_ || !meshes_->corners)
        return 0;
    // The whole picture as always, and with the chip done after every draw.
    std::vector<u32> px[2];
    for (int k = 0; k < 2; k++) {
        px[k].resize(size_t(kWidth) * kHeight);
        one_by_one_ = k;
        draw(f);
        one_by_one_ = false;
        read(kWidth, kHeight, px[k].data());
        keep(k ? "check1" : "check0", kWidth, kHeight, px[k].data());
    }
    u32 other = 0;
    for (size_t k = 0; k < px[0].size(); k++) {
        int most = 0;
        for (int c = 0; c < 24; c += 8)
            most = std::max(most, std::abs(int(px[0][k] >> c & 255) - int(px[1][k] >> c & 255)));
        other += most > 24;
    }
    say("check: %u draws, %u places, %u skins; one by one %u pixels are others", u32(f.draws.size()), u32(f.places.size()), u32(f.skins.size()), other);
    px[0] = {}, px[1] = {};

    const Meshes& all = *meshes_;
    Meshes own;
    own.parts = 1;
    // In what the picture leaves free: the console has no more of this memory to give.
    const u32 end = (f.order_used + Frame::kOrderStep - 1) & ~(Frame::kOrderStep - 1);
    if (all.parts < 3 || all.corners_used > 2 * Meshes::kPart || end + kMost > f.order_room) {
        say("check: no room (%u corners of meshes, %u of %u of the order)", all.corners_used, f.order_used, f.order_room);
        return 0;
    }
    own.corners = all.corners + 2 * Meshes::kPart;
    u16* const count = f.order + end;
    for (u32 k = 0; k < kMost; k++)
        count[k] = u16(k);

    Frame t;
    t.corners = f.corners, t.used = f.used, t.targets = f.targets, t.shape = f.shape, t.skins = f.skins, t.number = 1;
    for (TargetSize& s : t.targets)
        s.wipe = false;
    t.targets.push_back({0x7E57, kW, kH, true, true});
    t.shown = u16(t.targets.size() - 1);

    enum { kAsIs, kInOrder, kFlat, kTurned, kPosed, kScreen, kWays };
    static constexpr const char* kNames[kWays] = {"as it is", "in order", "without depth", "depth turned", "bones by the processor", "all by the processor"};
    u32 sums[2][kWays][2] = {}, tried[2] = {}, wrong = 0, kept = 0;
    std::vector<V> at;
    std::vector<gs::MeshCorner> posed;
    std::vector<u32> back(size_t(kW) * kH);
    for (int skin = 0; skin < 2; skin++) {
        std::vector<u32> these;
        for (u32 k = 0; k < f.draws.size(); k++)
            if (const Draw& d = f.draws[k]; d.mesh && !d.joint && !d.shaded() && d.skin == bool(skin) && !d.copy && d.count >= 12 && d.count <= kMost && f.targets[d.target].w >= 640)
                these.push_back(k);
        // First what passes the eye's plane: that is where cutting matters.
        const auto passes = [&](u32 k) {
            const Draw& d = f.draws[k];
            bool before = false, behind = false;
            for (u32 n = 0; n < d.count && !skin; n++) {
                const gs::MeshCorner& c = all.corners[size_t(d.part) * Meshes::kPart + f.order[d.first + n]];
                (placed(f.places[d.place].row, c.x, c.y, c.z).w > 0 ? before : behind) = true;
            }
            return before && behind;
        };
        std::vector<u32> first;
        for (const u32 k : these)
            if (first.size() < 5 && passes(k))
                first.push_back(k);
        const u32 want = 14, step = std::max<u32>(1, u32(these.size()) / want);
        std::vector<u32> turns = first;
        for (u32 n = 0; n < these.size(); n += step)
            turns.push_back(these[n]);
        for (u32 n = 0; n < these.size(); n++) // in place of those too small
            if (n % step)
                turns.push_back(these[n]);
        for (u32 n = 0, asked = 0; n < turns.size() && tried[skin] < want && asked < 80; n++, asked++) {
            Draw d = f.draws[turns[n]];
            const Place place = f.places[d.place];
            const gs::MeshCorner* const from = all.corners + size_t(d.part) * Meshes::kPart;
            at.clear(), posed.clear();
            u32 behind = 0;
            for (u32 k = 0; k < d.count; k++) {
                const u32 i = f.order[d.first + k];
                gs::MeshCorner c = from[skin ? 2 * i : i];
                if (skin) {
                    gs::MeshHold h;
                    std::memcpy(&h, &from[2 * i + 1], sizeof h);
                    double p[3] = {};
                    for (int b = 0; b < 4; b++)
                        for (int r = 0; r < 3; r++) {
                            const float* const m = f.skins[d.hold].bone[3 * std::min<u32>(h.bone[b], gs::MeshSkin::kBones - 1) + u32(r)];
                            p[r] += h.weight[b] * (double(m[0]) * c.x + double(m[1]) * c.y + double(m[2]) * c.z + m[3]);
                        }
                    c.x = float(p[0]), c.y = float(p[1]), c.z = float(p[2]);
                }
                V v = placed(place.row, c.x, c.y, c.z);
                if (skin) {
                    const double near = v.w - c.bias;
                    v = {v.x * near / v.w, v.y * near / v.w, v.z + c.bias, near};
                    c.bias = 0;
                } else {
                    v.z = d.backdrop ? -0.99999 * v.w : v.z + double(c.bias) * place.lit[3] * v.w;
                }
                behind += v.w <= 0 || v.z > v.w;
                at.push_back(v), posed.push_back(c);
            }
            Mask right(size_t(kW) * kH);
            for (size_t k = 0; k + 2 < at.size(); k += 3)
                fill(right, {at[k], at[k + 1], at[k + 2]});
            u32 area = 0;
            for (const u8 m : right)
                area += m;
            if (area < 40 && n >= first.size()) // too small to say anything
                continue;
            tried[skin]++;
            char line[400];
            int l = std::snprintf(line, sizeof line, "check: %s %u, %u corners, %u behind, %u pixels:", skin ? "fighter" : "stage", turns[n], d.count, behind, area);
            d.test = 1, d.blend = d.lift = d.fog = false, d.fixed_alpha = true, d.fix = 1, d.mask = 15, d.away = 0, d.target = t.shown;
            d.depth = 1, d.depth_write = true, d.clip[0] = d.clip[1] = 0, d.clip[2] = kW, d.clip[3] = kH;
            for (int way = 0; way < kWays; way++) {
                if ((way == kPosed && !skin) || (way == kScreen && behind))
                    continue;
                Draw o = d;
                Place p = place;
                o.place = 0;
                t.order = f.order, t.order_used = f.order_used;
                meshes_ = &all;
                if (way == kInOrder || way == kPosed || way == kScreen) {
                    for (u32 k = 0; k < d.count; k++) {
                        const u32 i = f.order[d.first + k];
                        if (way == kInOrder && skin) {
                            std::memcpy(own.corners + 2 * k, from + 2 * i, 2 * sizeof(gs::MeshCorner));
                        } else if (way == kInOrder) {
                            std::memcpy(own.corners + k, from + i, sizeof(gs::MeshCorner));
                        } else {
                            gs::MeshCorner c = posed[k];
                            if (way == kScreen)
                                c.x = float(at[k].x / at[k].w), c.y = float(at[k].y / at[k].w), c.z = 0, c.bias = 0;
                            std::memcpy(own.corners + k, &c, sizeof c);
                        }
                    }
                    meshes_ = &own, t.order = count, t.order_used = d.count, o.first = 0, o.part = 0;
                    if (way != kInOrder)
                        o.skin = o.mirror = false, o.shine = 0;
                    if (way == kScreen) {
                        std::memset(p.row, 0, sizeof p.row);
                        for (int k = 0; k < 4; k++)
                            p.row[k][k] = 1;
                    }
                }
                if (way == kPosed)
                    p.lit[2] = 1;
                if (way == kFlat)
                    for (auto& row : p.row)
                        row[2] = 0;
                if (way == kTurned)
                    for (auto& row : p.row)
                        row[2] = -row[2];
                t.places.assign(1, p), t.draws.assign(1, o);
                draw(t);
                bind(targets_[t.shown]);
                read(kW, kH, back.data());
                Mask got(back.size());
                for (size_t k = 0; k < back.size(); k++)
                    got[k] = back[k] >> 24 > 127;
                // Which row is read first is the library's affair.
                Mask over(got.size());
                for (int y = 0; y < kH; y++)
                    std::copy_n(&got[size_t(y) * kW], kW, &over[size_t(kH - 1 - y) * kW]);
                u32 more = beyond(got, right, false), less = beyond(right, got, false);
                if (const u32 m = beyond(over, right, false), s = beyond(right, over, false); m + s < more + less)
                    more = m, less = s;
                sums[skin][way][0] += more, sums[skin][way][1] += less;
                l += std::snprintf(line + l, sizeof line - size_t(l), " %s +%u -%u;", kNames[way], more, less);
                if (way == kAsIs && more + less > 20) {
                    wrong++;
                    if (kept < 6) {
                        for (size_t k = 0; k < back.size(); k++) // what is right in blue, what the chip made in red
                            back[k] = 0xFF000000 | (got[k] ? 255u : 0) | (right[k] ? 0xFF0000u : 0);
                        const char name[] = {'w', 'r', 'o', 'n', 'g', char('0' + kept++), 0};
                        keep(name, kW, kH, back.data());
                    }
                }
            }
            say("%s", line);
        }
    }
    meshes_ = &all;
    for (int skin = 0; skin < 2; skin++)
        for (int way = 0; way < kWays; way++)
            if (tried[skin])
                say("check: %s, %u draws, %s: %u pixels too many, %u too few", skin ? "fighters" : "stage", tried[skin], kNames[way], sums[skin][way][0], sums[skin][way][1]);
    glFinish();
    return wrong;
}

} // namespace t4r
