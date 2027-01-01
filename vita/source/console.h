#pragma once

// The game on the console: its settings, and the three threads that make a picture, each on a core of its own. The game's keeps what it
// draws for later (gs::Later); the second is its GS and VU1, which write it down for the chip (Recorder), while the game is at its next
// frame; the third gives it to the graphics chip (Screen), and waits for the display.

#include <atomic>
#include <memory>
#include <utility>

#include <psp2/kernel/cpu.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include "card.h"
#include "common/threads.h"
#include "game/game.h"
#include "gs/later.h"
#include "render/screen.h"
#include "sound_out.h"
#include "thread.h"
#include "tools/script.h"

namespace t4r {

struct Settings {
    int shape = 0;    // 16:9, 4:3
    int bars = 0;     // the console's place, to the sides
    int films = 1;    // 4:3, 16:9, 16:9 cut
    int stories = 0;  // 4:3, 16:9
    int height = 0;   // 544 lines, 448, 368
    int textures = 0; // full, half
    int filter = 0;   // smooth, the console's, sharp
    int models = 0;   // Recorder::Look::models
    int lock = 0;     // 60 fps, 30
    int endless = 0;
    int fast_math = 0; // the fight's accuracy: the PS2's, or fast
    void load(const std::string& path);
    bool save(const std::string& path) const;
};

// The game's reads of the card, beside it.
class CardReader final : public Reader {
public:
    ~CardReader() override { close(); }
    bool open() {
        return open_ = thread_.start("honmaru reader", 170, 1, 128 << 10, [this] {
            for (go_.wait(); !quit_; go_.wait())
                job_(), over_ = true, ended_.raise();
        });
    }
    void close() { // before what it reads from goes
        if (open_)
            quit_ = true, go_.raise(), thread_.join();
        open_ = false;
    }
    void start(std::function<void()> job) override {
        if (!open_)
            return job();
        while (ended_.try_wait()) {} // of those nobody waited for
        job_ = std::move(job), over_ = false, go_.raise();
    }
    bool done() override { return over_; }
    void wait() override {
        while (!over_)
            ended_.wait();
    }

private:
    Thread thread_;
    Signal go_{"honmaru read"}, ended_{"honmaru has read"};
    std::function<void()> job_;
    std::atomic<bool> over_{true}, quit_{false};
    bool open_ = false;
};

// Works out a part of the game's frame beside it. On the fourth core where a plugin has opened it (CapUnlocker); else on the picture
// thread's, before that one: behind it, it was held up in the middle of a part and the game waited (docs/HANDOFF.md, 2026-12-24).
class Helper final : public Reader {
public:
    ~Helper() override { close(); }
    // The first on the fourth core, when that is open; a second one on core 1, beside the picture's thread and before it: that one is a picture ahead of the
    // screen, and the game waits for this.
    bool open(bool second = false) {
        return open_ = thread_.start(second ? "honmaru helper 2" : "honmaru helper", second ? 95 : 92, 1, 256 << 10, [this, second] {
            fourth_ = !second && sceKernelChangeThreadCpuAffinityMask(sceKernelGetThreadId(), SCE_KERNEL_CPU_MASK_SYSTEM) >= 0; // refused: it stays
            settled_.raise();
            for (go_.wait(); !quit_; go_.wait()) {
                const u32 t0 = sceKernelGetProcessTimeLow();
                if (u32 none = 0; began_.compare_exchange_strong(none, t0)) {} // the field's first
                since_ = t0, at_it_ = true;
                job_();
                const u32 t1 = sceKernelGetProcessTimeLow();
                all_us_ += t1 - t0, at_it_ = false;
                work_us_ += t1 - t0, last_ = t1, over_ = true, ended_.raise();
            }
        });
    }
    bool fourth() { return settled_.wait(), settled_.raise(), fourth_; } // after open(); the signal stays for who asks again
    void close() {
        if (open_)
            quit_ = true, go_.raise(), thread_.join();
        open_ = false;
    }
    bool is_open() const { return open_; }
    void start(std::function<void()> job) override {
        while (ended_.try_wait()) {} // of those nobody waited for
        if (!given_)
            first(sceKernelGetProcessTimeLow());
        job_ = std::move(job), over_ = false, go_.raise();
    }
    bool done() override { return over_ && helps; }
    std::atomic<bool> helps{true}; // false: takes nothing new

    // For the log, on the game's thread, around each field: how long the helper has nothing to do until the field's first work is given to it,
    // and how long it was still at the field before's. Apart for fields after one that was not drawn.
    struct Idle {
        u32 fields = 0, idle_us = 0, before_us = 0, none = 0; // none: fields that gave it no new work
    };
    void field_begins(bool after_undrawn) { begun_ = sceKernelGetProcessTimeLow(), after_ = after_undrawn, given_ = false, held_ = !over_; }
    void field_ends() {
        if (!given_)
            first(sceKernelGetProcessTimeLow()), ++idle_[after_].none;
    }
    Idle idle(bool after_undrawn) { return std::exchange(idle_[after_undrawn], {}); }
    u32 began() { return began_.exchange(0); } // when the first since the last call was begun; 0: none
    // How long it has been at work since it was opened. For a thread of its own core, which stands still meanwhile.
    u32 busy_us(u32 now) const { return all_us_ + (at_it_ ? now - since_ : 0); }
    u32 worked_us() { return work_us_.exchange(0); }
    void wait() override {
        while (!over_)
            ended_.wait();
    }

private:
    void first(u32 now) {
        const u32 ended = over_ ? last_.load() : now, before = held_ && s32(ended - begun_) > 0 ? ended - begun_ : 0;
        Idle& to = idle_[after_];
        given_ = true, ++to.fields, to.before_us += before, to.idle_us += now - begun_ - before;
    }
    std::atomic<u32> work_us_{0}, last_{0}, began_{0}, all_us_{0}, since_{0};
    std::atomic<bool> at_it_{false};
    u32 begun_ = 0;
    bool given_ = true, after_ = false, held_ = false; // held: still at the field before's as this one began
    Idle idle_[2];

