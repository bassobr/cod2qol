#include "core/log.h"
#include <windows.h>
#include <cstdarg>
#include <cstdio>

namespace qol::log {
namespace {
CRITICAL_SECTION g_lock;
FILE* g_file = nullptr;
char g_modDir[MAX_PATH] = {};
}

const char* modDir() { return g_modDir; }

void init() {
    InitializeCriticalSection(&g_lock);
    char exe[MAX_PATH];
    GetModuleFileNameA(nullptr, exe, MAX_PATH);
    if (char* slash = strrchr(exe, '\\')) *slash = '\0';
    snprintf(g_modDir, sizeof(g_modDir), "%s\\cod2qol", exe);
    CreateDirectoryA(g_modDir, nullptr);

    char path[MAX_PATH];
    snprintf(path, sizeof(path), "%s\\cod2qol.log", g_modDir);
    g_file = fopen(path, "w");
}

// The game's main thread has only a 64 KB stack (packed exe header) - keep
// the formatting buffer off the stack; the lock protects it.
char g_buf[2048];

void write(const char* fmt, ...) {
    if (!g_file) return;
    SYSTEMTIME t;
    GetLocalTime(&t);
    EnterCriticalSection(&g_lock);
    char* buf = g_buf;
    va_list ap;
    va_start(ap, fmt);
    vsnprintf(buf, sizeof(g_buf), fmt, ap);
    va_end(ap);
    fprintf(g_file, "[%02d:%02d:%02d.%03d] %s\n", t.wHour, t.wMinute, t.wSecond, t.wMilliseconds, buf);
    fflush(g_file);
    LeaveCriticalSection(&g_lock);
}
} // namespace qol::log
