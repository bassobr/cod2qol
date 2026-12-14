// "Override graphics quality" (qol_gfxOverride) with three presets (qol_gfxPreset):
//   0 Original - every option of the game's own graphics menu at its maximum, plus the
//                engine defaults the menus do not expose (glow, distortion)
//   1 High     - beyond the original menus: 16x anisotropy, supersampled alpha (foliage,
//                fences), 16 dynamic lights, full model detail over a longer distance
//   2 Maximum  - High plus 8x MSAA (renderer limit raised from 4), 32 dynamic lights,
//                full model detail at any distance
// With the override off the game's own graphics settings apply unchanged. The player's
// own values are what the game writes to its config at all times (Dvar_WriteVariables
// hook), so the menus keep them and uninstalling the mod leaves them intact.
#include "render/graphics.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/loader_hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

// Dvar_ValueToString (0x42FE80): usercall ECX = dvar; cdecl (DvarValue) -> const char*
extern "C" __attribute__((naked)) const char* qol_dvarValueString(qol::engine::dvar_t* /*d*/,
                                                                  qol::engine::DvarValue /*v*/) {
    __asm__ volatile(
        "mov 0x4(%esp), %ecx\n\t"
        "push 0x8(%esp)\n\t"
        "mov $0x42FE80, %eax\n\t"
        "call *%eax\n\t"
        "add $4, %esp\n\t"
        "ret\n\t");
}

