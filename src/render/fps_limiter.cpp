// Com_Frame waits until 1000/com_maxfps whole milliseconds have passed, in a
// Sleep(0) busy loop: 120 fps is impossible (8 ms = 125, 9 ms = 111) and the
// spinning wastes battery on handhelds. We make the engine see com_maxfps = 0
// (it then only waits for the next millisecond tick) and pace frames ourselves
// against a QPC deadline. The engine still measures real elapsed milliseconds,
// so game time stays exact (e.g. 8,8,9 ms at 120 fps).
#include "render/fps_limiter.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <windows.h>
#include <mmsystem.h>
#include <algorithm>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <vector>

#ifndef CREATE_WAITABLE_TIMER_HIGH_RESOLUTION
#define CREATE_WAITABLE_TIMER_HIGH_RESOLUTION 0x00000002
#endif

namespace qol::fps {
namespace {
using namespace engine;

dvar_t* g_maxfps = nullptr;      // qol_maxfps: -1 auto (refresh rate), 0 unlimited, N
dvar_t* g_enabled = nullptr;     // qol_fpsLimiter: 0 = stock engine limiter (com_maxfps)
dvar_t g_zeroMaxfps{};           // what Com_Frame now reads instead of com_maxfps
dvar_t* g_zeroMaxfpsPtr = &g_zeroMaxfps;

LARGE_INTEGER g_freq;
int64_t g_deadline = 0;          // QPC ticks of the next frame start
int64_t g_lastFrame = 0;
HANDLE g_timer = nullptr;
bool g_highResTimer = false;
int64_t g_spinTicks = 0;         // final busy-wait window

// frame time statistics (ms), ring buffer + process CPU time since reset
constexpr int kStats = 4096;
float g_frameMs[kStats];
int g_statCount = 0, g_statPos = 0;
int64_t g_statWall0 = 0;
uint64_t g_statCpu0 = 0;

uint64_t processCpu100ns() {
    FILETIME c, e, k, u;
    GetProcessTimes(GetCurrentProcess(), &c, &e, &k, &u);
    return (uint64_t(k.dwHighDateTime) << 32 | k.dwLowDateTime) + (uint64_t(u.dwHighDateTime) << 32 | u.dwLowDateTime);
}

bool limiterOn() { return !g_enabled || g_enabled->current.enabled; }

void applyPatch(bool ours) {
    uintptr_t ptr = ours ? reinterpret_cast<uintptr_t>(&g_zeroMaxfpsPtr) : addr::com_maxfps;
    bool ok = hooks::patch(addr::Com_Frame_maxfpsRef + 1, &ptr, 4);
    QOL_LOG("fps limiter: %s (Com_Frame patch %s)", ours ? "cod2qol" : "stock engine (com_maxfps)", ok ? "ok" : "FAILED");
}

int64_t now() {
    LARGE_INTEGER t;
    QueryPerformanceCounter(&t);
    return t.QuadPart;
}

// Under gamescope (Steam Deck / SteamOS) Wine reports 60 Hz no matter what the
// panel runs at; Steam exports the real range, e.g. "45,90" (OLED) or "40,60" (LCD).
int gamescopeRefresh() {
    static int cached = -1;
    if (cached >= 0) return cached;
    cached = 0;
    char buf[64];
    DWORD n = GetEnvironmentVariableA("STEAM_DISPLAY_REFRESH_LIMITS", buf, sizeof(buf));
    if (n && n < sizeof(buf)) {
        const char* comma = strchr(buf, ',');
        int hi = atoi(comma ? comma + 1 : buf);
        if (hi >= 30 && hi <= 500) cached = hi;
    }
    if (cached) QOL_LOG("fps limiter: gamescope panel refresh %d Hz (STEAM_DISPLAY_REFRESH_LIMITS=%s)", cached, buf);
    return cached;
}

int refreshRate() {
    if (int g = gamescopeRefresh()) return g;
    auto vid = reinterpret_cast<const int*>(addr::cls_vidConfig);  // width, height, refresh, ...
    if (vid[2] > 1) return vid[2];
    DEVMODEA dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_CURRENT_SETTINGS, &dm) && dm.dmDisplayFrequency > 1)
        return int(dm.dmDisplayFrequency);
    return 60;
}

int targetFps() {
    int v = g_maxfps ? g_maxfps->current.integer : -1;
    return v < 0 ? refreshRate() : v;
}

