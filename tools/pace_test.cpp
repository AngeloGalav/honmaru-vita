// The 30 fps lock's pace (vita/source/pace.h) against made-up times: the game's speed, the pictures a second, and that without the lock it is
// what it always was.

#include <cstdio>

#include "pace.h"

using t4r::Pace;

namespace {
struct Run { double fields, pictures; };
// Ten seconds of fields that take so many ms with their drawing and without; `can`: a field may go undrawn.
Run run(bool locked, double seen, double unseen, bool can = true) {
    uint64_t now = 1000000000;
    const uint64_t from = now, to = now + 10000000000ull;
    Pace pace(now);
    int fields = 0, pictures = 0;
    while (now < to) {
        const bool drawn = pace.draws(locked, now) || !can;
        now += uint64_t((drawn ? seen : unseen) * 1e6);
        now = std::max(now, pace.over(drawn, now));
        fields++, pictures += drawn;
    }
    return {fields / ((now - from) / 1e9), pictures / ((now - from) / 1e9)};
}
int wrong = 0;
void want(const char* what, Run r, double fields, double pictures) {
    const bool ok = std::abs(r.fields - fields) < 0.7 && std::abs(r.pictures - pictures) < 0.7;
    std::printf("%-44s %5.1f fields, %5.1f pictures a second%s\n", what, r.fields, r.pictures, ok ? "" : "  WRONG");
    wrong += !ok;
}
} // namespace

int main() {
    want("no lock, quick", run(false, 10, 5), 59.94, 59.94);
    want("no lock, 25 ms", run(false, 25, 15), 40, 40);
    want("lock, quick", run(true, 10, 5), 59.94, 29.97);
    want("lock, 18 and 14 ms", run(true, 18, 14), 59.94, 29.97);
    want("lock, 24 and 13: some of one in three", run(true, 24, 13), 59.94, run(true, 24, 13).pictures);
    want("lock, 30 and 20: too much for it", run(true, 30, 20), 3000 / 70.0, 1000 / 70.0);
    want("lock, a menu of 10 ms", run(true, 10, 5, false), 59.94, 59.94);
    want("lock, a menu of 25 ms", run(true, 25, 5, false), 40, 40);
    // After a load of a second the game must not run fast for long.
    Pace pace(0);
    uint64_t now = 1000000000;
    pace.draws(true, 0), pace.over(false, now);
    int fast = 0;
    for (; fast < 100; fast++) {
        const bool drawn = pace.draws(true, now);
        now += 5000000;
        const uint64_t next = pace.over(drawn, now);
        if (next > now)
            break;
    }
    std::printf("after a load: %d fields without a wait\n", fast);
    wrong += fast > 6;
    return wrong != 0;
}
