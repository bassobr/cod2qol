#include "core/game.h"
#include "core/addresses_steam13.h"
#include "core/log.h"
#include <windows.h>
#include <initializer_list>

namespace qol::game {
namespace {
ExeInfo g_exe{};
}

const ExeInfo& exe() { return g_exe; }

void identify() {
    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    g_exe.base = uintptr_t(base);
    g_exe.timeDateStamp = nt->FileHeader.TimeDateStamp;
    g_exe.sizeOfImage = nt->OptionalHeader.SizeOfImage;
    g_exe.entryRva = nt->OptionalHeader.AddressOfEntryPoint;
    GetModuleFileNameA(nullptr, g_exe.path, sizeof(g_exe.path));
    QOL_LOG("exe: %s base=%08X ts=%08X size=%08X entry=%08X", g_exe.path, g_exe.base,
            g_exe.timeDateStamp, g_exe.sizeOfImage, g_exe.entryRva);
    // environment hints (Wine/Proton, Steam Deck)
    using wine_get_version_t = const char* (*)();
    auto wgv = reinterpret_cast<wine_get_version_t>((void*)GetProcAddress(GetModuleHandleA("ntdll.dll"), "wine_get_version"));
    char buf[256];
    for (const char* var : {"SteamDeck", "SteamOS", "STEAM_DISPLAY_REFRESH_LIMITS", "GAMESCOPE_WAYLAND_DISPLAY",
                            "SteamGameId", "PROTON_VERSION"}) {
        DWORD n = GetEnvironmentVariableA(var, buf, sizeof(buf));
        if (n && n < sizeof(buf)) QOL_LOG("env %s=%s", var, buf);
    }
    QOL_LOG("wine: %s", wgv ? wgv() : "no");
}

bool isSupported() {
    return addr::kExpectedTimeDateStamp != 0 && g_exe.timeDateStamp == addr::kExpectedTimeDateStamp &&
           g_exe.sizeOfImage == addr::kExpectedSizeOfImage;
}
} // namespace qol::game
