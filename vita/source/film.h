#pragma once

// The films: MP4s of pack.sh's (H.264 and AAC), through the console's own player and its video chip. A thread of the film's own takes the
// pictures and the sound from the player as they are due and gives the sound out; the game shows the newest picture there is.

#include <atomic>
#include <memory>
#include <mutex>
#include <string>

#include "platform/platform.h"
#include "sound_out.h"
#include "thread.h"

namespace t4r {

class CardFilm final : public FilmDecoder {
public:
    CardFilm(std::string folder, SoundOut& sound);
    ~CardFilm() override;
    bool open(const Disc& disc, int film, std::string& err) override;
    bool next(Picture& out) override;
    void read_audio(size_t, std::vector<s16>&) override {}
    int at() const override { return shown_; }

private:
    struct Player;
    // The film's thread:
    void work();
    bool take_picture(); // the newest that is due
    void take_sound();
    std::vector<u32> made_;
    std::vector<s16> early_; // the sound from before the game shows the film
    int early_rate_ = 0;
    u32 pictures_ = 0, last_us_ = 0, making_us_ = 0, gaps_ = 0, late_ = 0;
    int last_ = -1;
    bool sounding_ = false;

    std::string folder_;
    SoundOut& sound_;
    std::unique_ptr<Player> player_;
    Thread thread_;
    std::atomic<bool> quit_{false}, over_{false}, playing_{false}; // playing_: the game has begun to show it
    bool starved_ = false; // no memory for a picture: its thread's
    std::mutex lock_; // for the next three
    Picture ready_;
    int ready_at_ = 0;
    bool fresh_ = false;
    int shown_ = 0; // the game's thread's
};

} // namespace t4r
