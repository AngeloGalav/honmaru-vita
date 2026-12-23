#pragma once

// The game on the console: its settings, and the two threads that make a picture. The game's writes down what it draws (Recorder); the
// picture's gives it to the graphics chip (Screen), one behind, and waits for the display.

#include <atomic>
#include <memory>

#include "card.h"
#include "common/threads.h"
#include "game/game.h"
#include "render/screen.h"
#include "sound_out.h"
#include "thread.h"

namespace t4r {

struct Settings {
    int shape = 0;    // 16:9, 4:3
    int bars = 0;     // the console's place, to the sides
    int films = 1;    // 4:3, 16:9, 16:9 cut
    int stories = 0;  // 4:3, 16:9
    int height = 0;   // 544 lines, 448, 368
    int textures = 0; // full, half
    int filter = 0;   // smooth, the console's, sharp
    int endless = 0;
    void load(const std::string& path);
    bool save(const std::string& path) const;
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
    gs::Painter* painter() override { return &recorder_; }
    Workers& workers() override { return alone_; }
    SaveStore& saves() override { return saves_; }
    std::unique_ptr<FilmDecoder> film() override;
    void film_sound(const s16* pcm, size_t frames, int rate) override { sound_.film(pcm, frames, rate); }
    void film_sound_stop() override { sound_.film_stop(); }

private:
    static constexpr int kFrames = 2;
    void apply_look();
    void draw_pictures(); // the picture's thread
    bool start_graphics(std::string& err);

    Settings settings_;
    CardSaves saves_;
    NoWorkers alone_;
    Recorder recorder_;
    Screen screen_;
    SoundOut sound_;
    Disc disc_;
    std::unique_ptr<Game> game_;
    bool film_up_ = false, profile_ = false;

    Frame frames_[kFrames];
    Thread pictures_, waves_;
    Signal free_, ready_, begun_;
    std::string failed_;
    std::atomic<bool> quit_{false};
    std::atomic<u32> picture_us_{0}, picture_most_{0}, chip_us_{0}, shown_{0}, draws_{0}, scenes_{0};
};

} // namespace t4r
