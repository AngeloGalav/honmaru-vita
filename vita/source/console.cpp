#include "console.h"
#include "frame_times.h"
#include "platform/side.h"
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

#include "fight/force_draw.h"
#include "fight/round_begin.h"
#include "base/probe.h"
#include "film.h"
#include "log.h"
#include "pack/backdrop.h"
#include "pack/pack.h"
#include "pack/waves.h"
#include "pace.h"
#include "pad.h"
#include "title_card.h"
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
static constexpr u32 kTestSeconds = 45; // of the fight: its whole test
// What is tried, by the fifth number of fight.txt and the way of these two seconds: docs/HANDOFF.md, 2026-12-26.
static FrameTimes g_times;
static int g_trial = 3; // 0: nothing of what is tried, and Screen::lean in turns; 1: the core's solid parts, and fast math in turns; 2: these, and small effects in turns; 3: all of it as it is played, nothing in turns; 4: the same without small fog and light; 5: as 3, and what each sort of layer costs the chip, once, 15 s into the fight; 6: as 3, small effects from 1.6 and from 3.2 pictures of them in turns; 7: as 3, Look::lifts on and off in turns; 8: as 3, the second helper on and off in turns; 9: as 3, Look::moving on and off in turns; 10: as 3, Look::gathers on and off in turns; 11: as 3, and the layers' costs in two pictures (costs_now)
static std::atomic<int> g_way{0};
// Trial 11: what each sort of layer costs the chip in two pictures of the fight, by their number after the first hit (the sixth and seventh numbers of
// fight.txt: the fight is the same each time), or, where these are 0, in the first ones that the chip is slow with, some seconds apart.
static int g_cost_at[2] = {};
static std::atomic<u32> g_first_hit{0};
static bool costs_now(u32 number, u32 chip) {
    static u32 mean = 0, last = 0, done = 0;
    mean = (7 * mean + std::min(chip, 40000u)) / 8;
    const u32 hit = g_first_hit;
    if (g_trial != 11 || !hit || done == 2 || number <= hit)
        return false;
    const bool now = g_cost_at[0] ? number - hit == u32(g_cost_at[done]) : mean > 21500 && number - last > 300;
    if (now)
        last = number, done++, say("cost: picture %u, %u after the first hit; the chip had %u us a picture", number, number - hit, mean), mean = 0;
    return now;
}
static std::atomic<bool> g_seen{false};
static Screen::Watch g_watch; // trial 15: as 3, with each picture of the fight kept small
static void tries(Recorder::Look& look) {
    look.solid = g_trial != 0;
    look.small_mists = (g_trial == 2 && g_way == 0) || g_trial == 3 || g_trial >= 5;
    look.leads = g_trial != 18 && g_trial != 19; // 18: as 15, without this
    look.throws = g_trial != 14, look.flats = g_trial != 16; // 16: as 3, without this; 17: as 3, and before_draw does not wait
    look.lifts = g_trial != 7 || g_way == 0;
    look.moving = g_trial != 9 || g_way == 0;
    look.packs = g_trial != 26; // 26: as 3, without packed textures
    look.rows = g_trial != 27;  // 27: as 3, without the rows made on the VS screen
    look.one_trip = g_trial != 35; // 35: as 3, without this
    look.gathers = g_trial == 10 && g_way == 0;
    look.worth = g_trial == 6 && g_way == 1 ? 3.2f : g_trial == 28 ? 1e9f : g_trial == 29 ? 0.3f : 1.6f; // as 3, but soft pieces are never drawn small, 28, or already from 0.3 pictures of them on, 29
    look.small_shadows = g_trial >= 2; // not in turns: its targets would be made anew each time
}
#endif

Console::Console() : saves_(kData + "/saves"), free_("frames free", kFrames), ready_("frames ready"), begun_("graphics begun"), carded_("card made"), introduced_("card shown"), slots_("jobs free", 2), work_("jobs ready") {}

