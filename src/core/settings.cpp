#include "core/settings.h"
#include "core/game.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/localization.h"
#include "core/log.h"
#include "core/version.h"
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <map>
#include <string>

namespace qol::settings {
using namespace engine;

dvar_t* version = nullptr;
dvar_t* debug = nullptr;
dvar_t* skipIntro = nullptr;

namespace {
// qol_* dvars are deliberately NOT archived: the player profile config is
// executed after registration and would override cod2qol.cfg with stale
// values. cod2qol/cod2qol.cfg is the single source of truth.
constexpr uint16_t kQolFlags = DVAR_CODE;

// --- persistent store: <game>/cod2qol/cod2qol.cfg ("seta name value") ---
std::map<std::string, std::string> g_store;
bool g_storeDirty = false;

std::string storePath() { return std::string(log::modDir()) + "\\cod2qol.cfg"; }

void loadStore() {
    FILE* f = fopen(storePath().c_str(), "r");
    if (!f) return;
    char line[512];
    while (fgets(line, sizeof(line), f)) {
        char name[128], value[384] = {};
        if (sscanf(line, "seta %127s \"%383[^\"]\"", name, value) >= 1) g_store[name] = value;
    }
    fclose(f);
    QOL_LOG("settings: %u values loaded from cod2qol.cfg", unsigned(g_store.size()));
}

std::string valueString(const dvar_t* d) {
    char buf[64];
    switch (d->type) {
    case DVAR_BOOL: return d->current.enabled ? "1" : "0";
    case DVAR_FLOAT: snprintf(buf, sizeof(buf), "%g", d->current.value); return buf;
    case DVAR_STRING: return d->current.string ? d->current.string : "";
    default: snprintf(buf, sizeof(buf), "%i", d->current.integer); return buf;
    }
}

void saveStore() {
    FILE* f = fopen(storePath().c_str(), "w");
    if (!f) return;
    fprintf(f, "// cod2qol settings - written by the mod, changed in Options > Modern Options\n");
    for (auto& kv : g_store) fprintf(f, "seta %s \"%s\"\n", kv.first.c_str(), kv.second.c_str());
    fclose(f);
    g_storeDirty = false;
}

const char* stored(const char* name) {
    auto it = g_store.find(name);
    return it == g_store.end() ? nullptr : it->second.c_str();
}

struct Watch { dvar_t** dv; ChangeFn fn; uint32_t last; bool persist; };
Watch g_watch[64];
int g_watchCount = 0;

uint32_t snapshot(const dvar_t* d) {
    if (d->type == DVAR_STRING) {  // hash the string contents
        uint32_t h = 2166136261u;
        for (const char* s = d->current.string; s && *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
        return h;
    }
    return uint32_t(d->current.integer);
}

void printValue(const dvar_t* d) {
    switch (d->type) {
    case DVAR_BOOL: Com_Printf("  %-24s %s\n", d->name, d->current.enabled ? "1" : "0"); break;
    case DVAR_FLOAT: Com_Printf("  %-24s %g\n", d->name, d->current.value); break;
    case DVAR_STRING: Com_Printf("  %-24s \"%s\"\n", d->name, d->current.string); break;
    default: Com_Printf("  %-24s %i\n", d->name, d->current.integer); break;
    }
}

void cmdStatus() {
    QOL_LOG("qol_status: language=%i section='%s'", loc::language(), loc::get("COD2QOL_SECTION"));
    Com_Printf("^3cod2qol %s^7 (exe %08X, %s, language %i)\n", QOL_VERSION, game::exe().timeDateStamp,
               game::isSupported() ? "supported" : "unsupported", loc::language());
    for (int i = 0; i < g_watchCount; ++i)
        if (*g_watch[i].dv) printValue(*g_watch[i].dv);
}

void onDebugChanged(dvar_t* d) { QOL_LOG("qol_debug = %d", d->current.enabled); }

// The intro is started when com_introPlayed is 0 - but the active player
// profile's config (which stores "seta com_introPlayed 0") is executed after
// our dvars are registered and would undo any value we set. So both places
// that read the dvar pointer are redirected to a constant "already played"
// dvar instead (decided once at startup from qol_skipIntro).
dvar_t g_introPlayedTrue{};
dvar_t* g_introPlayedTruePtr = &g_introPlayedTrue;

void applySkipIntro() {
    if (!skipIntro || !skipIntro->current.enabled) return;
    g_introPlayedTrue.name = "com_introPlayed";
    g_introPlayedTrue.type = DVAR_BOOL;
    g_introPlayedTrue.current.enabled = g_introPlayedTrue.latched.enabled = true;
    uintptr_t ptr = reinterpret_cast<uintptr_t>(&g_introPlayedTruePtr);
    bool ok = hooks::patch(addr::introCheck1_imm, &ptr, 4) && hooks::patch(addr::introCheck2_imm, &ptr, 4);
    QOL_LOG("intro videos: skipped (%s)", ok ? "patched" : "PATCH FAILED");
}

void registerAll() {
    version = Dvar_RegisterString("qol_version", QOL_VERSION, DVAR_CODE | DVAR_ROM);
    debug = registerBool("qol_debug", false);
    skipIntro = registerBool("qol_skipIntro", true);
    Dvar_RegisterInt("qol_lang", -1, -1, 14, DVAR_CODE);  // developer: language preview for cod2qol texts
    watch(&version, nullptr, false);
    watch(&debug, onDebugChanged);
    watch(&skipIntro, nullptr);
    applySkipIntro();

    Cmd_AddCommand("qol_status", cmdStatus);
    Com_Printf("^3cod2qol %s^7 loaded - type qol_status\n", QOL_VERSION);
    QOL_LOG("dvars registered: qol_version=%p qol_debug=%p", (void*)version, (void*)debug);
}

void poll() {
    for (int i = 0; i < g_watchCount; ++i) {
        Watch& w = g_watch[i];
        if (!*w.dv) continue;
        uint32_t now = snapshot(*w.dv);
        if (now == w.last) continue;
        w.last = now;
        if (debug && debug->current.enabled) QOL_LOG("dvar changed: %s", (*w.dv)->name);
        if (w.persist) {
            g_store[(*w.dv)->name] = valueString(*w.dv);
            g_storeDirty = true;
        }
        if (w.fn) w.fn(*w.dv);
    }
    if (g_storeDirty) saveStore();
}
} // namespace

void flush() {
    // Same as a frame's poll, minus callbacks: catches changes made in the
    // very frame the game quits (e.g. "set qol_x 1; quit"). Called from the
    // quit command, while all dvars are still intact.
    for (int i = 0; i < g_watchCount; ++i) {
        Watch& w = g_watch[i];
        if (!*w.dv || !w.persist) continue;
        uint32_t snap = snapshot(*w.dv);
        if (snap == w.last) continue;
        w.last = snap;
        g_store[(*w.dv)->name] = valueString(*w.dv);
        g_storeDirty = true;
    }
    if (g_storeDirty) saveStore();
}

void watch(dvar_t** dv, ChangeFn fn, bool persist) {
    if (g_watchCount >= 64) return;
    g_watch[g_watchCount++] = {dv, fn, *dv ? snapshot(*dv) : 0, persist};
}

dvar_t* registerBool(const char* name, bool def) {
    const char* v = stored(name);
    return Dvar_RegisterBool(name, v ? atoi(v) != 0 : def, kQolFlags);
}
dvar_t* registerInt(const char* name, int def, int min, int max) {
    const char* v = stored(name);
    return Dvar_RegisterInt(name, v ? atoi(v) : def, min, max, kQolFlags);
}
dvar_t* registerFloat(const char* name, float def, float min, float max) {
    const char* v = stored(name);
    return Dvar_RegisterFloat(name, v ? float(atof(v)) : def, min, max, kQolFlags);
}

dvar_t* registerString(const char* name, const char* def) {
    const char* v = stored(name);
    dvar_t* existing = Dvar_FindVar(name);
    dvar_t* d = Dvar_RegisterString(name, v ? v : def, kQolFlags);
    if (debug && debug->current.enabled)
        QOL_LOG("registerString %s: stored=%s def=%s existed=%p -> current='%s' reset='%s' flags=%04X", name,
            v ? v : "(none)", def, (void*)existing, d && d->current.string ? d->current.string : "(null)",
            d && d->reset.string ? d->reset.string : "(null)", d ? d->flags : 0);
    return d;
}

const char* storedValue(const char* name) { return stored(name); }

namespace {
void (*oCom_Quit_f)() = nullptr;
void hkCom_Quit_f() {
    flush();  // dvar strings are cleared during engine shutdown - save before that
    oCom_Quit_f();
}
} // namespace

void install() {
    loadStore();
    hooks::create(addr::Com_Quit_f, &hkCom_Quit_f, &oCom_Quit_f, "Com_Quit_f");
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(poll);
}
} // namespace qol::settings
