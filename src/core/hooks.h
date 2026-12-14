#pragma once
#include <cstdint>

// Thin MinHook wrapper. All hooks are created disabled and enabled in one go.
namespace qol::hooks {
bool init();
void shutdown();

// Detour `target` -> `detour`; original trampoline stored in *original.
bool create(void* target, void* detour, void** original, const char* name);
bool enableAll();
// Forget a hook (e.g. its module was unloaded and loaded again at the same
// address - the fresh code is unpatched but MinHook still has an entry).
void remove(void* target);

template <typename T>
bool create(uintptr_t target, T detour, T* original, const char* name) {
    return create(reinterpret_cast<void*>(target), reinterpret_cast<void*>(detour),
                  reinterpret_cast<void**>(original), name);
}

// Byte patching helpers (handle page protection).
bool patch(uintptr_t addr, const void* bytes, size_t len);
bool nop(uintptr_t addr, size_t len);
// Writes a rel32 JMP/CALL at addr.
bool jmp(uintptr_t addr, const void* dest);
bool call(uintptr_t addr, const void* dest);
} // namespace qol::hooks
