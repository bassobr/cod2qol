// Miles (mss32.dll) loads DSOUND.DLL dynamically. Since Vista, DirectSound has
// no hardware 3D buffers and no EAX, so Miles' "Creative Labs EAX" providers
// cannot work. DSOAL is a dsound.dll replacement on top of OpenAL Soft that
// emulates both. We ship it in <game>/cod2qol/dsoal/ and redirect the load
// there (also its driver dsoal-aldrv.dll) - no system-wide DLL overrides are
// needed on Windows or under Proton.
#include "audio/eax.h"
#include "core/addresses_steam13.h"
#include "core/autotest.h"
#include "core/console_log.h"
#include "core/hooks.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/loader_hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <windows.h>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <string>

namespace qol::eax {
namespace {
using namespace engine;

bool g_active = false;               // redirect installed for this process
std::string g_dir, g_dsound, g_driver;
dvar_t* g_dsoalDvar = nullptr;       // qol_dsoal   (needs game restart)
dvar_t* g_hrtfDvar = nullptr;        // qol_hrtf    (needs game restart)
dvar_t* g_eaxDvar = nullptr;         // qol_eax     (applies on snd_restart)
dvar_t* g_providerDvar = nullptr;    // qol_soundProvider: what Miles actually uses (display only)
char g_usedProvider[128] = {};       // from the console line, applied next frame
volatile bool g_usedProviderNew = false;
constexpr const char* kEaxProvider = "Creative Labs EAX 3 (TM)";

// DSOAL and OpenAL Soft read their settings with getenv/_wgetenv, i.e. from the
// (shared) UCRT environment copy, which was taken when the CRT started - set
// both that copy and the process environment.
void setEnv(const char* name, const char* value) {
    SetEnvironmentVariableA(name, value);
    _putenv_s(name, value);
}

bool fileExists(const std::string& p) { return GetFileAttributesA(p.c_str()) != INVALID_FILE_ATTRIBUTES; }

bool storedBool(const char* name, bool def) {
    const char* v = settings::storedValue(name);
    return v ? atoi(v) != 0 : def;
}

const char* redirect(const char* requested) {
    if (qol::loader::namesEqual(requested, "dsound.dll")) return g_dsound.c_str();
    if (qol::loader::namesEqual(requested, "dsoal-aldrv.dll")) return g_driver.c_str();
    return nullptr;
}

void writeAlsoftConfig(bool hrtf) {
    std::string path = g_dir + "\\alsoft.ini";
    if (FILE* f = fopen(path.c_str(), "w")) {
        fprintf(f, "# written by cod2qol - see Options > Modern Options > Audio\n");
        // headphones: binaural HRTF rendering; otherwise OpenAL Soft's default
        fprintf(f, "[general]\n%s\n", hrtf ? "stereo-encoding = hrtf" : "# stereo-encoding = default");
        fclose(f);
    }
    setEnv("ALSOFT_CONF", path.c_str());
}

void enableLibraryLogs() {
    // only for debugging/autotests: both libraries log a lot
    std::string dsoalLog = g_dir + "\\dsoal.log", alLog = g_dir + "\\openal.log";
    DeleteFileA(dsoalLog.c_str());
    DeleteFileA(alLog.c_str());
    setEnv("DSOAL_LOGLEVEL", "3");  // trace; 4 = debug also logs every EAX property call (very large)
    setEnv("DSOAL_LOGFILE", dsoalLog.c_str());
    setEnv("ALSOFT_LOGLEVEL", "3");
    setEnv("ALSOFT_LOGFILE", alLog.c_str());
}

void onConsole(const char* line) {
    static const char kPrefix[] = "using 3D provider '";
    const char* p = strstr(line, kPrefix);
    if (!p) return;
    p += sizeof(kPrefix) - 1;
    size_t n = strcspn(p, "'");
    if (n >= sizeof(g_usedProvider)) n = sizeof(g_usedProvider) - 1;
    memcpy(g_usedProvider, p, n);
    g_usedProvider[n] = 0;
    g_usedProviderNew = true;
}

void frame() {
    if (!g_usedProviderNew || !g_providerDvar) return;
    g_usedProviderNew = false;
    Dvar_SetCommand("qol_soundProvider", g_usedProvider);
    QOL_LOG("eax: Miles 3D provider in use: %s", g_usedProvider);
}

void registerAll() {
    g_eaxDvar = settings::registerBool("qol_eax", true);
    settings::watch(&g_eaxDvar, [](dvar_t* d) { QOL_LOG("qol_eax = %d (applies on snd_restart)", d->current.enabled); });
    g_providerDvar = Dvar_RegisterString("qol_soundProvider", "-", DVAR_CODE);
    g_dsoalDvar = settings::registerBool("qol_dsoal", true);
    g_hrtfDvar = settings::registerBool("qol_hrtf", false);
    auto restartNote = [](dvar_t* d) {
        QOL_LOG("%s = %d (takes effect after restarting the game)", d->name, d->current.enabled);
    };
    settings::watch(&g_dsoalDvar, restartNote);
    settings::watch(&g_hrtfDvar, restartNote);
}
} // namespace
} // namespace qol::eax

