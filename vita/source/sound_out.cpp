#include "sound_out.h"

#include <psp2/audioout.h>
#include <psp2/kernel/processmgr.h>

#include <algorithm>
#include <cstring>

#include "log.h"

namespace t4r {

namespace {
constexpr int kFrames = 256;
}

bool SoundOut::open(GameSound& game) {
    game_ = &game;
    game.clock = true;
    // The reader goes before the GS's thread (97) on the same core: that one can be busy all the time, and then no music is read. It waits for
    // the card for the most part.
    return player_.start("honmaru sound", 64, 2, 128 << 10, [this] { play(); }) && reader_.start("honmaru data", 80, 2, 256 << 10, [this] {
        while (!quit_) {
            while (game_->serve_disc() && !quit_) {
            }
            sceKernelDelayThread(4000);
        }
    });
}

void SoundOut::close() {
    quit_ = true;
    player_.join(), reader_.join();
}

void SoundOut::play() {
    const int port = sceAudioOutOpenPort(SCE_AUDIO_OUT_PORT_TYPE_MAIN, kFrames, 48000, SCE_AUDIO_OUT_MODE_STEREO);
    if (port < 0) {
        say("sound: no output (%X)", unsigned(port));
        return;
    }
    // The device plays a block from where it lies after the call has returned: three, by turns.
    alignas(64) static s16 blocks[3][kFrames * 2];
    for (int turn = 0; !quit_; turn = (turn + 1) % 3) {
        s16* const to = blocks[turn];
        const u32 t0 = sceKernelGetProcessTimeLow();
        game_->render(to, kFrames);
        {
            std::lock_guard l(lock_);
            const size_t n = std::min<size_t>(kFrames, film_.size() / 2 - film_at_);
            for (size_t i = 0; i < 2 * n; i++)
                to[i] = s16(std::clamp(int(to[i]) + film_[2 * film_at_ + i], -32768, 32767));
            film_at_ += n;
            if (film_at_ > 8192) { // what is played goes
                film_.erase(film_.begin(), film_.begin() + long(2 * film_at_));
                film_at_ = 0;
            }
        }
        const u32 took = sceKernelGetProcessTimeLow() - t0;
        spent += took;
        if (took > u32(kFrames) * 1000000 / 48000)
            late++;
        sceAudioOutOutput(port, to);
    }
    sceAudioOutReleasePort(port);
}

void SoundOut::film(const s16* pcm, size_t frames, int rate) {
    std::lock_guard l(lock_);
    if (rate == 48000) {
        film_.insert(film_.end(), pcm, pcm + 2 * frames);
        return;
    }
    const double step = rate / 48000.0;
    for (size_t i = 0; i < frames; i++) { // between two frames, on a line
        for (; film_step_ < 1; film_step_ += step)
            for (int c = 0; c < 2; c++)
                film_.push_back(s16(film_last_[c] + (pcm[2 * i + size_t(c)] - film_last_[c]) * float(film_step_)));
        film_step_ -= 1;
        film_last_[0] = pcm[2 * i], film_last_[1] = pcm[2 * i + 1];
    }
}

size_t SoundOut::film_waiting() {
    std::lock_guard l(lock_);
    return film_.size() / 2 - film_at_;
}

void SoundOut::film_stop() {
    std::lock_guard l(lock_);
    film_.clear(), film_at_ = 0, film_step_ = 0;
    film_last_[0] = film_last_[1] = 0;
}

} // namespace t4r
