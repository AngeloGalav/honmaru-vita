// The game without a picture or sound, for the tests: from the disc or from the packed data, with scripted buttons. It prints a sum of
// the game's RAM and one of everything the painter is asked to draw, so two builds or two sources can be compared frame by frame.
//   play <disc image | data file> --frames N [--pad "560:cross,700-720:down"] [--every N] [--mode 2] [--saves DIR] [--no-paint] [--quiet]

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>

#include "common/files.h"
#include "common/threads.h"
#include "game/game.h"
#include "gs/draw.h"
#include "pack/pack.h"

using namespace honmaru;

namespace {

u32 mix(u32 h, const void* d, size_t n) { // 32 bits, so that the ARM's build is not all sums
    const u8* p = static_cast<const u8*>(d);
    for (; n >= 4; n -= 4, p += 4) {
        u32 w;
        std::memcpy(&w, p, 4);
        h = (h ^ w) * 0x01000193u, h ^= h >> 15;
    }
    for (; n; n--)
        h = (h ^ *p++) * 0x01000193u;
    return h;
}

class SumPainter final : public gs::Painter {
public:
    u32 sum = 0;
    u64 prims = 0, calls = 0;
    void paint(const gs::DrawState& d, std::span<const gs::Prim> list) override {
        prims += list.size(), calls++;
        const u32 s[] = {d.fb ? d.fb->page : ~0u, d.zb ? d.zb->page : ~0u, u32(d.x0), u32(d.y0), u32(d.x1), u32(d.y1), d.tfx, d.atst, d.aref, d.afail, d.ztst, d.ba, d.bb, d.bc, d.bd, d.fix,
                         d.fog[0], d.fog[1], d.fog[2], d.fbmsk, d.zmax, d.u.mode, u32(d.u.size), u32(d.u.lo), u32(d.u.hi), d.v.mode, u32(d.v.size), u32(d.v.lo), u32(d.v.hi),
                         u32(d.tme) | u32(d.fge) << 1 | u32(d.abe) << 2 | u32(d.fst) << 3 | u32(d.linear) << 4 | u32(d.tcc) << 5 | u32(d.zwrite) << 6 | u32(d.ate) << 7 | u32(d.date) << 8 |
                             u32(d.datm) << 9 | u32(d.colclamp) << 10 | u32(d.pabe) << 11 | u32(d.fba) << 12 | u32(d.fb16) << 13 | u32(d.fb24) << 14 | u32(d.smooth) << 15 | u32(d.copy) << 16};
        sum = mix(sum, s, sizeof s);
        const float f[] = {d.tw, d.th, d.narrow, d.aside};
        sum = mix(sum, f, sizeof f);
        if (d.tex)
            sum = mix(sum, &texture(*d.tex), 4);
        if (d.pal)
            sum = mix(sum, d.pal->data(), 1024);
        for (const gs::Prim& p : list)
            for (int k = 0; k < (p.kind == 0 ? 3 : p.kind == 3 ? 1 : 2); k++) {
                const gs::Vertex& v = p.v[k];
                const u32 w[] = {u32(p.kind) | u32(p.flat) << 8 | u32(v.fog) << 16, u32(v.x), u32(v.y), v.z, u32(v.rgba[0]) | u32(v.rgba[1]) << 8 | u32(v.rgba[2]) << 16 | u32(v.rgba[3]) << 24};
                const float t[] = {v.s, v.t, v.q};
                sum = mix(mix(sum, w, sizeof w), t, sizeof t);
            }
    }

private:
    const u32& texture(const gs::Texture& t) {
        const auto [it, fresh] = texts_.try_emplace(t.id, 0);
        if (fresh) {
            const u32 s[] = {u32(t.x0), u32(t.y0), u32(t.w), u32(t.h), u32(t.drawn), t.page, t.psm, t.ta0, t.ta1, u32(t.aem)};
            it->second = mix(mix(mix(0, s, sizeof s), t.idx.data(), t.idx.size()), t.rgba.data(), t.rgba.size() * 4);
        }
        return it->second;
    }
    std::map<u64, u32> texts_;
};

class NoPainter final : public gs::Painter {
    void paint(const gs::DrawState&, std::span<const gs::Prim>) override {}
};

class Head final : public Platform {
public:
    Head(const std::string& saves, bool paint) : saves_(saves), paint_(paint) {}
    gs::Painter* painter() override { return paint_ ? static_cast<gs::Painter*>(&sums) : &none_; }
    Workers& workers() override { return alone_; }
    SaveStore& saves() override { return saves_; }
    std::unique_ptr<FilmDecoder> film() override { return {}; }
    void film_sound(const s16*, size_t, int) override {}
    void film_sound_stop() override {}
    float shape() const override { return 16.0f / 9; }
    SumPainter sums;

private:
    FolderSaves saves_;
    NoWorkers alone_;
    NoPainter none_;
    bool paint_;
};

// The pad's word as the game reads it (honmaru docs/specs/input.md).
u32 button(const std::string& s) {
    static const char* const names[] = {"l1", "l2", "r1", "r2", "triangle", "circle", "cross", "square", "select", "l3", "r3", "start", "up", "right", "down", "left"};
    for (u32 k = 0; k < 16; k++)
        if (s == names[k])
            return 1u << k;
    std::fprintf(stderr, "what button is %s?\n", s.c_str());
    std::exit(2);
}
u32 scripted(const std::string& script, int frame) {
    u32 bits = 0;
    for (size_t a = 0; a < script.size();) {
        const size_t end = std::min(script.find(',', a), script.size());
        const std::string item = script.substr(a, end - a);
        a = end + 1;
        int from = 0, to = 0, used = 0;
        if (std::sscanf(item.c_str(), "%d-%d:%n", &from, &to, &used) != 2 || !used) {
            std::sscanf(item.c_str(), "%d:%n", &from, &used);
            to = from;
        }
        if (frame >= from && frame <= to)
            bits |= button(item.substr(size_t(used)));
    }
    return bits;
}

} // namespace

