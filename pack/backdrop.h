#pragma once

// The films behind the menus, decoded by the packer (beside the pack): their pictures never change, and the console took half of the character
// select's time to decode them, and several frames' for one of the title's. backdrop.bin: the select's, as it is. title.bin: the title's, in
// blocks (pack/blocks.h). Without the files, or with those of another stream, the game decodes them itself.

#include "platform/platform.h"
#include "scene/backdrop.h"

namespace honmaru {

struct BackdropHead {
    static constexpr t4r::u32 kMagic = 0x44423454, kBlocks = 0x43423454; // "T4BD", "T4BC"
    t4r::u32 magic = kMagic, frames = 0, w = 0, h = 0;
    t4r::u64 sum = 0;
    size_t bytes() const { return size_t(frames) * w * h * 4 / (magic == kBlocks ? 8 : 1); }
};

inline bool read_backdrop(t4r::ByteSource& from) {
    BackdropHead head;
    if (from.size() < sizeof head || !from.read_at(0, &head, sizeof head) || (head.magic != BackdropHead::kMagic && head.magic != BackdropHead::kBlocks) || head.frames > 1000 || head.w > 640 || head.h > 448)
        return false;
    t4r::BackdropPictures all{head.sum, head.frames, head.w, head.h, {}, {}};
    const size_t bytes = head.bytes();
    if (from.size() != sizeof head + bytes)
        return false;
    t4r::u8* to;
    if (head.magic == BackdropHead::kBlocks)
        all.blocks.resize(bytes / 8), to = reinterpret_cast<t4r::u8*>(all.blocks.data());
    else
        all.px.resize(bytes / 4), to = reinterpret_cast<t4r::u8*>(all.px.data());
    for (size_t at = 0; at < bytes; at += 256 << 10) // in pieces: others read the card meanwhile
        if (!from.read_at(sizeof head + at, to + at, std::min<size_t>(256 << 10, bytes - at)))
            return false;
    t4r::BackdropVideo::know(std::move(all));
    return true;
}

} // namespace honmaru
