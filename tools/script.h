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
#include <vector>

#include "base/bytes.h"
#include "fight/dispatch.h"
#include "platform/platform.h"
#include "sdk/rand.h"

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
    int place = -1;           // where in it: 0 to 2, a stage's A, B and C, of those that have them (the game draws one, but for the versus game); -1: as the game has it
    int kind = -1, at = 230;  // the kind of game started from the main menu at that frame (0x1DD7F8), instead of by its buttons
    int files[2] = {-1, -1};  // the fighters' files (character and costume)
    bool walks = false;       // in Tekken Force (kind 9, stages 12 to 15) the player walks through the stage by itself, never short of life or time
    // Then the four stages one after the other: every so many frames, from `through_from` on, what stops who walks by itself is left behind and a stage's last
    // enemy falls; after `through_most` in a stage in any case, as there are stones in stage 13 that it cannot pass. 0: neither.
    int through = 0, through_from = 0, through_most = 0;
    // From this frame of a fight on, what breaks in the stage (phone booths, windows) breaks once it is in the picture, the nearest first and one in `breaks_every`
    // frames at most; -1: never. `broke`: the last frame one did.
    int breaks = -1, breaks_every = 150, broke = -100000;
    bool begun = false;
    std::string pad2;         // the second pad's buttons, when it is there
    int pad2_gone = 1 << 30;  // and from this frame on it is not

    bool option(const std::string& a, const std::string& value) {
        if (a == "--stage") stage = std::atoi(value.c_str());
        else if (a == "--kind") kind = std::atoi(value.c_str());
        else if (a == "--breaks") return std::sscanf(value.c_str(), "%d/%d", &breaks, &breaks_every) >= 1 && breaks_every > 0;
        else if (a == "--place") place = std::atoi(value.c_str());
        else if (a == "--at") at = std::atoi(value.c_str());
        else if (a == "--walks") walks = std::atoi(value.c_str()) != 0;
        else if (a == "--pad2") pad2 = value;
        else if (a == "--pad2-gone") pad2_gone = std::atoi(value.c_str());
        else if (a == "--files") return std::sscanf(value.c_str(), "%d,%d", &files[0], &files[1]) == 2;
        else return false;
        return true;
    }
    static bool takes(const std::string& a) { return a == "--stage" || a == "--kind" || a == "--place" || a == "--breaks" || a == "--walks" || a == "--at" || a == "--files" || a == "--pad2" || a == "--pad2-gone"; }
    std::optional<t4r::u32> second(int frame) const { return pad2.empty() || frame >= pad2_gone ? std::nullopt : std::optional<t4r::u32>(scripted(pad2, frame)); }

    // Who walks by itself also chooses by itself: a press a second on the character select, whoever is under the cursor.
    u32 presses(std::span<const u8> ram, int frame) const {
        const u32 mode = t4r::rd32(ram, 0x357D38);
        return walks && kind == 9 && frame > at && frame % 60 == 0 && (mode == 6 || mode == 7) ? button("cross") : 0;
    }

    void before(std::span<u8> ram, int frame) {
        using namespace t4r;
        const bool force = kind == 9;
        begun |= rd32(ram, 0x357468) != 0;
        if (place >= 0 && !force)
            wr32(ram, 0x3577E0, u32(place)), wr32(ram, 0x3577E4, u32(place));
        if (force && stage >= 12 && !begun) // its place in the ladder, which has the stage; the game goes on from there
            wr32(ram, 0x2A8C28, u32(stage - 12));
        if (force && walks)
            walk(ram, frame);
        if (force && walks && through > 0 && frame % through == 0 && frame >= through_from && rd32(ram, 0x357D44) == 13)
            pass(ram, frame);
        if (breaks >= 0 && frame >= breaks && frame - broke >= breaks_every && rd32(ram, 0x357D38) == 4)
            break_one(ram, frame);
        if (stage >= 0 && !force)
            for (u32 k = 0; k < 9; k++)
                wr32(ram, 0x36C578 + 4 * k, u32(stage));
        const bool launch = kind >= 0 && !launched_ && frame >= at; // (a frame that is not drawn may have no call)
        if (launch) {
            launched_ = true;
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
                if (launch && again) {
                    wr32(ram, 0x2BA620 + 12 * slot, rd32(ram, costumes)); // the first one's costume too
                    wr16(ram, 0x2BA626 + 12 * slot, 1);
                } else if (launch) { // this costume only, unlocked
                    wr32(ram, costumes, rd32(ram, costumes) + 4 * rd16(ram, of + 2));
                    wr16(ram, costumes + 6, 1);
                    wr32(ram, of + 0x18, 0x1E2C88);
                }
            }
            for (u32 k = 0; stage >= 0 && k < 26; k++)
                wr32(ram, 0x36C4B8 + 4 * k, k == u32(stage) ? k : ~0u);
        }
        const u32 mode = rd32(ram, 0x357D38);
        if (kind == 7 && stage >= 0 && mode != 4) // practice draws its stage by itself
            wr32(ram, 0x357D5C, u32(stage));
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
    // The stage's objects that break: a script (place +0x30, steps +0x68) and a state (steps done +0x18; what it is hit with +0x10, core/fight/draw_scene.cpp).
    // In the picture: by the game's own view (docs/specs/view_probe.md of the core), well within its sides and no farther than some ten fighters are high.
    static float seen(std::span<u8> ram, const float (&at)[3]) {
        using namespace t4r;
        float v[3];
        for (u32 k = 0; k < 3; k++)
            v[k] = rdf(ram, 0x1CC9800 + 4 * k) * at[0] + rdf(ram, 0x1CC9810 + 4 * k) * at[1] + rdf(ram, 0x1CC9820 + 4 * k) * at[2] + rdf(ram, 0x1CC9830 + 4 * k);
        const auto in = [&](u32 plane) { return rdf(ram, plane) * -std::abs(v[0]) + rdf(ram, plane + 4) * -std::abs(v[1]) + rdf(ram, plane + 8) * v[2]; };
        return v[2] > 1000 && v[2] < 15000 && in(0x2C66A0 + 0x150) > 200 && in(0x2C66A0 + 0x180) > 200 ? v[2] : 0;
    }
    void break_one(std::span<u8> ram, int frame) {
        using namespace t4r;
        const u32 which = 2;
        fight::dispatch_set_sp(0x01FFFF00);
        const u32 fallen = u32(fight::dispatch(ram, 0x20CAB8, &which, 1).v0), states = rd32(ram, 0x1B33B20);
        if (fallen == 0 || states == 0)
            return;
        float least = 0;
        u32 best = ~0u;
        const u32 n = rd32(ram, fallen + 0x50), scripts = rd32(ram, fallen + 0x54);
        for (u32 k = 0; k < n && k < 256; k++) {
            const u32 script = scripts + 0x70 * k, state = states + 0x20 * k;
            if (rd32(ram, state + 0x18) >= rd32(ram, rd32(ram, script + 0x68) + 4))
                continue;
            const float at[3] = {rdf(ram, script + 0x30), rdf(ram, script + 0x34), rdf(ram, script + 0x38)}, far = seen(ram, at);
            if (far == 0)
                continue;
            if (best == ~0u || far < least)
                best = k, least = far;
        }
        if (best == ~0u)
            return;
        wr32(ram, states + 0x20 * best + 0x10, 0xFFFF), broke = frame;
        std::printf("%d: object %u of %u breaks, %.0f away\n", frame, best, n, double(least));
    }
    bool launched_ = false;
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