namespace qol::graphics {
namespace {
using namespace engine;

dvar_t* g_override = nullptr;  // qol_gfxOverride
dvar_t* g_preset = nullptr;    // qol_gfxPreset
dvar_t* g_uiLock = nullptr;    // menu lock state for the patched options_graphics.menu
dvar_t* g_uiTex = nullptr;
dvar_t* g_uiDl = nullptr;

struct Setting {
    const char* name;
    const char* value[3];  // original, high, maximum
};
const Setting kSettings[] = {
    {"r_picmip_manual", {"1", "1", "1"}},
    {"r_picmip", {"0", "0", "0"}},
    {"r_picmip_bump", {"0", "0", "0"}},
    {"r_picmip_spec", {"0", "0", "0"}},
    {"r_textureMode", {"anisotropic", "anisotropic", "anisotropic"}},
    {"r_anisotropy", {"8", "16", "16"}},
    {"r_aaSamples", {"4", "4", "8"}},
    {"r_aaAlpha", {"dither (fast)", "supersample (nice)", "supersample (nice)"}},
    {"r_dlightLimit", {"8", "16", "32"}},
    {"r_lodScale", {"1", "1", "1"}},
    {"r_lodBias", {"0", "0", "0"}},
    {"r_highLodDist", {"-1", "3000", "100000"}},
    {"r_zFeather", {"1", "1", "1"}},
    {"r_depthPrepassModels", {"1", "1", "1"}},
    {"r_glow", {"1", "1", "1"}},
    {"r_distortion", {"1", "1", "1"}},
    {"ai_corpseCount", {"64", "64", "64"}},
};
constexpr int kCount = sizeof(kSettings) / sizeof(kSettings[0]);

std::string g_user[kCount];   // the player's own values (from the config / original menus)
bool g_haveUser = false;
bool g_applied = false;       // preset values are in the dvars
int g_appliedPreset = -1;

bool active() { return g_override && g_override->current.enabled; }
int presetIndex() {
    int p = g_preset ? g_preset->current.integer : 0;
    return (p < 0 || p > 2) ? 0 : p;
}
const char* getString(const char* name) {
    using Fn = const char* (*)(const char*);
    const char* v = reinterpret_cast<Fn>(addr::Dvar_GetString)(name);
    return v ? v : "";
}

// ------------------------------------------------------- config protection
// Dvar_WriteVariables writes "seta name value" from each archived dvar's latched value.
DvarValue toValue(dvar_t* d, const std::string& s, bool& ok) {
    DvarValue v{};
    ok = true;
    switch (d->type) {
    case 0: v.enabled = atoi(s.c_str()) != 0; break;
    case 1: v.value = float(atof(s.c_str())); break;
    case 5: v.integer = atoi(s.c_str()); break;
    case 6: {  // enum: index into the value strings
        auto names = reinterpret_cast<const char* const*>(d->domainMax);
        ok = false;
        for (int i = 0; names && i < d->domainMin; ++i)
            if (names[i] && _stricmp(names[i], s.c_str()) == 0) { v.integer = i; ok = true; break; }
        break;
    }
    case 7: v.string = s.c_str(); break;
    default: ok = false; break;
    }
    return v;
}

constexpr const char* kDefault = "\x01";  // dvar did not exist: its default applies
void captureUser() {
    for (int i = 0; i < kCount; ++i)
        g_user[i] = Dvar_FindVar(kSettings[i].name) ? getString(kSettings[i].name) : kDefault;
    g_haveUser = true;
    QOL_LOG("graphics: player's own values captured (r_aaSamples %s, r_glow %s)", g_user[6].c_str(),
            g_user[14].c_str());
}

// raw: write current + latched directly (renderer being loaded: takes effect without a
// second vid_restart; also the only way past the cheat protection of r_highLodDist).
// otherwise: like the game's own menus (latched, effective with the next vid_restart).
void setValue(int i, const char* value, bool raw) {
    dvar_t* d = Dvar_FindVar(kSettings[i].name);
    bool registered = d && d->type != 7;
    bool cheat = d && (d->flags & 0x80);
    if (registered && (raw || cheat)) {
        bool ok;
        DvarValue v = toValue(d, value, ok);
        if (ok) { d->current = v; d->latched = v; return; }
    }
    if (cheat) return;  // not registered yet: the frame check sets it once the renderer has
    Dvar_SetCommand(kSettings[i].name, value);
}

void applyPreset(bool raw) {
    if (!g_haveUser) captureUser();
    int p = presetIndex();
    for (int i = 0; i < kCount; ++i) setValue(i, kSettings[i].value[p], raw);
    g_applied = true;
    g_appliedPreset = p;
    QOL_LOG("graphics: preset %d applied%s", p, raw ? " (renderer start)" : "");
}

void restoreUser(bool raw) {
    if (!g_haveUser) return;
    for (int i = 0; i < kCount; ++i) {
        if (g_user[i] == kDefault) {  // was not set before: back to the default
            if (dvar_t* d = Dvar_FindVar(kSettings[i].name)) {
                if (d->type != 7) { d->current = d->reset; d->latched = d->reset; }
            }
        } else {
            setValue(i, g_user[i].c_str(), raw);
        }
    }
    g_applied = false;
    QOL_LOG("graphics: player's own values restored");
}

// latched value as text (the engine's own formatter, as used for the config)
bool sameValue(dvar_t* d, DvarValue a, DvarValue b) {
    switch (d->type) {
    case 0: return a.enabled == b.enabled;
    case 1: { float x = a.value - b.value; return x < 0.001f && x > -0.001f; }
    case 5: case 6: return a.integer == b.integer;
    case 7: return a.string && b.string && strcmp(a.string, b.string) == 0;
    default: return true;
    }
}

// The original menus (or the console) changed a managed setting while the override is
// on: remember it as the player's value and keep the preset in effect.
void trackUserChanges() {
    if (!g_applied || !active()) return;
    int p = g_appliedPreset;
    for (int i = 0; i < kCount; ++i) {
        dvar_t* d = Dvar_FindVar(kSettings[i].name);
        bool ok;
        DvarValue want = d ? toValue(d, kSettings[i].value[p], ok) : DvarValue{};
        if (!d || !ok || sameValue(d, d->latched, want)) continue;
        if (d->flags & 0x80) {  // cheat-protected (LOD): only settable directly, menus cannot change it
            d->current = want;
            d->latched = want;
            continue;
        }
        const char* now = qol_dvarValueString(d, d->latched);
        QOL_LOG("graphics: %s changed to '%s' - kept as own value, preset stays", kSettings[i].name, now ? now : "?");
        if (now) g_user[i] = now;
        setValue(i, kSettings[i].value[p], false);
    }
}

void (*oWriteVariables)(int) = nullptr;
void hkWriteVariables(int file) {
    DvarValue saved[kCount];
    dvar_t* dv[kCount] = {};
    if (g_applied && g_haveUser) {
        for (int i = 0; i < kCount; ++i) {
            dvar_t* d = Dvar_FindVar(kSettings[i].name);
            bool ok;
            if (!d || g_user[i] == kDefault) continue;  // not in the config before: nothing to keep
            DvarValue u = toValue(d, g_user[i], ok);
            if (!ok) continue;
            dv[i] = d;
            saved[i] = d->latched;
            d->latched = u;
        }
    }
    oWriteVariables(file);
    for (int i = 0; i < kCount; ++i)
        if (dv[i]) dv[i]->latched = saved[i];
}

// ------------------------------------------------------- renderer
// Before R_Init registers the renderer dvars (gfx dll just loaded, config already run):
// put the preset values in place so no extra vid_restart is needed, and raise the
// r_aaSamples limit from 4 to 8 for the Maximum preset.
void onGfxLoaded(const char* name, HMODULE mod) {
    if (!loader::namesEqual(name, "gfx_d3d_x86_s.dll")) return;
    auto base = reinterpret_cast<uint8_t*>(mod);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    if (nt->FileHeader.TimeDateStamp != addr::gfx::kTimeDateStamp) return;
    uintptr_t at = uintptr_t(mod) + addr::gfx::aaSamplesMaxPush;
    if (*reinterpret_cast<uint8_t*>(at) == 0x6A && *reinterpret_cast<uint8_t*>(at + 1) == 4) {
        uint8_t patch[2] = {0x6A, 8};  // push 8
        hooks::patch(at, patch, sizeof(patch));
        QOL_LOG("graphics: r_aaSamples limit raised to 8");
    }
    if (active()) applyPreset(true);
    else if (g_applied) restoreUser(true);
}

void onSettingChanged(dvar_t*) {
    if (active()) applyPreset(false);
    else if (g_applied) restoreUser(false);
    // takes effect with the next vid_restart (menu "Apply")
}

void cmdStatus() {
    Com_Printf("qol_gfx: override %d preset %d applied %d\n", active(), presetIndex(), g_applied);
    for (int i = 0; i < kCount; ++i)
        Com_Printf("  %-22s now '%s'  own '%s'\n", kSettings[i].name, getString(kSettings[i].name),
                   g_haveUser ? g_user[i].c_str() : "?");
}

void registerAll() {
    g_override = settings::registerBool("qol_gfxOverride", false);
    g_preset = settings::registerInt("qol_gfxPreset", 0, 0, 2);
    settings::watch(&g_override, onSettingChanged);
    settings::watch(&g_preset, onSettingChanged);
    Cmd_AddCommand("qol_gfx", cmdStatus);
    g_uiLock = Dvar_RegisterString("ui_qol_gfxlock", "0", DVAR_CODE);
    g_uiTex = Dvar_RegisterString("ui_qol_gfx_tex", "off", DVAR_CODE);
    g_uiDl = Dvar_RegisterString("ui_qol_gfx_dl", "on", DVAR_CODE);
}

// dvars the patched graphics menu (options_graphics.menu) tests to show the options a
// preset controls as disabled: ui_qol_gfxlock, ui_qol_gfx_tex (texture rows), ui_qol_gfx_dl
void setUi(dvar_t* d, const char* v) {
    if (d && d->current.string && strcmp(d->current.string, v) != 0) Dvar_SetCommand(d->name, v);
}
void updateMenuLock() {
    bool lock = active();
    setUi(g_uiLock, lock ? "1" : "0");
    setUi(g_uiTex, lock ? "locked" : (atoi(getString("ui_r_picmip_manual")) == 1 ? "on" : "off"));
    setUi(g_uiDl, _stricmp(getString("r_rendererInUse"), "dx7") == 0 ? "dx7" : (lock ? "locked" : "on"));
}

int g_lastCheck = 0;
void frame() {
    updateMenuLock();
    int now = Sys_Milliseconds();
    if (now - g_lastCheck < 500) return;
    g_lastCheck = now;
    trackUserChanges();
}
} // namespace

void install() {
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(frame);
    loader::addOnLoad(onGfxLoaded);
    hooks::create(reinterpret_cast<void*>(addr::Dvar_WriteVariables), reinterpret_cast<void*>(&hkWriteVariables),
                  reinterpret_cast<void**>(&oWriteVariables), "Dvar_WriteVariables");
}
} // namespace qol::graphics
