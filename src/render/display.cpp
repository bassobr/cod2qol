#include "render/display.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/loader_hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <windows.h>
#include <algorithm>
#include <cstdio>
#include <cstring>
#include <set>
#include <string>
#include <utility>
#include <vector>

namespace {
struct VidConfig {
    int width, height, refresh, fullscreen;
    float aspectRatio;  // what the game uses for Hor+ fov and cinematics
    float pixelFactor;  // height*aspect/width - 1.0 means square pixels
};
static_assert(sizeof(VidConfig) == 24, "VidConfig layout");

struct WindowParms {
    int unk0, refresh;
    uint8_t fullscreen, pad[3];
    int x, y, width, height;
};

uintptr_t g_gfxBase = 0;
// vid_restart keeps the renderer at its address (see pinGfx)
uintptr_t g_lastBase = 0;
size_t g_lastSize = 0;
void* g_guard = nullptr;           // the old range, reserved between unload and reload
std::vector<void*> g_pins;         // every other place the renderer would fit, during the reload
void* g_testLowBlock = nullptr;    // test: a low block released by qol_test_regfxbase
qol::engine::dvar_t* g_autoAspect = nullptr;  // qol_autoAspect
qol::engine::dvar_t* g_borderless = nullptr;  // qol_borderless
qol::engine::dvar_t* g_customMode = nullptr;  // qol_customMode ("WxH" or "")

std::set<std::pair<int, int>> g_nativeModes;  // modes the adapter reported
bool g_borderlessWindow = false;              // decided per window creation

VidConfig* gfxVid() { return g_gfxBase ? reinterpret_cast<VidConfig*>(g_gfxBase + qol::addr::gfx::vidConfig) : nullptr; }
VidConfig* clientVid() { return reinterpret_cast<VidConfig*>(qol::addr::cls_vidConfig); }
qol::engine::dvar_t* gfxDvar(uintptr_t rva) {
    return g_gfxBase ? *reinterpret_cast<qol::engine::dvar_t**>(g_gfxBase + rva) : nullptr;
}
} // namespace

// ---------------------------------------------------------------- aspect fix
// The stock R_SetVidConfig maps "auto" to the closest of 4:3 / 16:10 / 16:9,
// so 21:9 and 32:9 are treated as 16:9 (stretched image, wrong fov). With
// qol_autoAspect we use the real render aspect and square pixels instead; the
// game's own Hor+ formula (CG_CalcFov) then does the right thing.
extern "C" {
void* qol_orig_SetVidConfig = nullptr;
void* qol_orig_CreateWindow = nullptr;
void qol_fixVidConfig();
void qol_preVidConfig(WindowParms* p);
}

// Runs before R_CreateWindow (which runs before R_SetVidConfig) with the window parms the renderer is about to
// use for the device and window: modes the display cannot do natively are
// run in a (borderless) window instead of failing in exclusive fullscreen.
void qol_preVidConfig(WindowParms* p) {
    if (!p) return;
    bool native = g_nativeModes.empty() || g_nativeModes.count({p->width, p->height});
    if (p->fullscreen && !native) {
        QOL_LOG("mode %dx%d is not a native display mode - using a borderless window", p->width, p->height);
        p->fullscreen = 0;
        g_borderlessWindow = true;
    } else {
        g_borderlessWindow = !p->fullscreen && g_borderless && g_borderless->current.enabled;
    }
    if (g_borderlessWindow) {
        HMONITOR mon = MonitorFromPoint(POINT{p->x, p->y}, MONITOR_DEFAULTTOPRIMARY);
        MONITORINFO mi{};
        mi.cbSize = sizeof(mi);
        if (GetMonitorInfoA(mon, &mi)) {
            int mw = mi.rcMonitor.right - mi.rcMonitor.left, mh = mi.rcMonitor.bottom - mi.rcMonitor.top;
            // centre on the monitor (top-left aligned when the mode is larger)
            p->x = mi.rcMonitor.left + (p->width < mw ? (mw - p->width) / 2 : 0);
            p->y = mi.rcMonitor.top + (p->height < mh ? (mh - p->height) / 2 : 0);
        }
    }
}