// Fights one after the other in one start, each from a line: a name, the kind of game, the stage, the two files and, if wanted, the place (A, B, C: 0 to 2, -1 any) and how
// many frames apart what breaks in the picture breaks (0: nothing), and the trial. `#` begins a remark.
struct Fights {
    struct One {
        std::string name;
        int kind = 1, stage = 0, files[2] = {28, 28}, place = -1, breaks = 0, trial = 3; // trial: of the console's test, what is done otherwise than in the game (console.cpp)
    };
    std::vector<One> list;
    size_t now = 0;

    void read(const std::string& text) {
        for (size_t at = 0; at < text.size();) {
            const size_t end = std::min(text.find('\n', at), text.size());
            const std::string line = text.substr(at, end - at);
            at = end + 1;
            char name[40] = {};
            One one;
            if (line[0] != '#' && std::sscanf(line.c_str(), "%39s %d %d %d %d %d %d %d", name, &one.kind, &one.stage, &one.files[0], &one.files[1], &one.place, &one.breaks, &one.trial) >= 5)
                one.name = name, list.push_back(one);
        }
    }
    // The set-up of the fight `now`, which is launched at `frame`. What the one before changed of the game's tables is put back first.
    Setup begin(std::span<u8> ram, int frame) {
        using namespace t4r;
        for (size_t k = 0; k < std::size(kTables); k++) {
            const auto [from, size] = kTables[k];
            if (kept_[k].empty())
                kept_[k].assign(ram.begin() + from, ram.begin() + from + size);
            else
                std::copy(kept_[k].begin(), kept_[k].end(), ram.begin() + from);
        }
        same(ram);
        const One& one = list[now];
        Setup s;
        s.kind = one.kind, s.stage = one.stage, s.at = frame, s.place = one.place, s.walks = one.kind == 9;
        s.files[0] = one.files[0], s.files[1] = one.files[1];
        if (one.breaks > 0)
            s.breaks = frame + 510, s.breaks_every = one.breaks;
        return s;
    }

    // The game's random numbers from one and the same place, at a launch and at the fight's first picture: a fight in a list comes out the same each time.
    static void same(std::span<u8> ram) { t4r::sdk::rand_lcg_seed(ram, 20328), t4r::wr32(ram, 0x3569D8, 1); }

private:
    static constexpr std::pair<u32, u32> kTables[] = {{0x2BA620, 12 * 21}, {0x30E100, 0x1C * 112}, {0x36C520, 4 * 21}, {0x36C4B8, 4 * 26}}; // costumes, files, who and where comes next
    std::vector<u8> kept_[std::size(kTables)];
};

} // namespace honmaru
