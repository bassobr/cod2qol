#include "core/localization.h"
#include <cstdio>
#include "input/gamepad.h"
#include "core/engine.h"
#include "core/hooks.h"
#include "core/loc_strings.gen.h"
#include "core/log.h"
#include "input/glyphs.h"
#include <cstdlib>
#include <cstring>

// Referenced from the asm detour below (C linkage, i686 adds a leading '_').
extern "C" {
void* qol_orig_GetString = nullptr;
const char* qol_loc_lookup(const char* ref);
const char* qol_loc_post(const char* ref, const char* text);
}

namespace qol::loc {
namespace {
engine::dvar_t* g_locLanguage = nullptr;
}

int language() {
    // qol_lang (developer): preview cod2qol's own texts in another language
    static engine::dvar_t* s_override = nullptr;
    if (!s_override) s_override = engine::Dvar_FindVar("qol_lang");
    if (s_override && s_override->current.integer >= 0 && s_override->current.integer < loc_data::kLanguageCount)
        return s_override->current.integer;
    if (!g_locLanguage) g_locLanguage = engine::Dvar_FindVar("loc_language");
    int lang = g_locLanguage ? g_locLanguage->current.integer : 0;
    return (lang >= 0 && lang < loc_data::kLanguageCount) ? lang : 0;
}

const char* get(const char* key) {
    if (!key) return nullptr;
    if (strncmp(key, "KEY_AUX", 7) == 0) return glyphs::auxKeyName(atoi(key + 7));
    if (strncmp(key, "COD2QOL_", 8) != 0) return nullptr;
    for (const auto& e : loc_data::kEntries)
        if (strcmp(e.key, key) == 0) return e.text[language()];
    return nullptr;
}
} // namespace qol::loc

extern "C" const char* qol_loc_lookup(const char* ref) { return qol::loc::get(ref); }
// Console-era strings the layout options use ("@MENU_SOUTHPAW" ...): if a language
// release lacks one, answer with ours instead of showing the raw reference.
extern "C" const char* qol_loc_post(const char* ref, const char* text) {
    static const char* const kFallback[][2] = {
        {"MENU_THUMBSTICK_LAYOUT", "COD2QOL_FB_STICK_LAYOUT"}, {"MENU_BUTTON_LAYOUT", "COD2QOL_FB_BUTTON_LAYOUT"},
        {"MENU_SOUTHPAW", "COD2QOL_FB_SOUTHPAW"},             {"MENU_LEGACY", "COD2QOL_FB_LEGACY"},
        {"MENU_LEGACY_SOUTHPAW", "COD2QOL_FB_LEGACY_SOUTHPAW"}, {"MENU_FINEST_HOUR", "COD2QOL_FB_FINEST_HOUR"},
    };
    // "Click to start / continue" after loading a level: with the controller in use,
    // name the button that does it (pad_menu starts the mission on A / Start).
    if (ref && qol::gamepad::padType() != 0 && qol::gamepad::lastDevice() == qol::gamepad::Device::Gamepad) {
        const char* fmt = nullptr;
        if (strcmp(ref, "MENU_CLICK_TO_START_THE_MISSION") == 0) fmt = qol::loc::get("COD2QOL_PRESS_TO_START");
        else if (strcmp(ref, "MENU_CLICK_TO_CONTINUE") == 0) fmt = qol::loc::get("COD2QOL_PRESS_TO_CONTINUE");
        if (fmt) {
            static char buf[160];
            snprintf(buf, sizeof(buf), fmt, qol::glyphs::auxKeyName(1));
            return buf;
        }
    }
    if (const char* pad = qol::glyphs::padText(ref)) return pad;
    if ((!text || !*text) && ref)
        for (const auto& f : kFallback)
            if (strcmp(ref, f[0]) == 0) return qol::loc::get(f[1]);
    return qol::glyphs::substitute(text);
}

// SEH_StringEd_GetString: EAX = reference in, EAX = text/NULL out; the engine
// expects EBX/ESI/EDI preserved (ECX/EDX may be clobbered).
//  1. our own references (COD2QOL_*, KEY_AUX*) are answered directly
//  2. everything else goes to the engine; the result is post-processed
//     (gamepad button labels for "[{command}]" placeholders)
extern "C" __attribute__((naked)) void qol_hk_GetString() {
    __asm__ volatile(
        "push %eax\n\t"                 // [esp] = ref
        "push %eax\n\t"
        "call _qol_loc_lookup\n\t"
        "add $4, %esp\n\t"
        "test %eax, %eax\n\t"
        "jz 1f\n\t"
        "add $4, %esp\n\t"
        "ret\n"
        "1:\n\t"
        "mov (%esp), %eax\n\t"
        "call *_qol_orig_GetString\n\t" // EAX = engine text or NULL
        "push %eax\n\t"                 // text
        "push 4(%esp)\n\t"              // ref
        "call _qol_loc_post\n\t"
        "add $12, %esp\n\t"             // args + saved ref
        "ret\n\t");
}

namespace qol::loc {
bool install() {
    return hooks::create(reinterpret_cast<void*>(addr::SEH_StringEd_GetString),
                         reinterpret_cast<void*>(&qol_hk_GetString), &qol_orig_GetString,
                         "SEH_StringEd_GetString");
}
} // namespace qol::loc