void qol_fixVidConfig() {
    VidConfig* v = gfxVid();
    if (!v || !g_autoAspect || !g_autoAspect->current.enabled || v->height <= 0) return;
    qol::engine::dvar_t* ar = gfxDvar(qol::addr::gfx::r_aspectRatio);
    if (ar && ar->current.integer != 0) return;  // user forced a fixed ratio
    float stock = v->aspectRatio;
    v->aspectRatio = float(v->width) / float(v->height);
    v->pixelFactor = 1.0f;
    QOL_LOG("vidConfig %dx%d: aspect %.4f -> %.4f (native)", v->width, v->height, stock, v->aspectRatio);
}

extern "C" __attribute__((naked)) void qol_hk_SetVidConfig() {
    // usercall: EAX = window parms (untouched), cdecl otherwise
    __asm__ volatile(
        "call *_qol_orig_SetVidConfig\n\t"
        "pushal\n\t"
        "call _qol_fixVidConfig\n\t"
        "popal\n\t"
        "ret\n\t");
}

// R_CreateWindow: usercall ESI = window parms
extern "C" __attribute__((naked)) void qol_hk_CreateWindow() {
    __asm__ volatile(
        "pushal\n\t"
        "push %esi\n\t"
        "call _qol_preVidConfig\n\t"
        "add $4, %esp\n\t"
        "popal\n\t"
        "jmp *_qol_orig_CreateWindow\n\t");
}

