#pragma once
#include <windows.h>

// LoadLibrary interception: logs every module load (diagnostics for Phase 0),
// lets feature modules react to gfx_d3d_x86_s.dll and redirect dsound.dll.
namespace qol::loader {
using OnLoad = void (*)(const char* name, HMODULE mod);
using Redirect = const char* (*)(const char* requested);  // return path or nullptr
// FreeLibrary: called before the module is released (before = true, image still mapped)
// and afterwards (before = false; stillLoaded tells whether the image survived).
using OnUnload = void (*)(HMODULE mod, bool before, bool stillLoaded);

bool install();
// ASCII case-insensitive compare without system calls - callbacks run inside
// LoadLibrary, and on Windows lstrcmpiA may itself load DLLs (recursion).
bool namesEqual(const char* a, const char* b);
void addOnLoad(OnLoad cb);
void addRedirect(Redirect cb);
void addOnUnload(OnUnload cb);
} // namespace qol::loader
