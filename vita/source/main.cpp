// Starts the game: the processor at its full speed, a thread for the game with a stack as deep as it needs, and a log.

#include <psp2/appmgr.h>
#include <psp2/io/stat.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/message_dialog.h>
#include <psp2/power.h>
#include <vitaGL.h>

#include <cstdio>

#include "console.h"
#include "log.h"

// The program's memory: the C library's heap, and one for Sony's shader compiler.
extern "C" {
int _newlib_heap_size_user = 176 * 1024 * 1024;
unsigned int sceLibcHeapSize = 24 * 1024 * 1024;
}

int main() {
    using namespace t4r;
    scePowerSetArmClockFrequency(444);
    scePowerSetBusClockFrequency(222);
    scePowerSetGpuClockFrequency(222);
    scePowerSetGpuXbarClockFrequency(166);
    sceIoMkdir("ux0:data/honmaru", 0777);
    log_open("ux0:data/honmaru/honmaru.log");
    say("honmaru for the PS Vita, " HONMARU_VERSION);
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
    sceKernelExitProcess(0);
    return 0;
}

#ifdef HONMARU_PAD
extern "C" __attribute__((used)) const char honmaru_pad[8192] = {1}; // vita/CMakeLists.txt
#endif
