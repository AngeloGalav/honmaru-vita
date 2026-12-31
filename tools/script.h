#pragma once

// Buttons by a script, for the tools: "560:cross,700-720:down", by the frame.

#include <algorithm>
#include <bit>
#include <cmath>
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
    bool walks = false;       // in Tekken Force (kind 9, stages 12 to 15) the player walks through the stage by itself, never short of life or time
    // Then the four stages one after the other: every so many frames, from `through_from` on, what stops who walks by itself is left behind and a stage's last
    // enemy falls; after `through_most` in a stage in any case, as there are stones in stage 13 that it cannot pass. 0: neither.
    int through = 0, through_from = 0, through_most = 0;
    bool begun = false;
    std::string pad2;         // the second pad's buttons, when it is there

    bool option(const std::string& a, const std::string& value) {
        if (a == "--stage") stage = std::atoi(value.c_str());
        else if (a == "--kind") kind = std::atoi(value.c_str());
        else if (a == "--at") at = std::atoi(value.c_str());
        else if (a == "--walks") walks = std::atoi(value.c_str()) != 0;
        else if (a == "--pad2") pad2 = value;
        else if (a == "--files") return std::sscanf(value.c_str(), "%d,%d", &files[0], &files[1]) == 2;
        else return false;
        return true;
    }
    static bool takes(const std::string& a) { return a == "--stage" || a == "--kind" || a == "--walks" || a == "--at" || a == "--files" || a == "--pad2"; }
    std::optional<t4r::u32> second(int frame) const { return pad2.empty() ? std::nullopt : std::optional<t4r::u32>(scripted(pad2, frame)); }

    // Who walks by itself also chooses by itself: a press a second on the character select, whoever is under the cursor.
    u32 presses(std::span<const u8> ram, int frame) const {
        const u32 mode = t4r::rd32(ram, 0x357D38);
        return walks && kind == 9 && frame > at && frame % 60 == 0 && (mode == 6 || mode == 7) ? button("cross") : 0;
    }

    void before(std::span<u8> ram, int frame) {
        using namespace t4r;
        const bool force = kind == 9;
        begun |= rd32(ram, 0x357468) != 0;
        if (force && stage >= 12 && !begun) // its place in the ladder, which has the stage; the game goes on from there
            wr32(ram, 0x2A8C28, u32(stage - 12));
        if (force && walks)
            walk(ram, frame);
        if (force && walks && through > 0 && frame % through == 0 && frame >= through_from && rd32(ram, 0x357D44) == 13)
            pass(ram, frame);
        if (stage >= 0 && !force)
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
            for (const int& file : files) {
                if (file < 0)
                    continue;
                const u32 of = 0x30E100 + 0x1C * u32(file), own = rd16(ram, of), costumes = 0x2BA620 + 12 * own;
                // Against itself: nobody is drawn twice, so the second one is somebody else, who has this one's costume for a list.
                const bool again = &file == &files[1] && files[0] >= 0 && own == rd16(ram, 0x30E100 + 0x1C * u32(files[0]));
                const u32 slot = again ? (own + 1) % 19 : own;
                wr32(ram, 0x36C520 + 4 * slot, slot);
                wr32(ram, 0x35789C, rd32(ram, 0x35789C) | 1u << slot);
                if (frame == at && again) {
                    wr32(ram, 0x2BA620 + 12 * slot, rd32(ram, costumes)); // the first one's costume too
                    wr16(ram, 0x2BA626 + 12 * slot, 1);
                } else if (frame == at) { // this costume only, unlocked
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

  private:
    int came_ = 0;
    u32 stage_ = 0;
    float were_[2] = {};
    void pass(std::span<u8> ram, int frame) {
        using namespace t4r;
        const u32 block = rd32(ram, 0x357468);
        if (block == 0)
            return;
        const u32 who = rd32(ram, block + 0x7A8), last = rd32(ram, block + 0x1754);
        const bool there = last > 0x100000 && last < 0x1FF0000;
        if (const u32 now = rd32(ram, 0x357D5C); stage_ != now)
            stage_ = now, came_ = frame;
        if (through_most > 0 && frame - came_ > through_most && stage_ < 15 && there) {
            if (came_ = frame + 3000; rd32(ram, 0x357830) == 0x12) // the fight goes on: its end is this one's fall
                wr32(ram, last + 0x6BC, 0);
            return;
        }
        if (there && ram[last + 0x19B] && rd32(ram, block + 0x1758) != 0) {
            wr32(ram, last + 0x6BC, 0);
            return;
        }
        if (who == 0)
            return;
        bool out = false;
        for (u32 enemy = rd32(ram, block + 0x1B0); enemy != 0; enemy = rd32(ram, enemy + 12))
            out |= s32(rd32(ram, rd32(ram, enemy + 4) + 0x6BC)) > 0;
        const float at[2] = {rdf(ram, who + 0xE00), rdf(ram, who + 0xE08)}, dx = rdf(ram, block + 0x7B0) - at[0], dz = rdf(ram, block + 0x7B8) - at[1], far = std::hypot(dx, dz);
        if (!out && std::hypot(at[0] - were_[0], at[1] - were_[1]) < 200 && far > 1)
            for (const u32 to : {who, who + 0xE00})
                wr32(ram, to, std::bit_cast<u32>(at[0] + dx * std::min(1.0f, 1500 / far))), wr32(ram, to + 8, std::bit_cast<u32>(at[1] + dz * std::min(1.0f, 1500 / far)));
        were_[0] = at[0], were_[1] = at[1];
    }
    // As the core's tools/fight_diff/script.h has it: a hit is enough for its enemies; with none of them out it slides towards the goal. A door in stage 15 stops it.
    static void walk(std::span<u8> ram, int frame) {
        using namespace t4r;
        if (rd32(ram, 0x2A8BF8) != 9 || rd32(ram, 0x357D44) != 13 || rd32(ram, 0x357468) == 0)
            return;
        const u32 block = rd32(ram, 0x357468), who = rd32(ram, block + 0x7A8);
        wr32(ram, who + 0x6BC, rd32(ram, who + 0x6C0));
        wr32(ram, 0x356064, std::max(rd32(ram, 0x356064), 1800u));
        bool out = false;
        for (u32 enemy = rd32(ram, block + 0x1B0); enemy != 0; enemy = rd32(ram, enemy + 12))
            if (const u32 it = rd32(ram, enemy + 4); s32(rd32(ram, it + 0x6BC)) > 0)
                wr32(ram, it + 0x6BC, frame % 120 == 0 ? 0 : 0x10000), out = true;
        const float dx = rdf(ram, block + 0x7B0) - rdf(ram, who + 0xE00), dz = rdf(ram, block + 0x7B8) - rdf(ram, who + 0xE08);
        const float far = std::hypot(dx, dz);
        if (out || !(far > 200))
            return;
        for (const u32 place : {who, who + 0xE00}) // where its root and its body are
            wr32(ram, place, std::bit_cast<u32>(rdf(ram, place) + dx / far * 160)), wr32(ram, place + 8, std::bit_cast<u32>(rdf(ram, place + 8) + dz / far * 160));
    }
};

} // namespace honmaru
