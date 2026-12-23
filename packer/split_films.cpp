// honmaru-films: takes the films off the player's disc as FFmpeg can read them, for pack.sh to make the Vita's from.
//   honmaru-films <disc image> <folder>    NN.m2v and NN.wav of each film, and films.txt: "NN first-picture end-picture" (end 0: all)

#include <cstdio>
#include <filesystem>
#include <memory>

#include "common/files.h"
#include "disc/disc.h"
#include "video/movie_stream.h"

using namespace t4r;

namespace {
struct Close {
    void operator()(std::FILE* f) const { std::fclose(f); }
};
using File = std::unique_ptr<std::FILE, Close>;

bool split(const Disc& disc, const video::MovieInfo& m, const std::string& to) {
    const File picture(std::fopen((to + ".m2v").c_str(), "wb")), sound(std::fopen((to + ".wav").c_str(), "wb"));
    if (!picture || !sound)
        return false;
    Bytes head(44);
    bool ok = std::fwrite(head.data(), 1, 44, sound.get()) == 44;
    video::MovieAudioDecoder decoder;
    std::vector<s16> pcm;
    u32 bytes = 0;
    const u64 end = disc.index()[m.record].size / video::kMovieBlockBytes * video::kMovieBlockBytes;
    for (u64 at = 0; ok && at < end; at += video::kMovieBlockBytes) {
        const Bytes b = disc.read_record_range(m.record, at, video::kMovieBlockBytes);
        if (b.size() < video::kMovieBlockBytes)
            return false;
        pcm.clear();
        decoder.decode(ByteSpan(b).subspan(video::kMovieVideoBytes), pcm);
        ok = std::fwrite(b.data(), 1, video::kMovieVideoBytes, picture.get()) == video::kMovieVideoBytes && std::fwrite(pcm.data(), 2, pcm.size(), sound.get()) == pcm.size();
        bytes += u32(pcm.size() * 2);
    }
    std::copy_n("RIFF", 4, head.begin()), std::copy_n("WAVEfmt ", 8, head.begin() + 8), std::copy_n("data", 4, head.begin() + 36);
    wr32(head, 4, 36 + bytes), wr32(head, 16, 16), wr16(head, 20, 1), wr16(head, 22, 2), wr32(head, 24, u32(video::kMovieSampleRate)), wr32(head, 28, 4u * video::kMovieSampleRate);
    wr16(head, 32, 4), wr16(head, 34, 16), wr32(head, 40, bytes);
    return ok && std::fseek(sound.get(), 0, SEEK_SET) == 0 && std::fwrite(head.data(), 1, 44, sound.get()) == 44 && std::fflush(sound.get()) == 0 && std::fflush(picture.get()) == 0;
}
} // namespace

int main(int argc, char** argv) {
    std::string err;
    Disc disc;
    if (argc != 3 || !disc.open(FileSource::open(argv[1], err), err))
        return std::fprintf(stderr, "honmaru-films <disc image> <folder>  %s\n", err.c_str()), 1;
    std::filesystem::create_directories(argv[2]);
    const File list(std::fopen((std::string(argv[2]) + "/films.txt").c_str(), "w"));
    if (!list)
        return std::fprintf(stderr, "cannot write in %s\n", argv[2]), 1;
    for (int k = 0; k < video::kMovieCount; k++) {
        video::MovieInfo m;
        if (!video::movie_info(disc, k, m, err)) {
            std::fprintf(stderr, "%s\n", err.c_str());
            continue;
        }
        char name[8];
        std::snprintf(name, sizeof name, "%02d", k);
        if (!split(disc, m, std::string(argv[2]) + "/" + name))
            return std::fprintf(stderr, "film %d could not be written (is the disk full?)\n", k), 1;
        std::fprintf(list.get(), "%s %d %d\n", name, m.first_frame, std::max(m.end_frame, 0));
    }
}
