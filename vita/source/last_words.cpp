// When the program gives up (abort: an exception nobody caught, no memory left), the log says why and where, for addr2line
// (vita/where.sh). The console itself would only close it.

#include <malloc.h>
#include <psp2/kernel/processmgr.h>
#include <psp2/kernel/threadmgr.h>

#include <cxxabi.h>
#include <exception>
#include <typeinfo>

#include "log.h"

extern "C" {
extern char __executable_start, __etext; // the program's code
[[noreturn]] void __wrap_abort() {
    static bool already = false;
    if (!already) {
        already = true;
        const std::type_info* t = abi::__cxa_current_exception_type();
        if (t)
            try {
                throw;
            } catch (const std::exception& e) {
                t4r::say("%s", e.what());
            } catch (...) {
            }
        const struct mallinfo m = mallinfo();
        t4r::say("gave up: %s; %u KB of the heap in use, %u KB free in it", t ? t->name() : "no exception", unsigned(m.uordblks) / 1024, unsigned(m.fordblks) / 1024);
        // What looks like a return address on the stack: more than were called, but the real ones among them, in order.
        SceKernelThreadInfo info = {};
        info.size = sizeof info;
        unsigned here = 0;
        const unsigned* at = &here;
        if (sceKernelGetThreadInfo(sceKernelGetThreadId(), &info) >= 0) {
            const unsigned* const end = reinterpret_cast<const unsigned*>(static_cast<char*>(info.stack) + info.stackSize);
            const unsigned low = reinterpret_cast<unsigned>(&__executable_start), high = reinterpret_cast<unsigned>(&__etext);
            t4r::say("thread %s, the code begins at %08X", info.name, low);
            for (int n = 0; at < end && n < 48; at++)
                if ((*at & 1) && *at > low && *at < high)
                    t4r::say("  %08X", *at - 1 - low), n++;
        }
    }
    t4r::log_flush();
    sceKernelExitProcess(1);
    for (;;) {
    }
}
}
