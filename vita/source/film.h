#pragma once

// The films: MP4s of pack.sh's (H.264 and AAC), through the console's own player and its video chip.

#include <memory>
#include <string>

#include "platform/platform.h"

namespace t4r {

class CardFilm final : public FilmDecoder {
public:
    explicit CardFilm(std::string folder);
    ~CardFilm() override;
    bool open(const Disc& disc, int film, std::string& err) override;
    bool next(Picture& out) override;
    void read_audio(size_t frames, std::vector<s16>& out) override;

private:
    struct Player;
    bool take_picture(); // the newest that is due
    void take_sound();
    std::string folder_;
    std::unique_ptr<Player> player_;
    std::vector<s16> pcm_;
    size_t pcm_at_ = 0;
    std::vector<u32> rgba_;
    int width_ = 0, height_ = 0;
    u32 pictures_ = 0, last_us_ = 0;
};

} // namespace t4r
