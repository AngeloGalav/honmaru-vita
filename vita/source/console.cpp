#include "console.h"
#ifdef HONMARU_SIDE_TIMES
#include "platform/side.h"
#endif
#include "counters.h"

#include <malloc.h>
#include <psp2/display.h>
#include <psp2/power.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>
#include <vitashark.h>

#include <algorithm>
#include <cstdio>

#include "fight/round_begin.h"
#include "base/probe.h"
#include "film.h"
#include "log.h"
#include "pack/backdrop.h"
#include "pack/pack.h"
#include "pack/waves.h"
#include "pace.h"
#include "pad.h"
#include "tools/script.h"

// vitaGL's own: its beginning, and what the chip counts up at each scene's end.
extern "C" void init_gxm(void);
extern "C" SceGxmNotification query_fence;

namespace t4r {

namespace {
const std::string kData = "ux0:data/honmaru", kSettings = kData + "/settings.txt";
constexpr int kHeights[] = {544, 448, 368};
constexpr float kWide = float(Screen::kWidth) / Screen::kHeight; // the screen's own shape: a picture of 544 lines is drawn dot for dot
constexpr u32 kCorners = 60000, kOrder = 160000; // of a picture: twice what a busy fight has

struct Kept {
    const char* name;
    int Settings::* at;
    int most;
};
constexpr Kept kKept[] = {{"shape", &Settings::shape, 1}, {"bars", &Settings::bars, 1}, {"films", &Settings::films, 2}, {"stories", &Settings::stories, 1}, {"height", &Settings::height, 2},
                          {"textures", &Settings::textures, 1}, {"filter", &Settings::filter, 2}, {"models", &Settings::models, 3}, {"endless_select", &Settings::endless, 1}, {"fast_math", &Settings::fast_math, 1}, {"lock", &Settings::lock, 1}};

u32 now_us() { return sceKernelGetProcessTimeLow(); }
} // namespace

void Settings::load(const std::string& path) {
    Bytes text;
    if (!read_file(path, text))
        return;
    text.push_back(0);
    const char* at = reinterpret_cast<const char*>(text.data());
    char name[32];
    for (int value = 0, used = 0; std::sscanf(at, "%31s %d%n", name, &value, &used) == 2; at += used)
        for (const Kept& k : kKept)
            if (std::string(name) == k.name)
                this->*k.at = std::clamp(value, 0, k.most);
}

bool Settings::save(const std::string& path) const {
    std::string text;
    for (const Kept& k : kKept)
        text += std::string(k.name) + " " + std::to_string(this->*k.at) + "\n";
    return write_file(path, ByteSpan(reinterpret_cast<const u8*>(text.data()), text.size()));
}

#ifdef HONMARU_FIGHT_TEST
static constexpr u32 kTestSeconds = 45, kCostAt = 28; // of the fight: its whole test, and when what a picture costs is measured, once
static std::atomic<bool> g_cost{false}, g_quick{true};
// One picture by vitaGL and by libGXM itself: how long each takes, and whether they are the same. Both are kept on the card.
static void both_ways(Screen& screen, const Frame& f, const std::string& folder) {
    Frame t = f;
    t.made.clear(), t.dropped.clear();
    std::vector<u32> px[3];
    for (int k = 0; k < 3; k++) { // vitaGL's twice: what differs by itself
        screen.quick = k == 2;
        screen.draw(t);
        px[k].resize(size_t(Screen::kWidth) * Screen::kHeight);
        glReadPixels(0, 0, Screen::kWidth, Screen::kHeight, GL_RGBA, GL_UNSIGNED_BYTE, px[k].data());
        glFinish();
        u32 all = 0, given = 0;
        constexpr u32 kTimes = 6;
        for (u32 n = 0; n < kTimes; n++) {
            const u32 t0 = now_us();
            screen.draw(t);
            const u32 t1 = now_us();
            glFinish();
            given += t1 - t0, all += now_us() - t0;
        }
        u32 other = 0, most = 0, far = 0;
        for (size_t i = 0; i < px[0].size(); i++) {
            u32 off = 0;
            for (int c = 0; c < 24; c += 8)
                off = std::max(off, u32(std::abs(int(px[0][i] >> c & 255) - int(px[k][i] >> c & 255))));
            other += off != 0, far += off > 8, most = std::max(most, off);
        }
        say("both ways: %s: %u us, of which %u to give %u draws, %u of them by libGXM; %u pixels other than the first's, %u by more than 8, at most %u", k == 2 ? "libGXM" : "vitaGL", unsigned(all / kTimes), unsigned(given / kTimes),
            unsigned(screen.stats.draws), unsigned(screen.stats.quick), unsigned(other), unsigned(far), unsigned(most));
        if (k)
            write_file(folder + (k == 2 ? "/quick.rgba" : "/gl.rgba"), {reinterpret_cast<const u8*>(px[k].data()), px[k].size() * 4});
    }
    // Where libGXM's goes: without the tiles, and by parts (the clock is asked for each, so their sum is more than the whole above).
    screen.quick = true;
    Quick& q = screen.by_hand();
    for (const bool parts : {false, true}) {
        q.tiles = parts, q.timed = parts;
        std::fill(std::begin(q.part_us), std::end(q.part_us), 0);
        u32 given = 0, all = 0;
        for (int n = 0; n < 6; n++) {
            const u32 t0 = q.since = now_us();
            screen.draw(t);
            const u32 t1 = now_us();
            glFinish();
            given += t1 - t0, all += now_us() - t0;
        }
        say("both ways: libGXM %s: %u us, of which %u to give; before %u, programs %u, sources %u, numbers %u, tiles %u, draws %u", parts ? "by parts" : "without tiles", unsigned(all / 6), unsigned(given / 6),
            unsigned(q.part_us[0] / 6), unsigned(q.part_us[1] / 6), unsigned(q.part_us[2] / 6), unsigned(q.part_us[3] / 6), unsigned(q.part_us[4] / 6), unsigned(q.part_us[5] / 6));
    }
    q.tiles = true, q.timed = false;
    // What the memory costs the chip at most: with one small texture for all, and with all corners read from one place while hardly a pixel is drawn.
    const auto whole = [&](const char* name) {
        screen.draw(t), glFinish();
        u32 given = 0, all = 0;
        for (int n = 0; n < 6; n++) {
            const u32 t0 = now_us();
            screen.draw(t);
            given += now_us() - t0;
            glFinish();
            all += now_us() - t0;
        }
        say("memory: %s: %u us, of which %u to give", name, unsigned(all / 6), unsigned(given / 6));
    };
    screen.quick = false, whole("vitaGL, as it is");
    screen.one_texture(true), whole("vitaGL, one small texture"), screen.one_texture(false);
    screen.quick = true;
    for (Draw& d : t.draws)
        if (d.target < t.targets.size() && t.targets[d.target].key >= Canvas::kScreen)
            d.within = false, d.clip[0] = d.clip[1] = 0, d.clip[2] = d.clip[3] = 32;
    whole("libGXM, a corner of the picture");
    q.still = true, whole("libGXM, a corner, no corner of a model fetched"), q.still = false;
}
#endif

Console::Console() : saves_(kData + "/saves"), free_("frames free", kFrames), ready_("frames ready"), begun_("graphics begun"), slots_("jobs free", 2), work_("jobs ready") {}

Console::~Console() {
    sound_.close();
    quit_ = true;
    work_.raise(), free_.raise();
    writer_.join();
    ready_.raise();
    pictures_.join();
}

std::vector<Setting> Console::display() {
    return {{"ASPECT RATIO", "16:9 fills the screen and shows more of the stage\nat the sides. 4:3 is the console's.", {"16:9", "4:3"}, settings_.shape},
            {"LIFE BARS", "In a fight: 4:3 keeps the console's place, 16:9\ngoes to the sides of a wide picture.", {"4:3", "16:9"}, settings_.bars},
            {"MOVIES", "4:3 is how they were made. 16:9 draws them out,\n16:9 CUT leaves out their top and bottom.", {"4:3", "16:9", "16:9 CUT"}, settings_.films},
            {"STORY PICTURES", "The paintings that tell a story. 4:3 is how they\nwere made, 16:9 draws them out.", {"4:3", "16:9"}, settings_.stories},
            {"RESOLUTION", "How finely the picture is drawn. Fewer lines are\nless work for the graphics chip.", {"544 LINES", "448 LINES", "368 LINES"}, settings_.height},
            {"TEXTURES", "Half takes a quarter of the memory and is\nquicker to draw.", {"FULL", "HALF"}, settings_.textures},
            {"TEXTURE FILTER", "Smooth filters everything, Console what the game\nfiltered, Sharp nothing.", {"SMOOTH", "CONSOLE", "SHARP"}, settings_.filter},
            {"MODELS", "For testing. Meshes is the quick way, Strips the old\none; or only the stage or the fighters as meshes.", {"MESHES", "STAGE ONLY", "FIGHTERS ONLY", "STRIPS"}, settings_.models},
            {"FRAME RATE", "30 draws only every other frame of a fight, so that it\nkeeps its speed where 60 are too many.", {"60 FPS", "30 FPS"}, settings_.lock}};
}

void Console::set_display(size_t line, int value) {
    int Settings::* const lines[] = {&Settings::shape, &Settings::bars, &Settings::films, &Settings::stories, &Settings::height, &Settings::textures, &Settings::filter, &Settings::models, &Settings::lock};
    if (line >= std::size(lines))
        return;
    settings_.*lines[line] = value;
    apply_look();
    if (!settings_.save(kSettings))
        say("settings: cannot be written");
}

void Console::set_endless_select(bool on) {
    settings_.endless = on;
    if (!settings_.save(kSettings))
        say("settings: cannot be written");
}
void Console::set_fast_math(bool on) {
    settings_.fast_math = on;
    if (!settings_.save(kSettings))
        say("settings: cannot be written");
}

float Console::shape() const { return film_up_ ? (settings_.films == 0 ? 4.0f / 3 : kWide) : settings_.shape == 0 ? kWide : 4.0f / 3; }

void Console::apply_look() {
    look_ = {shape(), kHeights[std::clamp(settings_.height, 0, 2)], settings_.textures == 1, Recorder::Look::Filter(settings_.filter), settings_.models};
}

std::unique_ptr<FilmDecoder> Console::film() { return std::make_unique<CardFilm>(kData + "/films", sound_); }

bool Console::open(std::string& err) {
    sceIoMkdir(kData.c_str(), 0777);
    sceIoMkdir((kData + "/programs").c_str(), 0777);
#ifdef HONMARU_FIGHT_TEST
    settings_ = {}; // as they come, and no lock
    Quick::testing = true;
    setup_.kind = 1, setup_.stage = 3, setup_.files[0] = 56, setup_.files[1] = 29, setup_.at = 90;
    say("fight test: the demo's fight, over by itself after %u s of it", kTestSeconds);
#else
    settings_.load(kSettings);
#endif
    if (Bytes any; read_file(kData + "/check.txt", any))
        check_ = true;
    if (Bytes any; read_file(kData + "/flash.txt", any))
        flash_ = true;
    if (Bytes any; read_file(kData + "/chip.txt", any))
        cost_ = true;
    if (Bytes any; read_file(kData + "/profile.txt", any))
        profile_ = true;
    pad_open();
    if (!pictures_.start("honmaru picture", 96, 1, 512 << 10, [this] { draw_pictures(); }))
        return err = "no thread for the picture", false;
    begun_.wait();
    if (!failed_.empty())
        return err = failed_, false;
    std::shared_ptr<ByteSource> data = CardFile::open(kData + "/tekken4.pak");
    if (!data)
        return err = "no ux0:data/honmaru/tekken4.pak: make it with honmaru-pack from your disc", false;
    if (!writer_.start("honmaru gs", 97, 2, 512 << 10, [this] { write_pictures(); }))
        return err = "no thread for the GS", false;
    data = honmaru::PackSource::open(data, err);
    if (!data || !disc_.open(data, err))
        return false;
    say("data: open");
    if (!reader_.open())
        say("loads: no thread for them");
    if (!helper_.open())
        say("helper: no thread for it");
    else
        say("helper: on %s", helper_.fourth() ? "the fourth core" : "core 1, the fourth is closed");
    game_ = std::make_unique<Game>(*this, disc_);
    apply_look();
    // For the tests: straight into a fight. fight.txt on the card: the kind of game (1: the computer against itself), the stage, the two fighters' files.
    if (Bytes text; read_file(kData + "/fight.txt", text)) {
        const std::string line(text.begin(), text.end());
        honmaru::Setup s;
        if (std::sscanf(line.c_str(), "%d %d %d %d", &s.kind, &s.stage, &s.files[0], &s.files[1]) >= 1)
            s.at = 90, setup_ = s, say("game: straight to a fight, by fight.txt: stage %d", s.stage);
    }
    if (!(setup_.kind >= 0 ? game_->start(err, 2) : game_->start(err)))
        return false;
    say("game: begun");
    // The stages' water starts already rolling, a million steps on: the packer has worked out where; without its file, now, not when the
    // fight is waited for.
    if (Bytes places; read_file(kData + "/waves.bin", places) && honmaru::read_waves(places))
        say("waves: from the PC");
    else
        waves_.start("honmaru waves", 180, 2, 64 << 10, [work = fight::waves_beforehand(game_->ram())] {
        const u32 t0 = now_us();
        work();
        say("waves: ready after %u ms", unsigned(now_us() - t0) / 1000);
    });
    // The films behind the title and the select, decoded by the packer: read once, the title's first, as it comes first. The other title's is
    // for who has everything (video_request in the core), and is read when it is met.
    film_reader_.start("honmaru backdrop", 180, 1, 64 << 10, [this] {
        const auto get = [](const char* name) {
            const u32 t0 = now_us();
            const std::shared_ptr<CardFile> file = CardFile::open(kData + "/" + name);
            if (file && honmaru::read_backdrop(*file))
                say("%s: read in %u ms", name, unsigned(now_us() - t0) / 1000);
            else
                say("%s: not there, its film is decoded here", name);
        };
        get("title.bin"), get("backdrop.bin");
        honmaru::BackdropHead other;
        if (const std::shared_ptr<CardFile> file = CardFile::open(kData + "/title2.bin"); !file || !file->read_at(0, &other, sizeof other))
            return;
        while (!quit_ && BackdropVideo::last() != other.sum)
            sceKernelDelayThread(200000);
        if (!quit_)
            get("title2.bin");
    });
    if (!sound_.open(game_->sound()))
        say("sound: no thread for it");
    return true;
}

bool Console::start_graphics(std::string& err) {
    vglSetVDMBufferSize(1 << 20);
    vglSetVertexBufferSize(4 << 20);
    vglSetFragmentBufferSize(1 << 20);
    vglSetUSSEBufferSize(512 << 10);
    vglSetupRenderTargetScenesNum(1, 4);
    vglSetCircularPoolSize(2 << 20); // 32 MB otherwise, which pushed the pictures out of the video memory
    init_gxm(); // before the memory is counted: it keeps some for itself
    SceKernelFreeMemorySizeInfo free = {};
    free.size = sizeof free;
    sceKernelGetFreeMemorySize(&free);
    const int video = (free.size_cdram - (32 << 20)) & ~(256 * 1024 - 1), contiguous = std::max(1 << 20, (free.size_phycont - (12 << 20)) & ~((1 << 20) - 1)); // 12 MB of this and 32 of the video memory: the films' decoder and its pictures
    const int ram = std::clamp(int(free.size_user / 3), 12 << 20, 24 << 20) & ~4095;
    vglInitWithCustomSizes(0, Screen::kWidth, Screen::kHeight, ram, video, contiguous, 6 << 20, SCE_GXM_MULTISAMPLE_NONE);
    say("graphics: %d MB of %d free, %d MB of video memory, %d MB contiguous", ram >> 20, int(free.size_user) >> 20, video >> 20, contiguous >> 20);
    if (shark_init(nullptr) < 0)
        return err = "Sony's shader compiler is missing: ur0:data/libshacccg.suprx", false;
    shark_install_log_cb([](const char* text, shark_log_level level, int line) {
        if (level != SHARK_LOG_INFO)
            say("program, line %d: %s", line, text);
    });
    vglWaitVblankStart(GL_TRUE);
    if (!screen_.open(kData + "/programs", err))
        return false;
    if (!screen_.room(frames_, kFrames, kCorners, kOrder))
        return err = "no memory for the picture's corners", false;
    if (!screen_.room(recorder_.meshes, 3)) // 6 MB: a fight has 1
        say("graphics: no memory for the models' meshes: drawn the slow way");
    free = {}, free.size = sizeof free;
    sceKernelGetFreeMemorySize(&free);
    say("graphics: ready; %d MB of memory are nobody's", int(free.size_user) >> 20);
    return true;
}

// How long each picture stays on the screen. vitaGL asks on the display's own thread, just before a picture's turn, and waits after it for as many
// refreshes as eglSwapInterval last said.
namespace {
struct {
    std::atomic<bool> two[8] = {}; // by the picture's number; at most three are under way
    std::atomic<u32> fence[8] = {}; // the chip's count once it has drawn it
    std::atomic<u32> given{0};
    std::atomic<u32> once{0}, twice{0}, longer{0}; // pictures for two fields: how many stayed for one refresh, two, more
    u32 turn = 0;
    int since = 0;
    bool was_two = false;
    Shows shows;
} on_screen;
void next_on_screen(void*) {
    const int count = sceDisplayGetVcount(), stayed = count - on_screen.since;
    if (on_screen.was_two)
        ++(stayed < 2 ? on_screen.once : stayed == 2 ? on_screen.twice : on_screen.longer);
    const bool two = on_screen.two[on_screen.turn++ % 8];
    on_screen.since = count, on_screen.was_two = two;
    const u32 next = on_screen.turn;
    const bool waits = s32(on_screen.given - next) > 0 && s32(*query_fence.address - on_screen.fence[next % 8]) >= 0;
    eglSwapInterval(nullptr, on_screen.shows.refreshes(two, waits));
}
} // namespace

void Console::write_pictures() {
    Counters counters("the GS");
    for (int turn = 0, frame = 0;; turn ^= 1, frame = (frame + 1) % kFrames) {
        work_.wait();
        free_.wait();
        if (quit_)
            return;
        const u32 t0 = now_us();
#ifdef T4R_PROBES
        const u32 sound0 = sound_.spent;
        static u32 count = 0;
        Probe::on = count++ % 64 == 0; // this frame's parts are timed
#endif
        counters.begin();
        Job& job = jobs_[turn];
        Frame& f = frames_[frame];
        recorder_.look = job.look;
        recorder_.begin(f);
        job.drawn.play();
        f.two = job.two;
        recorder_.end(job.shown.fade, job.shown.painted ? job.shown.fade_amount : 1.0f, job.shown.again);
        used_ = f.used, prims_ = f.stats.prims, meshes_ = f.stats.meshes, strips_ = f.stats.strips, lost_ = f.stats.lost, texture_kb_ = u32(recorder_.texture_bytes() / 1024);
        counters.end();
        const u32 spent = now_us() - t0;
        writing_us_ += spent;
        if (spent > writing_most_)
            writing_most_ = spent;
        ready_.raise();
        slots_.raise();
#ifdef T4R_PROBES
        if (Probe::on) {
            std::string line;
            for (int k = 0; k < Probe::kCount; k++)
                if (Probe::times[k]) {
                    char one[80];
                    std::snprintf(one, sizeof one, "; %s %u us in %u", Probe::kNames[k], Probe::spent[k], Probe::times[k]);
                    line += one, Probe::spent[k] = Probe::times[k] = 0;
                }
            say("the GS's frame %u: %u us, %u of them the sound's%s", unsigned(count - 1), unsigned(spent), unsigned(sound_.spent - sound0), line.c_str());
        }
#endif
    }
}

void Console::draw_pictures() {
    Counters counters("the picture");
    if (std::string err; !start_graphics(err))
        failed_ = err.empty() ? "no graphics" : err;
    begun_.raise();
    if (!failed_.empty())
        return;
    vglSetDisplayCallback(next_on_screen);
    u32 was = 0, before = 0; // the count at the end of the picture before
    bool any = false;
    for (int turn = 0;; turn = (turn + 1) % kFrames) {
        ready_.wait();
        if (quit_) {
            vglSetDisplayCallback(nullptr);
            glFinish(), sceGxmDisplayQueueFinish();
            return;
        }
        const u32 t0 = now_us();
        // For measuring (profile.txt on the card): every 15 seconds one picture's time on the chip, group by group.
        counters.begin();
        const u32 now = t0 / 15000000;
        screen_.timed = profile_ && now != was;
        was = now;
        screen_.draw(frames_[turn]);
        counters.end();
        if (screen_.timed) { // and what it looks like
            static int number = 0;
            static std::vector<u32> px;
            px.resize(size_t(Screen::kWidth) * Screen::kHeight);
            glReadPixels(0, 0, Screen::kWidth, Screen::kHeight, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            write_file(kData + "/shot" + std::to_string(number++ % 8) + ".rgba", {reinterpret_cast<const u8*>(px.data()), px.size() * 4});
        }
        // For testing (check.txt on the card), once, in the first fight with models of both kinds: what the chip makes of them. The picture stands
        // still for some seconds.
        static int seen = 0;
        if (const Frame& f = frames_[turn]; check_ && seen >= 0 && (seen = f.skins.size() > 8 && f.places.size() > 20 ? seen + 1 : 0) > 40) {
            seen = -1;
            say("check: begins; the picture stands still for some seconds");
            const u32 wrong = screen_.check(f, [](const char* name, int w, int h, const u32* px) { write_file(kData + "/" + name + ".rgba", {reinterpret_cast<const u8*>(px), size_t(w) * size_t(h) * 4}); });
            say("check: done in %u ms, %u wrong", unsigned((now_us() - t0) / 1000), wrong);
            screen_.draw(f);
        }
        if (const Frame& f = frames_[turn]; flash_ && f.skins.size() > 8 && f.places.size() > 20)
            screen_.flashes(f, [](const char* name, int w, int h, const u32* px) { write_file(kData + "/" + name + ".rgba", {reinterpret_cast<const u8*>(px), size_t(w) * size_t(h) * 4}); });
        // For measuring (chip.txt on the card): a fight's picture some seconds into it, and another after each pause without a fight.
        static int fought = 0, quiet = 0;
        if (const Frame& f = frames_[turn]; cost_) {
            if (f.skins.size() > 8 && f.places.size() > 20)
                fought++, quiet = 0;
            else if (++quiet > 30)
                fought = 0;
            if (fought == 200)
                screen_.cost(f);
        }
#ifdef HONMARU_FIGHT_TEST
        if (g_cost.exchange(false))
            both_ways(screen_, frames_[turn], kData);
        screen_.quick = g_quick;
#endif
        const u32 spent = now_us() - t0;
        if (spent > 60000)
            say("picture: a slow one, %u us: %u textures in %u, %u programs in %u, %u draws", unsigned(spent), unsigned(screen_.stats.made), unsigned(screen_.stats.making_us), unsigned(screen_.stats.programs), unsigned(screen_.stats.programs_us), unsigned(screen_.stats.draws));
        on_screen.two[on_screen.given % 8] = frames_[turn].two;
        vglSwapBuffers(GL_FALSE);
        // The chip draws this one while the next is given to it. The one before must be done: its corners are written over next.
        const u32 t1 = now_us(), mine = query_fence.value;
        on_screen.fence[on_screen.given % 8] = mine, ++on_screen.given;
        while (any && s32(*query_fence.address - before) < 0)
            sceKernelDelayThread(150);
        before = mine;
        chip_us_ += now_us() - t1, picture_us_ += spent, shown_++;
        if (spent > picture_most_)
            picture_most_ = spent;
        draws_ = screen_.stats.draws, scenes_ = screen_.stats.scenes;
        if (any)
            free_.raise();
        any = true;
    }
}

void Console::run() {
    const auto now_ns = [] { return u64(sceKernelGetProcessTimeWide()) * 1000; };
    Pace pace(now_ns());
    int turn = 0; // of jobs_
    std::string script; // for the tests: buttons by the field (tools/script.h) from pad.txt, on top of the pad's
    if (Bytes text; read_file(kData + "/pad.txt", text))
        for (const u8 c : text)
            if (c > ' ')
                script += char(c);
    Counters counters("the game");
    honmaru::Fighters fighters(game_->ram());
    bool fight = false;
    u32 step_us = 0, pairs = 0, pairs_us = 0, pairs_most = 0, pairs_late = 0; // with the lock: two steps and a drawing
    u32 fields = 0, told = 0, unseen = 0, game_us = 0, game_most = 0, waited_us = 0, since = now_us(), sound_told = sound_.spent;
    for (;;) {
        if (fields % 64 == 0)
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
        if (const bool film = game_->film() != nullptr; film != film_up_)
            film_up_ = film, apply_look();
        const u32 t0 = now_us();
        slots_.wait();
        // What a job draws is in the game's RAM for the field after it, no longer: with a field between that was not drawn, it must be done.
        if (pace.skipped())
            slots_.wait(), slots_.raise();
        const bool seen = pace.draws(settings_.lock == 1);
        const u32 t1 = now_us();
        counters.begin();
        Job& job = jobs_[turn];
        job.look = look_, job.two = pace.skipped();
        if (!pace.skipped()) // (ram() would wait for the cloth of a field that was not drawn; what this sets is there by then)
            setup_.before(game_->ram(), int(fields));
        helper_.field_begins(pace.skipped());
        job.shown = game_->frame(pad_word() | (script.empty() ? 0 : honmaru::scripted(script, int(fields))), {}, seen);
        if (!job.shown.unseen)
            job.drawn.swap(now_);
        helper_.field_ends();
        game_->sound().end_field();
        counters.end();
        const u32 t2 = now_us();
        if (job.shown.unseen)
            step_us = t2 - t1;
        else if (job.two) {
            const u32 both = step_us + (t2 - t1);
            ++pairs, pairs_us += both, pairs_most = std::max(pairs_most, both), pairs_late += both > 33366;
        }
        if (job.shown.unseen)
            slots_.raise(), ++unseen; // the picture before stays
        else
            turn ^= 1, work_.raise();
        game_us += t2 - t1, waited_us += t1 - t0, game_most = std::max(game_most, t2 - t1);
        ++fields, ++told;
        // (Not after a field that was not drawn: ram() would wait for the cloth, which has until the next.)
        if (job.shown.unseen) {
        } else if (const honmaru::Fighters now(game_->ram()); (game_->mode() == 4) != fight || !(now == fighters)) {
            fight = game_->mode() == 4, fighters = now;
            if (fight)
                say("fight: the files of the fighters %d and %d, stage %u", now.files[0], now.files[1], unsigned(rd32(game_->ram(), 0x36C578)));
        }
        if (const u32 all = now_us() - since; all >= (game_->mode() == 4 ? 1000000u : 5000000u)) { // a fight changes fast
            const u32 n = std::max<u32>(1, shown_.exchange(0));
            say("mode %u: %u.%u fields a second; the game %u us, at most %u; the GS %u us, at most %u; the picture %u us, at most %u; then the chip %u us; waiting %u us; %u draws in %u scenes, %u corners, of %u triangles %u meshes' and %u by the strip, %u KB of textures, %u lost; sound %u us, late %u; heap %u KB", game_->mode(),
                unsigned(told * 1000000ull / all), unsigned(told * 10000000ull / all % 10), game_us / told, game_most, writing_us_.exchange(0) / told, writing_most_.exchange(0), picture_us_.exchange(0) / n, picture_most_.exchange(0), chip_us_.exchange(0) / n, waited_us / told, draws_.load(), scenes_.load(), used_.load(), prims_.load(), meshes_.load(), strips_.load(),
                texture_kb_.load(), lost_.load(), u32(sound_.spent - sound_told) / told, sound_.late.exchange(0), unsigned(mallinfo().uordblks) / 1024);
            const Game::Spent s = game_->spent();
            const Helper::Idle one = helper_.idle(false), two = helper_.idle(true); // on the same line: a line costs up to 4 ms
            const auto each = [](u32 us, const Helper::Idle& of) { return us / std::max<u32>(1, of.fields); };
            say("  of the game: its routines %u us, its drawing %u (display lists %u, geometry %u); %u fields not drawn; the helper works %u us a field; idle at a field's start %u us, after %u at the one before's work (%u fields, %u without work); after an undrawn field %u us, after %u (%u, %u)", s.step / told, s.draw / told, s.lists / told, s.geometry / told, unseen,
                helper_.worked_us() / told, each(one.idle_us, one), each(one.before_us, one), one.fields, one.none, each(two.idle_us, two), each(two.before_us, two), two.fields, two.none);
            const u32 once = on_screen.once.exchange(0), twice = on_screen.twice.exchange(0), longer = on_screen.longer.exchange(0);
            const u32 speed = u32(told * 1001000000ull / all / 60); // in tenths of a percent
            if (pairs)
                say("  the lock: %u.%u %% of the game's speed, %u.%u pictures a second; two steps and a drawing %u us, at most %u, %u of %u over 33.4 ms; on the screen for two refreshes %u, for more %u, for one %u", speed / 10, speed % 10,
                    unsigned((told - unseen) * 1000000ull / all), unsigned((told - unseen) * 10000000ull / all % 10), pairs_us / pairs, pairs_most, pairs_late, pairs, twice, longer, once);
#ifdef HONMARU_SIDE_TIMES // a core with counters in platform/side.h (tools/time_side.py)
            if (game_->mode() == 4) {
                static constexpr const char* kNames[] = {"motion", "pose", "cloth", "sprites", "rigs", "stage", "flocks"};
                std::string line;
                for (u32 k = 0; k < std::size(kNames); k++) {
                    char of[80];
                    std::snprintf(of, sizeof of, "; %s %u %u %u", kNames[k], side_us[k][0] / told, side_us[k][1] / told, side_us[k][2] / told);
                    line += of, side_us[k][0] = side_us[k][1] = side_us[k][2] = 0;
                }
                say("  beside, us a field, by the game, waited for, by the helper%s; motion: %u calls, the helper free at %u, begun there %u, at most %u us waited for", line.c_str(), motion_n[0], motion_n[1], motion_n[2], motion_n[3]);
                motion_n[0] = motion_n[1] = motion_n[2] = motion_n[3] = 0;
            }
#endif
            pairs = pairs_us = pairs_most = pairs_late = 0;
            told = unseen = game_us = game_most = waited_us = 0, since += all, sound_told = sound_.spent;
        }
#ifdef HONMARU_FIGHT_TEST
        // The fight's clock begins with its first picture. Every two seconds the other way of drawing what is cut out; what a line says is of the way in the line before.
        static u32 fought = 0, turned = 0, way = 1;
        const bool in_fight = game_->mode() == 4 && fight;
        if (const u32 t = now_us(); in_fight && !fought)
            fought = turned = t, say("fight test: begins, way 1"); // what is tried, another in each test: 1 the draws by libGXM itself, 0 by vitaGL
        else if (in_fight && t - turned >= 2000000)
            turned = t, way ^= 1, g_quick = way, say("fight test: way %u", way);
        if (static bool asked = false; in_fight && !asked && now_us() - fought >= kCostAt * 1000000)
            asked = true, g_cost = true;
        if (const u32 t = now_us(); (fought && t - fought >= kTestSeconds * 1000000) || t >= 180000000) {
            say("fight test: %s", fought ? "over" : "no fight came");
            return; // the threads end one after the other (~Console), then main() ends the program: cut off in the middle of its work, it crashed
        }
#endif
        const u64 now = now_ns();
        if (const u64 next = pace.over(!job.shown.unseen, now); now < next)
            sceKernelDelayThread(SceUInt((next - now) / 1000));
    }
}

} // namespace t4r
