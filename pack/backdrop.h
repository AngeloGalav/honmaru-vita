#pragma once

// The film behind the character select, decoded by the packer (backdrop.bin, beside the pack): its pictures never change, and the console
// took half of the select's time to decode them. Without the file, or with one of another stream, the game decodes them itself.

#include "platform/platform.h"
#include "scene/backdrop.h"

namespace honmaru {

struct BackdropHead {
    static constexpr t4r::u32 kMagic = 0x44423454; // "T4BD"
    t4r::u32 magic = kMagic, frames = 0, w = 0, h = 0;
    t4r::u64 sum = 0;
};

inline bool read_backdrop(t4r::ByteSource& from) {
    BackdropHead head;
    if (from.size() < sizeof head || !from.read_at(0, &head, sizeof head) || head.magic != BackdropHead::kMagic || head.frames > 1000 || head.w > 640 || head.h > 448)
        return false;
    t4r::BackdropPictures all{head.sum, head.frames, head.w, head.h, {}};
    const size_t words = size_t(head.frames) * head.w * head.h;
    if (from.size() != sizeof head + words * 4)
        return false;
    all.px.resize(words);
    for (size_t at = 0; at < words; at += 65536) // in pieces: others read the card meanwhile
        if (!from.read_at(sizeof head + at * 4, all.px.data() + at, std::min<size_t>(65536, words - at) * 4))
            return false;
    t4r::BackdropVideo::know(std::move(all));
    return true;
}

} // namespace honmaru
