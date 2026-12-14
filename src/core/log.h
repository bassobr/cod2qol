#pragma once
// Simple thread-safe file logger: <game dir>/cod2qol/cod2qol.log
namespace qol::log {
void init();                      // creates folder + truncates log
void write(const char* fmt, ...)  // printf-style, appends newline
    __attribute__((format(printf, 1, 2)));
const char* modDir();             // absolute "<game dir>\cod2qol" (no trailing slash)
}
#define QOL_LOG(...) ::qol::log::write(__VA_ARGS__)
