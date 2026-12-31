// For testing: which draw makes something that is wrong on one row of a picture. The picture is drawn again and again, each time without one of its draws;
// those that change the row are written down with all their numbers and the triangles that lie on it. On a PC: tools/view --blame.

#include <algorithm>
#include <cmath>
#include <cstdarg>
#include <cstdio>
#include <cstdlib>
#include <string>

#ifdef __vita__
#include <vitaGL.h>
#else
#include <GLES2/gl2.h>
#endif

#include "render/screen.h"

namespace t4r {
void say(const char* format, ...);

void Screen::blame(const Frame& f, int row, const std::function<void(const std::string& name, const void* data, size_t bytes)>& keep) {
    std::string out;
    const auto put = [&](const char* format, ...) {
        char line[600];
        va_list a;
        va_start(a, format);
        out.append(line, size_t(std::clamp(std::vsnprintf(line, sizeof line, format, a), 0, int(sizeof line) - 1)));
        va_end(a);
    };
    const auto rows = [&](const char* name, const float (*m)[4], int n) {
        for (int k = 0; k < n; k++)
            put("  %s%d %.9g %.9g %.9g %.9g\n", name, k, double(m[k][0]), double(m[k][1]), double(m[k][2]), double(m[k][3]));
    };
    Frame t = f;
    t.made.clear(), t.dropped.clear(), t.number = 1;
    std::vector<u32> usual(kWidth), now(kWidth), whole(size_t(kWidth) * kHeight);
    const auto look = [&](std::vector<u32>& to) { draw(t), glFinish(), glReadPixels(0, kHeight - 1 - row, kWidth, 1, GL_RGBA, GL_UNSIGNED_BYTE, to.data()); };
    const auto shot = [&](const std::string& name) { glReadPixels(0, 0, kWidth, kHeight, GL_RGBA, GL_UNSIGNED_BYTE, whole.data()), keep(name + ".rgba", whole.data(), whole.size() * 4); };
    const std::string name = "blame" + std::to_string(f.number);
    look(usual), look(usual), shot(name);
    const auto light = [](u32 p) { return int(p & 255) + int(p >> 8 & 255) + int(p >> 16 & 255); };
    put("picture %d, %u draws, row %d\n", f.number, u32(f.draws.size()), row);
    size_t best = 0;
    long most = 0;
    for (size_t k = 0; k < f.draws.size(); k++) {
        t.draws.assign(f.draws.begin(), f.draws.end());
        t.draws.erase(t.draws.begin() + k);
        look(now);
        int n = 0, x0 = kWidth, x1 = -1;
        long lighter = 0;
        for (int x = 0; x < kWidth; x++)
            if (const int d = light(now[size_t(x)]) - light(usual[size_t(x)]); std::abs(d) > 12)
                n++, lighter += d, x0 = std::min(x0, x), x1 = std::max(x1, x);
        if (n < (row == 484 ? 60 : 8))
            continue;
        const Draw& d = f.draws[k];
        if (lighter > most)
            most = lighter, best = k;
        put("draw %u (%s): %d pixels of the row change, from %d to %d, light %+ld each of 765\n", u32(k), sort_of(d, f).c_str(), n, x0, x1, lighter / n);
        put("  first %u count %u mesh %d part %u place %u away %u thrown %u env %u lamp %d flat %d kind %d tfx %u test %u blend %d sub %d src %d dst %d mask %u depth %u write %d wrap %u target %u source %u texture %u clip %d %d %d %d small %d\n",
            d.first, d.count, d.mesh, d.part, d.place, d.away, d.thrown, d.env, d.lamp, d.flat, int(d.kind), d.tfx, d.test, d.blend, d.subtract, int(d.src), int(d.dst), d.mask, d.depth, d.depth_write, d.wrap, d.target, d.source, d.texture, d.clip[0],
            d.clip[1], d.clip[2], d.clip[3], d.small);
        put("  times %.9g %.9g ref %.9g fix %.9g alphas %.9g %.9g fog %d %.9g %.9g %.9g map %.9g %.9g %.9g %.9g\n", double(d.times[0]), double(d.times[1]), double(d.ref), double(d.fix), double(d.alphas[0]), double(d.alphas[1]), d.fog, double(d.fog_colour[0]),
            double(d.fog_colour[1]), double(d.fog_colour[2]), double(d.map[0]), double(d.map[1]), double(d.map[2]), double(d.map[3]));
        for (u32 n3 = 0; !d.mesh && d.count <= 60 && n3 < d.count; n3++) {
            const Corner& c = f.corners[d.first + n3];
            put("  corner %.9g %.9g %.9g %08x %.9g %.9g %.9g\n", double(c.x), double(c.y), double(c.z), c.rgba, double(c.s), double(c.t), double(c.q));
        }
        if (!d.mesh || d.skin || d.joint || !meshes_)
            continue;
        const Place& p = f.places[d.place];
        rows("row", p.row, 4), rows("lit", &p.lit, 1);
        if (d.shaded())
            rows("world", f.lamps[d.hold].world, 4), rows("view", f.lamps[d.hold].view, 4);
        for (u32 n3 = 0; n3 + 2 < d.count; n3 += 3) {
            const gs::MeshCorner* c[3];
            double q[3][4];
            int above = 0, below = 0, before = 0;
            for (u32 i = 0; i < 3; i++) {
                c[i] = &meshes_->corners[size_t(d.part) * Meshes::kPart + f.order[d.first + n3 + i]];
                for (int a = 0; a < 4; a++)
                    q[i][a] = double(p.row[0][a]) * c[i]->x + double(p.row[1][a]) * c[i]->y + double(p.row[2][a]) * c[i]->z + double(p.row[3][a]);
                before += q[i][3] > 0;
                const double y = 1 - 2 * (row + 0.5) / kHeight, side = q[i][1] - y * q[i][3], other = q[i][1] + y * q[i][3]; // whichever way up the target is
                above += side > 0 || other > 0, below += side < 0 || other < 0;
            }
            if (!before || !above || !below)
                continue;
            put("  triangle %u:", n3 / 3);
            for (u32 i = 0; i < 3; i++)
                put(" [%.9g %.9g %.9g %08x st %.9g %.9g bias %g -> %.6g %.6g %.6g %.6g]", double(c[i]->x), double(c[i]->y), double(c[i]->z), c[i]->rgba, double(c[i]->s), double(c[i]->t), double(c[i]->bias), q[i][0], q[i][1], q[i][2], q[i][3]);
            put("\n");
        }
    }
    if (most > 0) {
        put("the strongest: draw %u\n", u32(best));
        t.draws.assign(f.draws.begin(), f.draws.end());
        t.draws.erase(t.draws.begin() + best);
        look(now), shot(name + "without");
    }
    // The see-through layers whose corners the processor places, over ground that the chip places: so many of the GS's steps of depth nearer or farther,
    // and without the depth's test. What it changes is that the ground's own depth comes out otherwise.
    const auto layer = [](const Draw& d) { return !d.mesh && d.kind != Draw::kSheet && d.blend && d.depth >= 2 && d.source == kNoSlot && d.src == Draw::kDstAlpha; };
    std::vector<std::pair<u32, float>> were;
    for (const Draw& d : f.draws)
        for (u32 k = 0; layer(d) && k < d.count; k++)
            were.push_back({d.first + k, f.corners[d.first + k].z});
    const auto told = [&](const char* what, int steps) {
        look(now);
        int n = 0, x0 = kWidth, x1 = -1;
        long lighter = 0;
        for (int x = 0; x < kWidth; x++)
            if (const int by = light(now[size_t(x)]) - light(usual[size_t(x)]); std::abs(by) > 6)
                n++, lighter += by, x0 = std::min(x0, x), x1 = std::max(x1, x);
        put("%s %d: %d pixels of the row change, from %d to %d, light %+ld each\n", what, steps, n, x0, x1, n ? lighter / n : 0);
    };
    t.draws.assign(f.draws.begin(), f.draws.end());
    put("%u corners of such layers\n", u32(were.size()));
    for (const int steps : {-64, -16, -8, -6, -5, -4, -3, -2, -1, 0, 1, 2, 3, 4, 6, 8, 16, 64}) {
        for (const auto& [at, z] : were)
            f.corners[at].z = z + float(steps) / 65536;
        told("the layers nearer by", steps);
        if (steps == 16)
            shot(name + "nearer");
    }
    for (const auto& [at, z] : were)
        f.corners[at].z = z;
    for (Draw& d : t.draws)
        if (layer(d))
            d.depth = 1, d.depth_write = false;
    told("the layers over all", 0);
    keep(name + ".txt", out.data(), out.size());
    t.draws.assign(f.draws.begin(), f.draws.end());
    look(now); // as it was
    say("blame: picture %d, the strongest is draw %u", f.number, u32(best));
}
} // namespace t4r
