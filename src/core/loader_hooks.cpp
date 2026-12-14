#include "core/loader_hooks.h"
#include "core/hooks.h"
#include "core/log.h"
#include <cstring>

namespace qol::loader {
namespace {
constexpr int kMax = 8;
OnLoad g_onLoad[kMax];
Redirect g_redirect[kMax];
int g_onLoadCount = 0, g_redirectCount = 0;

decltype(&LoadLibraryExA) oLoadLibraryExA = nullptr;
decltype(&LoadLibraryExW) oLoadLibraryExW = nullptr;

const char* baseName(const char* p) {
    const char* s = strrchr(p, '\\');
    const char* f = strrchr(p, '/');
    if (f > s) s = f;
    return s ? s + 1 : p;
}

// LoadLibraryExA forwards to LoadLibraryExW internally (Windows and Wine), so
// our W hook sees every A call again - with the very same name. That
// forwarded call must pass straight through (a redirect would recurse until
// the stack overflows), while loads nested inside it - e.g. DSOAL's DllMain
// loading its OpenAL driver - still need to be handled normally.
thread_local const char* t_forwarding = nullptr;
// Set while our own pre/post processing runs. Anything it triggers (Windows
// may load NLS/locale DLLs for string or file APIs) passes straight through.
thread_local int t_busy = 0;

// Data/resource mappings are not executable images - never redirect or notify them.
constexpr DWORD kDataFlags = LOAD_LIBRARY_AS_DATAFILE | LOAD_LIBRARY_AS_DATAFILE_EXCLUSIVE | LOAD_LIBRARY_AS_IMAGE_RESOURCE;
bool isDataLoad(DWORD flags) { return (flags & kDataFlags) != 0; }

bool isBareName(const char* p) { return !strchr(p, '\\') && !strchr(p, '/') && !strchr(p, ':'); }

const char* findRedirect(const char* name) {
    if (!isBareName(name)) return nullptr;  // explicit paths are never redirected
    for (int i = 0; i < g_redirectCount; ++i)
        if (const char* r = g_redirect[i](name)) return r;
    return nullptr;
}

void notify(const char* name, HMODULE mod) {
    for (int i = 0; i < g_onLoadCount; ++i) g_onLoad[i](baseName(name), mod);
}

HMODULE WINAPI hkLoadLibraryExA(LPCSTR name, HANDLE file, DWORD flags) {
    if (!name || t_busy || isDataLoad(flags)) return oLoadLibraryExA(name, file, flags);
    ++t_busy;
    const char* r = findRedirect(name);
    const char* effective = r ? r : name;
    bool already = GetModuleHandleA(effective) != nullptr;
    --t_busy;
    const char* outer = t_forwarding;
    t_forwarding = effective;
    HMODULE m = oLoadLibraryExA(effective, file, flags);
    if (!m && r) {
        // replacement failed to load or initialise (e.g. DSOAL without an audio
        // device) - fall back to what was originally requested
        QOL_LOG("LoadLibrary(%s) => %s FAILED (%lu) - falling back to the original", name, r, GetLastError());
        t_forwarding = name;
        m = oLoadLibraryExA(name, file, flags);
        effective = name;
        r = nullptr;
    }
    t_forwarding = outer;
    if (!already) {
        ++t_busy;
        QOL_LOG("LoadLibrary(%s)%s%s -> %p", name, effective != name ? " => " : "",
                effective != name ? effective : "", m);
        if (m) notify(name, m);
        --t_busy;
    }
    return m;
}

HMODULE WINAPI hkLoadLibraryExW(LPCWSTR name, HANDLE file, DWORD flags) {
    if (!name || t_busy || isDataLoad(flags)) return oLoadLibraryExW(name, file, flags);
    // narrow copy by hand (WideCharToMultiByte may load NLS data on Windows)
    char narrow[MAX_PATH];
    size_t n = 0;
    for (; name[n] && n + 1 < sizeof(narrow); ++n) narrow[n] = name[n] < 0x80 ? char(name[n]) : '?';
    narrow[n] = 0;
    if (t_forwarding && namesEqual(narrow, t_forwarding)) {
        // the internal A->W forward of a call our A hook is already handling
        const char* outer = t_forwarding;
        t_forwarding = nullptr;
        HMODULE m = oLoadLibraryExW(name, file, flags);
        t_forwarding = outer;
        return m;
    }
    ++t_busy;
    bool redirect = findRedirect(narrow) != nullptr;
    bool already = !redirect && GetModuleHandleW(name) != nullptr;
    --t_busy;
    if (redirect) return hkLoadLibraryExA(narrow, file, flags);
    HMODULE m = oLoadLibraryExW(name, file, flags);
    if (!already) {
        ++t_busy;
        QOL_LOG("LoadLibraryW(%s) -> %p", narrow, m);
        if (m) notify(narrow, m);
        --t_busy;
    }
    return m;
}
} // namespace

namespace {
using FreeLibrary_t = BOOL(WINAPI*)(HMODULE);
FreeLibrary_t oFreeLibrary = nullptr;
OnUnload g_onUnload[kMax];
int g_onUnloadCount = 0;

bool imageMapped(HMODULE m) {
    MEMORY_BASIC_INFORMATION mbi;
    return VirtualQuery(m, &mbi, sizeof(mbi)) && mbi.Type == MEM_IMAGE && mbi.AllocationBase == m;
}

BOOL WINAPI hkFreeLibrary(HMODULE m) {
    if (!m || (uintptr_t(m) & 3) || t_busy) return oFreeLibrary(m);  // data mappings / nested calls
    for (int i = 0; i < g_onUnloadCount; ++i) g_onUnload[i](m, true, true);
    BOOL r = oFreeLibrary(m);
    bool alive = imageMapped(m);
    for (int i = 0; i < g_onUnloadCount; ++i) g_onUnload[i](m, false, alive);
    return r;
}
} // namespace

bool namesEqual(const char* a, const char* b) {
    for (;; ++a, ++b) {
        char x = (*a >= 'A' && *a <= 'Z') ? char(*a + 32) : *a;
        char y = (*b >= 'A' && *b <= 'Z') ? char(*b + 32) : *b;
        if (x != y) return false;
        if (!x) return true;
    }
}

void addOnLoad(OnLoad cb) { if (g_onLoadCount < kMax) g_onLoad[g_onLoadCount++] = cb; }
void addRedirect(Redirect cb) { if (g_redirectCount < kMax) g_redirect[g_redirectCount++] = cb; }
void addOnUnload(OnUnload cb) { if (g_onUnloadCount < kMax) g_onUnload[g_onUnloadCount++] = cb; }

bool install() {
    // LoadLibraryA/W forward to the Ex variants in kernelbase on Win10+ and Wine.
    HMODULE kb = GetModuleHandleA("kernelbase.dll");
    if (!kb) kb = GetModuleHandleA("kernel32.dll");
    bool ok = hooks::create((void*)GetProcAddress(kb, "LoadLibraryExA"), (void*)hkLoadLibraryExA,
                            (void**)&oLoadLibraryExA, "LoadLibraryExA");
    ok &= hooks::create((void*)GetProcAddress(kb, "LoadLibraryExW"), (void*)hkLoadLibraryExW,
                        (void**)&oLoadLibraryExW, "LoadLibraryExW");
    ok &= hooks::create((void*)GetProcAddress(kb, "FreeLibrary"), (void*)hkFreeLibrary,
                        (void**)&oFreeLibrary, "FreeLibrary");
    return ok;
}
} // namespace qol::loader
