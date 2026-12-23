#pragma once

namespace t4r {
// A line for ux0:data/honmaru/honmaru.log, there at once: after a crash it is what there is to go by.
void say(const char* format, ...) __attribute__((format(printf, 1, 2)));
bool log_open(const char* path);
} // namespace t4r
