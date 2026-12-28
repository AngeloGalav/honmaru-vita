#include "log.h"

#include <psp2/io/fcntl.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <algorithm>
#include <atomic>
#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <reent.h>

namespace t4r {

namespace {
constexpr unsigned kRoom = 64 << 10; // a power of two
SceUID g_file = -1, g_come = -1;
std::mutex g_lock; // of those who say something; the writer takes none, or one of them could wait for it
char g_ring[kRoom];
std::atomic<unsigned> g_said{0}, g_written{0}, g_slowest{0}, g_lost{0}; // the first two only grow

int write_lines(SceSize, void*) {
    for (;;) {
        sceKernelWaitSema(g_come, 1, nullptr);
        for (unsigned at = g_written, to = g_said; at != to; at = g_written, to = g_said) {
            const unsigned n = std::min({to - at, kRoom - at % kRoom, 4096u}); // to the ring's end at most
            const unsigned t0 = sceKernelGetProcessTimeLow();
            sceIoWrite(g_file, g_ring + at % kRoom, n);
            const unsigned took = sceKernelGetProcessTimeLow() - t0;
            if (took > g_slowest)
                g_slowest = took;
            g_written = at + n;
        }
    }
}
} // namespace

bool log_open(const char* path) {
    g_file = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    if (g_file < 0)
        return false;
    g_come = sceKernelCreateSema("honmaru log", 0, 0, 1 << 20, nullptr);
    const SceUID by = sceKernelCreateThread("honmaru log", write_lines, 191, 16 << 10, 0, 1 << 17, nullptr); // after everything on core 1
    if (g_come >= 0 && (by < 0 || sceKernelStartThread(by, 0, nullptr) < 0))
        sceKernelDeleteSema(g_come), g_come = -1;
    return true;
}

unsigned log_slowest() { return g_slowest.exchange(0); }

unsigned log_lost() { return g_lost; }

void log_flush() {
    for (int k = 0; k < 100 && g_come >= 0 && g_written != g_said; k++)
        sceKernelDelayThread(10000);
}

void say(const char* format, ...) {
    char line[1024];
    const unsigned ms = sceKernelGetProcessTimeLow() / 1000;
    int n = std::snprintf(line, sizeof line, "%6u.%03u ", ms / 1000, ms % 1000);
    va_list a;
    va_start(a, format);
    n += std::vsnprintf(line + n, sizeof line - size_t(n) - 1, format, a);
    va_end(a);
    if (n > int(sizeof line) - 2)
        n = int(sizeof line) - 2;
    line[n++] = '\n';
    line[n] = 0;
    std::lock_guard lock(g_lock);
    if (g_file < 0)
        return;
    if (g_come < 0) { // no thread for it
        sceIoWrite(g_file, line, SceSize(n));
        return;
    }
    const unsigned at = g_said;
    if (at + unsigned(n) - g_written > kRoom) { // the card is far behind: better a line less than a wait
        g_lost++;
        return;
    }
    for (int k = 0; k < n; k++)
        g_ring[(at + unsigned(k)) % kRoom] = line[k];
    g_said = at + unsigned(n);
    sceKernelSignalSema(g_come, 1);
}

} // namespace t4r

// What the game prints (stdout, stderr) goes to the log as well.
extern "C" _ssize_t __real__write_r(_reent* r, int fd, const void* from, size_t n);
extern "C" _ssize_t __wrap__write_r(_reent* r, int fd, const void* from, size_t n) {
    if (fd != 1 && fd != 2)
        return __real__write_r(r, fd, from, n);
    int len = int(n > 900 ? 900 : n);
    const char* text = static_cast<const char*>(from);
    while (len > 0 && text[len - 1] == '\n')
        len--;
    if (len > 0)
        t4r::say("%.*s", len, text);
    return _ssize_t(n);
}
