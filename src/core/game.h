#pragma once
#include <cstdint>

// Identification of the host executable. Hook addresses are only valid for the
// exact build listed in addresses_steam13.h; anything else -> pass-through mode.
namespace qol::game {
struct ExeInfo {
    uintptr_t base;
    uint32_t timeDateStamp;
    uint32_t sizeOfImage;
    uint32_t entryRva;
    char path[260];
};

const ExeInfo& exe();
void identify();        // fills exe(), logs details
bool isSupported();     // true only for the known Steam 1.3 CoD2SP_s.exe
} // namespace qol::game