namespace qol::display {
namespace {
// ------------------------------------------------------------ borderless
decltype(&CreateWindowExA) oCreateWindowExA = nullptr;

HWND WINAPI hkCreateWindowExA(DWORD exStyle, LPCSTR cls, LPCSTR title, DWORD style, int x, int y, int w, int h,
                              HWND parent, HMENU menu, HINSTANCE inst, LPVOID param) {
    bool gameWindow = HIWORD(uintptr_t(cls)) && strcmp(cls, "CoD2") == 0;
    if (gameWindow && g_borderlessWindow && style == 0xC80000) {
        // The renderer enlarged w/h by the frame size (AdjustWindowRectEx);
        // undo that to get the client size, then create a frameless popup.
        RECT frame{0, 0, 0, 0};
        AdjustWindowRectEx(&frame, style, FALSE, exStyle);
        w -= frame.right - frame.left;
        h -= frame.bottom - frame.top;
        style = WS_POPUP;
        QOL_LOG("borderless window %dx%d at %d,%d", w, h, x, y);
    } else if (gameWindow) {
        QOL_LOG("game window style %08lX %dx%d at %d,%d", style, w, h, x, y);
    }
    return oCreateWindowExA(exStyle, cls, title, style, x, y, w, h, parent, menu, inst, param);
}

// ------------------------------------------------------------ mode list
// r_mode is an enum built from the adapter's display modes. We append the
// desktop resolution and qol_customMode so any resolution can be selected;
// non-native ones are run windowed (see qol_preVidConfig).
using Dvar_RegisterEnum_t = engine::dvar_t* (*)(const char*, const char**, int, uint16_t);
Dvar_RegisterEnum_t oDvar_RegisterEnum = nullptr;

bool parseMode(const char* s, int& w, int& h) {
    return s && sscanf(s, "%dx%d", &w, &h) == 2 && w >= 640 && h >= 360 && w <= 16384 && h <= 16384;
}

engine::dvar_t* hkDvar_RegisterEnum(const char* name, const char** values, int def, uint16_t flags) {
    if (!name || strcmp(name, "r_mode") != 0 || !values) return oDvar_RegisterEnum(name, values, def, flags);

    g_nativeModes.clear();
    std::vector<std::pair<int, int>> modes;
    for (const char** v = values; *v; ++v) {
        int w, h;
        if (parseMode(*v, w, h)) { modes.push_back({w, h}); g_nativeModes.insert({w, h}); }
    }
    auto add = [&](int w, int h, const char* why) {
        for (auto& m : modes) if (m.first == w && m.second == h) return;
        modes.push_back({w, h});
        QOL_LOG("r_mode: added %dx%d (%s)", w, h, why);
    };
    DEVMODEA dm{};
    dm.dmSize = sizeof(dm);
    if (EnumDisplaySettingsA(nullptr, ENUM_REGISTRY_SETTINGS, &dm) && dm.dmPelsWidth >= 640)
        add(int(dm.dmPelsWidth), int(dm.dmPelsHeight), "desktop");
    int cw, ch;
    if (g_customMode && parseMode(g_customMode->current.string, cw, ch)) add(cw, ch, "qol_customMode");
    // Keep whatever r_mode currently selects or has pending (vid_restart re-registers
    // r_mode; a previously added custom mode would otherwise vanish and the engine
    // would fall back to 640x480). Before the first registration the profile config
    // may have created r_mode as a plain string dvar holding e.g. "2560x1080".
    if (engine::dvar_t* old = engine::Dvar_FindVar("r_mode")) {
        auto keep = [&](const char* str, const char* why) {
            int w, h;
            if (parseMode(str, w, h)) add(w, h, why);
        };
        if (old->type == engine::DVAR_STRING) {
            keep(old->current.string, "r_mode from config");
        } else if (old->type == engine::DVAR_ENUM) {
            auto list = reinterpret_cast<const char**>(old->domainMax);
            for (int idx : {old->current.integer, old->latched.integer})
                if (list && idx >= 0 && idx < old->domainMin) keep(list[idx], "current r_mode");
        }
    }
    std::sort(modes.begin(), modes.end(), [](auto& a, auto& b) {
        return a.first != b.first ? a.first < b.first : a.second < b.second;
    });

    // Strings must outlive the dvar; r_mode is re-registered on vid_restart,
    // so every generation is kept (a few hundred bytes).
    static std::vector<std::vector<std::string>> s_strings;
    static std::vector<std::vector<const char*>> s_lists;
    s_strings.emplace_back();
    s_lists.emplace_back();
    char buf[32];
    for (auto& m : modes) { snprintf(buf, sizeof(buf), "%dx%d", m.first, m.second); s_strings.back().push_back(buf); }
    for (auto& str : s_strings.back()) s_lists.back().push_back(str.c_str());
    s_lists.back().push_back(nullptr);

    // keep the engine's default (index into the original list) pointing at the same mode
    int newDef = 0;
    int valueCount = 0;
    while (values[valueCount]) ++valueCount;
    int dw = 0, dh = 0;
    if (def >= 0 && def < valueCount && parseMode(values[def], dw, dh)) {
        for (size_t i = 0; i < modes.size(); ++i) if (modes[i] == std::make_pair(dw, dh)) newDef = int(i);
    }
    QOL_LOG("r_mode: %u modes (%u native)", unsigned(modes.size()), unsigned(g_nativeModes.size()));
    return oDvar_RegisterEnum(name, s_lists.back().data(), newDef, flags);
}

void cmdDisplay() {
    using namespace engine;
    if (dvar_t* mode = gfxDvar(addr::gfx::r_mode)) {
        auto list = reinterpret_cast<const char**>(mode->domainMax);
        Com_Printf("r_mode = %i (%s), %i modes:\n", mode->current.integer,
                   (list && mode->current.integer < mode->domainMin) ? list[mode->current.integer] : "?", mode->domainMin);
        QOL_LOG("r_mode index %i of %i", mode->current.integer, mode->domainMin);
        for (int i = 0; list && i < mode->domainMin; ++i) QOL_LOG("  mode[%i] %s", i, list[i]);
    }
    for (auto [name, v] : {std::pair<const char*, VidConfig*>{"gfx", gfxVid()}, {"client", clientVid()}}) {
        if (!v) continue;
        Com_Printf("%s vidConfig: %dx%d @%dHz fs=%d aspect=%.4f pixel=%.4f\n", name, v->width, v->height,
                   v->refresh, v->fullscreen, v->aspectRatio, v->pixelFactor);
        QOL_LOG("%s vidConfig: %dx%d @%dHz fs=%d aspect=%.4f pixel=%.4f", name, v->width, v->height, v->refresh,
                v->fullscreen, v->aspectRatio, v->pixelFactor);
    }
    float fovX = *reinterpret_cast<float*>(addr::cg_refdef_fovX);
    float fovY = *reinterpret_cast<float*>(addr::cg_refdef_fovY);
    dvar_t* fov = *reinterpret_cast<dvar_t**>(addr::cg_fov);
    Com_Printf("cg_fov %.1f -> fov_x %.2f fov_y %.2f\n", fov ? fov->current.value : 0.f, fovX, fovY);
    QOL_LOG("cg_fov %.1f -> fov_x %.2f fov_y %.2f (cg aspect %.4f)", fov ? fov->current.value : 0.f, fovX, fovY,
            *reinterpret_cast<float*>(addr::cg_aspect));
    int uiMenus = *reinterpret_cast<int*>(addr::uiDC + 0x12C);
    int hudMenus = *reinterpret_cast<int*>(0xF48B60 + 0x12C);
    QOL_LOG("menuDefs loaded: ui %d/64, cgame %d/64", uiMenus, hudMenus);
    int dw = GetSystemMetrics(SM_CXSCREEN), dh = GetSystemMetrics(SM_CYSCREEN);
    QOL_LOG("desktop %dx%d", dw, dh);
}

void hookGfx() {
    // The loader lock is held here; MinHook only allocates/patches memory.
    hooks::create(reinterpret_cast<void*>(g_gfxBase + addr::gfx::R_SetVidConfig),
                  reinterpret_cast<void*>(&qol_hk_SetVidConfig), &qol_orig_SetVidConfig, "R_SetVidConfig");
    hooks::create(reinterpret_cast<void*>(g_gfxBase + addr::gfx::R_CreateWindow),
                  reinterpret_cast<void*>(&qol_hk_CreateWindow), &qol_orig_CreateWindow, "R_CreateWindow");
    hooks::enableAll();
}

void unhookGfx() {
    hooks::remove(reinterpret_cast<void*>(g_gfxBase + addr::gfx::R_SetVidConfig));
    hooks::remove(reinterpret_cast<void*>(g_gfxBase + addr::gfx::R_CreateWindow));
}

void onGfxLoaded(const char* name, HMODULE mod) {
    if (!qol::loader::namesEqual(name, "gfx_d3d_x86_s.dll")) return;
    auto base = reinterpret_cast<uint8_t*>(mod);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != addr::gfx::kTimeDateStamp) {
        QOL_LOG("gfx dll timestamp %08lX unknown - display features disabled", nt->FileHeader.TimeDateStamp);
        return;
    }
    if (g_gfxBase == uintptr_t(mod)) return;  // already hooked (extra reference)
    g_gfxBase = uintptr_t(mod);
    QOL_LOG("gfx dll at %08X", unsigned(g_gfxBase));
    for (void* p : g_pins) VirtualFree(p, 0, MEM_RELEASE);
    g_pins.clear();
    if (g_lastBase) {
        if (g_gfxBase == g_lastBase) QOL_LOG("renderer reloaded at its address");
        else QOL_LOG("WARNING: renderer reloaded at another address (%08X -> %08X)", unsigned(g_lastBase),
                     unsigned(g_gfxBase));
    }
    {
        auto b = reinterpret_cast<uint8_t*>(mod);
        auto h = reinterpret_cast<IMAGE_NT_HEADERS*>(b + reinterpret_cast<IMAGE_DOS_HEADER*>(b)->e_lfanew);
        g_lastBase = g_gfxBase;
        g_lastSize = (h->OptionalHeader.SizeOfImage + 0xFFFF) & ~size_t(0xFFFF);
    }
    hookGfx();
}

// vid_restart frees and reloads the renderer, possibly at another base: the hooks
// are removed while the old image is still mapped, never afterwards.
// The game starts its render backend thread (r_smp_backend) once and keeps it across
// vid_restart: it stays inside the backend loop of the renderer DLL. The renderer is unloaded
// and loaded again, and when it comes back at the same address the thread simply runs on in
// the new, identical code. If it comes back somewhere else - as soon as a lower free region
// appeared in between - the thread runs into unmapped memory and the game crashes (also
// without the mod). So the old address range is kept free after the unload, and right
// before the reload every other free region the renderer would fit into is reserved for
// the moment of the load: the loader has no other choice than the old address.
size_t alignUp(size_t v) { return (v + 0xFFFF) & ~size_t(0xFFFF); }
void pinGfx() {
    if (!g_guard) return;
    VirtualFree(g_guard, 0, MEM_RELEASE);
    g_guard = nullptr;
    SYSTEM_INFO si;
    GetSystemInfo(&si);
    uintptr_t addr = uintptr_t(si.lpMinimumApplicationAddress), end = uintptr_t(si.lpMaximumApplicationAddress);
    uintptr_t keepBegin = g_lastBase, keepEnd = g_lastBase + g_lastSize;
    auto reserve = [](uintptr_t from, uintptr_t to) {
        from = alignUp(from);
        if (to <= from) return;
        if (void* p = VirtualAlloc(reinterpret_cast<void*>(from), to - from, MEM_RESERVE, PAGE_NOACCESS))
            g_pins.push_back(p);
    };
    MEMORY_BASIC_INFORMATION mbi;
    while (addr < end && VirtualQuery(reinterpret_cast<void*>(addr), &mbi, sizeof(mbi))) {
        uintptr_t rs = uintptr_t(mbi.BaseAddress), re = rs + mbi.RegionSize;
        if (mbi.State == MEM_FREE && re - alignUp(rs) >= g_lastSize) {
            if (rs <= keepBegin && keepEnd <= re) {  // leave exactly the old range free
                reserve(rs, keepBegin);
                reserve(keepEnd, re);
            } else {
                reserve(rs, re);
            }
        }
        addr = re;
    }
    QOL_LOG("renderer reload: old range %08X-%08X kept, %d other regions held", unsigned(keepBegin),
            unsigned(keepEnd), int(g_pins.size()));
}
const char* beforeLoad(const char* name) {
    if (loader::namesEqual(name, "gfx_d3d_x86_s.dll")) pinGfx();
    return nullptr;  // never a redirect
}

void onFree(HMODULE mod, bool before, bool stillLoaded) {
    if (!g_gfxBase || uintptr_t(mod) != g_gfxBase) return;
    if (before) {
        unhookGfx();
    } else if (stillLoaded) {
        hookGfx();  // only a reference was dropped
    } else {
        QOL_LOG("gfx dll unloaded");
        g_guard = VirtualAlloc(reinterpret_cast<void*>(g_lastBase), g_lastSize, MEM_RESERVE, PAGE_NOACCESS);
        if (!g_guard) QOL_LOG("WARNING: old renderer range %08X already taken", unsigned(g_lastBase));
        g_gfxBase = 0;
    }
}

void registerAll() {
    g_autoAspect = settings::registerBool("qol_autoAspect", true);
    g_borderless = settings::registerBool("qol_borderless", true);
    g_customMode = settings::registerString("qol_customMode", "off");
    // cg_fov is normally registered by cgame when a level loads; register it
    // now with the engine's own parameters so the menu slider works in the
    // main menu too (cgame re-registers it later and keeps the value).
    engine::Dvar_RegisterFloat("cg_fov", 80.0f, 1.0f, 160.0f, 0x1400);
    settings::watch(&g_borderless, nullptr);
    settings::watch(&g_customMode, nullptr);
    settings::watch(&g_autoAspect, [](engine::dvar_t*) {
        engine::Com_Printf("qol_autoAspect changed - takes effect after vid_restart\n");
    });
    engine::Cmd_AddCommand("qol_display", cmdDisplay);
    // test (cod2qol/test_gfxbase.flag): a low block reserved at start is released, so the next
    // vid_restart finds a lower free region - the situation that moved the renderer before
    engine::Cmd_AddCommand("qol_test_regfxbase", [] {
        if (g_testLowBlock) VirtualFree(g_testLowBlock, 0, MEM_RELEASE);
        engine::Com_Printf("qol_test_regfxbase: low block %p released\n", g_testLowBlock);
        QOL_LOG("test: low block %p released", g_testLowBlock);
        g_testLowBlock = nullptr;
    });}
} // namespace

void install() {
    hooks::create(addr::Dvar_RegisterEnum, &hkDvar_RegisterEnum, &oDvar_RegisterEnum, "Dvar_RegisterEnum");
    hooks::create(reinterpret_cast<void*>(GetProcAddress(GetModuleHandleA("user32.dll"), "CreateWindowExA")),
                  reinterpret_cast<void*>(&hkCreateWindowExA), reinterpret_cast<void**>(&oCreateWindowExA),
                  "CreateWindowExA");
    loader::addOnLoad(onGfxLoaded);
    loader::addOnUnload(onFree);
    loader::addRedirect(beforeLoad);
    char flag[MAX_PATH];
    wsprintfA(flag, "%s\\test_gfxbase.flag", log::modDir());
    if (GetFileAttributesA(flag) != INVALID_FILE_ATTRIBUTES) {
        g_testLowBlock = VirtualAlloc(nullptr, 0x2000000, MEM_RESERVE, PAGE_NOACCESS);
        QOL_LOG("test: low block %p reserved", g_testLowBlock);
    }
    game_hooks::onInitDvars(registerAll);
}
} // namespace qol::display
