// The game without a picture or sound, for the tests: from the disc or from the packed data, with scripted buttons. It prints a sum of
// the game's RAM and one of everything the painter is asked to draw, so two builds or two sources can be compared frame by frame.
//   play <disc image | data file> --frames N [--pad "560:cross,700-720:down"] [--every N] [--mode 2] [--stage 0] [--kind 0] [--files 56,12] [--saves DIR] [--no-paint] [--quiet]
// For tools/cost.sh, --measure N: from frame N on, the frames go through measured_frame(), which is all that callgrind counts.

#include <malloc.h>

#include <algorithm>
#include <chrono>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <map>
#include <thread>

#if __has_include(<valgrind/callgrind.h>)
#include <valgrind/callgrind.h>
#else
#define CALLGRIND_START_INSTRUMENTATION
#endif

#include "common/files.h"
#include "common/threads.h"
#include "game/game.h"
#include "gs/draw.h"
#include "gs/later.h"
#include "pack/pack.h"
#include "pack/backdrop.h"
#include "pack/waves.h"
#include "fight/round_start.h"
#include "render/recorder.h"
#include "tools/script.h"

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
    bool dump = false; // print each draw
    void paint(const gs::DrawState& d, std::span<const gs::Prim> list) override {
        prims += list.size(), calls++;
        if (dump) {
            const u32 was = sum;
            dump = false, sum = 0;
            paint({.tex = d.tex}, {}), prims -= list.size() * 0;
            const u32 tex = sum;
            sum = 0;
            if (d.pal)
                sum = mix(0, d.pal->data(), d.tex && most_[d.tex->id] < 16 ? 64 : 1024);
            const auto axis = [](const gs::Axis& x) { return std::to_string(x.mode) + ":" + std::to_string(x.size) + "/" + std::to_string(x.lo) + "-" + std::to_string(x.hi); };
            std::printf("draw prims %zu kind %d fb %X z %X tex %08X %d,%d %dx%d%s %s %s %s pal %08X blend %d%d%d%d.%d test %d.%d.%d.%d z%d%s tcc%d tfx%d fog%d lin%d fst%d msk %08X zmax %X clip %d,%d-%d,%d%s%s\n", list.size(), list[0].kind, d.fb ? d.fb->page : 0, d.zb ? d.zb->page : 0xFFF, tex, d.tex ? d.tex->x0 : 0, d.tex ? d.tex->y0 : 0, d.tex ? d.tex->w : 0, d.tex ? d.tex->h : 0,
                        d.tme ? "" : " none", d.tme && d.tex->drawn ? ("DRAWN " + std::to_string(d.tex->page)).c_str() : "-", axis(d.u).c_str(), axis(d.v).c_str(), sum, d.abe ? d.ba : 9, d.bb, d.bc, d.bd, d.fix, d.ate, d.atst, d.aref, d.afail, d.ztst, d.zwrite ? "w" : "", d.tcc, d.tfx, d.fge, d.linear, d.fst, d.fbmsk, d.zmax, d.x0, d.y0, d.x1, d.y1, d.smooth ? " smooth" : "", d.copy ? " copy" : "");
            for (const gs::Prim& p : list)
                for (int k = 0; k < (p.kind == 0 ? 3 : p.kind == 3 ? 1 : 2); k++)
                    std::printf("  %d,%d %X %02X%02X%02X%02X fog %u %a %a %a\n", p.v[k].x, p.v[k].y, p.v[k].z, p.v[k].rgba[0], p.v[k].rgba[1], p.v[k].rgba[2], p.v[k].rgba[3], p.v[k].fog, double(p.v[k].s), double(p.v[k].t), double(p.v[k].q));
            dump = true, sum = was, calls--;
        }
        const u32 s[] = {d.fb ? d.fb->page : ~0u, d.zb ? d.zb->page : ~0u, u32(d.x0), u32(d.y0), u32(d.x1), u32(d.y1), d.tfx, d.atst, d.aref, d.afail, d.ztst, d.ba, d.bb, d.bc, d.bd, d.fix,
                         d.fog[0], d.fog[1], d.fog[2], d.fbmsk, d.zmax, d.u.mode, u32(d.u.size), u32(d.u.lo), u32(d.u.hi), d.v.mode, u32(d.v.size), u32(d.v.lo), u32(d.v.hi),
                         u32(d.tme) | u32(d.fge) << 1 | u32(d.abe) << 2 | u32(d.fst) << 3 | u32(d.linear) << 4 | u32(d.tcc) << 5 | u32(d.zwrite) << 6 | u32(d.ate) << 7 | u32(d.date) << 8 |
                             u32(d.datm) << 9 | u32(d.colclamp) << 10 | u32(d.pabe) << 11 | u32(d.fba) << 12 | u32(d.fb16) << 13 | u32(d.fb24) << 14 | u32(d.smooth) << 15 | u32(d.copy) << 16};
        const u32 before = sum;
        sum = mix(0, s, sizeof s);
        const float f[] = {d.tw, d.th, d.narrow, d.aside};
        sum = mix(sum, f, sizeof f);
        if (d.tex)
            sum = mix(sum, &texture(*d.tex), 4);
        if (d.pal)
            sum = mix(sum, d.pal->data(), d.tex && most_[d.tex->id] < 16 ? 64 : 1024); // a palette of 16 has no more
        const u32 state = sum; // a draw in two calls is the same draw
        sum = state == last_ ? before : mix(before, &state, 4);
        last_ = state;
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
            most_[t.id] = t.idx.empty() ? 0 : *std::max_element(t.idx.begin(), t.idx.end());
            it->second = mix(mix(mix(0, s, sizeof s), t.idx.data(), t.idx.size()), t.rgba.data(), t.rgba.size() * 4);
        }
        return it->second;
    }
    u32 last_ = 0;
    std::map<u64, u32> texts_;
    std::map<u64, u8> most_; // the highest index
};

