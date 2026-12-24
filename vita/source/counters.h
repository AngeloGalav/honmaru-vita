#pragma once

// How much of a thread's frame it is really at work: the time the console says the thread has run, against the clock, and how often others
// took its place. (The processor's own counters, ScePerf, are not there for a program like this one: its calls lead nowhere, a crash.)
// One of these belongs to one thread: begin() and end() around each frame's work; every kFrames of them a line in the log.

#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include "base/bytes.h"
#include "log.h"

namespace t4r {

class Counters {
public:
    explicit Counters(const char* of) : of_(of) {}
    void begin() { from_ = now(); }
    void end() {
        const Now to = now();
        if (!from_.good || !to.good)
            return;
        us_ += to.us - from_.us, ran_ += to.ran - from_.ran, by_threads_ += to.by_threads - from_.by_threads, by_console_ += to.by_console - from_.by_console;
        if (++frames_ < kFrames)
            return;
        say("counters: %s: %u us a frame, at work %u of them; set aside for a thread %u times in %u frames, for the console %u", of_, us_ / kFrames, unsigned(ran_ / kFrames), by_threads_, kFrames, by_console_);
        frames_ = us_ = by_threads_ = by_console_ = 0, ran_ = 0;
    }

private:
    static constexpr u32 kFrames = 60;
    struct Now {
        u32 us = 0, by_threads = 0, by_console = 0;
        u64 ran = 0;
        bool good = false;
    };
    static Now now() {
        SceKernelThreadInfo info = {};
        info.size = sizeof info;
        Now n;
        n.good = sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) >= 0;
        n.us = sceKernelGetProcessTimeLow(), n.ran = u64(info.runClocks), n.by_threads = u32(info.threadPreemptCount), n.by_console = u32(info.intrPreemptCount);
        return n;
    }
    const char* const of_;
    Now from_;
    u32 frames_ = 0, us_ = 0, by_threads_ = 0, by_console_ = 0;
    u64 ran_ = 0;
};

} // namespace t4r