int main(int argc, char** argv) {
    std::string from, pad, saves = "/tmp/play-saves";
    int frames = 600, every = 60, mode = 2;
    bool paint = true, quiet = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const auto next = [&] { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--frames") frames = std::atoi(next());
        else if (a == "--pad") pad = next();
        else if (a == "--every") every = std::max(1, std::atoi(next()));
        else if (a == "--mode") mode = std::atoi(next());
        else if (a == "--saves") saves = next();
        else if (a == "--no-paint") paint = false;
        else if (a == "--quiet") quiet = true;
        else from = a;
    }
    std::string err;
    std::shared_ptr<ByteSource> source = FileSource::open(from, err);
    if (u32 magic = 0; source && source->read_at(0, &magic, 4) && magic == kPackMagic)
        source = PackSource::open(source, err);
    Disc disc;
    if (!source || !disc.open(source, err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    Head head(saves, paint);
    Game game(head, disc);
    if (!game.start(err, u32(mode)))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    using clock = std::chrono::steady_clock;
    double spent = 0, most = 0;
    std::vector<s16> pcm(2 * 801);
    for (int f = 0; f < frames; f++) {
        const auto t0 = clock::now();
        game.frame(scripted(pad, f));
        const double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
        spent += ms, most = std::max(most, ms);
        game.sound().end_field();
        while (game.sound().serve_disc()) {
        }
        game.sound().render(pcm.data(), f % 5 < 4 ? 801 : 800);
        if ((f + 1) % every == 0) {
            if (!quiet)
                std::printf("%6d mode %u ram %08X picture %08X sound %08X prims %llu\n", f + 1, game.mode(), mix(0, game.ram().data(), game.ram().size()), head.sums.sum,
                            mix(0, pcm.data(), pcm.size() * 2), (unsigned long long)head.sums.prims);
            std::fprintf(stderr, "%6d %.3f ms a frame, at most %.3f\n", f + 1, spent / every, most);
            spent = most = 0;
        }
    }
}
