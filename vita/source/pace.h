#pragma once

// When the game's next field is due, and with the 30 fps lock, which fields are drawn and how long a picture stays. Nothing of the console in it: tools/pace_test.cpp.

#include <algorithm>
#include <cstdint>

namespace t4r {

class Pace {
public:
    static constexpr uint64_t kField = 1001000000ull / 60; // the console's 59.94 fields a second, in ns
    static constexpr int kSkips = 1;                       // fields not drawn, one after the other: one of two is always drawn, however late the game is
    static constexpr uint64_t kBehind = 3 * kField;        // what is caught up on with the lock; the rest is lost, as after a load

    // What is caught up on without the lock. With nothing, each field a little too long put the game that much later for good, until a picture
    // missed its refresh: a hitch for some fifteen fields of 18 ms, at 60 fields a second.
    uint64_t makes_up = kField;

    explicit Pace(uint64_t now) : due_(now) {}
    // Whether the field that begins now is to be drawn: all of them without the lock; with it every other one, never fewer.
    bool draws(bool locked) {
        locked_ = locked;
        return !locked || skipped_ >= kSkips;
    }
    // The field is over, drawn or not. Until when to wait before the next: not later than `now` when it is late.
    uint64_t over(bool drawn, uint64_t now) {
        const bool asked = locked_ && skipped_ > 0; // drawn because it was its turn, not because it could not be left out
        due_ += kField;
        if (const uint64_t behind = !locked_ ? makes_up : !drawn || asked ? kBehind : 0; due_ + behind < now)
            due_ = now - behind; // a late field starts the next one at once
        skipped_ = drawn ? 0 : skipped_ + 1;
        return due_;
    }
    uint64_t due() const { return due_; }
    bool skipped() const { return skipped_ > 0; } // the field before was not drawn

private:
    uint64_t due_; // when the next field should begin
    int skipped_ = 0;
    bool locked_ = false;
};

// For how many of the screen's refreshes a picture stays, at least: two when it stands for two fields. Asked as each picture's turn comes.
class Shows {
public:
    static constexpr int kEarly = 30; // pictures

    // `two`: it stands for two fields; `waits`: the next one is done already. After a late picture the screen is behind the
    // game for good, as both go on at the same rate. When a next one has been waiting all of the last second, one picture stays for a single
    // refresh, so that the buttons don't lag more and more.
    int refreshes(bool two, bool waits) {
        early_ = two && waits ? early_ + 1 : 0;
        if (!two || early_ >= kEarly)
            return early_ = 0, 1;
        return 2;
    }

private:
    int early_ = 0;
};

} // namespace t4r
