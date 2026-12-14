#pragma once
#include <cstdint>

namespace qol::sig {
// IDA-style pattern, e.g. "55 8B EC 83 E4 ?? 81 EC". Searches the module's
// executable sections. Returns 0 if not found or not unique (when unique=true).
uintptr_t find(void* module, const char* pattern, bool unique = true);
// Resolve a rel32 operand (E8/E9 call/jmp or [rip]-style) located at `at`.
inline uintptr_t rel32(uintptr_t at) { return at + 4 + *reinterpret_cast<int32_t*>(at); }
} // namespace qol::sig
