// honmaru-waves: where the stages' water starts, worked out once (pack/waves.h).
//   honmaru-waves <disc image> <to>

#include <cstdio>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/waves.h"

using namespace t4r;

int main(int argc, char** argv) {
    if (argc != 3)
        return std::fprintf(stderr, "usage: honmaru-waves <disc image> <to>\n"), 2;
    Disc disc;
    if (std::string err; !open_disc(disc, argv[1], err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    Bytes ram(32 << 20);
    const Bytes raw = disc.boot_elf();
    ElfImage elf;
    if (std::string err; !elf.load(raw, err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    for (const ElfImage::Seg& s : elf.segments())
        if (size_t(s.vaddr) + s.size <= ram.size())
            std::memcpy(ram.data() + s.vaddr, raw.data() + s.off, s.size);
    fight::waves_beforehand(ram)();
    const std::vector<fight::FlowPlace> places = fight::flow_known();
    const u32 head[2] = {honmaru::kWavesMagic, u32(places.size())};
    std::FILE* f = std::fopen(argv[2], "wb");
    if (!f || std::fwrite(head, sizeof head, 1, f) != 1 || std::fwrite(places.data(), sizeof places[0], places.size(), f) != places.size() || std::fclose(f) != 0)
        return std::perror(argv[2]), 1;
    std::printf("%zu places of the water\n", places.size());
    return places.empty();
}
