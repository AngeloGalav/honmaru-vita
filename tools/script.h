#pragma once

// Buttons by a script, for the tools: "560:cross,700-720:down", by the frame.

#include <algorithm>
#include <cstdio>
#include <cstdlib>
#include <optional>
#include <string>
#include <utility>

#include "base/bytes.h"
#include "fight/dispatch.h"
#include "platform/platform.h"

namespace honmaru {
using t4r::u8, t4r::u16, t4r::u32;

inline u32 button(const std::string& s) {
    static const char* const names[] = {"l1", "l2", "r1", "r2", "triangle", "circle", "cross", "square", "select", "l3", "r3", "start", "up", "right", "down", "left"};
    for (u32 k = 0; k < 16; k++)
        if (s == names[k])
            return 1u << k;
    std::fprintf(stderr, "what button is %s?\n", s.c_str());
    std::exit(2);
}
inline int script_frame = 0; // the last asked for
inline u32 scripted(const std::string& script, int frame) {
    script_frame = frame;
    u32 bits = 0;
    for (size_t a = 0; a < script.size();) {
        const size_t end = std::min(script.find(',', a), script.size());
        const std::string item = script.substr(a, end - a);
        a = end + 1;
        int from = 0, to = 0, used = 0;
        if (std::sscanf(item.c_str(), "%d-%d:%n", &from, &to, &used) != 2 || !used) {
            std::sscanf(item.c_str(), "%d:%n", &from, &used);
            to = from;
        }
        if (frame >= from && frame <= to)
            bits |= button(item.substr(size_t(used)));
    }
    return bits;
}

// For tests: reads that are over only when they have been asked after so many times (LOADS=n in the environment; without it, at once), from the
// field LOADS_FROM on.
class LateReader final : public t4r::Reader {
public:
    static t4r::Reader* asked() {
        static LateReader one;
        const char* const n = std::getenv("LOADS");
        const char* const from = std::getenv("LOADS_FROM");
        return n ? one.late_ = std::atoi(n), one.from_ = from ? std::atoi(from) : 0, &one : nullptr;
    }
    void start(std::function<void()> job) override { job_ = std::move(job), left_ = script_frame >= from_ ? late_ : 0; }
    bool done() override {
        if (left_-- > 0)
            return false;
        return wait(), true;
    }
    void wait() override { // before it is over, the game would stand still for it
        if (job_ && left_ >= 0)
            std::fprintf(stderr, "stood still: a read asked for with %d to go, frame %d\n", left_ + 1, script_frame);
        if (job_)
            std::exchange(job_, nullptr)();
    }

private:
    std::function<void()> job_;
    int late_ = 0, left_ = 0, from_ = 0;
};

// The two fighters' files (character and costume) in a fight, -1 for one that isn't there: each record is found at 0x2A9420, its file at +0x48.
struct Fighters {
    int files[2] = {-1, -1};
    explicit Fighters(std::span<const t4r::u8> ram) {
        for (t4r::u32 k = 0; k < 2; k++)
            if (const t4r::u32 at = t4r::rd32(ram, 0x2A9420 + 4 * k); at >= 0x1000 && at < ram.size() - 0x100)
                files[k] = t4r::s16(t4r::rd16(ram, at + 0x48));
    }
    bool operator==(const Fighters&) const = default;
};

// A game set up from outside, for tests: call `before` ahead of every frame.
struct Setup {
    int stage = -1;           // of every fight of the ladder: 0 to 16
    int kind = -1, at = 230;  // the kind of game started from the main menu at that frame (0x1DD7F8), instead of by its buttons
    int files[2] = {-1, -1};  // the fighters' files (character and costume)
    std::string pad2;         // the second pad's buttons, when it is there

    bool option(const std::string& a, const std::string& value) {
        if (a == "--stage") stage = std::atoi(value.c_str());
        else if (a == "--kind") kind = std::atoi(value.c_str());
        else if (a == "--pad2") pad2 = value;
        else if (a == "--files") return std::sscanf(value.c_str(), "%d,%d", &files[0], &files[1]) == 2;
        else return false;
        return true;
    }
    static bool takes(const std::string& a) { return a == "--stage" || a == "--kind" || a == "--files" || a == "--pad2"; }
    std::optional<t4r::u32> second(int frame) const { return pad2.empty() ? std::nullopt : std::optional<t4r::u32>(scripted(pad2, frame)); }

    void before(std::span<u8> ram, int frame) const {
        using namespace t4r;
        if (stage >= 0)
            for (u32 k = 0; k < 9; k++)
                wr32(ram, 0x36C578 + 4 * k, u32(stage));
        if (kind >= 0 && frame == at) {
            const u32 args[2] = {u32(kind), kind == 1 ? 0u : 1u};
            fight::dispatch_set_sp(0x01FFFF00);
            fight::dispatch(ram, 0x1DD7F8, args, 2);
        }
        if (kind == 1 && frame >= at) { // the attract fight, the computer on both sides, draws from what it has not shown yet
            if (files[0] >= 0)
                for (u32 k = 0; k < 21; k++)
                    wr32(ram, 0x36C520 + 4 * k, ~0u);
            for (const int file : files) {
                if (file < 0)
                    continue;
                const u32 of = 0x30E100 + 0x1C * u32(file), slot = rd16(ram, of), costumes = 0x2BA620 + 12 * slot;
                wr32(ram, 0x36C520 + 4 * slot, slot);
                wr32(ram, 0x35789C, rd32(ram, 0x35789C) | 1u << slot);
                if (frame == at) { // this costume only, unlocked
                    wr32(ram, costumes, rd32(ram, costumes) + 4 * rd16(ram, of + 2));
                    wr16(ram, costumes + 6, 1);
                    wr32(ram, of + 0x18, 0x1E2C88);
                }
            }
            for (u32 k = 0; stage >= 0 && k < 26; k++)
                wr32(ram, 0x36C4B8 + 4 * k, k == u32(stage) ? k : ~0u);
        }
        const u32 mode = rd32(ram, 0x357D38);
        for (u32 p = 0; p < 2; p++) {
            if (files[p] < 0)
                continue;
            const u32 file = u32(files[p]), select = 0x36C340 + 0x68 * p;
            if (mode == 6 || mode == 7) { // the select's records
                wr32(ram, select + 0x10, file);
                if (rd32(ram, select + 0x40) != ~0u)
                    wr32(ram, select + 0x40, file);
            }
            if (p == 1) { // the first opponent
                wr32(ram, 0x36C5A0, rd16(ram, 0x30E100 + 0x1C * file));
                wr32(ram, 0x36C5A4, rd16(ram, 0x30E102 + 0x1C * file));
            }
        }
    }
};

} // namespace honmaru
