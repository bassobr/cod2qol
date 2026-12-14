#include "core/hooks.h"
#include "core/log.h"
#include <windows.h>
#include <MinHook.h>
#include <cstring>

namespace qol::hooks {
bool init() {
    MH_STATUS s = MH_Initialize();
    if (s != MH_OK) QOL_LOG("MinHook init failed: %s", MH_StatusToString(s));
    return s == MH_OK;
}

void shutdown() {
    MH_DisableHook(MH_ALL_HOOKS);
    MH_Uninitialize();
}

bool create(void* target, void* detour, void** original, const char* name) {
    MH_STATUS s = MH_CreateHook(target, detour, original);
    if (s != MH_OK) {
        QOL_LOG("hook %-28s @%p FAILED: %s", name, target, MH_StatusToString(s));
        return false;
    }
    QOL_LOG("hook %-28s @%p", name, target);
    return true;
}

bool enableAll() { return MH_EnableHook(MH_ALL_HOOKS) == MH_OK; }

void remove(void* target) {
    // Disabling writes the saved prologue back, then the entry and its trampoline
    // are released. Only call this while the target module is still mapped.
    if (MH_RemoveHook(target) == MH_OK) QOL_LOG("hook @%p removed", target);
}

bool patch(uintptr_t addr, const void* bytes, size_t len) {
    DWORD old;
    if (!VirtualProtect(reinterpret_cast<void*>(addr), len, PAGE_EXECUTE_READWRITE, &old)) return false;
    memcpy(reinterpret_cast<void*>(addr), bytes, len);
    VirtualProtect(reinterpret_cast<void*>(addr), len, old, &old);
    FlushInstructionCache(GetCurrentProcess(), reinterpret_cast<void*>(addr), len);
    return true;
}

bool nop(uintptr_t addr, size_t len) {
    uint8_t buf[64];
    if (len > sizeof(buf)) return false;
    memset(buf, 0x90, len);
    return patch(addr, buf, len);
}

static bool rel32(uintptr_t addr, const void* dest, uint8_t op) {
    uint8_t buf[5] = {op};
    int32_t rel = int32_t(reinterpret_cast<uintptr_t>(dest) - (addr + 5));
    memcpy(buf + 1, &rel, 4);
    return patch(addr, buf, 5);
}
bool jmp(uintptr_t addr, const void* dest) { return rel32(addr, dest, 0xE9); }
bool call(uintptr_t addr, const void* dest) { return rel32(addr, dest, 0xE8); }
} // namespace qol::hooks
