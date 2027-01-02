// honmaru-waves: where the stages' water starts, worked out once (pack/waves.h).
//   honmaru-waves <disc image> <to>

#include <cstdio>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/waves.h"
#include "packer/steps.h"

using namespace t4r;

std::string honmaru::make_waves(const Disc& disc, const std::string& to) {
    Bytes ram(32 << 20);
    const Bytes raw = disc.boot_elf();
    ElfImage elf;
    if (std::string err; !elf.load(raw, err))
        return err;
    for (const ElfImage::Seg& s : elf.segments())
        if (size_t(s.vaddr) + s.size <= ram.size())
            std::memcpy(ram.data() + s.vaddr, raw.data() + s.off, s.size);
    fight::waves_beforehand(ram)();
    const std::vector<fight::FlowPlace> places = fight::flow_known();
    const u32 head[2] = {honmaru::kWavesMagic, u32(places.size())};
    std::FILE* f = std::fopen(to.c_str(), "wb");
    if (!f || std::fwrite(head, sizeof head, 1, f) != 1 || std::fwrite(places.data(), sizeof places[0], places.size(), f) != places.size() || std::fclose(f) != 0)
        return "Cannot write " + to;
    std::printf("%zu places of the water\n", places.size());
    return places.empty() ? "The places of the stages' water were not found." : "";
}

#ifndef HONMARU_ONE_PROGRAM
int main(int argc, char** argv) {
    if (argc != 3)
        return std::fprintf(stderr, "usage: honmaru-waves <disc image> <to>\n"), 2;
    Disc disc;
    if (std::string err; !open_disc(disc, argv[1], err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    const std::string wrong = honmaru::make_waves(disc, argv[2]);
    return wrong.empty() ? 0 : (std::fprintf(stderr, "%s\n", wrong.c_str()), 1);
}
#endif