    Thread thread_;
    Signal go_{"honmaru help"}, ended_{"honmaru has helped"}, settled_{"honmaru helper is there"};
    bool fourth_ = false;
    std::function<void()> job_;
    std::atomic<bool> over_{true}, quit_{false};
    bool open_ = false;
};

class Console final : public Platform {
public:
    Console();
    ~Console() override;
    bool open(std::string& err); // on the game's thread, which run() is on too
    void run();

    std::vector<Setting> display() override;
    void set_display(size_t line, int value) override;
    float shape() const override;
    bool wide_bars() const override { return settings_.bars == 1; }
    bool cut_films() const override { return settings_.films == 2; }
    bool wide_stories() const override { return settings_.stories == 1; }
    bool endless_select() const override { return settings_.endless == 1; }
    void set_endless_select(bool on) override;
    // The core asks for them from its 58b2ce8 on (FIGHT ACCURACY): then they get their `override`.
    bool fast_math() const override;
    void set_fast_math(bool on) override;
    gs::Painter* painter() override { return &now_; }
    Workers& workers() override { return alone_; }
    Reader* reader() override { return &reader_; }
    Reader* helper() override { return helper_.is_open() ? &helper_ : nullptr; }
    Reader* second_helper() override { return second_.is_open() ? &second_ : nullptr; }
    bool cloth_first() override; // before the rigs and the stage
    u32 second_takes() override; // not the cloth: it has the core of the picture's thread, which stands still for as long
    SaveStore& saves() override { return saves_; }
    std::unique_ptr<FilmDecoder> film() override;
    void before_draw() override;
    void film_sound(const s16* pcm, size_t frames, int rate) override { sound_.film(pcm, frames, rate); }
    void film_sound_stop() override { sound_.film_stop(); }

private:
    // One written, one drawn, one that the chip is at. (A fourth was tried, 2026-12-30: next to no picture less was late, and all of them came 5 to 20 ms later.)
    static constexpr int kFrames = 3;
    void apply_look();
    void write_pictures(); // the GS's thread
    void introduce();
    void draw_pictures(); // the picture's thread
    bool start_graphics(std::string& err);

    Settings settings_;
    honmaru::Setup setup_; // for the tests: nothing
    honmaru::Fights fights_; // and these one after the other
    std::atomic<bool> heavy_{false}; // the last picture had many draws
    CardSaves saves_;
    NoWorkers alone_;
    Recorder recorder_;
    // A frame of the game's on its way to the second thread. That one is at most one behind: what a display list refers to in the
    // game's RAM lasts as long (tools/play --late shows it).
    struct Job {
        explicit Job(Recorder& r) : drawn(r) {}
        gs::Later drawn;
        Recorder::Look look;
        Game::Shown shown;
        bool two = false; // the field before it was not drawn
        u32 game_us = 0;
    } jobs_[2]{Job(recorder_), Job(recorder_)};
    gs::Later now_{recorder_};
    Recorder::Look look_;
    Screen screen_;
    SoundOut sound_;
    Disc disc_;
    CardReader reader_; // (after the disc, before the game)
    Helper helper_, second_; // (before the game, which they work for)
    std::unique_ptr<Game> game_;
    bool film_up_ = false, profile_ = false;
    bool flash_ = false; // flash.txt: pictures with something black for one of them alone are kept
    bool cost_ = false;  // chip.txt: what each fight's picture costs the chip, once a fight
    bool check_ = false; // check.txt: the models one by one, once

    Frame frames_[kFrames];
    Thread pictures_, writer_, waves_, film_reader_;
    std::vector<u32> card_; // the port's, made as soon as the data is open
    Signal free_, ready_, begun_, carded_, introduced_, slots_, work_;
    std::string failed_;
    std::atomic<int> writing_{0}; // pictures given to the GS's thread that it is not done with
    bool waits_ = true;           // before_draw() does; not in the test's trial 17
    u32 draw_by_ = 0;             // but not after this, when it is set: the drawing would make the game late
    std::atomic<bool> quit_{false};
    std::atomic<u32> numbers_most_{0}; // KB of the programs' numbers in one picture (Screen::Stats::numbers): their ring has 12 MB
    std::atomic<u32> picture_us_{0}, picture_most_{0}, chip_us_{0}, shown_{0}, draws_{0}, scenes_{0}, writing_us_{0}, writing_most_{0};
    std::atomic<u32> used_{0}, prims_{0}, meshes_{0}, strips_{0}, texture_kb_{0}, lost_{0}; // of the last picture written
};

} // namespace t4r
