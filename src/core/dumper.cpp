// Diagnostics: dump the unpacked CoD2SP_s.exe image for offline analysis.
// The shipped exe is packed (only a decompression stub is visible on disk), so
// we write the in-memory image once the game has finished unpacking - when it
// loads its renderer DLL - plus a map of resolved import slots (imports.txt).
// Only active when cod2qol/dump.flag exists (developer tool).
#include "core/dumper.h"
#include "core/log.h"
#include <windows.h>
#include <tlhelp32.h>
#include <cstdint>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>
#include <vector>

namespace qol::dumper {
namespace {
bool g_done = false;

void collectExports(HMODULE mod, const char* modName, std::unordered_map<uint32_t, std::string>& out) {
    auto base = reinterpret_cast<uint8_t*>(mod);
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    auto& dir = nt->OptionalHeader.DataDirectory[IMAGE_DIRECTORY_ENTRY_EXPORT];
    if (!dir.VirtualAddress) return;
    auto exp = reinterpret_cast<IMAGE_EXPORT_DIRECTORY*>(base + dir.VirtualAddress);
    auto funcs = reinterpret_cast<uint32_t*>(base + exp->AddressOfFunctions);
    auto names = reinterpret_cast<uint32_t*>(base + exp->AddressOfNames);
    auto ords = reinterpret_cast<uint16_t*>(base + exp->AddressOfNameOrdinals);
    std::vector<const char*> nameOf(exp->NumberOfFunctions, nullptr);
    for (DWORD i = 0; i < exp->NumberOfNames; ++i)
        if (ords[i] < exp->NumberOfFunctions) nameOf[ords[i]] = reinterpret_cast<const char*>(base + names[i]);
    for (DWORD i = 0; i < exp->NumberOfFunctions; ++i) {
        uint32_t rva = funcs[i];
        if (!rva || (rva >= dir.VirtualAddress && rva < dir.VirtualAddress + dir.Size)) continue;  // forwarder
        std::string label = std::string(modName) + "!" +
                            (nameOf[i] ? nameOf[i] : ("#" + std::to_string(i + exp->Base)));
        out.emplace(uint32_t(uintptr_t(base) + rva), std::move(label));
    }
}

void writeImportMap(const uint8_t* img, uint32_t size, uintptr_t base, const char* path) {
    std::unordered_map<uint32_t, std::string> exports;
    HANDLE snap = CreateToolhelp32Snapshot(TH32CS_SNAPMODULE, GetCurrentProcessId());
    if (snap == INVALID_HANDLE_VALUE) return;
    MODULEENTRY32 me{};
    me.dwSize = sizeof(me);
    for (BOOL ok = Module32First(snap, &me); ok; ok = Module32Next(snap, &me))
        if (me.hModule != reinterpret_cast<HMODULE>(base)) collectExports(me.hModule, me.szModule, exports);
    CloseHandle(snap);

    FILE* f = fopen(path, "w");
    if (!f) return;
    unsigned hits = 0;
    for (uint32_t off = 0x1000; off + 4 <= size; off += 4) {
        uint32_t v;
        memcpy(&v, img + off, 4);
        auto it = exports.find(v);
        if (it == exports.end()) continue;
        fprintf(f, "%08X %s\n", unsigned(base + off), it->second.c_str());
        ++hits;
    }
    fclose(f);
    QOL_LOG("dumper: %u import slots -> %s", hits, path);
}
} // namespace

void dumpExe(const char* reason) {
    if (g_done) return;
    g_done = true;

    auto base = reinterpret_cast<uint8_t*>(GetModuleHandleA(nullptr));
    auto nt = reinterpret_cast<IMAGE_NT_HEADERS*>(base + reinterpret_cast<IMAGE_DOS_HEADER*>(base)->e_lfanew);
    uint32_t size = nt->OptionalHeader.SizeOfImage;

    // Copy page by page; unreadable/uncommitted pages stay zero.
    std::vector<uint8_t> img(size, 0);
    for (uint32_t off = 0; off < size;) {
        MEMORY_BASIC_INFORMATION mbi;
        if (!VirtualQuery(base + off, &mbi, sizeof(mbi))) break;
        uint32_t regionEnd = uint32_t(reinterpret_cast<uint8_t*>(mbi.BaseAddress) + mbi.RegionSize - base);
        if (regionEnd > size) regionEnd = size;
        bool readable = mbi.State == MEM_COMMIT && !(mbi.Protect & (PAGE_NOACCESS | PAGE_GUARD));
        if (readable) memcpy(img.data() + off, base + off, regionEnd - off);
        off = regionEnd;
    }

    // Rewrite section headers so file layout == memory layout.
    auto dnt = reinterpret_cast<IMAGE_NT_HEADERS*>(img.data() + reinterpret_cast<IMAGE_DOS_HEADER*>(img.data())->e_lfanew);
    auto sec = IMAGE_FIRST_SECTION(dnt);
    for (unsigned i = 0; i < dnt->FileHeader.NumberOfSections; ++i, ++sec) {
        sec->PointerToRawData = sec->VirtualAddress;
        uint32_t next = (i + 1 < dnt->FileHeader.NumberOfSections) ? sec[1].VirtualAddress : size;
        sec->SizeOfRawData = sec->Misc.VirtualSize = next - sec->VirtualAddress;
        sec->Characteristics |= IMAGE_SCN_MEM_READ | IMAGE_SCN_MEM_WRITE | IMAGE_SCN_MEM_EXECUTE;
    }
    dnt->OptionalHeader.FileAlignment = dnt->OptionalHeader.SectionAlignment;

    char dir[MAX_PATH], path[MAX_PATH];
    snprintf(dir, sizeof(dir), "%s\\dump", log::modDir());
    CreateDirectoryA(dir, nullptr);
    snprintf(path, sizeof(path), "%s\\CoD2SP_s.unpacked.exe", dir);
    if (FILE* f = fopen(path, "wb")) {
        fwrite(img.data(), 1, img.size(), f);
        fclose(f);
        QOL_LOG("dumper: image (%u bytes, trigger: %s) -> %s", size, reason, path);
    }
    snprintf(path, sizeof(path), "%s\\imports.txt", dir);
    writeImportMap(img.data(), size, uintptr_t(base), path);
}
} // namespace qol::dumper
