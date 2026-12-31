// Starts the game: the processor at its full speed, a thread for the game with a stack as deep as it needs, and a log.

#include <psp2/appmgr.h>
#include <psp2/io/fcntl.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <vitaGL.h>

#include <atomic>
#include <cstdio>
#include <cstring>

#include "console.h"
#include "log.h"

// The program's memory: the C library's heap, and one for Sony's shader compiler.
extern "C" {
int _newlib_heap_size_user = 240 * 1024 * 1024; // 176 were full after two fights and a film. Outside it: 24 for the graphics, 24 for the compiler, the console's players
unsigned int sceLibcHeapSize = 24 * 1024 * 1024;
}

// How quick the console is with things known: to hold the frame's times against.
static void measure() {
    using namespace t4r;
    static u32 far[1 << 20]; // 4 MB
    const auto now = [] { return u32(sceKernelGetProcessTimeLow()); };
    const u32 t0 = now();
    u32 n = 1000000;
    __asm__ volatile("1: subs %0, %0, #1\n bne 1b\n" : "+r"(n) : : "cc");
    const u32 t1 = now();
    std::memset(far, 1, sizeof far);
    const u32 t2 = now();
    u32 at = 0;
    for (u32 k = 0; k < 100000; k++) // each place by the one before, 100,000 of them all over
        at = (at * 1664525 + 1013904223 + *static_cast<volatile u32*>(&far[at & 0xFFFFF]));
    const u32 t3 = now();
    for (u32 k = 0; k < 100000; k++) // the same in 16 KB
        at = (at * 1664525 + 1013904223 + *static_cast<volatile u32*>(&far[at & 0xFFF]));
    const u32 t4 = now();
    for (u32 k = 0; k < 100000; k++) // in 256 KB: the second cache
        at = (at * 1664525 + 1013904223 + *static_cast<volatile u32*>(&far[at & 0xFFFF]));
    const u32 t5 = now();
    static std::atomic<int> one;
    for (u32 k = 0; k < 100000; k++) // what every copy of a shared_ptr does
        one.fetch_add(1);
    const u32 t6 = now();
    say("measure: 100,000 reads in the second cache %u us; 100,000 counts shared by threads %u us", t5 - t4, t6 - t5);
    say("measure: a million turns %u us; 4 MB written %u us; 100,000 reads far %u us, near %u us (%u)", t1 - t0, t2 - t1, t3 - t2, t4 - t3, unsigned(at & 1));
}

int main() {
    using namespace t4r;
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceIoMkdir("ux0:data/honmaru", 0777);
    sceIoRemove("ux0:data/honmaru/honmaru.old.log"), sceIoRename("ux0:data/honmaru/honmaru.log", "ux0:data/honmaru/honmaru.old.log"); // the start before this one's
    log_open("ux0:data/honmaru/honmaru.log");
    say("honmaru for the PS Vita, " HONMARU_VERSION);
    say("clocks: the processor %d, its bus %d, the chip %d, its bus %d", scePowerGetArmClockFrequency(), scePowerGetBusClockFrequency(), scePowerGetGpuClockFrequency(), scePowerGetGpuXbarClockFrequency());
    measure();
    Thread game;
    game.start("honmaru game", 100, 0, 4 << 20, [] {
        Console on;
        std::string err;
        if (on.open(err))
            on.run();
        say("stopped: %s", err.c_str());
        sceKernelDelayThread(500000);
    });
    game.join();
    say("closed");
    log_flush();
    sceKernelExitProcess(0);
    return 0;
}

#ifdef HONMARU_PAD
extern "C" __attribute__((used)) const char honmaru_pad[8192] = {1}; // vita/CMakeLists.txt
#endif
