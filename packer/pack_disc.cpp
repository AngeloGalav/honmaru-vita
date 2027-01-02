// honmaru-pack: the player's disc into the Vita's data file. The films and the sound go through their own steps (docs/PACK.md).
//   honmaru-pack <disc image> <to>              write the data file, as it is on the disc: nothing to unpack on the console
//   honmaru-pack --small <disc image> <to>      the same, compressed
//   honmaru-pack --check <disc image> <file>    read every sector it holds back and compare it with the disc's

#include <algorithm>
#include <atomic>
#include <cstdio>
#include <cstring>
#include <functional>
#include <map>
#include <thread>

#include <zstd.h>

#include "common/files.h"
#include "disc/disc.h"
#include "pack/pack.h"
#include "packer/steps.h"

using namespace honmaru;

namespace {

constexpr int kFirstFilm = 47, kLastFilm = 74;

void all(size_t n, const std::function<void(size_t)>& job) {
    std::atomic<size_t> next{0};
    std::vector<std::thread> on;
    for (unsigned k = 0; k < std::max(1u, std::thread::hardware_concurrency() / 2); k++)
        on.emplace_back([&] {
            for (size_t i; (i = next++) < n;)
                job(i);
        });
    for (std::thread& t : on)
        t.join();
}

// What of the disc the game reads: the file system, SYSTEM.CNF, the program and the archive's records. Left out: the films (files of
// their own), the I/O processor's modules (the port has its own sound), and record 0, noise that nothing was seen to read.
std::vector<PackRun> parts(const Disc& disc) {
    std::vector<PackRun> runs{{16, 1, 0}};
    const auto add = [&](u32 first, u64 bytes) {
        if (bytes)
            runs.push_back({first, u32((bytes + kSector - 1) / kSector), 0});
    };
    u8 pvd[kSector];
    disc.iso().read_at(16 * kSector, pvd, kSector);
    add(rd32({pvd, kSector}, 156 + 2), rd32({pvd, kSector}, 156 + 10));
    for (const IsoEntry& e : disc.iso().entries())
        if (e.dir || e.path == "SYSTEM.CNF" || e.path == disc.boot_elf_name())
            add(e.lba, e.size);
    for (int i = 1; i < DataBinIndex::kCount; i++)
        if (const DataBinRecord& r = disc.index()[i]; !r.empty() && (i < kFirstFilm || i > kLastFilm))
            add(disc.data_bin().lba + r.lba, r.size);
    std::sort(runs.begin(), runs.end(), [](const PackRun& a, const PackRun& b) { return a.first < b.first; });
    runs.erase(std::unique(runs.begin(), runs.end(), [](const PackRun& a, const PackRun& b) { return a.first == b.first; }), runs.end());
    return runs;
}

} // namespace

