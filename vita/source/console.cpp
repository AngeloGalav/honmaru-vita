#include "console.h"

#include <malloc.h>
#include <psp2/gxm.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/sysmem.h>
#include <vitaGL.h>
#include <vitashark.h>

#include <algorithm>
#include <cstdio>

#include "film.h"
#include "log.h"
#include "pack/pack.h"
#include "pad.h"
#include "tools/script.h"

extern "C" void init_gxm(void); // vitaGL's own

namespace t4r {

namespace {
const std::string kData = "ux0:data/honmaru", kSettings = kData + "/settings.txt";
constexpr int kHeights[] = {544, 448, 368};
constexpr u32 kCorners = 60000; // of a picture: twice what a busy fight has

struct Kept {
    const char* name;
    int Settings::* at;
    int most;
};
constexpr Kept kKept[] = {{"shape", &Settings::shape, 1}, {"bars", &Settings::bars, 1}, {"films", &Settings::films, 2}, {"stories", &Settings::stories, 1}, {"height", &Settings::height, 2},
                          {"textures", &Settings::textures, 1}, {"filter", &Settings::filter, 2}, {"endless_select", &Settings::endless, 1}};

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

Console::Console() : saves_(kData + "/saves"), free_("frames free", kFrames), ready_("frames ready"), begun_("graphics begun") {}

Console::~Console() {
    sound_.close();
    quit_ = true;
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
            {"TEXTURE FILTER", "Smooth filters everything, Console what the game\nfiltered, Sharp nothing.", {"SMOOTH", "CONSOLE", "SHARP"}, settings_.filter}};
}

void Console::set_display(size_t line, int value) {
    int Settings::* const lines[] = {&Settings::shape, &Settings::bars, &Settings::films, &Settings::stories, &Settings::height, &Settings::textures, &Settings::filter};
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

float Console::shape() const { return film_up_ ? (settings_.films == 0 ? 4.0f / 3 : 16.0f / 9) : settings_.shape == 0 ? 16.0f / 9 : 4.0f / 3; }

void Console::apply_look() {
    recorder_.look = {shape(), kHeights[std::clamp(settings_.height, 0, 2)], settings_.textures == 1, Recorder::Look::Filter(settings_.filter)};
}

std::unique_ptr<FilmDecoder> Console::film() { return std::make_unique<CardFilm>(kData + "/films"); }

bool Console::open(std::string& err) {
    sceIoMkdir(kData.c_str(), 0777);
    sceIoMkdir((kData + "/programs").c_str(), 0777);
    settings_.load(kSettings);
    if (Bytes any; read_file(kData + "/alphatest.txt", any))
        alpha_test_ = true;
    pad_open();
    if (!pictures_.start("honmaru picture", 96, 1, 512 << 10, [this] { draw_pictures(); }))
        return err = "no thread for the picture", false;
    begun_.wait();
    if (!failed_.empty())
        return err = failed_, false;
    std::shared_ptr<ByteSource> data = CardFile::open(kData + "/tekken4.pak");
    if (!data)
        return err = "no ux0:data/honmaru/tekken4.pak: make it with honmaru-pack from your disc", false;
    data = honmaru::PackSource::open(data, err);
    if (!data || !disc_.open(data, err))
        return false;
    say("data: open");
    game_ = std::make_unique<Game>(*this, disc_);
    apply_look();
    if (!game_->start(err))
        return false;
    say("game: begun");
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
    init_gxm(); // before the memory is counted: it keeps some for itself
    SceKernelFreeMemorySizeInfo free = {};
    free.size = sizeof free;
    sceKernelGetFreeMemorySize(&free);
    const int video = (free.size_cdram - (32 << 20)) & ~(256 * 1024 - 1), contiguous = std::max(1 << 20, (free.size_phycont - (12 << 20)) & ~((1 << 20) - 1)); // 12 MB of this and 32 of the video memory: the films' decoder and its pictures
    const int ram = std::clamp(int(free.size_user / 3), 12 << 20, 24 << 20) & ~4095;
    vglInitWithCustomSizes(256 << 10, Screen::kWidth, Screen::kHeight, ram, video, contiguous, 6 << 20, SCE_GXM_MULTISAMPLE_NONE);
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
    if (!screen_.room(frames_, kFrames, kCorners))
        return err = "no memory for the picture's corners", false;
    say("graphics: ready");
    return true;
}

void Console::draw_pictures() {
    if (std::string err; !start_graphics(err))
        failed_ = err.empty() ? "no graphics" : err;
    begun_.raise();
    if (!failed_.empty())
        return;
    u32 sum = 0, n = 0, was = 0;
    for (int turn = 0;; turn = (turn + 1) % kFrames) {
        ready_.wait();
        if (quit_)
            return;
        const u32 t0 = now_us();
        // For measuring (alphatest.txt on the card): the chip's time, five seconds with the alpha test and five without.
        const u32 fifth = t0 / 5000000;
        if (alpha_test_ && fifth != was) {
            if (n)
                say("alpha test %s: the chip and its driver %u us a picture, over %u; %u draws of %u test", screen_.skip_tests ? "OFF" : "on", unsigned(sum / n), n, screen_.stats.tests, screen_.stats.draws);
            sum = n = 0, was = fifth, screen_.skip_tests = fifth & 1;
        }
        screen_.draw(frames_[turn]);
        const u32 spent = now_us() - t0;
        if (alpha_test_)
            glFinish(), sum += now_us() - t0, n++;
        vglSwapBuffers(GL_FALSE);
        // The chip reads the corners after the swap: the frame is free once the next one is on its way (two of them, and
        // vitaGL waits for the display before a third).
        glFinish();
        picture_us_ += spent, shown_++;
        if (spent > picture_most_)
            picture_most_ = spent;
        draws_ = screen_.stats.draws, scenes_ = screen_.stats.scenes;
        free_.raise();
    }
}

void Console::run() {
    // The console's 59.94 fields a second. A late field starts the next one at once, without catching up on more than a few.
    constexpr u64 kField = 1001000000ull / 60; // in ns
    u64 next = u64(sceKernelGetProcessTimeWide()) * 1000 + kField;
    int turn = 0;
    std::string script; // for the tests: buttons by the field (tools/script.h) from pad.txt, on top of the pad's
    if (Bytes text; read_file(kData + "/pad.txt", text))
        for (const u8 c : text)
            if (c > ' ')
                script += char(c);
    u32 fields = 0, game_us = 0, game_most = 0, waited_us = 0, since = now_us();
    for (;;) {
        if (fields % 64 == 0)
            sceKernelPowerTick(SCE_KERNEL_POWER_TICK_DEFAULT);
        if (const bool film = game_->film() != nullptr; film != film_up_)
            film_up_ = film, apply_look();
        const u32 t0 = now_us();
        free_.wait();
        const u32 t1 = now_us();
        Frame& frame = frames_[turn];
        recorder_.begin(frame);
        const Game::Shown shown = game_->frame(pad_word() | (script.empty() ? 0 : honmaru::scripted(script, int(fields))));
        recorder_.end(shown.fade, shown.painted ? shown.fade_amount : 1.0f, shown.again);
        game_->sound().end_field();
        const u32 t2 = now_us();
        turn = (turn + 1) % kFrames;
        ready_.raise();
        game_us += t2 - t1, waited_us += t1 - t0, game_most = std::max(game_most, t2 - t1);
        if (++fields % 300 == 0) { // every five seconds
            const u32 all = now_us() - since, n = std::max<u32>(1, shown_.exchange(0));
            say("mode %u: %u.%u fields a second; the game %u us, at most %u; the picture %u us, at most %u; waiting %u us; %u draws in %u scenes, %u corners, %u KB of textures, %u lost; sound late %u; heap %u KB", game_->mode(),
                unsigned(300000000ull / all), unsigned(3000000000ull / all % 10), game_us / 300, game_most, picture_us_.exchange(0) / n, picture_most_.exchange(0), waited_us / 300, draws_.load(), scenes_.load(), frame.used,
                unsigned(recorder_.texture_bytes() / 1024), frame.stats.lost, sound_.late.exchange(0), unsigned(mallinfo().uordblks) / 1024);
            game_us = game_most = waited_us = 0, since = now_us();
        }
        const u64 now = u64(sceKernelGetProcessTimeWide()) * 1000;
        if (now < next)
            sceKernelDelayThread(SceUInt((next - now) / 1000));
        next = std::max(now, next) + kField;
    }
}

} // namespace t4r
