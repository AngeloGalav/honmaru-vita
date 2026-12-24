#pragma once

// What a thread's time goes on, by the processor's own counters: nothing when the console has none to give.
// One of these belongs to one thread: turn() at the end of each of its frames; every kFrames of them a line in the log.

#include <psp2/kernel/processmgr.h>
#include <psp2/perf.h>
#include <psp2/sysmodule.h>

#include "base/bytes.h"
#include "log.h"

namespace t4r {

class Counters {
public:
    explicit Counters(const char* of) : of_(of) {}
    // Around the work of a frame: what the thread waits for others is left out.
    void begin() {
        if (state_ < 0)
            return;
        if (state_ == 0) {
            const int a = sceSysmoduleLoadModule(SCE_SYSMODULE_PERF), b = scePerfArmPmonReset(SCE_PERF_ARM_PMON_THREAD_ID_SELF);
            state_ = b < 0 ? -1 : 1;
            say("counters: %s: module %X, reset %X", of_, unsigned(a), unsigned(b));
            if (state_ < 0)
                return;
            choose();
        }
        since_ = sceKernelGetProcessTimeLow();
        for (u32 k = 0; k < kEach; k++)
            scePerfArmPmonSetCounterValue(SCE_PERF_ARM_PMON_THREAD_ID_SELF, k, 0);
        scePerfArmPmonStart(SCE_PERF_ARM_PMON_THREAD_ID_SELF);
    }
    void end() {
        if (state_ <= 0)
            return;
        scePerfArmPmonStop(SCE_PERF_ARM_PMON_THREAD_ID_SELF);
        for (u32 k = 0; k < kEach; k++) {
            SceUInt32 v = 0;
            scePerfArmPmonGetCounterValue(SCE_PERF_ARM_PMON_THREAD_ID_SELF, k, &v);
            sum_[k] += v;
        }
        us_ += sceKernelGetProcessTimeLow() - since_;
        if (++frames_ < kFrames)
            return;
        const auto each = [&](u32 k) { return unsigned(sum_[k] / kFrames / 1000); };
        const Set& s = kSets[set_];
        say("counters: %s: %u us a frame; in thousands: %s %u, %s %u, %s %u, %s %u, %s %u, %s %u", of_, us_ / kFrames, s.name[0], each(0), s.name[1], each(1), s.name[2], each(2), s.name[3], each(3), s.name[4], each(4), s.name[5], each(5));
        set_ = (set_ + 1) % (sizeof kSets / sizeof *kSets);
        choose();
    }

private:
    static constexpr u32 kEach = 6, kFrames = 40;
    struct Set {
        u8 event[kEach];
        const char* name[kEach];
    };
    static constexpr Set kSets[] = {
        {{0x11, 0x68, 0x61, 0x60, 0x81, 0x86}, {"cycles", "instructions", "waits for data", "waits for code", "waits to write", "waits for order (dmb)"}},
        {{0x11, 0x83, 0x82, 0x10, 0x03, 0x01}, {"cycles", "waits for data's pages", "waits for code's pages", "branches missed", "data misses", "code misses"}},
        {{0x11, 0x92, 0x63, 0x0F, 0x66, 0x67}, {"cycles", "dmb", "locked writes", "unaligned", "cycles of none sent", "cycles of none there"}},
    };
    void choose() {
        for (u32 k = 0; k < kEach; k++)
            scePerfArmPmonSelectEvent(SCE_PERF_ARM_PMON_THREAD_ID_SELF, k, kSets[set_].event[k]), sum_[k] = 0;
        frames_ = 0, us_ = 0;
    }
    const char* const of_;
    int state_ = 0;
    u32 set_ = 0, frames_ = 0, us_ = 0, since_ = 0;
    u64 sum_[kEach] = {};
};

} // namespace t4r
