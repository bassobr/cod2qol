// cod2qol entry point. Built as mss32.dll; every Miles export is forwarded to
// mss32_orig.dll via exports.def, so the game's audio keeps working untouched.
#include "audio/eax.h"
#include "core/autotest.h"
#include "core/console_log.h"
#include "core/crashdump.h"
#include "core/dumper.h"
#include "core/game.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/loader_hooks.h"
#include "core/localization.h"
#include "core/log.h"
#include "core/settings.h"
#include "input/gamepad.h"
#include "input/glyphs.h"
#include "input/pad_assist.h"
#include "input/pad_menu.h"
#include "render/display.h"
#include "render/graphics.h"
#include "ui/menu_patch.h"
#include "render/fps_limiter.h"
#include "core/version.h"
#include <windows.h>

namespace {
bool fileExists(const char* name) {
    char path[MAX_PATH];
    wsprintfA(path, "%s\\%s", qol::log::modDir(), name);
    return GetFileAttributesA(path) != INVALID_FILE_ATTRIBUTES;
}

void onModuleLoad(const char* name, HMODULE) {
    // The packed exe is fully unpacked long before the renderer is loaded.
    if (qol::loader::namesEqual(name, "gfx_d3d_x86_s.dll")) qol::dumper::dumpExe("gfx_d3d_x86_s.dll load");
}

void startup() {
    qol::log::init();
    QOL_LOG("cod2qol %s starting", QOL_VERSION);
    qol::crash::install();
    qol::game::identify();

    if (!qol::hooks::init()) return;
    qol::loader::install();  // diagnostics are useful even on unknown builds

    bool supported = qol::game::isSupported();
    // developer tool: dump the unpacked exe for analysis, only on request (cod2qol/dump.flag)
    if (fileExists("dump.flag")) qol::loader::addOnLoad(onModuleLoad);

    if (supported) {
        QOL_LOG("supported executable detected - enabling features");
        qol::game_hooks::install();
        qol::settings::install();
        qol::autotest::install();
        qol::loc::install();
        qol::console_log::install();
        qol::display::install();
        qol::graphics::install();
        qol::menu_patch::install();
        qol::eax::install();
        qol::gamepad::install();
        qol::glyphs::install();
        qol::pad_assist::install();
        qol::pad_menu::install();
        qol::fps::install();  // keep last: its frame callback paces the engine frame
        // Feature modules register their hooks here (phases 2-6).
    } else {
        QOL_LOG("executable not recognised - diagnostics-only mode");
    }

    if (!qol::hooks::enableAll()) QOL_LOG("enabling hooks failed");
}
} // namespace

BOOL WINAPI DllMain(HINSTANCE inst, DWORD reason, LPVOID) {
    if (reason == DLL_PROCESS_ATTACH) {
        DisableThreadLibraryCalls(inst);
        startup();
    } else if (reason == DLL_PROCESS_DETACH) {
        QOL_LOG("shutdown");
    }
    return TRUE;
}
