#pragma once

namespace t4r {
// A line for ux0:data/honmaru/honmaru.log. A thread of its own writes it, after everything else: the card can take a quarter of a second for one, and no
// thread of the game is to wait for that. When the program gives up, what there is is written first (log_flush).
void say(const char* format, ...) __attribute__((format(printf, 1, 2)));
bool log_open(const char* path);
void log_flush(); // waits until all lines so far are on the card, a second at most
unsigned log_slowest(); // of the writes since the last time asked, in us
unsigned log_lost(); // lines there was no room for
} // namespace t4r
