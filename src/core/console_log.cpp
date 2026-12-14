#include "core/console_log.h"
#include "core/addresses_steam13.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <cstdarg>
#include <cstdio>
#include <cstring>

namespace qol::console_log {
namespace {
using Com_Printf_t = void (*)(const char* fmt, ...);
Com_Printf_t oCom_Printf = nullptr;
bool g_forced = false;
Listener g_listeners[8];
int g_listenerCount = 0;
thread_local int g_depth = 0;

// Buffers are per thread and off the stack: the main thread has only 64 KB
// of stack (packed exe header) and Com_Printf is called deep inside it.
thread_local char t_buf[4096];
thread_local char t_clean[4096];

void hkCom_Printf(const char* fmt, ...) {
    char* buf = t_buf;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(t_buf), fmt, ap);
    va_end(ap);
    oCom_Printf("%s", buf);

    bool mirror = g_forced || (settings::debug && settings::debug->current.enabled);
    if (g_depth || (!mirror && !g_listenerCount)) return;
    ++g_depth;
    // strip colour codes (^0-^9) and trailing newline
    char* clean = t_clean;
    size_t n = 0;
    for (const char* s = buf; *s && n + 1 < sizeof(t_clean); ++s) {
        if (s[0] == '^' && s[1] >= '0' && s[1] <= '9') { ++s; continue; }
        clean[n++] = *s;
    }
    while (n && (clean[n - 1] == '\n' || clean[n - 1] == '\r')) --n;
    clean[n] = 0;
    if (n && mirror) QOL_LOG("con: %s", clean);
    for (int i = 0; n && i < g_listenerCount; ++i) g_listeners[i](clean);
    --g_depth;
}
} // namespace

void setForced(bool on) { g_forced = on; }
void addListener(Listener fn) { if (g_listenerCount < 8) g_listeners[g_listenerCount++] = fn; }

bool install() {
    return hooks::create(addr::Com_Printf, &hkCom_Printf, &oCom_Printf, "Com_Printf");
}
} // namespace qol::console_log