class NoPainter final : public gs::Painter {
public:
    bool meshes = false; // as the Vita's painter: strips and meshes are its own work
private:
    void paint(const gs::DrawState&, std::span<const gs::Prim>) override {}
    bool strip(const gs::DrawState&, const Strip&) override { return meshes; }
    bool takes(const std::shared_ptr<const gs::Mesh>&) override { return meshes; }
    bool blocks() override { return true; }
    bool shades(const gs::MeshShade& s) override { return meshes && (s.thrown || s.mirror || ((s.look <= 3 || s.look == 7) && (s.light == 0 || s.light == 2))); }
    bool silhouettes() override { return meshes; }
};

// A film made up here, of so many pictures: to see that the game shows each of them, by its fields or by a clock of the film's own.
class MadeUpFilm final : public FilmDecoder {
public:
    MadeUpFilm(int pictures, bool own_clock) : pictures_(pictures), own_(own_clock) {}
    bool open(const Disc&, int film, std::string&) override { return film_ = film, true; }
    bool next(Picture& out) override {
        const int now = own_ ? asked_++ * 3 / 7 : asked_++; // the clock's: a little slower than a picture every two fields
        if (now >= pictures_)
            return false;
        if (now == shown_)
            return true;
        shown_ = now;
        out.width = 640, out.height = 448;
        out.rgba.resize(640 * 448);
        for (size_t i = 0; i < out.rgba.size(); i++)
            out.rgba[i] = 0xFF000000 | u32(i * u32(now + 1) * 2654435761u + u32(film_)) >> 8;
        return true;
    }
    void read_audio(size_t frames, std::vector<s16>& out) override { out.insert(out.end(), own_ ? 0 : 2 * frames, s16(asked_)); }
    int at() const override { return own_ ? std::max(shown_, 0) : -1; }

private:
    int pictures_, film_ = 0, asked_ = 0, shown_ = -1;
    bool own_;
};

