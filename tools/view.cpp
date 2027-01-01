// The console's drawing (vita/source/render) on a PC, with OpenGL ES 2 and no window: pictures of a scripted game as PNGs.
//   view <disc image | data file> --frames N --shots 300,700-760/10 [--pad "560:cross"] [--mode 2] [--stage 0] [--kind 0] [--files 56,12] [--out DIR] [--shape 4:3|16:9] [--half] [--software] [--height 544]
// Prints what the drawing costs at each picture saved.

#define EGL_EGLEXT_PROTOTYPES
#include "platform/side.h"
#include <malloc.h>
#include <EGL/egl.h>
#include <EGL/eglext.h>
#include <GLES2/gl2.h>

#include <cstdarg>
#include <cstring>
#include <set>

#include "common/files.h"
#include "common/png.h"
#include "common/threads.h"
#include "fight/force_draw.h"
#include "game/game.h"
#include "pack/backdrop.h"
#include "pack/pack.h"
#include "render/screen.h"
#include "tools/script.h"
#include "vita/source/settings.h"

namespace t4r {
void say(const char* format, ...) {
    va_list a;
    va_start(a, format);
    std::vfprintf(stderr, format, a);
    va_end(a);
    std::fputc('\n', stderr);
}
} // namespace t4r
using namespace honmaru;

namespace {
class Eyes final : public Platform {
public:
    explicit Eyes(const std::string& saves) : saves_(saves) {}
    gs::Painter* painter() override { return software ? nullptr : &recorder; }
    Workers& workers() override { return alone_; }
    Reader* reader() override { return honmaru::LateReader::asked(); }
    Reader* second_helper() override { // HELPER=2: with the second one
        static OneThread* const one = std::getenv("HELPER") && std::atoi(std::getenv("HELPER")) > 1 ? new OneThread : nullptr;
        return one;
    }
    u32 second_takes() override { return ~(1u << Side::kCloth); } // as on the console
    Reader* helper() override { // HELPER=1 in the environment: as on the console
        static OneThread* const one = std::getenv("HELPER") ? new OneThread : nullptr;
        return one;
    }
    SaveStore& saves() override { return saves_; }
    std::unique_ptr<FilmDecoder> film() override { return {}; }
    void film_sound(const s16*, size_t, int) override {}
    void film_sound_stop() override {}
    std::vector<Setting> display() override { return settings_.lines(); } // the console's own page
    void set_display(size_t line, int value) override { line == 9 ? void(settings_.back = value) : void(); }
    float shape() const override { return software ? 4.0f / 3 : recorder.look.shape; }
    Recorder recorder;
    bool software = false; // the core's own picture, 640 by 448, which is exact: to compare with

private:
    FolderSaves saves_;
    Settings settings_;
    NoWorkers alone_;
};

bool context(std::string& err, bool desktop) { // desktop: OpenGL itself, which counts pixels
    const auto of = reinterpret_cast<PFNEGLGETPLATFORMDISPLAYEXTPROC>(eglGetProcAddress("eglGetPlatformDisplayEXT"));
    EGLDisplay on = of ? of(EGL_PLATFORM_SURFACELESS_MESA, EGL_DEFAULT_DISPLAY, nullptr) : EGL_NO_DISPLAY;
    const EGLint want[] = {EGL_SURFACE_TYPE, EGL_PBUFFER_BIT, EGL_RENDERABLE_TYPE, desktop ? EGL_OPENGL_BIT : EGL_OPENGL_ES2_BIT, EGL_RED_SIZE, 8, EGL_GREEN_SIZE, 8, EGL_BLUE_SIZE, 8, EGL_ALPHA_SIZE, 8, EGL_NONE};
    const EGLint size[] = {EGL_WIDTH, Screen::kWidth, EGL_HEIGHT, Screen::kHeight, EGL_NONE}, two[] = {EGL_CONTEXT_CLIENT_VERSION, 2, EGL_NONE};
    EGLConfig config;
    EGLint n = 0;
    if (on == EGL_NO_DISPLAY || !eglInitialize(on, nullptr, nullptr) || !eglBindAPI(desktop ? EGL_OPENGL_API : EGL_OPENGL_ES_API) || !eglChooseConfig(on, want, &config, 1, &n) || n < 1)
        return err = "no EGL", false;
    const EGLSurface to = eglCreatePbufferSurface(on, config, size);
    const EGLContext c = eglCreateContext(on, config, EGL_NO_CONTEXT, two);
    return eglMakeCurrent(on, to, to, c) || (err = "no OpenGL ES", false);
}
} // namespace

