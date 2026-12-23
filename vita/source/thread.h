#pragma once

// A thread of the console's: its own stack, a place among the others, a processor.

#include <psp2/kernel/threadmgr.h>

#include <functional>

namespace t4r {

class Thread {
public:
    ~Thread() { join(); }
    // priority: 64 is before everything, 160 the usual, 191 after everything; core 0 to 2.
    bool start(const char* name, int priority, int core, unsigned stack, std::function<void()> work) {
        work_ = std::move(work);
        id_ = sceKernelCreateThread(name, [](SceSize, void* at) { return (*static_cast<Thread**>(at))->work_(), 0; }, priority, stack, 0, 1 << (16 + core), nullptr);
        Thread* self = this;
        return id_ >= 0 && sceKernelStartThread(id_, sizeof self, &self) >= 0;
    }
    void join() {
        if (id_ < 0)
            return;
        sceKernelWaitThreadEnd(id_, nullptr, nullptr);
        sceKernelDeleteThread(id_);
        id_ = -1;
    }

private:
    SceUID id_ = -1;
    std::function<void()> work_;
};

// Counts up and is waited for.
class Signal {
public:
    explicit Signal(const char* name, int at_first = 0) : id_(sceKernelCreateSema(name, 0, at_first, 64, nullptr)) {}
    ~Signal() { sceKernelDeleteSema(id_); }
    void raise() { sceKernelSignalSema(id_, 1); }
    void wait() { sceKernelWaitSema(id_, 1, nullptr); }
    bool try_wait() { return sceKernelPollSema(id_, 1) >= 0; }

private:
    SceUID id_;
};

} // namespace t4r
