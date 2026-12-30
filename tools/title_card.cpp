// The port's card as the console shows it, from the player's data: title_card <tekken4.pak> <out.ppm>
#include "title_card.h"

#include <cstdio>
#include <memory>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/pack.h"

int main(int n, char** args) {
    using namespace t4r;
    if (n < 3)
        return std::fprintf(stderr, "title_card <tekken4.pak> <out.ppm>\n"), 2;
    std::string err;
    std::shared_ptr<ByteSource> source = FileSource::open(args[1], err);
    if (u32 magic = 0; source && source->read_at(0, &magic, 4) && magic == honmaru::kPackMagic)
        source = honmaru::PackSource::open(source, err);
    Disc disc;
    std::vector<u32> px;
    if (!source || !disc.open(source, err) || !title_card(disc, px))
        return std::fprintf(stderr, "no card: %s\n", err.c_str()), 1;
    std::FILE* const f = std::fopen(args[2], "wb");
    if (!f)
        return 1;
    std::fprintf(f, "P6 %d %d 255\n", kCardWidth, kCardHeight);
    for (const u32 p : px)
        std::fputc(int(p & 0xFF), f), std::fputc(int(p >> 8 & 0xFF), f), std::fputc(int(p >> 16 & 0xFF), f);
    return std::fclose(f);
}
