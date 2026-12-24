#pragma once

// When the game's next field is due, and with the 30 fps lock, which fields are drawn. Nothing of the console in it: tools/pace_test.cpp.

#include <algorithm>
#include <cstdint>

namespace t4r {

class Pace {
public:
    static constexpr uint64_t kField = 1001000000ull / 60; // the console's 59.94 fields a second, in ns
    static constexpr int kSkips = 2;                       // fields not drawn, one after the other: never fewer than 20 pictures a second
    static constexpr uint64_t kBehind = 3 * kField;        // what is caught up on with the lock; the rest is lost, as after a load

    explicit Pace(uint64_t now) : due_(now) {}
    // Whether the field that begins now is to be drawn: all of them without the lock; with it every other one, or one of three when the game
    // is more than a field late.
    bool draws(bool locked, uint64_t now) {
        locked_ = locked;
        return !locked || (skipped_ > 0 && (skipped_ >= kSkips || now < due_ + kField));
    }
    // The field is over, drawn or not. Until when to wait before the next: not later than `now` when it is late.
    uint64_t over(bool drawn, uint64_t now) {
        const bool asked = locked_ && skipped_ > 0; // drawn because it was its turn, not because it could not be left out
        due_ += kField;
        if (const uint64_t behind = locked_ && (!drawn || asked) ? kBehind : 0; due_ + behind < now)
            due_ = now - behind; // a late field starts the next one at once
        skipped_ = drawn ? 0 : skipped_ + 1;
        return due_;
    }
    bool skipped() const { return skipped_ > 0; } // the field before was not drawn

private:
    uint64_t due_; // when the next field should begin
    int skipped_ = 0;
    bool locked_ = false;
};

} // namespace t4r
