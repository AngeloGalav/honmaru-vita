#include "title_card.h"

#include "disc/disc.h"
#include "disc/elf.h"
#include "scene/text.h"

namespace t4r {
bool title_card(Disc& disc, std::vector<u32>& px) {
    const Bytes program = disc.boot_elf(); // outlives the ElfImage, which borrows it
    ElfImage elf;
    TextPrinter text;
    if (std::string err; !elf.load(program, err) || !text.load_program(elf, err) || !text.load_record1(disc.read_record_decompressed(1), err))
        return false;
    px.assign(size_t(kCardWidth) * kCardHeight, 0xFF000000);
    const Canvas on(px.data(), kCardWidth, kCardHeight);
    constexpr int kWords = 7, kLinks = 6, kWhite = 7, kGrey = 11; // the game's numbers (docs/specs/text.md of the core)
    const auto line = [&](int y, bool link, const char* s) {
        const int font = link ? kLinks : kWords;
        text.draw(on, (kCardWidth - text.measure(s, font)) / 2, y, font, link ? kGrey : kWhite, 0x80, s);
    };
    line(70, false, "AI-assisted port by AngeloGalav"), line(96, true, "github.com/AngeloGalav");
    line(152, false, "Based on the work of:");
    line(192, false, "AngeloGalav's honmaru"), line(217, true, "github.com/AngeloGalav/honmaru");
    line(256, false, "Rinnegatamante's vitaGL"), line(281, true, "github.com/Rinnegatamante/vitaGL");
    return true;
}
} // namespace t4r
