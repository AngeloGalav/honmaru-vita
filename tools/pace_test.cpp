// The 30 fps lock's pace (vita/source/pace.h) against made-up times: the game's speed, the pictures a second, and that without the lock it is
// what it always was. And how long each picture stays on a made-up screen.

#include <cstdio>
#include <vector>

#include "pace.h"

using t4r::Pace;
using t4r::Shows;

namespace {
struct Run { double fields, pictures; };
// Ten seconds of fields that take so many ms with their drawing and without; `can`: a field may go undrawn.
Run run(bool locked, double seen, double unseen, bool can = true, int every = 0, double slow = 0) { // one in `every` takes `slow`
    uint64_t now = 1000000000;
    const uint64_t from = now, to = now + 10000000000ull;
    Pace pace(now);
    int fields = 0, pictures = 0;
    while (now < to) {
        const bool drawn = pace.draws(locked) || !can;
        now += uint64_t((every && fields % every == every - 1 ? slow : drawn ? seen : unseen) * 1e6);
        now = std::max(now, pace.over(drawn, now));
        fields++, pictures += drawn;
    }
    return {fields / ((now - from) / 1e9), pictures / ((now - from) / 1e9)};
}
// With the lock: minutes of steps and drawings that take `both` ms, one in `every` taking `late`; the picture is done `after` ms later and goes to a
// screen whose refreshes are `slow` times as long as the game's fields. How many pictures stayed for one refresh, two and more, and the longest
// that one waited for its turn in the last minute, ms.
struct Shown { int once = 0, twice = 0, more = 0; double lag = 0; };
Shown shown(double minutes, double both, int every, double late, double after = 30, double slow = 1) {
    std::vector<double> done;
    uint64_t now = 1000000000;
    Pace pace(now);
    const uint64_t to = now + uint64_t(minutes * 60e9);
    while (now < to) {
        const bool drawn = pace.draws(true), slowly = every && drawn && int(done.size()) % every == every - 1;
        now += uint64_t((drawn ? both * 0.6 + (slowly ? late - both : 0) : both * 0.4) * 1e6);
        if (drawn)
            done.push_back(now / 1e6 + after);
        now = std::max(now, pace.over(drawn, now));
    }
    const double refresh = Pace::kField / 1e6 * slow;
    Shows shows;
    Shown r;
    long at = 0, was = 0; // refreshes
    for (size_t k = 0; k < done.size(); k++) {
        // Its turn: at the refresh it was given to the screen after, if the one before has had its time.
        const long can = std::max(at, long(done[k] / refresh)), on = can + 1;
        if (k > 10) {
            const long stayed = on - was;
            ++(stayed < 2 ? r.once : stayed == 2 ? r.twice : r.more);
            if (done[k] > done.back() - 60000)
                r.lag = std::max(r.lag, on * refresh - done[k]);
        }
        was = on;
        at = can + shows.refreshes(true, k + 1 < done.size() && done[k + 1] <= can * refresh);
    }
    return r;
}
int wrong = 0;
void want_shown(const char* what, Shown r, int uneven, double lag) {
    const bool ok = r.once + r.more <= uneven && r.lag <= lag;
    std::printf("%-44s %5d pictures for two refreshes, %d for one, %d for more; up to %.0f ms before its turn%s\n", what, r.twice, r.once, r.more, r.lag, ok ? "" : "  WRONG");
    wrong += !ok;
}
void want(const char* what, Run r, double fields, double pictures) {
    const bool ok = std::abs(r.fields - fields) < 0.7 && std::abs(r.pictures - pictures) < 0.7;
    std::printf("%-44s %5.1f fields, %5.1f pictures a second%s\n", what, r.fields, r.pictures, ok ? "" : "  WRONG");
    wrong += !ok;
}
} // namespace

int main() {
    want("no lock, quick", run(false, 10, 5), 59.94, 59.94);
    want("no lock, 25 ms", run(false, 25, 15), 40, 40);
    want("no lock, 13 ms and every tenth 24", run(false, 13, 5, true, 10, 24), 59.94, 59.94);
    want("no lock, 13 ms and every hundredth 24", run(false, 13, 5, true, 100, 24), 59.94, 59.94);
    want("no lock, 13 ms and every tenth 200", run(false, 13, 5, true, 10, 200), 10000 / (200 + 9 * Pace::kField / 1e6 - Pace::kField / 1e6), 10000 / (200 + 9 * Pace::kField / 1e6 - Pace::kField / 1e6)); // after a load no more than one field is made up
    want("lock, quick", run(true, 10, 5), 59.94, 29.97);
    want("lock, 18 and 14 ms", run(true, 18, 14), 59.94, 29.97);
    want("lock, 24 and 13: too much, one of two still", run(true, 24, 13), 2000 / 37.0, 1000 / 37.0);
    want("lock, 30 and 20: the same", run(true, 30, 20), 2000 / 50.0, 1000 / 50.0);
    want("lock, a menu of 10 ms", run(true, 10, 5, false), 59.94, 59.94);
    want("lock, a menu of 25 ms", run(true, 25, 5, false), 40, 40);
    want_shown("on the screen: 28 ms", shown(5, 28, 0, 0), 0, 34);
    want_shown("28 ms, one in 50 takes 40", shown(5, 28, 50, 40), 2, 50);
    want_shown("28 ms, one in 200 takes 70", shown(5, 28, 200, 70), 200, 90);
    want_shown("28 ms, a screen a little slower", shown(20, 28, 0, 0, 30, 1.0001), 10, 70);
    want_shown("28 ms, a screen a little quicker", shown(20, 28, 0, 0, 30, 0.9999), 10, 70);
    // After a load of a second the game must not run fast for long.
    Pace pace(0);
    uint64_t now = 1000000000;
    pace.draws(true), pace.over(false, now);
    int fast = 0;
    for (; fast < 100; fast++) {
        const bool drawn = pace.draws(true);
        now += 5000000;
        const uint64_t next = pace.over(drawn, now);
        if (next > now)
            break;
    }
    std::printf("after a load: %d fields without a wait\n", fast);
    wrong += fast > 6;
    return wrong != 0;
}
