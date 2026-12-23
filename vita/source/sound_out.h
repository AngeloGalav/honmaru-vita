#pragma once

// The game's sound and the films' on the console's speakers: one thread makes both, 256 frames of 48 kHz at a time, and another reads
// what the game's sound asks of the data.

#include <atomic>
#include <mutex>
#include <vector>

#include "game/sound.h"
#include "thread.h"

namespace t4r {

class SoundOut {
public:
    ~SoundOut() { close(); }
    bool open(GameSound& game);
    void close();
    void film(const s16* pcm, size_t frames, int rate); // played after what was given before
    void film_stop();
    size_t film_waiting(); // frames of 48 kHz given and not played yet
    std::atomic<u32> late{0}; // blocks that took longer to make than to play
    std::atomic<u32> spent{0}; // us making them, ever: nothing of ours goes before this thread, so it is what the GS's core loses to it

private:
    void play();
    GameSound* game_ = nullptr;
    Thread player_, reader_;
    std::atomic<bool> quit_{false};
    std::mutex lock_;
    std::vector<s16> film_; // stereo at 48 kHz
    size_t film_at_ = 0;
    double film_step_ = 0; // where the next frame lies between the last two given
    s16 film_last_[2] = {};
};

} // namespace t4r