class Head final : public Platform {
public:
    Head(const std::string& saves, bool paint) : saves_(saves), paint_(paint) {}
    gs::Painter* painter() override { return record ? static_cast<gs::Painter*>(&written) : late ? static_cast<gs::Painter*>(&queue[0]) : paint_ ? static_cast<gs::Painter*>(&sums) : &none_; }
    Workers& workers() override { return alone_; }
    Reader* reader() override { return honmaru::LateReader::asked(); }
    Reader* helper() override { // HELPER=1 in the environment: as on the console
        static OneThread* const one = std::getenv("HELPER") ? new OneThread : nullptr;
        return one;
    }
    SaveStore& saves() override { return saves_; }
    std::unique_ptr<FilmDecoder> film() override { return films ? std::make_unique<MadeUpFilm>(films, films_by_time) : nullptr; }
    int films = 0; // pictures of a made-up one; none: they are passed over
    bool films_by_time = false;
    void film_sound(const s16*, size_t n, int) override { film_frames += n; }
    size_t film_frames = 0;
    void film_sound_stop() override {}
    float shape() const override { return 16.0f / 9; }
    SumPainter sums;
    NoPainter none_;
    bool late = false; // each picture is painted when the game is done with the next one: as late as it can get on another thread
    gs::Later queue[2]{gs::Later(sums), gs::Later(sums)};
    // The console's own painter, as its GS's thread has it, writing pictures nobody draws.
    bool record = false;
    Recorder recorder;
    gs::Later written{recorder};
    Frame frames[3];
    int turn = 0;
    void room() {
        u16* const order = new u16[3 * Meshes::kFixed + 3 * 200000];
        for (u32 k = 0; k < 3; k++) {
            Frame& f = frames[k];
            f.corners = new Corner[f.room = 100000], f.order = order, f.order_from = 3 * Meshes::kFixed + k * 200000, f.order_room = f.order_from + 200000;
        }
        recorder.meshes.fixed = order;
        recorder.meshes.corners = new gs::MeshCorner[size_t(3) * Meshes::kPart + Meshes::kMoving * Meshes::kPictures];
        recorder.meshes.parts = 3, recorder.meshes.moving = 3;
        record = true;
    }

private:
    FolderSaves saves_;
    NoWorkers alone_;
    bool paint_;
};

// The pad's word as the game reads it (honmaru docs/specs/input.md).

} // namespace

__attribute__((noinline)) void measured_frame(Game& game, u32 pad) {
    game.frame(pad);
    asm volatile("");
}

__attribute__((noinline)) void gs_thread(Head& head, const Game::Shown& shown) { // what is counted for the GS's thread
    head.recorder.begin(head.frames[head.turn]);
    head.written.play();
    head.recorder.end(shown.fade, shown.painted ? shown.fade_amount : 1.0f, shown.again);
    head.turn = (head.turn + 1) % 3;
    asm volatile("");
}