// S_OpenMiles3DProvider(const char* name) with AL = verbose flag. While DSOAL
// is active and qol_eax is on, open the EAX provider instead of the 2D one
// (a provider the player explicitly picked from the EAX family is kept).
extern "C" {
void* qol_orig_OpenProvider = nullptr;
const char* qol_pickProvider(const char* requested);
}

const char* qol_pickProvider(const char* requested) {
    using namespace qol::eax;
    if (!g_active || !g_eaxDvar || !g_eaxDvar->current.enabled) return requested;
    if (requested && strncmp(requested, "Creative Labs EAX", 17) == 0) return requested;
    QOL_LOG("eax: provider '%s' -> '%s'", requested ? requested : "(null)", kEaxProvider);
    return kEaxProvider;
}

extern "C" __attribute__((naked)) void qol_hk_OpenProvider() {
    __asm__ volatile(
        "pushal\n\t"
        "mov 0x24(%esp), %eax\n\t"   // name argument (above the 8 saved registers + return address)
        "push %eax\n\t"
        "call _qol_pickProvider\n\t"
        "add $4, %esp\n\t"
        "mov %eax, 0x24(%esp)\n\t"
        "popal\n\t"
        "jmp *_qol_orig_OpenProvider\n\t");
}

namespace qol::eax {
void install() {
    g_dir = std::string(log::modDir()) + "\\dsoal";
    // Not "dsound.dll": Wine/Proton would load its builtin dsound for that
    // name even from an explicit path.
    g_dsound = g_dir + "\\dsoal-dsound.dll";
    g_driver = g_dir + "\\dsoal-aldrv.dll";
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(frame);
    console_log::addListener(onConsole);

    if (!storedBool("qol_dsoal", true)) {
        QOL_LOG("eax: DSOAL disabled (qol_dsoal 0) - system DirectSound");
        return;
    }
    if (!fileExists(g_dsound) || !fileExists(g_driver)) {
        QOL_LOG("eax: %s missing - system DirectSound", fileExists(g_dsound) ? "dsoal-aldrv.dll" : "dsoal-dsound.dll");
        return;
    }
    writeAlsoftConfig(storedBool("qol_hrtf", false));
    if (autotest::requested() || storedBool("qol_debug", false)) enableLibraryLogs();
    loader::addRedirect(redirect);
    g_active = true;
    hooks::create(addr::S_OpenMiles3DProvider, reinterpret_cast<void*>(&qol_hk_OpenProvider), &qol_orig_OpenProvider,
                  "S_OpenMiles3DProvider");
    QOL_LOG("eax: dsound.dll -> %s", g_dsound.c_str());
}
} // namespace qol::eax
