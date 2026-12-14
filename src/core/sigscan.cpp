#include "core/sigscan.h"
#include <windows.h>
#include <vector>
#include <cstdlib>

namespace qol::sig {
namespace {
struct Byte { uint8_t v; bool wild; };

std::vector<Byte> parse(const char* p) {
    std::vector<Byte> out;
    while (*p) {
        if (*p == ' ') { ++p; continue; }
        if (*p == '?') { out.push_back({0, true}); while (*p == '?') ++p; continue; }
        char* end;
        out.push_back({uint8_t(strtoul(p, &end, 16)), false});
        p = end;
    }
    return out;
}
} // namespace

uintptr_t find(void* module, const char* pattern, bool unique) {
    auto pat = parse(pattern);
    if (pat.empty()) return 0;
    auto base = reinterpret_cast<uint8_t*>(module);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto sec = IMAGE_FIRST_SECTION(nt);

    uintptr_t hit = 0;
    for (unsigned i = 0; i < nt->FileHeader.NumberOfSections; ++i, ++sec) {
        if (!(sec->Characteristics & IMAGE_SCN_MEM_EXECUTE)) continue;
        uint8_t* start = base + sec->VirtualAddress;
        size_t size = sec->Misc.VirtualSize;
        for (size_t off = 0; off + pat.size() <= size; ++off) {
            size_t j = 0;
            while (j < pat.size() && (pat[j].wild || start[off + j] == pat[j].v)) ++j;
            if (j != pat.size()) continue;
            if (!unique) return uintptr_t(start + off);
            if (hit) return 0;  // ambiguous
            hit = uintptr_t(start + off);
        }
    }
    return hit;
}
} // namespace qol::sig