void waitUntil(int64_t deadline) {
    for (;;) {
        int64_t remaining = deadline - now();
        if (remaining <= 0) return;
        if (remaining > g_spinTicks) {
            int64_t sleepTicks = remaining - g_spinTicks;
            if (g_timer) {
                LARGE_INTEGER due;
                due.QuadPart = -(sleepTicks * 10000000LL / g_freq.QuadPart);  // relative, 100 ns units
                if (due.QuadPart < 0 && SetWaitableTimer(g_timer, &due, 0, nullptr, nullptr, FALSE)) {
                    WaitForSingleObject(g_timer, INFINITE);
                    continue;
                }
            }
            Sleep(DWORD(sleepTicks * 1000 / g_freq.QuadPart));
            continue;
        }
        YieldProcessor();
    }
}

void frame() {
    int fps = limiterOn() ? targetFps() : 0;
    int64_t t = now();
    if (fps > 0) {
        int64_t period = g_freq.QuadPart / fps;
        if (g_deadline == 0 || t - g_deadline > period * 2) g_deadline = t;  // first frame / long stall: resync
        else g_deadline += period;
        waitUntil(g_deadline);
        t = now();
    } else {
        g_deadline = 0;
    }
    if (g_lastFrame) {
        g_frameMs[g_statPos] = float(double(t - g_lastFrame) * 1000.0 / double(g_freq.QuadPart));
        g_statPos = (g_statPos + 1) % kStats;
        g_statCount = std::min(g_statCount + 1, kStats);
    }
    g_lastFrame = t;
}

void cmdStats() {
    if (!strcmp(Cmd_Argv(1), "reset")) {
        g_statCount = g_statPos = 0;
        g_statWall0 = now();
        g_statCpu0 = processCpu100ns();
        Com_Printf("qol_fpsstats: reset\n");
        return;
    }
    if (g_statCount < 10) { Com_Printf("qol_fpsstats: not enough frames\n"); return; }
    std::vector<float> v(g_frameMs, g_frameMs + g_statCount);
    double sum = 0;
    for (float f : v) sum += f;
    double avg = sum / v.size(), var = 0;
    for (float f : v) var += (f - avg) * (f - avg);
    std::sort(v.begin(), v.end());
    float p99 = v[size_t(v.size() * 0.99)], p01 = v[size_t(v.size() * 0.01)];
    double wall = double(now() - g_statWall0) / double(g_freq.QuadPart);
    double cpu = g_statWall0 ? double(processCpu100ns() - g_statCpu0) / 1e7 / wall * 100.0 : -1;
    char line[320];
    snprintf(line, sizeof(line),
             "fps %s target %d: avg %.2f fps (%.3f ms), 1%% low %.1f fps (p99 %.3f ms), p1 %.3f ms, stddev %.3f ms, "
             "cpu %.0f%%, n=%d",
             limiterOn() ? "qol" : "stock", limiterOn() ? targetFps() : 0, 1000.0 / avg, avg, 1000.0 / p99, p99, p01,
             std::sqrt(var / v.size()), cpu, int(v.size()));
    Com_Printf("%s\n", line);
    QOL_LOG("%s", line);
}

void registerAll() {
    g_maxfps = settings::registerInt("qol_maxfps", -1, -1, 1000);
    settings::watch(&g_maxfps, [](dvar_t* d) {
        QOL_LOG("qol_maxfps = %d (target %d fps)", d->current.integer, targetFps());
        g_deadline = 0;
    });
    g_enabled = settings::registerBool("qol_fpsLimiter", true);
    settings::watch(&g_enabled, [](dvar_t* d) { applyPatch(d->current.enabled); g_deadline = 0; });
    if (!g_enabled->current.enabled) applyPatch(false);
    Cmd_AddCommand("qol_fpsstats", cmdStats);
}
} // namespace

void install() {
    QueryPerformanceFrequency(&g_freq);
    timeBeginPeriod(1);
    g_timer = CreateWaitableTimerExW(nullptr, nullptr, CREATE_WAITABLE_TIMER_HIGH_RESOLUTION, TIMER_ALL_ACCESS);
    g_highResTimer = g_timer != nullptr;
    if (!g_timer) g_timer = CreateWaitableTimerExW(nullptr, nullptr, 0, TIMER_ALL_ACCESS);
    // high-resolution timers wake within ~0.5 ms; otherwise allow ~1.5 ms of spinning
    g_spinTicks = g_freq.QuadPart * (g_highResTimer ? 600 : 1500) / 1000000;

    g_zeroMaxfps.name = "com_maxfps";
    g_zeroMaxfps.type = DVAR_INT;
    QOL_LOG("fps limiter: %s timer, spin %.2f ms", g_highResTimer ? "high-resolution" : "standard",
            double(g_spinTicks) * 1000.0 / double(g_freq.QuadPart));
    applyPatch(true);

    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(frame);  // registered last: runs right before the engine frame
}
} // namespace qol::fps
