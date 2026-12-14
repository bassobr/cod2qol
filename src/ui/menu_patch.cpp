// Patches the game's own menu files while the game loads them (LoadScriptFile), so the
// mod never ships copies of them: ui/options.menu (which also receives the mod's own menu)
// and ui/options_graphics.menu are read from the player's installation, changed in memory
// (menu_patch_text.cpp) and
// handed to the engine's LoadScriptMemory. If a file does not look as expected, the
// original is loaded unchanged.
#include "ui/menu_patch.h"
#include "core/addresses_steam13.h"
#include "core/hooks.h"
#include "core/log.h"
#include "ui/menu_patch_text.h"
#include <cctype>
#include <cstring>
#include <string>

// LoadScriptMemory (0x43B2D0): usercall EAX = name, ECX = length; cdecl (const char* text)
extern "C" __attribute__((naked)) void* qol_LoadScriptMemory(const char* /*text*/, int /*length*/,
                                                            const char* /*name*/) {
    __asm__ volatile(
        "mov 0xc(%esp), %eax\n\t"
        "mov 0x8(%esp), %ecx\n\t"
        "push 0x4(%esp)\n\t"
        "mov $0x43B2D0, %edx\n\t"
        "call *%edx\n\t"
        "add $4, %esp\n\t"
        "ret\n\t");
}

namespace qol::menu_patch {
namespace {
using FS_ReadFile_t = int (*)(const char* name, void** buffer);
using FS_FreeFile_t = void (*)(void* buffer);

enum Kind { None, Options, Graphics };

Kind kindOf(const char* name) {
    if (!name) return None;
    std::string n(name);
    for (char& c : n) c = c == '\\' ? '/' : char(tolower(static_cast<unsigned char>(c)));
    if (n == "ui/options.menu") return Options;
    if (n == "ui/options_graphics.menu") return Graphics;
    return None;
}

void* (*oLoadScriptFile)(const char*) = nullptr;
void* hkLoadScriptFile(const char* name) {
    Kind k = kindOf(name);
    if (k == None) return oLoadScriptFile(name);
    void* buf = nullptr;
    int len = reinterpret_cast<FS_ReadFile_t>(addr::FS_ReadFile)(name, &buf);
    if (len < 0 || !buf) return oLoadScriptFile(name);
    std::string text = normalizeNewlines(std::string(static_cast<const char*>(buf), size_t(len)));
    reinterpret_cast<FS_FreeFile_t>(addr::FS_FreeFile)(buf);
    bool ok = k == Options ? patchOptionsMenu(text) : patchGraphicsMenu(text);
    if (!ok) {
        QOL_LOG("menu_patch: %s has an unexpected layout - loaded unchanged", name);
        return oLoadScriptFile(name);
    }
    QOL_LOG("menu_patch: %s patched (%d -> %d bytes)", name, len, int(text.size()));
    return qol_LoadScriptMemory(text.c_str(), int(text.size()), name);
}
} // namespace

void install() {
    hooks::create(reinterpret_cast<void*>(addr::LoadScriptFile), reinterpret_cast<void*>(&hkLoadScriptFile),
                  reinterpret_cast<void**>(&oLoadScriptFile), "LoadScriptFile");
}
} // namespace qol::menu_patch
