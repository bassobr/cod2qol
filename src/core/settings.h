#pragma once
#include "core/engine.h"

// cod2qol's own dvars. Registered after Com_InitDvars; values saved in the
// player's profile config like any archived engine dvar.
namespace qol::settings {
extern engine::dvar_t* version;  // qol_version (read-only)
extern engine::dvar_t* debug;    // qol_debug   (verbose logging)
extern engine::dvar_t* skipIntro; // qol_skipIntro (skip logo videos at startup)

void install();  // hooks registration + change polling + console commands
void flush();    // persist pending changes now (called from the quit command)

// Called once per frame for every watched dvar whose value changed.
// persist=true stores the value in cod2qol/cod2qol.cfg.
using ChangeFn = void (*)(engine::dvar_t* dv);
void watch(engine::dvar_t** dv, ChangeFn fn, bool persist = true);

// Register an archived qol_* dvar whose initial value comes from cod2qol.cfg
// (global, available before any player profile is loaded). Call from an
// game_hooks::onInitDvars callback, then watch() it.
engine::dvar_t* registerBool(const char* name, bool def);
engine::dvar_t* registerInt(const char* name, int def, int min, int max);
engine::dvar_t* registerFloat(const char* name, float def, float min, float max);
engine::dvar_t* registerString(const char* name, const char* def);

// Value saved in cod2qol.cfg (available at DLL load, before any dvar exists).
const char* storedValue(const char* name);
} // namespace qol::settings
