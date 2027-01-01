#pragma once

// For the fight test alone: what each picture took every thread and the chip, kept in memory and written to the card when the fight is over, as the
// log would hold the threads up. Every thread writes its own fields of a picture and counts the pictures itself: all have them in the same order.

#include <cstdio>
#include <iterator>
#include <string>
#include <vector>

#include "base/bytes.h"
#include "card.h"

namespace t4r {

// platform/side.h's works, in its order (Side::Work).
inline constexpr const char* kSideNames[] = {"crowd", "motion", "pose", "chains", "cloth", "people", "poses", "nodes", "sprites", "rigs", "stage", "late", "flocks", "broken", "tidy", "prepare"};
inline constexpr u32 kSides = u32(std::size(kSideNames));

struct FrameTime {
    u32 number = 0, at_ms = 0, way = 0; // way: of what a trial has in turns
    u32 game = 0, waited = 0, step = 0, draw = 0; // the game's thread, us; waited: for the thread after it, before it began
    u32 held = 0;                                 // it stood still between its step and its drawing until the GS's thread was done (trial 12); in none of the four before
    u32 side[kSides][3] = {};                     // of each work given to the helpers (platform/side.h): the game's own part, its wait, the helpers'
    u32 health[2] = {}, slots = 0;                // the fighters' health; hit slots in use (docs/specs/contact.md), a bit each, guarded ones 4 bits up
    u32 gs = 0, sound = 0;                        // the GS's thread, us; the sound's share of the time meanwhile
    u32 draws = 0, flat = 0, corners = 0, made = 0; // the picture's draws, those that are no mesh's, their corners, new textures
    u32 picture = 0, chip = 0, stayed = 0;        // the picture's thread and the chip, us; refreshes on the screen
    // In the picture's time: the second helper at work, which goes before that thread on its core; before the first draw; between two draws where that took
    // more than Screen::kStall without the helper, and how often.
    u32 over = 0, before_draws = 0, stall = 0, stalls = 0, turns = 0; // turns: changes of the program
    u32 second[kSides] = {}; // of the helpers' share of each work, the second one's
    // When each began with this picture, us of one clock for all; 0: not at all. The drawing: after the step and what it stood still. A helper: the
    // first it was given in this field (what it is still at from the field before is not that).
    u32 game_at = 0, draw_at = 0, gs_at = 0, picture_at = 0, chip_at = 0, helper_at[2] = {};
};

class FrameTimes {
public:
    static constexpr u32 kKept = 8192;
    FrameTimes() : all_(kKept) {}
    FrameTime& of(u32 number) { return all_[number % kKept]; }
    bool write(const std::string& path, u32 first, u32 end) {
        std::string text = "number at_ms way game waited step draw gs sound draws flat corners made picture chip stayed health1 health2 slots held game_at draw_at gs_at picture_at chip_at helper1_at helper2_at over before_draws stall stalls turns";
        for (const char* n : kSideNames)
            for (const char* who : {"_game", "_wait", "_helper"})
                text += std::string(" ") + n + who;
        for (const char* n : kSideNames)
            text += std::string(" ") + n + "_second";
        text += '\n';
        for (u32 k = end - first > kKept ? end - kKept : first; k != end; k++) {
            const FrameTime& f = of(k);
            for (const u32 v : {f.number, f.at_ms, f.way, f.game, f.waited, f.step, f.draw, f.gs, f.sound, f.draws, f.flat, f.corners, f.made, f.picture, f.chip, f.stayed, f.health[0], f.health[1], f.slots, f.held, f.game_at, f.draw_at, f.gs_at, f.picture_at, f.chip_at, f.helper_at[0], f.helper_at[1], f.over, f.before_draws, f.stall, f.stalls, f.turns})
                text += std::to_string(v) + ' ';
            for (const auto& w : f.side)
                for (const u32 v : w)
                    text += std::to_string(v) + ' ';
            for (const u32 v : f.second)
                text += std::to_string(v) + ' ';
            text.back() = '\n';
        }
        return write_file(path, {reinterpret_cast<const u8*>(text.data()), text.size()});
    }

private:
    std::vector<FrameTime> all_;
};

} // namespace t4r