int main(int argc, char** argv) {
    std::string from, pad, saves = "/tmp/play-saves";
    int slow = 0;
    bool record = false;
    bool poses_now = false;
    int frames = 600, every = 60, mode = 2, measure = -1, dump = -1;
    Setup setup;
    std::string ram_to;
    int films = 0;
    bool films_by_time = false;
    bool paint = true, quiet = false, meshes = false, late = false, beside = false;
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const auto next = [&] { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--frames") frames = std::atoi(next());
        else if (a == "--pad") pad = next();
        else if (a == "--every") every = std::max(1, std::atoi(next()));
        else if (a == "--mode") mode = std::atoi(next());
        else if (Setup::takes(a)) setup.option(a, next());
        else if (a == "--saves") saves = next();
        else if (a == "--measure") measure = std::atoi(next());
        else if (a == "--dump") dump = std::atoi(next()); // each draw of that frame, and its corners
        else if (a == "--films") films = std::atoi(next()); // made-up ones of so many pictures, where the disc's would be
        else if (a == "--films-by-time") films_by_time = true;
        else if (a == "--ram") ram_to = next(); // the game's memory at the end, into a file
        else if (a == "--no-paint") paint = false;
        else if (a == "--late") late = true;
        else if (a == "--backdrop") {
            std::string why;
            const auto film = FileSource::open(next(), why);
            if (!film || !read_backdrop(*film))
                return std::fprintf(stderr, "no backdrop\n"), 1;
        }
        else if (a == "--waves") { // the packer's, as the console has them
            Bytes places;
            if (std::FILE* w = std::fopen(next(), "rb")) {
                places.resize(1 << 16), places.resize(std::fread(places.data(), 1, places.size(), w));
                std::fclose(w);
            }
            if (!read_waves(places))
                return std::fprintf(stderr, "no places of the water\n"), 1;
        }
        else if (a == "--beside") beside = true; // the pictures on a thread of their own, for the thread sanitizer
        else if (a == "--meshes") paint = false, meshes = true;
        else if (a == "--record") record = true; // through the console's painter; for callgrind: --toggle-collect='gs_thread*'
        else if (a == "--quiet") quiet = true;
        else if (a == "--poses-now") poses_now = true; // the motions' first poses all at once, as the original
        else if (a == "--slow") slow = std::atoi(next()); // names the frames whose game took longer, in microseconds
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
    head.films = films, head.films_by_time = films_by_time;
    head.none_.meshes = meshes, head.late = late || beside;
    if (record)
        head.room();
    std::string line; // of --late, until its picture is painted
    Game game(head, disc);
    if (!game.start(err, u32(mode)))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    using clock = std::chrono::steady_clock;
    double spent = 0, most = 0;
    std::vector<s16> pcm(2 * 801);
    for (int f = 0; f < frames; f++) {
        const auto t0 = clock::now();
        std::thread other;
        if (beside)
            other = std::thread([&] { head.queue[1].play(); });
        setup.before(game.ram(), f);
        if (poses_now)
            t4r::fight::first_poses_finish(game.ram(), t4r::fight::hook_call_f);
        if (dump >= 0)
            head.sums.dump = f == dump;
        if (f == measure)
            CALLGRIND_START_INSTRUMENTATION;
        if (record)
            gs_thread(head, game.frame(scripted(pad, f), setup.second(f)));
        else if (measure >= 0 && f >= measure)
            measured_frame(game, scripted(pad, f));
        else
            game.frame(scripted(pad, f), setup.second(f));
        if (beside)
            other.join(), head.queue[1].swap(head.queue[0]);
        const double ms = std::chrono::duration<double, std::milli>(clock::now() - t0).count();
        spent += ms, most = std::max(most, ms);
        if (slow && ms * 1000 > slow)
            std::printf("frame %d, mode %u: %.1f ms\n", f, unsigned(game.mode()), ms);
        game.sound().end_field();
        while (game.sound().serve_disc()) {
        }
        game.sound().render(pcm.data(), f % 5 < 4 ? 801 : 800);
        const auto tell = [&] {
            if (!line.empty())
                std::printf(line.c_str(), head.sums.sum, (unsigned long long)head.sums.prims);
            line.clear();
        };
        if (late) {
            head.queue[1].play(), head.queue[1].swap(head.queue[0]);
            tell();
        }
        if ((f + 1) % every == 0) {
            if (!quiet) {
                char text[200];
                std::snprintf(text, sizeof text, "%6d mode %u ram %08X picture %%08X sound %08X prims %%llu\n", f + 1, game.mode(), mix(0, game.ram().data(), game.ram().size()), mix(0, pcm.data(), pcm.size() * 2));
                line = text;
                if (!late || f + 1 == frames)
                    head.queue[1].play(), tell();
            }
            const struct mallinfo2 m = mallinfo2(); // of the first arena: MALLOC_ARENA_MAX=1 for all of it
            std::fprintf(stderr, "%6d %.3f ms a frame, at most %.3f; mode %u, %zu KB of memory\n", f + 1, spent / every, most, unsigned(game.mode()), (m.uordblks + m.hblkhd) / 1024);
            spent = most = 0;
        }
    }
    if (std::FILE* to = ram_to.empty() ? nullptr : std::fopen(ram_to.c_str(), "wb")) {
        std::fwrite(game.ram().data(), 1, game.ram().size(), to);
        std::fclose(to);
    }
}
