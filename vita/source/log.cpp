#include "log.h"

#include <psp2/io/fcntl.h>
#include <psp2/kernel/clib.h>
#include <psp2/kernel/processmgr.h>

#include <cstdarg>
#include <cstdio>
#include <mutex>
#include <reent.h>

namespace t4r {

namespace {
SceUID g_file = -1;
std::mutex g_lock;
} // namespace

bool log_open(const char* path) {
    g_file = sceIoOpen(path, SCE_O_WRONLY | SCE_O_CREAT | SCE_O_TRUNC, 0666);
    return g_file >= 0;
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
    sceClibPrintf("%s", line);
    if (g_file >= 0)
        sceIoWrite(g_file, line, SceSize(n));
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