int main(int argc, char** argv) {
    bool meshes = true, times = false;
    std::string programs;
    std::string from, pad, saves = "/tmp/view-saves", out = "build/view", shots;
    int frames = 600, mode = 2, check = -1, cost = -1, blame = -1, loose = 0, heap = 0, draws = 1, unseen = 0;
    Setup setup;
    Fights fights;
    int fights_each = 600;
    if (const char* const list = std::getenv("FIGHTS"))
        fights.read(list);
    if (const char* const each = std::getenv("FIGHTS_EACH"))
        fights_each = std::atoi(each);
    Recorder::Look look;
    bool software = false;
    int cover = 0; // of each so many frames, the pixels put out by each sort of draw, in pictures of the screen's size
    bool sheds = true, spoils = false; // Screen's
    bool lean = true; // Screen::lean
    std::string watched; // where Screen::watch goes
    int small_shift = 2; // Screen::small_shift
    for (int i = 1; i < argc; i++) {
        const std::string a = argv[i];
        const auto next = [&] { return i + 1 < argc ? argv[++i] : ""; };
        if (a == "--frames") frames = std::atoi(next());
        else if (a == "--pad") pad = next();
        else if (a == "--mode") mode = std::atoi(next());
        else if (Setup::takes(a)) setup.option(a, next());
        else if (a == "--saves") saves = next();
        else if (a == "--out") out = next();
        else if (a == "--shots") shots = next();
        else if (a == "--time") times = true;
        else if (a == "--loose") loose = std::atoi(next()); // names the pictures with so many triangles or more outside the meshes
        else if (a == "--heap") heap = std::atoi(next()), mallopt(M_ARENA_MAX, 1); // the memory in use, every so many frames
        else if (a == "--cost") cost = std::atoi(next()); // what that frame's parts cost this machine's chip (render/chip.cpp)
        else if (a == "--blame") blame = std::atoi(next()); // which of that frame's draws make its row 484, or BLAME_ROW (render/blame.cpp)
        else if (a == "--check") check = std::atoi(next()); // that frame's models one by one (render/check.cpp)
        else if (a == "--cover") cover = std::atoi(next());
        else if (a == "--halves") look.halves = std::atoi(next()) != 0;
        else if (a == "--unseen") look.unseen = std::atoi(next()) != 0;
        else if (a == "--solid") look.solid = std::atoi(next()) != 0;
        else if (a == "--shadows") look.small_shadows = std::atoi(next()) != 0;
        else if (a == "--packs") look.packs = std::atoi(next()) != 0;
        else if (a == "--mists") look.small_mists = std::atoi(next()) != 0;
        else if (a == "--gathers") look.gathers = std::atoi(next()) != 0;
        else if (a == "--sheds") sheds = std::atoi(next()) != 0;
        else if (a == "--spoils") spoils = std::atoi(next()) != 0;
        else if (a == "--dense") look.dense = std::atoi(next()) != 0;
        else if (a == "--trip") look.one_trip = std::atoi(next()) != 0;
        else if (a == "--boxes") look.boxes = std::atoi(next()) != 0;
        else if (a == "--bakes") look.bakes = std::atoi(next()) != 0;
        else if (a == "--moving") look.moving = std::atoi(next()) != 0;
        else if (a == "--lifts") look.lifts = std::atoi(next()) != 0;
        else if (a == "--beside") look.leaves_out = std::atoi(next()) == 0; // 1: with what lies beside the picture
        else if (a == "--joins") look.joins = std::atoi(next()) != 0;
        else if (a == "--lean") lean = std::atoi(next()) != 0;
        else if (a == "--worth") look.worth = float(std::atof(next()));
        else if (a == "--mist-size") small_shift = std::atoi(next());
        else if (a == "--watch") watched = next();
        else if (a == "--flats") look.flats = std::atoi(next()) != 0;
        else if (a == "--leads") look.leads = std::atoi(next()) != 0;
        else if (a == "--beds") look.beds = std::atoi(next()) != 0;
        else if (a == "--stacks") look.stacks = std::atoi(next()) != 0;
        else if (a == "--throws") look.throws = std::atoi(next()) != 0;
        else if (a == "--tight") look.tight = std::atoi(next()) != 0;
        else if (a == "--direct") look.direct = std::atoi(next()) != 0;
        else if (a == "--cuts") look.cuts = std::atoi(next()) != 0;
        else if (a == "--models") look.models = std::atoi(next()); // recorder.h
        else if (a == "--programs") programs = next(); // a folder for list.txt: the programs met, for vita/programs.txt
        else if (a == "--backdrop") { // the packer's, as the console has it
            std::string why;
            const auto film = FileSource::open(next(), why);
            if (!film || !read_backdrop(*film))
                return std::fprintf(stderr, "no backdrop\n"), 1;
        }
        else if (a == "--draw") draws = std::max(1, std::atoi(next())); // one frame of so many, as the 30 fps lock does
        else if (a == "--beaten") fight::beaten_most = u32(std::atoi(next())); // 600, as on the console: Tekken Force's beaten enemies leave after so many frames
        else if (a == "--no-meshes") meshes = false;
        else if (a == "--software") software = true;
        else if (a == "--half") look.half_textures = true;
        else if (a == "--height") look.height = std::atoi(next());
        else if (a == "--shape") look.shape = std::strcmp(next(), "4:3") == 0 ? 4.0f / 3 : 16.0f / 9;
        else from = a;
    }
    std::set<int> wanted;
    for (size_t at = 0; at < shots.size();) {
        const size_t end = std::min(shots.find(',', at), shots.size());
        int a = 0, b = 0, step = 1;
        const int n = std::sscanf(shots.substr(at, end - at).c_str(), "%d-%d/%d", &a, &b, &step);
        for (int f = a; f <= (n > 1 ? b : a); f += std::max(step, 1))
            wanted.insert(f);
        at = end + 1;
    }
    std::string err;
    std::shared_ptr<ByteSource> source = FileSource::open(from, err);
    if (u32 magic = 0; source && source->read_at(0, &magic, 4) && magic == kPackMagic)
        source = PackSource::open(source, err);
    Disc disc;
    Screen screen;
    screen.sheds = sheds, screen.spoils = spoils;
    screen.lean = lean, screen.small_shift = small_shift;
    Screen::Watch watch;
    if (!watched.empty())
        watch.room(u32(frames)), screen.watch = &watch;
    Frame frame;
    if (!source || !disc.open(source, err) || !context(err, cover > 0) || !screen.open(programs, err) || !screen.room(&frame, 1, 100000, 200000))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    std::filesystem::create_directories(out);
    Eyes eyes(saves);
    eyes.recorder.look = look, eyes.software = software;
    if (const char* most = std::getenv("MESH_ROOM")) // corners of a part to be used, to try its turns
        eyes.recorder.meshes.most = std::min(u32(std::atoi(most)), Meshes::kPart);
    if (meshes && !screen.room(eyes.recorder.meshes, 3))
        return 1;
    Game game(eyes, disc);
    if (!game.start(err, u32(mode)))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    // THROUGH=n (from frame THROUGH_FROM on, no longer than THROUGH_MOST in a stage): with --walks, Tekken Force's stages one after the other (script.h).
    for (const auto& [name, to] : {std::pair{"THROUGH", &setup.through}, {"THROUGH_FROM", &setup.through_from}, {"THROUGH_MOST", &setup.through_most}})
        if (const char* const v = std::getenv(name))
            *to = std::atoi(v);
    std::vector<s16> pcm(2 * 801);
    std::vector<u32> px(size_t(Screen::kWidth) * Screen::kHeight), rows(px.size());
    for (int f = 0; f < frames; f++) {
        game.time_picture = times && f % 50 == 0;
        eyes.recorder.begin(frame);
        if (fights.list.size()) { // FIGHTS: a list as the console's test has it, FIGHTS_EACH frames from a fight's first picture on
            static int since = -1;
            const bool on = rd32(game.ram(), 0x357D38) == 4 && rd32(game.ram(), 0x357D44) == 13; // it is played
            if (f == 90)
                setup = fights.begin(game.ram(), f);
            if (since < 0 && f > setup.at + 5 && on)
                since = f, fights.same(game.ram()), std::printf("FIGHT %s begins at %d, files %d %d stage %u place %u\n", fights.list[fights.now].name.c_str(), f, Fighters(game.ram()).files[0], Fighters(game.ram()).files[1], rd32(game.ram(), 0x357D5C), rd32(game.ram(), 0x3577E0));
            if (since >= 0 && f - since >= fights_each) {
                if (++fights.now >= fights.list.size())
                    break;
                setup = fights.begin(game.ram(), f), since = -1;
            }
        }
        setup.before(game.ram(), f);
        const Game::Shown shown = game.frame(scripted(pad, f) | setup.presses(game.ram(), f), setup.second(f), f % draws == 0);
        if (shown.unseen)
            unseen++;
        else
            eyes.recorder.end(shown.fade, shown.fade_amount, shown.again);
        if (const u32 one_by_one = frame.stats.prims - frame.stats.meshes - frame.stats.strips; loose && int(one_by_one) >= loose)
            std::printf("%d: %u triangles one by one, %u of meshes, part %u begun\n", f, one_by_one, frame.stats.meshes, eyes.recorder.meshes.begun);
        if (const char* const every = std::getenv("LIE"); every && f % std::max(1, std::atoi(every)) == 0) { // Tekken Force's waiting list: who is still there and since when it lies
            const std::span<u8> ram = game.ram();
            const auto word = [&](u32 at) { return at >= 0x100000 && at < 0x2000000 && at % 4 == 0 ? rd32(ram, at) : 0u; };
            const u32 blk = word(0x357468);
            for (u32 at = blk ? word(blk + 0x1AC) : 0, n = 0; at && n < 64; at = word(at + 0xC), n++)
                if (const u32 who = word(at + 4); who > 0x100000 && who < 0x1FF0000 && ram[who + 0x19B])
                    std::printf("LIE %d who %X time %u\n", f, who, rd16(ram, at + 0x1C));
        }
        // The slow way: models the core has no mesh for go through the PS2's own programs.
        static u32 slow = 0, slow_pictures = 0;
        if (f % draws == 0)
            slow = std::max(slow, frame.stats.strips), slow_pictures += frame.stats.strips > 0;
        if (heap && f % heap == 0) {
            const struct mallinfo2 m = mallinfo2();
            std::printf("%d: mode %u stage %u.%u.%X heap %zu KB, textures %zu KB, meshes %u corners, by the strip at most %u in %u pictures\n", f, rd32(game.ram(), 0x357D38), rd32(game.ram(), 0x357D5C), rd32(game.ram(), 0x357D44), rd32(game.ram(), 0x357830), (m.uordblks + m.hblkhd) / 1024, eyes.recorder.texture_bytes() / 1024, eyes.recorder.meshes.begun * Meshes::kPart + eyes.recorder.meshes.used, slow, slow_pictures);
            slow = slow_pictures = 0;
        }
        if (std::getenv("SAME")) // whether a fight comes out as another did: its draws, its loose corners and the random numbers' state
            std::printf("SAME %d draws %zu corners %u state %08x\n", f, frame.draws.size(), frame.used, rd32(game.ram(), rd32(game.ram(), 0x304B94) + 0x58));
        if (std::getenv("PEOPLE")) { // the draws of those who stand behind the fight, and how many they are
            u32 theirs = 0, corners = 0, more = 0, last = ~0u;
            for (const Draw& d : frame.draws)
                if (d.mesh && d.joint)
                    theirs++, corners += d.count, more += d.place != last, last = d.place;
            std::printf("PEOPLE %d draws %zu theirs %u corners %u places %u\n", f, frame.draws.size(), theirs, corners, more);
        }
        if (const char* const list = std::getenv("LIST"); list && f == std::atoi(list)) // that frame's draws one by one
            for (size_t k = 0; k < frame.draws.size(); k++) {
                const Draw& d = frame.draws[k];
                std::printf("LIST %zu mesh %d place %u part %u skin %d joint %d shaded %d kind %d tfx %u test %u ref %.3g blend %d src %d dst %d mask %u depth %u write %d wrap %u target %u source %u texture %u count %u small %d times %.4g %.4g fix %.3g fog %d area %.0f\n", k, d.mesh, d.place, d.part, d.skin,
                            d.joint, d.shaded(), int(d.kind), d.tfx, d.test, double(d.ref), d.blend, int(d.src), int(d.dst), d.mask, d.depth, d.depth_write, d.wrap, d.target, d.source, d.texture, d.count, d.small, double(d.times[0]), double(d.times[1]), double(d.fix), d.fog, double(d.area));
                for (u32 c = 0; !d.mesh && c < d.count && c < 6; c++)
                    std::printf("CORNER %08x%s", frame.corners[d.first + c].rgba, c == 5 ? "\n" : " ");
            }
        if (f == cost)
            screen.cost(frame);
        if (f == blame)
            screen.blame(frame, std::getenv("BLAME_ROW") ? std::atoi(std::getenv("BLAME_ROW")) : 484, [&](const std::string& name, const void* data, size_t bytes) {
                if (std::FILE* to = std::fopen((out + "/" + name).c_str(), "wb"))
                    std::fwrite(data, 1, bytes, to), std::fclose(to);
            });
        if (f == check)
            screen.check(frame, [](const char*, int, int, const u32*) {});
        if (shown.unseen) // the picture before stays
            ;
        else if (shown.painted) {
        static std::map<u32, std::string> soft_seen;
        if (std::getenv("SOFT"))
            for (const NewTexture& n : frame.made)
                if (n.pal && !n.tex->idx.empty()) {
                    const int w = n.tex->w, h = n.tex->h;
                    int x0 = w, y0 = h, x1 = 0, y1 = 0, some = 0, faint = 0;
                    std::string shape;
                    for (int y = 0; y < h; y++)
                        for (int x = 0; x < w; x++) {
                            const u32 a = (*n.pal)[n.tex->idx[size_t(y) * size_t(w) + size_t(x)]] >> 24;
                            faint += a > 0 && a <= 4;
                            if (a > 0)
                                some++, x0 = std::min(x0, x), x1 = std::max(x1, x + 1), y0 = std::min(y0, y), y1 = std::max(y1, y + 1);
                        }
                    char text[160];
                    std::snprintf(text, sizeof text, "%dx%d, %.0f %% not clear (%.0f %% faint), those within %d %d to %d %d (%.0f %%)", w, h, 100.0 * some / (w * h), 100.0 * faint / (w * h), x0, y0, x1, y1, 100.0 * std::max(0, x1 - x0) * std::max(0, y1 - y0) / (w * h));
                    // How much would be left of it: eight sides round it, and squares of its texels with something in or next to them.
                    std::string more = text;
                    const auto shown = [&](int x, int y) { return x >= 0 && y >= 0 && x < w && y < h && (*n.pal)[n.tex->idx[size_t(y) * size_t(w) + size_t(x)]] >> 24 > 0; };
                    for (int margin : {0, 2, 4}) {
                        int e[4][2] = {{999, -999}, {999, -999}, {999, -999}, {999, -999}};
                        for (int y = 0; y < h; y++)
                            for (int x = 0; x < w; x++)
                                if (shown(x, y)) {
                                    const int v[4] = {x, y, x + y, x - y};
                                    for (int i = 0; i < 4; i++)
                                        e[i][0] = std::min(e[i][0], v[i] - margin * (i < 2 ? 1 : 2)), e[i][1] = std::max(e[i][1], v[i] + margin * (i < 2 ? 1 : 2));
                                }
                        int in = 0;
                        for (int y = 0; y < h; y++)
                            for (int x = 0; x < w; x++) {
                                const int v[4] = {x, y, x + y, x - y};
                                bool is = true;
                                for (int i = 0; i < 4; i++)
                                    is &= v[i] >= e[i][0] && v[i] <= e[i][1];
                                in += is;
                            }
                        std::snprintf(text, sizeof text, "; margin %d: eight sides %.0f %%", margin, 100.0 * in / (w * h));
                        more += text;
                        for (int cell : {4, 8, 16}) {
                            int cells = 0;
                            for (int y = 0; y < h; y += cell)
                                for (int x = 0; x < w; x += cell) {
                                    bool is = false;
                                    for (int b = y - margin; b < y + cell + margin && !is; b++)
                                        for (int a = x - margin; a < x + cell + margin && !is; a++)
                                            is = shown(a, b);
                                    cells += is;
                                }
                            std::snprintf(text, sizeof text, ", by %d %.0f %%", cell, 100.0 * cells * cell * cell / (w * h));
                            more += text;
                        }
                    }
                    soft_seen[n.slot] = more;
                }
        std::vector<u32> counts;
        if (cover && f % cover == 0 && (wanted.empty() || wanted.count(f)))
            screen.counts = &counts;
            screen.draw(frame);
        screen.counts = nullptr;
        if (counts.size() == frame.draws.size() && !counts.empty()) {
            std::map<std::string, std::pair<double, int>> sorts;
            double all = 0;
            for (size_t k = 0; k < counts.size(); k++) {
                const Draw& d = frame.draws[k];
                const std::string name = Screen::sort_of(d, frame);
                const double part = counts[k] / (960.0 * 544);
                sorts[name].first += part, sorts[name].second++, all += part;
            }
            std::vector<std::pair<std::string, std::pair<double, int>>> in(sorts.begin(), sorts.end());
            std::sort(in.begin(), in.end(), [](const auto& a, const auto& b) { return a.second.first > b.second.first; });
            std::printf("cover %d: %.2f pictures in %zu draws:", f, all, counts.size());
            for (size_t k = 0; k < in.size() && in[k].second.first >= 0.03; k++)
                std::printf(" | %s %.2f in %d", in[k].first.c_str(), in[k].second.first, in[k].second.second);
            std::printf("\n");
            if (std::getenv("FLATS")) // each draw that is no mesh's
                for (size_t k = 0; k < counts.size(); k++)
                    if (const Draw& d = frame.draws[k]; !d.mesh)
                        std::printf("  flat %zu %s: tex %u first %u count %u src %d dst %d test %d ref %.2f z %.0f/%d mask %d clip %d %d %d %d lift %d kind %d small %d drawn %.4f\n", k, Screen::sort_of(d, frame).c_str(), unsigned(d.texture), d.first, d.count, int(d.src), int(d.dst), int(d.test), d.ref, double(d.depth), int(d.depth_write), int(d.mask), int(d.clip[0]), int(d.clip[1]), int(d.clip[2]), int(d.clip[3]), int(d.lift), int(d.kind), int(d.small), counts[k] / (960.0 * 544));
            if (std::getenv("SOFT")) { // what is drawn small: how much of the picture it lies over, and what of its images is clear
                for (const Draw& d : frame.draws)
                    if ((d.small || std::getenv("SOFT")[0] == '2') && d.blend && !d.depth_write && !d.mesh && d.dst != Draw::kOne) { // SOFT=2: also what is not drawn small
                        float x0 = 1e9f, y0 = 1e9f, x1 = -1e9f, y1 = -1e9f;
                        double quads = 0, clear = 0, cut = 0, texels = 0;
                        const auto at = soft_seen.find(d.texture);
                        for (u32 k = d.first; k + 5 < d.first + d.count; k += 6) {
                            float a0 = 1e9f, b0 = 1e9f, a1 = -1e9f, b1 = -1e9f;
                            for (u32 c = k; c < k + 6; c++) {
                                const Corner& q = frame.corners[c];
                                a0 = std::min(a0, q.x), a1 = std::max(a1, q.x), b0 = std::min(b0, q.y), b1 = std::max(b1, q.y);
                            }
                            const auto in = [](float v, float most) { return std::clamp(v, 0.0f, most); };
                            const double area = double(in(a1, 960) - in(a0, 960)) * double(in(b1, 544) - in(b0, 544)) / (960.0 * 544);
                            quads += area;
                            if (area > 0)
                                x0 = std::min(x0, in(a0, 960)), x1 = std::max(x1, in(a1, 960)), y0 = std::min(y0, in(b0, 544)), y1 = std::max(y1, in(b1, 544));
                            if (k < d.first + 18 || (k - d.first) % 300 == 0)
                                for (u32 c = k; c < k + 6; c++)
                                    std::printf("%s%.2f,%.2f,%.5f st %.4f,%.4f q %.3f %08x wrap %d%s", c == k ? "  quad " : " | ", frame.corners[c].x, frame.corners[c].y, frame.corners[c].z, frame.corners[c].s, frame.corners[c].t, frame.corners[c].q, frame.corners[c].rgba, int(d.wrap), c == k + 5 ? "\n" : "");
                        }
                        (void)clear, (void)cut, (void)texels;
                        std::printf("  soft%s: tex %u, %u quads, %.2f screens by their boxes, all within %.0f %.0f to %.0f %.0f (%.2f)", d.small ? "" : " full", unsigned(d.texture), d.count / 6, quads, x0, y0, x1, y1, (x1 - x0) * (y1 - y0) / (960.0 * 544));
                        if (at != soft_seen.end())
                            std::printf("; %s", at->second.c_str());
                        std::printf("\n");
                    }
            }
            if (std::getenv("RUNS")) // the picture's draws in their order, joined where they are alike
                for (size_t k = 0; k < counts.size();) {
                    const auto what = [&](size_t n) {
                        const Draw& d = frame.draws[n];
                        return std::string(d.small ? "SMALL " : "") + Screen::sort_of(d, frame) + (d.little ? " little" : "") + (d.source != kNoSlot ? " reads" : "") + " src" + std::to_string(d.src) + " dst" + std::to_string(d.dst);
                    };
                    const std::string of = what(k);
                    double seen = 0, thought = 0;
                    const size_t first = k;
                    for (; k < counts.size() && what(k) == of; k++)
                        seen += counts[k] / (960.0 * 544), thought += frame.draws[k].area / (960.0 * 544);
                    std::printf("  run %zu-%zu %s: drawn %.2f, thought %.2f\n", first, k - 1, of.c_str(), seen, thought);
                }
        }
        } else
            screen.draw_pixels(shown.pixels, Game::kWidth, Game::kHeight, 4.0f / 3, false);
        game.sound().end_field();
        while (game.sound().serve_disc()) {
        }
        game.sound().render(pcm.data(), f % 5 < 4 ? 801 : 800);
        if (const unsigned e = glGetError())
            std::fprintf(stderr, "%d: GL error %X\n", f, e);
        if (static u32 most = 0; screen.stats.numbers > most)
            most = screen.stats.numbers, std::printf("%d: the programs' numbers: %u KB, the most so far, in %u draws\n", f, most / 1024, screen.stats.draws);
        if (!wanted.count(f))
            continue;
        if (software) {
            char name[32];
            std::snprintf(name, sizeof name, "/s%05d.png", f);
            write_png(out + name, Game::kWidth, Game::kHeight, shown.pixels);
            continue;
        }
        glReadPixels(0, 0, Screen::kWidth, Screen::kHeight, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
        for (int y = 0; y < Screen::kHeight; y++)
            std::memcpy(&rows[size_t(y) * Screen::kWidth], &px[size_t(Screen::kHeight - 1 - y) * Screen::kWidth], size_t(Screen::kWidth) * 4);
        size_t clear = 0; // a display that looks at the alpha would show what is behind
        for (u32& p : rows)
            clear += p >> 24 != 255, p |= 0xFF000000;
        if (clear)
            std::printf("%d: %zu pixels are not opaque\n", f, clear);
        char name[32];
        std::snprintf(name, sizeof name, "/f%05d.png", f);
        write_png(out + name, Screen::kWidth, Screen::kHeight, rows.data());
        std::printf("%d: prims %u (%u of meshes, %u by the strip; %u corners in part %u) corners %u draws %u (%u test) scenes %u programs so far %u; textures %zu KB, new texels %u, lost %u; program changes %u, scissors %u; depth: %u passes, %u read, %u kept, %u missed\n", f, frame.stats.prims, frame.stats.meshes, frame.stats.strips, eyes.recorder.meshes.used, eyes.recorder.meshes.begun, screen.stats.corners, screen.stats.draws, screen.stats.tests,
                    screen.stats.scenes, screen.stats.programs, eyes.recorder.texture_bytes() / 1024, frame.stats.texels, frame.stats.lost, screen.stats.turns, screen.stats.clips, screen.stats.passes, screen.stats.read, screen.stats.kept, screen.stats.missed);
    }
    if (!watched.empty())
        if (std::FILE* const to = std::fopen(watched.c_str(), "wb"))
            std::fwrite(watch.px.data(), size_t(Screen::Watch::kW) * Screen::Watch::kH * 2, watch.n, to), std::fclose(to);
    if (draws > 1)
        std::printf("%d of %d frames not drawn\n", unseen, frames);
}
