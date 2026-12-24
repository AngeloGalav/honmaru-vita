#include "pack/pack.h"

#include <algorithm>
#include <cstdio>
#include <cstring>

#include <zstd.h>

namespace honmaru {

std::shared_ptr<PackSource> PackSource::open(std::shared_ptr<ByteSource> file, std::string& err) {
    auto p = std::make_shared<PackSource>();
    PackHeader& h = p->head_;
    if (!file || !file->read_at(0, &h, sizeof h) || h.magic != kPackMagic)
        return err = "not a data file of honmaru's packer", nullptr;
    if (h.version != kPackVersion)
        return err = "the data file is version " + std::to_string(h.version) + ", this game reads version " + std::to_string(kPackVersion) + ": pack the disc again", nullptr;
    const size_t bytes = h.runs * sizeof(PackRun) + h.chunks * sizeof(PackChunk);
    Bytes packed(h.tables_size), tables(bytes);
    if (h.runs > 1u << 16 || h.chunks > 1u << 20 || !file->read_at(h.tables_at * 16ull, packed.data(), packed.size()) ||
        ZSTD_decompress(tables.data(), bytes, packed.data(), packed.size()) != bytes)
        return err = "the data file is damaged or not whole", nullptr;
    u32 sum = 0;
    for (size_t k = 0; k < bytes; k += 4)
        sum += rd32(tables, k);
    if (sum != h.check)
        return err = "the data file is damaged", nullptr;
    p->runs_.resize(h.runs), p->chunks_.resize(h.chunks);
    std::memcpy(p->runs_.data(), tables.data(), h.runs * sizeof(PackRun));
    std::memcpy(p->chunks_.data(), tables.data() + h.runs * sizeof(PackRun), h.chunks * sizeof(PackChunk));
    for (const PackRun& r : p->runs_)
        if (r.sectors == 0 || u64(r.chunk) + (r.sectors + kChunkSectors - 1) / kChunkSectors > h.chunks)
            return err = "the data file is damaged", nullptr;
    p->file_ = std::move(file);
    p->unpacker_ = ZSTD_createDCtx();
    return p;
}

PackSource::~PackSource() { ZSTD_freeDCtx(static_cast<ZSTD_DCtx*>(unpacker_)); }

bool PackSource::unpack(u32 chunk, u32 bytes, void* to) {
    const PackChunk& c = chunks_[chunk];
    if (c.size == bytes)
        return file_->read_at(c.at * 16ull, to, bytes);
    packed_.resize(std::max<size_t>(packed_.size(), c.size));
    if (!file_->read_at(c.at * 16ull, packed_.data(), c.size))
        return false;
    const size_t n = ZSTD_decompressDCtx(static_cast<ZSTD_DCtx*>(unpacker_), to, bytes, packed_.data(), c.size);
    if (n != bytes) {
        u32 sum = 0; // of what was read: is it the file or the unpacking?
        for (u32 k = 0; k < c.size; k++)
            sum = sum * 31 + packed_[k];
        char text[128];
        std::snprintf(text, sizeof text, "pack: chunk %u: %s; %u bytes at %llu, sum %08X\n", chunk, ZSTD_isError(n) ? ZSTD_getErrorName(n) : "a wrong size", unsigned(c.size), c.at * 16ull, sum);
        std::fputs(text, stderr);
    }
    return n == bytes;
}

bool PackSource::read_at(u64 at, void* to, size_t n) {
    u8* out = static_cast<u8*>(to);
    while (n > 0) {
        const u32 sector = u32(at / kSector);
        auto r = std::upper_bound(runs_.begin(), runs_.end(), sector, [](u32 s, const PackRun& x) { return s < x.first; });
        if (r == runs_.begin() || sector - (--r)->first >= r->sectors) {
            std::fprintf(stderr, "pack: sector %u of the disc is not in the data file\n", sector);
            return false;
        }
        const u32 k = (sector - r->first) / kChunkSectors;
        const u32 whole = std::min(kChunkSectors, r->sectors - k * kChunkSectors) * kSector;
        const u32 from = u32(at - (u64(r->first) + u64(k) * kChunkSectors) * kSector);
        u32 take = u32(std::min<u64>(n, whole - from));
        if (const PackChunk* c = &chunks_[r->chunk + k]; c->size == whole) { // not packed: straight from the file, with those that follow it there
            const u64 file_at = c->at * 16ull + from;
            u32 last = k, bytes = whole;
            while (take < n && bytes == kChunkSectors * kSector && (last + 1) * kChunkSectors < r->sectors) {
                const u32 next = std::min(kChunkSectors, r->sectors - (last + 1) * kChunkSectors) * kSector;
                if (c[1].size != next || c[1].at * 16ull != c->at * 16ull + bytes)
                    break;
                last++, c++, bytes = next;
                take += u32(std::min<u64>(n - take, next));
            }
            // A small read of a piece takes it whole, below: more of it tends to follow.
            if (take >= whole / 2 || last != k) {
                if (!file_->read_at(file_at, out, take))
                    return false;
                out += take, at += take, n -= take;
                continue;
            }
        }
        const std::lock_guard l(lock_); // (what is read as it is needs none)
        if (take == whole) {
            if (!unpack(r->chunk + k, whole, out))
                return false;
        } else {
            Kept* it = std::find_if(std::begin(kept_), std::end(kept_), [&](const Kept& x) { return x.chunk == r->chunk + k; });
            if (it == std::end(kept_)) {
                it = std::min_element(std::begin(kept_), std::end(kept_), [](const Kept& a, const Kept& b) { return a.used < b.used; });
                it->chunk = ~0u;
                it->data.resize(whole);
                if (!unpack(r->chunk + k, whole, it->data.data()))
                    return false;
                it->chunk = r->chunk + k;
            }
            it->used = ++clock_;
            std::memcpy(out, it->data.data() + from, take);
        }
        out += take, at += take, n -= take;
    }
    return true;
}

} // namespace honmaru