std::string honmaru::pack_data(const Disc& disc, const std::string& to, bool small, const Tell& tell) {
    std::vector<PackRun> runs = parts(disc);
    struct Piece {
        u64 at;
        u32 bytes;
        Bytes raw, kept;
    };
    std::vector<Piece> pieces;
    for (PackRun& r : runs) {
        r.chunk = u32(pieces.size());
        for (u32 s = 0; s < r.sectors; s += kChunkSectors)
            pieces.push_back({(u64(r.first) + s) * kSector, std::min(kChunkSectors, r.sectors - s) * kSector, {}, {}});
    }
    std::atomic<size_t> done{0};
    std::atomic<bool> stop{false}, cut{false};
    all(pieces.size(), [&](size_t i) {
        if (stop || cut)
            return;
        Piece& p = pieces[i];
        p.raw.resize(p.bytes);
        try {
            disc.iso().read_at(p.at, p.raw.data(), p.bytes);
        } catch (const std::exception&) {
            return void(cut = true);
        }
        if (!tell(0.7 * double(++done) / double(pieces.size())))
            stop = true;
        if (small) {
            p.kept.resize(ZSTD_compressBound(p.bytes));
            p.kept.resize(ZSTD_compress(p.kept.data(), p.kept.size(), p.raw.data(), p.bytes, 19));
        }
        if (!small || p.kept.size() + p.bytes / 64 >= p.bytes) // not worth the unpacking
            p.kept = p.raw;
    });
    if (stop)
        return kStopped;
    if (cut)
        return "The disc image cannot be read to its end: it is not complete.";
    std::FILE* f = std::fopen(to.c_str(), "wb");
    if (!f)
        return "Cannot write " + to;
    bool full = false;
    PackHeader h;
    h.disc_sectors = u32(disc.iso().image_size() / kSector);
    h.runs = u32(runs.size()), h.chunks = u32(pieces.size());
    u64 at = 0, raw = 0, again = 0;
    const auto put = [&](const void* d, size_t n) {
        static const u8 none[16] = {};
        const size_t gap = (16 - n % 16) % 16;
        const u32 here = u32(at / 16);
        if (std::fwrite(d, 1, n, f) != n || std::fwrite(none, 1, gap, f) != gap)
            full = true;
        at += n + gap;
        return here;
    };
    put(&h, sizeof h);
    std::map<Bytes, PackChunk> seen;
    std::vector<PackChunk> chunks;
    for (Piece& p : pieces) {
        if (full || stop)
            break;
        if (!tell(0.7 + 0.3 * double(chunks.size()) / double(pieces.size())))
            stop = true;
        raw += p.bytes;
        const auto [it, fresh] = seen.try_emplace(std::move(p.raw));
        if (fresh)
            it->second = {put(p.kept.data(), p.kept.size()), u32(p.kept.size())};
        else
            again += p.bytes;
        chunks.push_back(it->second);
        p.kept = {};
    }
    if (full || stop)
        return std::fclose(f), full ? "Cannot write " + to + ": is the disk full?" : std::string(kStopped);
    Bytes tables(runs.size() * sizeof(PackRun) + chunks.size() * sizeof(PackChunk));
    std::memcpy(tables.data(), runs.data(), runs.size() * sizeof(PackRun));
    std::memcpy(tables.data() + runs.size() * sizeof(PackRun), chunks.data(), chunks.size() * sizeof(PackChunk));
    for (size_t k = 0; k < tables.size(); k += 4)
        h.check += rd32(tables, k);
    Bytes packed(ZSTD_compressBound(tables.size()));
    packed.resize(ZSTD_compress(packed.data(), packed.size(), tables.data(), tables.size(), 19));
    h.tables_size = u32(packed.size()), h.tables_at = put(packed.data(), packed.size());
    std::fseek(f, 0, SEEK_SET);
    full = std::fwrite(&h, sizeof h, 1, f) != 1 || full;
    if (std::fclose(f) != 0 || full)
        return "Cannot write " + to + ": is the disk full?";
    std::printf("%zu parts, %zu chunks: %.1f MB of the disc, %.1f MB of them twice or more, in %.1f MB\n", runs.size(), chunks.size(), raw / 1e6, again / 1e6, at / 1e6);
    return {};
}

std::string honmaru::check_data(const Disc& disc, const std::string& path, const Tell& tell) {
    std::string err;
    auto pack = PackSource::open(FileSource::open(path, err), err);
    if (!pack)
        return err;
    const std::vector<PackRun> runs = parts(disc);
    std::atomic<u64> same{0};
    std::atomic<int> bad{0};
    std::atomic<size_t> done{0};
    std::atomic<bool> stop{false};
    all(runs.size(), [&](size_t i) {
        if (stop || !tell(double(done++) / double(runs.size())))
            return void(stop = true);
        const u64 at = u64(runs[i].first) * kSector;
        const size_t n = size_t(runs[i].sectors) * kSector;
        Bytes a(n), b(n), c(n);
        try {
            disc.iso().read_at(at, a.data(), n);
        } catch (const std::exception&) {
            return void(bad++);
        }
        bool ok = pack->read_at(at, b.data(), n) && a == b;
        for (size_t k = 0; ok && k < n; k += 5000) // and in pieces, across the chunks' edges
            ok = pack->read_at(at + k, c.data() + k, std::min<size_t>(5000, n - k));
        if (ok && a == c)
            same += n;
        else
            std::fprintf(stderr, "sector %u: %u sectors differ from the disc's\n", runs[i].first, runs[i].sectors), bad++;
    });
    if (stop)
        return kStopped;
    Disc again;
    if (!again.open(pack, err))
        return "The data file does not open as a disc: " + err;
    std::printf("%.1f MB the same as on the disc, %d parts not\n", double(same) / 1e6, int(bad));
    return bad ? "The data file is not the same as the disc." : "";
}

#ifndef HONMARU_ONE_PROGRAM
int main(int argc, char** argv) {
    const bool checking = argc == 4 && std::string(argv[1]) == "--check";
    const bool small = argc == 4 && std::string(argv[1]) == "--small";
    if (argc != 3 && !checking && !small)
        return std::fprintf(stderr, "usage: honmaru-pack [--check | --small] <disc image> <data file>\n"), 2;
    Disc disc;
    if (std::string err; !open_disc(disc, argv[argc - 2], err))
        return std::fprintf(stderr, "%s\n", err.c_str()), 1;
    const Tell none = [](double) { return true; };
    const std::string wrong = checking ? check_data(disc, argv[argc - 1], none) : pack_data(disc, argv[argc - 1], small, none);
    return wrong.empty() ? 0 : (std::fprintf(stderr, "%s\n", wrong.c_str()), 1);
}
#endif
