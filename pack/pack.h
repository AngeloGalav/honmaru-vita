#pragma once

// The data file the packer makes on the PC (docs/PACK.md): the parts of the disc the game reads, in compressed chunks, each kept
// once, at the sectors they had. The game's core reads its disc through a ByteSource; PackSource is one, so nothing above it knows.

#include <mutex>
#include <string>
#include <vector>

#include "platform/platform.h"

namespace honmaru {

using namespace t4r;

constexpr u32 kPackMagic = 0x4B503454; // "T4PK"
constexpr u32 kPackVersion = 1;
constexpr u32 kSector = 2048;
constexpr u32 kChunkSectors = 32; // 64 KB: a chunk is what is read and unpacked at a time

struct PackHeader {
    u32 magic = kPackMagic, version = kPackVersion;
    u32 disc_sectors = 0; // the image's
    u32 runs = 0, chunks = 0;
    u32 tables_at = 0, tables_size = 0; // packed: the runs, then the chunks
    u32 check = 0; // of the tables, unpacked: the sum of their words
};
struct PackRun { // sectors of the disc one after the other
    u32 first = 0, sectors = 0, chunk = 0; // its first chunk; the last may be shorter
};
struct PackChunk {
    u32 at = 0;   // in 16 bytes from the file's start
    u32 size = 0; // as kept; the size it has unpacked: not packed
};

class PackSource final : public ByteSource {
public:
    static std::shared_ptr<PackSource> open(std::shared_ptr<ByteSource> file, std::string& err);
    ~PackSource() override;
    u64 size() const override { return u64(head_.disc_sectors) * kSector; }
    bool read_at(u64 at, void* to, size_t n) override; // from any thread

private:
    struct Kept {
        u32 chunk = ~0u, used = 0;
        Bytes data;
    };
    bool unpack(u32 chunk, u32 bytes, void* to);

    std::shared_ptr<ByteSource> file_;
    PackHeader head_;
    std::vector<PackRun> runs_;
    std::vector<PackChunk> chunks_;
    std::mutex lock_; // a chunk at a time: the music's reads slip in between a long load's
    void* unpacker_ = nullptr;
    Bytes packed_;
    Kept kept_[4]; // the last chunks read in part
    u32 clock_ = 0;
};

} // namespace honmaru