Console::~Console() {
    sound_.close();
    quit_ = true;
    work_.raise(), free_.raise(), carded_.raise();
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
bool Console::fast_math() const {
#ifdef HONMARU_FIGHT_TEST
    return g_trial == 1 && g_way == 1; // whatever the settings have
#endif
    return settings_.fast_math == 1;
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
    setup_.kind = 1, setup_.stage = 3, setup_.files[0] = 28, setup_.files[1] = 28, setup_.at = 90;
    say("fight test: the computer against itself, over by itself after %u s of it", kTestSeconds);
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
    const u32 t0 = now_us();
    if (!title_card(disc_, card_))
        card_.clear(), say("the port's card: no letters for it");
    say("the port's card: made in %u ms", unsigned(now_us() - t0) / 1000);
    carded_.raise();
    if (!reader_.open())
        say("loads: no thread for them");
    if (!helper_.open())
        say("helper: no thread for it");
    else
        say("helper: on %s", helper_.fourth() ? "the fourth core" : "core 1, the fourth is closed");
    if (helper_.is_open() && helper_.fourth() && !second_.open(true))
        say("helper: no thread for a second one");
    game_ = std::make_unique<Game>(*this, disc_);
    fight::beaten_most = 600; // Tekken Force's beaten enemies leave after ten seconds, in the picture or not (Angelo, 2026-12-30)
    apply_look();
    // For the tests: straight into a fight. fight.txt on the card: the kind of game (1: the computer against itself), the stage, the two fighters' files.
    if (Bytes text; read_file(kData + "/fight.txt", text)) {
        const std::string line(text.begin(), text.end());
        honmaru::Setup s;
#ifdef HONMARU_FIGHT_TEST
        std::sscanf(line.c_str(), "%*d %*d %*d %*d %d %d %d", &g_trial, &g_cost_at[0], &g_cost_at[1]);
        tries(recorder_.look), cost_ |= g_trial == 5, say("fight test: trial %d", g_trial);
        if (g_trial == 15 || g_trial == 18)
            g_watch.room(2200);
        waits_ = g_trial != 17;
#endif
        if (std::sscanf(line.c_str(), "%d %d %d %d", &s.kind, &s.stage, &s.files[0], &s.files[1]) >= 1)
            s.at = 90, s.walks = s.kind == 9;
#ifdef HONMARU_FIGHT_TEST
        if (g_trial == 31) // as 3, and from the stage of fight.txt on Tekken Force is played through, some twenty seconds of a stage: the enemies of 15 were slow only then
            s.through = 200, s.through_most = 800;
        if (g_trial == 32) // as 3, in the stage's A, B or C (0 to 2, the sixth number), and with the seventh one what breaks there breaks, every so many frames
            s.place = g_cost_at[0], s.breaks = g_cost_at[1] > 0 ? 600 : -1, s.breaks_every = std::max(g_cost_at[1], 1);
#endif
        if (s.kind >= 0)
            setup_ = s, say("game: straight to a fight, by fight.txt: stage %d", s.stage);
    }
#ifdef HONMARU_FIGHT_TEST
    // fights.txt: several, one after the other, all of it as it is played (trial 3); the times of each in fights/<its name>.txt, and fights/over at the end.
    if (Bytes text, one; !read_file(kData + "/fight.txt", one) && read_file(kData + "/fights.txt", text)) { // (setup_ has the fight of a start without either)
        fights_.read(std::string(text.begin(), text.end()));
        if (!fights_.list.empty())
            g_trial = 3, tries(recorder_.look), setup_ = {}, setup_.kind = 1, setup_.at = 1 << 30, sceIoMkdir((kData + "/fights").c_str(), 0777), say("fight test: %u fights by fights.txt", unsigned(fights_.list.size()));
    }
#endif
#ifdef HONMARU_STRAIGHT
    if (setup_.kind < 0) { // the same way, but nobody plays it for the player: the character select comes first
        static constexpr int kTo[] = {HONMARU_STRAIGHT};
        setup_.kind = kTo[0], setup_.stage = kTo[1], setup_.at = 90, say("game: straight to stage %d of kind %d", kTo[1], kTo[0]);
    }
#endif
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
    const int ram = (std::clamp(int(free.size_user / 3), 12 << 20, 24 << 20) + (10 << 20)) & ~4095; // the 10: the ring of the programs' numbers has 12 MB, not 2 (vita/build.sh)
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
    say("graphics: ready; %d MB of memory are nobody's, %u KB are left of the pictures'", int(free.size_user) >> 20, unsigned(vglMemFree(VGL_MEM_RAM) / 1024));
    return true;
}

// How long each picture stays on the screen. vitaGL asks on the display's own thread, just before a picture's turn, and waits after it for as many
// refreshes as eglSwapInterval last said.
namespace {
struct {
    std::atomic<bool> two[8] = {}; // by the picture's number; at most three are under way
    std::atomic<u32> fence[8] = {}; // the chip's count once it has drawn it
    std::atomic<u32> given{0};
    std::atomic<u32> shown{0}, late{0}; // pictures for one field, and those that stayed for more than one refresh
    std::atomic<u32> once{0}, twice{0}, longer{0}; // pictures for two fields: how many stayed for one refresh, two, more
    u32 turn = 0;
    int since = 0;
    bool was_two = false;
    Shows shows;
} on_screen;
// Pictures of which a thread or the chip had more than a field's 16.7 ms to do, and which of them the most.
struct {
    std::atomic<u32> pictures{0}, over{0}, game{0}, gs{0}, picture{0}, chip{0};
} slow;
void next_on_screen(void*) {
    const int count = sceDisplayGetVcount(), stayed = count - on_screen.since;
    if (on_screen.was_two)
        ++(stayed < 2 ? on_screen.once : stayed == 2 ? on_screen.twice : on_screen.longer);
    else
        ++on_screen.shown, on_screen.late += stayed > 1;
#ifdef HONMARU_FIGHT_TEST
    if (on_screen.turn)
        g_times.of(on_screen.turn - 1).stayed = u32(stayed);
#endif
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
#ifdef HONMARU_FIGHT_TEST
        const u32 sound_before = sound_.spent;
#endif
#ifdef T4R_PROBES
        const u32 sound0 = sound_.spent;
        static u32 count = 0;
        Probe::on = count++ % 64 == 0; // this frame's parts are timed
#endif
        counters.begin();
        Job& job = jobs_[turn];
        Frame& f = frames_[frame];
        recorder_.look = job.look;
#ifdef HONMARU_FIGHT_TEST
        tries(recorder_.look);
#endif
        recorder_.begin(f);
        job.drawn.play();
        f.two = job.two, f.game_us = job.game_us;
        recorder_.end(job.shown.fade, job.shown.painted ? job.shown.fade_amount : 1.0f, job.shown.again);
        used_ = f.used, prims_ = f.stats.prims, meshes_ = f.stats.meshes, strips_ = f.stats.strips, lost_ = f.stats.lost, texture_kb_ = u32(recorder_.texture_bytes() / 1024);
        counters.end();
        const u32 spent = now_us() - t0;
        writing_us_ += spent, f.gs_us = spent;
#ifdef HONMARU_FIGHT_TEST
        static u32 written = 0;
        FrameTime& it = g_times.of(written++);
        heavy_ = f.draws.size() >= 550;
        it.way = u32(g_way), it.gs = spent, it.gs_at = t0, it.sound = sound_.spent - sound_before, it.draws = u32(f.draws.size()), it.corners = f.used, it.made = u32(f.made.size()), it.flat = 0;
        for (const Draw& d : f.draws)
            it.flat += !d.mesh;
#endif
        if (spent > writing_most_)
            writing_most_ = spent;
        ready_.raise();
        writing_--;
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

// The GS's thread and the game's drawing both go through much memory: side by side each took about twice as long, and one late picture was enough to
// bring the next ones there too (docs/CORE-REQUESTS.md, 19). So the drawing begins when that thread is done with the pictures before.
void Console::before_draw() {
    while (waits_ && writing_ > 0 && !quit_ && !(draw_by_ && s32(now_us() - draw_by_) >= 0))
        sceKernelDelayThread(50);
}

// The port's own card, before the game's first logo: five seconds, or until a button is pressed. The game is made ready meanwhile.
void Console::introduce() {
    constexpr u32 kShown = 5000000, kFade = 250000, kHeld = 1000000;
    carded_.wait();
    if (quit_ || card_.empty())
        return;
    screen_.draw_pixels(card_.data(), kCardWidth, kCardHeight, 0, false, 1);
    card_ = {};
    const auto show = [&](float dark) { screen_.draw_pixels(nullptr, kCardWidth, kCardHeight, 0, false, dark), vglSwapBuffers(GL_FALSE); };
    const u32 t0 = now_us();
    bool free = false; // what is held from before does not count
    for (u32 t = 0; !quit_ && t < kShown; t = now_us() - t0) {
        const bool pressed = pad_word() != 0;
        if (free && pressed)
            break;
        free |= !pressed;
        show(t < kFade ? 1 - float(t) / kFade : 0);
    }
    // The button that ends it is not one for the game too.
    const u32 t1 = now_us();
    for (u32 t = 0; !quit_ && (t < kFade || (t < kHeld && pad_word())); t = now_us() - t1)
        show(std::min(1.0f, float(t) / kFade));
    show(1);
    say("the port's card: %u ms", unsigned(now_us() - t0) / 1000);
}

bool Console::cloth_first() {
#ifdef HONMARU_FIGHT_TEST
    return g_trial != 30; // 30: as 3, and it goes after all else, as before 2026-12-31
#else
    return true;
#endif
}

u32 Console::second_takes() {
#ifdef HONMARU_FIGHT_TEST
    if (g_trial == 25) // 25: as 3, and it takes all, as before 2026-12-31
        return ~0u;
    // 33: as 3, but after a picture with many draws the second helper leaves the stage to the first one, which has time left there: it stands in the picture's
    // thread's way. 34: and the chains.
    constexpr u32 kStage = 1u << Side::kStage | 1u << Side::kLate;
    if ((g_trial == 33 || g_trial == 34) && heavy_)
        return ~(1u << Side::kCloth | kStage | (g_trial == 34 ? 1u << Side::kChains : 0));
#endif
    return ~(1u << Side::kCloth);
}

void Console::draw_pictures() {
    Counters counters("the picture");
    if (std::string err; !start_graphics(err))
        failed_ = err.empty() ? "no graphics" : err;
    begun_.raise();
    if (!failed_.empty())
        return;
    introduce();
    introduced_.raise();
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
#ifdef HONMARU_FIGHT_TEST
        screen_.lean = g_trial != 0 || g_way == 0;
        screen_.small_shift = g_trial == 13 ? 1 : 2; // 13: as 3, with the small picture half as wide and high as the picture, as before 2026-12-30
        screen_.watch = (g_trial == 15 || g_trial == 18) && g_seen ? &g_watch : nullptr;
#endif
#ifdef HONMARU_FIGHT_TEST
        // 23: as 3, and this thread goes before the second helper.
        if (static bool first = false; g_trial == 23 && !first)
            first = true, say("fight test: the picture's thread goes first: %d", sceKernelChangeThreadPriority(sceKernelGetThreadId(), 94));
        if (!screen_.beside)
            screen_.beside = [this] { return second_.busy_us(now_us()); };
        const u32 beside = second_.busy_us(now_us());
#endif
        screen_.draw(frames_[turn]);
#ifdef HONMARU_FIGHT_TEST
        {
            FrameTime& it = g_times.of(on_screen.given);
            it.over = second_.busy_us(now_us()) - beside, it.before_draws = screen_.stats.before_us, it.stall = screen_.stats.stall_us, it.stalls = screen_.stats.stalls, it.turns = screen_.stats.turns;
        }
        if (!g_seen && screen_.stats.draws > 200)
            g_seen = true, say("fight test: the fight is on the screen");
#endif
        counters.end();
        if (screen_.timed) { // and what it looks like
            static int number = 0;
            static std::vector<u32> px;
            px.resize(size_t(Screen::kWidth) * Screen::kHeight);
            glReadPixels(0, 0, Screen::kWidth, Screen::kHeight, GL_RGBA, GL_UNSIGNED_BYTE, px.data());
            write_file(kData + "/shot" + std::to_string(number++ % 8) + ".rgba", {reinterpret_cast<const u8*>(px.data()), px.size() * 4});
        }
#ifdef HONMARU_FIGHT_TEST
        // 19: as 3, and which draws make the row of two pictures by their numbers (render/blame.cpp); each takes half a minute.
        if (const Frame& f = frames_[turn]; g_trial == 19 && f.number && (f.number == g_cost_at[0] || f.number == g_cost_at[1]))
            screen_.blame(f, 484, [](const std::string& name, const void* data, size_t bytes) { say("fight test: %s: %s", name.c_str(), write_file(kData + "/" + name, {static_cast<const u8*>(data), bytes}) ? "written" : "not written"); });
#endif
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
#ifdef HONMARU_FIGHT_TEST
        static u32 chip_was = 0;
        if (costs_now(on_screen.given, chip_was))
            screen_.cost(frames_[turn]);
#endif
        if (const Frame& f = frames_[turn]; cost_) {
            if (f.skins.size() > 8 && f.places.size() > 20)
                fought++, quiet = 0;
            else if (++quiet > 30)
                fought = 0;
#ifdef HONMARU_FIGHT_TEST
            if (fought == 900)
#else
            if (fought == 200)
#endif
                screen_.cost(f);
        }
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
        // The picture before this one is done: the chip was at it since the one before that, or since it was begun, if that was later.
        static u32 done = 0, begun = 0, one[3] = {};
        const u32 t2 = now_us();
        if (any) {
            const u32 chip = t2 - (s32(begun - done) > 0 ? begun : done), most = std::max({one[0], one[1], one[2], chip});
#ifdef HONMARU_FIGHT_TEST
            g_times.of(on_screen.given - 2).chip = chip, g_times.of(on_screen.given - 2).chip_at = t2 - chip, chip_was = chip;
#endif
            ++slow.pictures;
            if (most > 18500) // a steady 60 has the chip done now a little sooner, now a little later than 16.7 ms
                ++slow.over, ++(most == chip ? slow.chip : most == one[0] ? slow.game : most == one[1] ? slow.gs : slow.picture);
        }
        done = t2, begun = t0, one[0] = frames_[turn].game_us, one[1] = frames_[turn].gs_us, one[2] = spent;
#ifdef HONMARU_FIGHT_TEST
        g_times.of(on_screen.given - 1).picture = spent, g_times.of(on_screen.given - 1).picture_at = t0;
#endif
        before = mine;
        chip_us_ += t2 - t1, picture_us_ += spent, shown_++;
        if (spent > picture_most_)
            picture_most_ = spent;
        numbers_most_ = std::max(numbers_most_.load(), screen_.stats.numbers / 1024); // only this thread makes it larger
        draws_ = screen_.stats.draws, scenes_ = screen_.stats.scenes;
        if (any)
            free_.raise();
        any = true;
    }
}

void Console::run() {
    introduced_.wait();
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
    Game::Spent spent; // since the last lines
#ifdef HONMARU_FIGHT_TEST
    u32 given = 0, first = 0; // pictures; the fight's first
#endif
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
#ifdef HONMARU_FIGHT_TEST
        pace.makes_up = g_trial == 20 ? 0 : Pace::kField; // 20: as 3, with the clock as it was before 2026-12-30
#endif
        // before_draw() waits no longer than leaves the drawing its time in this field: it made the game late in the Mall and on the street.
        static u32 drew = 0; // the last drawing's time
        draw_by_ = std::max(1u, u32((pace.due() + Pace::kField) / 1000) - drew);
#ifdef HONMARU_FIGHT_TEST
        if (g_trial == 22) // 22: as 3, and it waits until the pictures before are written, as before 2026-12-30
            draw_by_ = 0;
#endif
        counters.begin();
        Job& job = jobs_[turn];
        job.look = look_, job.two = pace.skipped();
        u32 chosen = 0;
        if (!pace.skipped()) // (ram() would wait for the cloth of a field that was not drawn; what this sets is there by then)
            setup_.before(game_->ram(), int(fields)), chosen = setup_.presses(game_->ram(), int(fields));
#ifdef HONMARU_FIGHT_TEST
        static int broke = setup_.broke;
        if (setup_.broke != broke)
            if (broke = setup_.broke; broke > 0)
                say("fight test: something of the stage breaks, picture %d", int(given));
#endif
        helper_.field_begins(pace.skipped());
#ifdef HONMARU_FIGHT_TEST
        helper_.began(), second_.began();
#endif
        job.shown = game_->frame(pad_word() | chosen | (script.empty() ? 0 : honmaru::scripted(script, int(fields))), {}, seen);
        if (!job.shown.unseen)
            job.drawn.swap(now_), job.game_us = now_us() - t1;
        helper_.field_ends();
        game_->sound().end_field();
        counters.end();
        const u32 t2 = now_us();
        const Game::Spent took = game_->spent();
        drew = took.draw;
        spent.step += took.step, spent.draw += took.draw, spent.lists += took.lists, spent.geometry += took.geometry;
#ifdef HONMARU_FIGHT_TEST
        if (!job.shown.unseen) {
            FrameTime& it = g_times.of(given);
            it.number = given++, it.at_ms = t1 / 1000, it.game = t2 - t1, it.waited = t1 - t0, it.step = took.step, it.draw = took.draw, it.slots = 0;
            it.chip = it.stayed = 0;
            it.held = took.held, it.game -= took.held;
            it.game_at = t1, it.draw_at = t2 - took.draw, it.helper_at[0] = helper_.began(), it.helper_at[1] = second_.began();
            if (game_->mode() == 4)
                for (u32 k = 0; k < 2; k++) {
                    const u32 f = rd32(game_->ram(), 0x2A9420 + 4 * k) & 0x1FFFFFF;
                    it.health[k] = f ? rd32(game_->ram(), f + 0x6BC) >> 16 : 0;
                    if (const u32 was = given > 1 ? g_times.of(given - 2).health[k] : 0; it.health[k] && it.health[k] < was && !g_first_hit)
                        g_first_hit = given - 1;
                    for (u32 slot = 0; f && slot < 2; slot++) {
                        const u32 at = f + 0x544 + 0x30 * slot, bit = 2 * k + slot;
                        it.slots |= u32(game_->ram()[at + 0x28] != 0) << bit | u32(game_->ram()[at + 0x29] != 0) << (bit + 4);
                    }
                }
#ifdef HONMARU_SIDE_TIMES
            static_assert(std::size(side_us) == kSides && Side::kWorks == kSides);
            static u32 were[kSides][3] = {};
            for (u32 k = 0; k < kSides; k++)
                for (u32 w = 0; w < 3; w++) {
                    const u32 now = side_us[k][w];
                    it.side[k][w] = now >= were[k][w] ? now - were[k][w] : now, were[k][w] = now; // (they begin at 0 again each second)
                }
            static u32 second_were[kSides] = {};
            for (u32 k = 0; k < kSides; k++)
                it.second[k] = side_second[k] - second_were[k], second_were[k] = side_second[k];
#endif
        }
#endif
        if (job.shown.unseen)
            step_us = t2 - t1;
        else if (job.two) {
            const u32 both = step_us + (t2 - t1);
            ++pairs, pairs_us += both, pairs_most = std::max(pairs_most, both), pairs_late += both > 33366;
        }
        if (job.shown.unseen)
            slots_.raise(), ++unseen; // the picture before stays
        else
            writing_++, turn ^= 1, work_.raise();
        game_us += t2 - t1, waited_us += t1 - t0, game_most = std::max(game_most, t2 - t1);
        ++fields, ++told;
        // (Not after a field that was not drawn: ram() would wait for the cloth, which has until the next.)
        if (job.shown.unseen) {
        } else if (const honmaru::Fighters now(game_->ram()); (game_->mode() == 4) != fight || !(now == fighters)) {
            fight = game_->mode() == 4, fighters = now;
            if (fight)
                say("fight: the files of the fighters %d and %d, stage %u", now.files[0], now.files[1], unsigned(rd32(game_->ram(), 0x357D5C)));
        }
        if (const u32 all = now_us() - since; all >= (game_->mode() == 4 ? 1000000u : 5000000u)) { // a fight changes fast
            const u32 n = std::max<u32>(1, shown_.exchange(0));
            say("mode %u: %u.%u fields a second; the game %u us, at most %u; the GS %u us, at most %u; the picture %u us, at most %u; then the chip %u us; waiting %u us; %u draws in %u scenes, %u corners, of %u triangles %u meshes' and %u by the strip, %u KB of textures, %u lost; sound %u us, late %u; heap %u KB; the programs' numbers at most %u KB", game_->mode(),
                unsigned(told * 1000000ull / all), unsigned(told * 10000000ull / all % 10), game_us / told, game_most, writing_us_.exchange(0) / told, writing_most_.exchange(0), picture_us_.exchange(0) / n, picture_most_.exchange(0), chip_us_.exchange(0) / n, waited_us / told, draws_.load(), scenes_.load(), used_.load(), prims_.load(), meshes_.load(), strips_.load(),
                texture_kb_.load(), lost_.load(), u32(sound_.spent - sound_told) / told, sound_.late.exchange(0), unsigned(mallinfo().uordblks) / 1024, numbers_most_.exchange(0));
            const Game::Spent s = std::exchange(spent, {});
            const Helper::Idle one = helper_.idle(false), two = helper_.idle(true); // on the same line: a line costs up to 4 ms
            const auto each = [](u32 us, const Helper::Idle& of) { return us / std::max<u32>(1, of.fields); };
            say("  of the game: its routines %u us, its drawing %u (display lists %u, geometry %u); %u fields not drawn; the helper works %u us a field, the second %u; idle at a field's start %u us, after %u at the one before's work (%u fields, %u without work); after an undrawn field %u us, after %u (%u, %u)", s.step / told, s.draw / told, s.lists / told, s.geometry / told, unseen,
                helper_.worked_us() / told, second_.is_open() ? second_.worked_us() / told : 0, each(one.idle_us, one), each(one.before_us, one), one.fields, one.none, each(two.idle_us, two), each(two.before_us, two), two.fields, two.none);
            say("  late: %u of %u pictures stayed longer than one refresh; %u of %u over 18.5 ms, the slowest for them the game %u, the GS %u, the picture %u, the chip %u; clocks %d %d %d %d", on_screen.late.exchange(0), on_screen.shown.exchange(0),
                slow.over.exchange(0), slow.pictures.exchange(0), slow.game.exchange(0), slow.gs.exchange(0), slow.picture.exchange(0), slow.chip.exchange(0), scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(),
                scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
            say("  the log's slowest write: %u us; %u lines lost", log_slowest(), log_lost());
            const u32 once = on_screen.once.exchange(0), twice = on_screen.twice.exchange(0), longer = on_screen.longer.exchange(0);
            const u32 speed = u32(told * 1001000000ull / all / 60); // in tenths of a percent
            if (pairs)
                say("  the lock: %u.%u %% of the game's speed, %u.%u pictures a second; two steps and a drawing %u us, at most %u, %u of %u over 33.4 ms; on the screen for two refreshes %u, for more %u, for one %u", speed / 10, speed % 10,
                    unsigned((told - unseen) * 1000000ull / all), unsigned((told - unseen) * 10000000ull / all % 10), pairs_us / pairs, pairs_most, pairs_late, pairs, twice, longer, once);
#ifdef HONMARU_SIDE_TIMES // a core with counters in platform/side.h (tools/time_side.py)
            if (game_->mode() == 4) {
                std::string line;
                for (u32 k = 0; k < kSides; k++) {
                    char of[80];
                    std::snprintf(of, sizeof of, "; %s %u %u %u", kSideNames[k], side_us[k][0] / told, side_us[k][1] / told, side_us[k][2] / told);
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
        // The fight's clock begins with its first picture. Every two seconds what is tried is the other way; what a line says is of the way in the line before.
        static u32 fought = 0, turned = 0, way = 0, launched = 0;
        const bool several = !fights_.list.empty();
        if (several && !launched && fields >= 90) // the next of them
            g_trial = fights_.list[fights_.now].trial, setup_ = fights_.begin(game_->ram(), int(fields)), launched = now_us(), say("fight test: launches %s, %u of %u, trial %d", fights_.list[fights_.now].name.c_str(), unsigned(fights_.now + 1), unsigned(fights_.list.size()), g_trial);
        const bool in_fight = game_->mode() == 4 && fight && (!several || fought || (launched && int(fields) > setup_.at + 5 && rd32(game_->ram(), 0x357D44) == 13));
        if (const u32 t = now_us(); (in_fight && !fought) || (in_fight && t - turned >= 2000000)) {
            const bool begins = !fought;
            if (begins && several)
                honmaru::Fights::same(game_->ram());
            way = begins ? 0 : way ^ 1, turned = t; // tried now, another in each test: what it is, tries() has
            fought = begins ? t : fought;
            g_way = int(way);
            second_.helps = g_trial != 24 && (g_trial != 8 || g_way == 0); // 24: as 3, without the second helper
            first = begins ? given - 1 : first;
            say(begins ? "fight test: begins, way %u" : "fight test: way %u", way);
        }
        static u32 last_stage = 0, stage = 0; // when Tekken Force's last one began to be played
        if (const u32 now = in_fight ? rd32(game_->ram(), 0x357D5C) : stage; g_trial == 31 && now != stage)
            stage = now, say("fight test: stage %u, from picture %d on", now, int(given));
        if (stage == 15 && !last_stage && rd32(game_->ram(), 0x357D44) == 13)
            last_stage = now_us();
        if (const u32 t = now_us(); (fought && t - fought >= (kTestSeconds + (g_trial == 11 ? 30 : g_trial == 19 ? 100 : 0)) * 1000000 && (g_trial != 31 || (last_stage && t - last_stage >= 40000000))) || (several ? launched && t - launched >= 120000000 : t >= (g_trial == 31 ? 330000000u : 180000000u))) {
            if (several) {
                const std::string& name = fights_.list[fights_.now].name;
                say("fight test: %s: %s", name.c_str(), !fought ? "no fight came" : g_times.write(kData + "/fights/" + name + ".txt", first, given) ? "over" : "no room for its times");
                if (++fights_.now < fights_.list.size()) {
                    fought = launched = 0, g_first_hit = 0;
                    continue;
                }
                write_file(kData + "/fights/over", {reinterpret_cast<const u8*>("over\n"), 5});
                say("fight test: over");
                return;
            }
            if (fought && !g_times.write(kData + "/frames.txt", first, given))
                say("fight test: no room for frames.txt");
            if (const u32 n = g_watch.n; n)
                say("fight test: %u pictures to watch.bin: %s", unsigned(n), write_file(kData + "/watch.bin", {reinterpret_cast<const u8*>(g_watch.px.data()), size_t(n) * Screen::Watch::kW * Screen::Watch::kH * 2}) ? "written" : "not written");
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
