#include "core/game_hooks.h"
#include "core/addresses_steam13.h"
#include "core/hooks.h"
#include "core/log.h"
#include <windows.h>

namespace qol::game_hooks {
namespace {
constexpr int kMax = 16;
Callback g_init[kMax], g_frame[kMax];
int g_initCount = 0, g_frameCount = 0;

using VoidFn = void (*)();
VoidFn oCom_InitDvars = nullptr;
VoidFn oCom_Frame = nullptr;

void hkCom_InitDvars() {
    oCom_InitDvars();
    QOL_LOG("Com_InitDvars done - registering cod2qol dvars/commands");
    for (int i = 0; i < g_initCount; ++i) g_init[i]();
}

// Free stack below the current frame (main thread reserve is only 64 KB).
int stackFree() {
    MEMORY_BASIC_INFORMATION mbi;
    char probe = 0;
    VirtualQuery(&probe, &mbi, sizeof(mbi));
    return int(reinterpret_cast<uintptr_t>(&probe) - reinterpret_cast<uintptr_t>(mbi.AllocationBase));
}

void hkCom_Frame() {
    static int s_minFree = 1 << 30, s_frames = 0;
    int f = stackFree();
    if (f < s_minFree) { s_minFree = f; QOL_LOG("stack headroom at Com_Frame: %d bytes", f); }
    (void)s_frames;
    for (int i = 0; i < g_frameCount; ++i) g_frame[i]();
    oCom_Frame();
}
} // namespace

void onInitDvars(Callback cb) { if (g_initCount < kMax) g_init[g_initCount++] = cb; }
void onFrame(Callback cb) { if (g_frameCount < kMax) g_frame[g_frameCount++] = cb; }

bool install() {
    bool ok = hooks::create(addr::Com_InitDvars, &hkCom_InitDvars, &oCom_InitDvars, "Com_InitDvars");
    ok &= hooks::create(addr::Com_Frame, &hkCom_Frame, &oCom_Frame, "Com_Frame");
    return ok;
}
} // namespace qol::game_hooks
