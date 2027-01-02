// honmaru-backdrop: the pictures of the films behind the menus, decoded once (pack/backdrop.h).
//   honmaru-backdrop <disc image> <folder>        backdrop.bin, title.bin, title2.bin

#include <array>
#include <atomic>
#include <cstdio>
#include <filesystem>
#include <string>
#include <thread>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/backdrop.h"
#include "pack/blocks.h"
#include "packer/steps.h"

using namespace t4r;

namespace {

std::vector<u64> in_blocks(const BackdropPictures& all) {
    const u32 across = all.w / 4, rows = all.h / 4 * all.frames; // the pictures are one under the other
    std::vector<u64> to(size_t(across) * rows);
    std::atomic<u32> next{0};
    std::vector<std::thread> hands;
    for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency() / 2); k++)
        hands.emplace_back([&] {
            for (u32 y; (y = next++) < rows;)
                for (u32 x = 0; x < across; x++) {
                    int px[16][3];
                    for (u32 i = 0; i < 16; i++)
                        for (u32 c = 0; c < 3; c++)
                            px[i][c] = int(all.px[size_t(4 * y + i / 4) * all.w + 4 * x + i % 4] >> 8 * c & 255);
                    to[size_t(y) * across + x] = honmaru::pack_block(px);
                }
        });
    for (std::thread& t : hands)
        t.join();
    return to;
}

std::string write(const std::string& path, const BackdropPictures& all, bool blocks) {
    honmaru::BackdropHead h;
    h.magic = blocks ? h.kBlocks : h.kMagic, h.frames = all.frames, h.w = all.w, h.h = all.h, h.sum = all.sum;
    const std::vector<u64> packed = blocks ? in_blocks(all) : std::vector<u64>{};
    const void* const from = blocks ? static_cast<const void*>(packed.data()) : all.px.data();
    std::FILE* f = std::fopen((path + ".part").c_str(), "wb");
    const bool whole = f && std::fwrite(&h, sizeof h, 1, f) == 1 && std::fwrite(from, 1, h.bytes(), f) == h.bytes();
    std::error_code bad;
    if (!f || std::fclose(f) != 0 || !whole || (std::filesystem::rename(path + ".part", path, bad), bad))
        return "Cannot write " + path + ": is the disk full?";
    return {};
}

} // namespace

std::string honmaru::make_backdrops(const Disc& disc, const std::string& folder) {
    // Found by their headers: the one stream of 240 by 176 (docs/behaviour/menus.md section 9.15 of honmaru), and the two of 640 by 448.
    int selects = 0, titles = 0;
    for (int i = 0; i < DataBinIndex::kCount; i++) {
        const Bytes head = disc.read_record_head(i, 0x1000);
        if (head.size() < 0x40)
            continue;
        const u32 at = rd32(head, 4);
        if (rd32(head, 0) == 0 || at > head.size() - 0x20 || rd32(head, at + 0x10) != rd16(head, at + 4))
            continue;
        const u32 across = rd16(head, at), down = rd16(head, at + 2);
        const bool select = across == 15 && down == 11, title = across == 40 && down == 28;
        if ((!select || selects) && (!title || titles == 2))
            continue;
        Bytes ram(0x10);
        const Bytes file = disc.read_record_decoded(i);
        ram.insert(ram.end(), file.begin(), file.end());
        BackdropVideo film;
        if (std::string err; !film.read(ram, 0x10, err))
            continue;
        const BackdropPictures all = film.decoded();
        const std::string name = select ? "backdrop.bin" : titles ? "title2.bin" : "title.bin";
        if (std::string wrong = write(folder + "/" + name, all, title); !wrong.empty())
            return wrong;
        (select ? selects : titles)++;
        std::printf("%s: record %d, %u pictures of %u by %u\n", name.c_str(), i, all.frames, all.w, all.h);
    }
    return selects == 1 && titles == 2 ? "" : "The films behind the menus were not all found: " + std::to_string(selects) + " of 1, " + std::to_string(titles) + " of 2.";
}

#ifndef HONMARU_ONE_PROGRAM
int main(int argc, char** argv) {
    if (argc != 3)
        return std::fprintf(stderr, "usage: honmaru-backdrop <disc image> <folder>\n"), 2;
    Disc disc;
    if (std::string err; !open_disc(disc, argv[1], err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    const std::string wrong = honmaru::make_backdrops(disc, argv[2]);
    return wrong.empty() ? 0 : (std::fprintf(stderr, "%s\n", wrong.c_str()), 1);
}
#endif
