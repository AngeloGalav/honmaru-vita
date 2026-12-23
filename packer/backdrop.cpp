// honmaru-backdrop: the pictures of the film behind the character select, decoded once (pack/backdrop.h).
//   honmaru-backdrop <disc image> <to>

#include <cstdio>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/backdrop.h"

using namespace t4r;

int main(int argc, char** argv) {
    if (argc != 3)
        return std::fprintf(stderr, "usage: honmaru-backdrop <disc image> <to>\n"), 2;
    Disc disc;
    if (std::string err; !open_disc(disc, argv[1], err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    // The one stream of 240 by 176 (docs/behaviour/menus.md §9.15 of honmaru): found by its header.
    for (int i = 0; i < DataBinIndex::kCount; i++) {
        const Bytes head = disc.read_record_head(i, 0x1000);
        if (head.size() < 0x40)
            continue;
        const u32 at = rd32(head, 4);
        if (rd32(head, 0) == 0 || at > head.size() - 0x20 || rd16(head, at) != 15 || rd16(head, at + 2) != 11 || rd32(head, at + 0x10) != rd16(head, at + 4))
            continue;
        Bytes ram(0x10);
        const Bytes file = disc.read_record_decoded(i);
        ram.insert(ram.end(), file.begin(), file.end());
        BackdropVideo film;
        if (std::string err; !film.read(ram, 0x10, err))
            continue;
        const BackdropPictures all = film.decoded();
        honmaru::BackdropHead h;
        h.frames = all.frames, h.w = all.w, h.h = all.h, h.sum = all.sum;
        std::FILE* f = std::fopen(argv[2], "wb");
        if (!f || std::fwrite(&h, sizeof h, 1, f) != 1 || std::fwrite(all.px.data(), 4, all.px.size(), f) != all.px.size() || std::fclose(f) != 0)
            return std::perror(argv[2]), 1;
        std::printf("the select's film: record %d, %u pictures of %u by %u\n", i, all.frames, all.w, all.h);
        return 0;
    }
    return std::fprintf(stderr, "the select's film is not found\n"), 1;
}
