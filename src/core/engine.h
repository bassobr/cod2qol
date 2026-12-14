#pragma once
// Typed access to CoD2SP_s.exe (Steam 1.3) engine functions and structures.
// All functions are cdecl. Addresses: addresses_steam13.h / docs/RE_NOTES.md.
#include "core/addresses_steam13.h"
#include <cstdint>

namespace qol::engine {

enum DvarType : uint8_t {
    DVAR_BOOL = 0, DVAR_FLOAT = 1, DVAR_VEC2 = 2, DVAR_VEC3 = 3, DVAR_VEC4 = 4,
    DVAR_INT = 5, DVAR_ENUM = 6, DVAR_STRING = 7, DVAR_COLOR = 8,
};

// Flag values as used by the engine itself for its own dvars.
enum DvarFlags : uint16_t {
    DVAR_ARCHIVE = 0x0001,
    DVAR_ROM = 0x0040,
    DVAR_CODE = 0x1000,  // set on (almost) every engine-registered dvar
};

union DvarValue {
    bool enabled;
    int integer;
    float value;
    const char* string;
    const float* vector;
};

struct dvar_t {
    const char* name;      // +0x00
    uint16_t flags;        // +0x04
    uint8_t type;          // +0x06
    uint8_t modified;      // +0x07
    DvarValue current;     // +0x08
    DvarValue latched;     // +0x0C
    DvarValue reset;       // +0x10
    int32_t domainMin;     // +0x14 (enum: string count)
    int32_t domainMax;     // +0x18 (enum: const char** strings)
    dvar_t* next;          // +0x1C
    dvar_t* hashNext;      // +0x20
};
static_assert(sizeof(dvar_t) == 0x24, "dvar_t layout");

using Com_Printf_t = void (*)(const char* fmt, ...);
using Cmd_AddCommand_t = void (*)(const char* name, void (*fn)());
using Dvar_FindVar_t = dvar_t* (*)(const char* name);
using Dvar_RegisterBool_t = dvar_t* (*)(const char* name, bool value, uint16_t flags);
using Dvar_RegisterInt_t = dvar_t* (*)(const char* name, int value, int min, int max, uint16_t flags);
using Dvar_RegisterFloat_t = dvar_t* (*)(const char* name, float value, float min, float max, uint16_t flags);
using Dvar_RegisterString_t = dvar_t* (*)(const char* name, const char* value, uint16_t flags);
using Dvar_RegisterEnum_t = dvar_t* (*)(const char* name, const char** values, int defaultIndex, uint16_t flags);

inline const auto Com_Printf = reinterpret_cast<Com_Printf_t>(addr::Com_Printf);
inline const auto Cmd_AddCommand = reinterpret_cast<Cmd_AddCommand_t>(addr::Cmd_AddCommand);
inline const auto Dvar_FindVar = reinterpret_cast<Dvar_FindVar_t>(addr::Dvar_FindVar);
inline const auto Dvar_RegisterBool = reinterpret_cast<Dvar_RegisterBool_t>(addr::Dvar_RegisterBool);
inline const auto Dvar_RegisterInt = reinterpret_cast<Dvar_RegisterInt_t>(addr::Dvar_RegisterInt);
inline const auto Dvar_RegisterFloat = reinterpret_cast<Dvar_RegisterFloat_t>(addr::Dvar_RegisterFloat);
inline const auto Dvar_RegisterString = reinterpret_cast<Dvar_RegisterString_t>(addr::Dvar_RegisterString);
inline const auto Dvar_RegisterEnum = reinterpret_cast<Dvar_RegisterEnum_t>(addr::Dvar_RegisterEnum);

using Menus_FindByName_t = void* (*)(void* dc, const char* name);
using Menus_Open_t = void (*)(void* dc, void* menu);
inline const auto Menus_FindByName = reinterpret_cast<Menus_FindByName_t>(addr::Menus_FindByName);
inline const auto Menus_Open = reinterpret_cast<Menus_Open_t>(addr::Menus_Open);

inline void Cbuf_AddText(const char* text) {
    // Engine-specific convention: text in EAX; preserves EBX/ESI/EDI.
    uintptr_t fn = addr::Cbuf_AddText;
    __asm__ volatile("call *%1" : "+a"(text) : "r"(fn) : "ecx", "edx", "memory", "cc");
}

// Same as the console's "set name value" (creates the dvar if needed).
inline void Dvar_SetCommand(const char* name, const char* value) {
    uintptr_t fn = addr::Dvar_SetCommand;
    __asm__ volatile(
        "push %%ebx\n\t"
        "push %%edi\n\t"
        "mov %%eax, %%edi\n\t"
        "mov %%edx, %%ebx\n\t"
        "call *%%ecx\n\t"
        "pop %%edi\n\t"
        "pop %%ebx\n\t"
        : "+a"(name), "+d"(value), "+c"(fn)
        :
        : "memory", "cc");
}

inline int Sys_Milliseconds() { return reinterpret_cast<int (*)()>(addr::Sys_Milliseconds)(); }

enum SysEventType { SE_NONE = 0, SE_KEY = 1, SE_CHAR = 2 };

// Sys_QueEvent: usercall EAX = time, then cdecl (type, value, value2, ptrLength, ptr).
void Sys_QueEvent(int time, int type, int value, int value2);  // engine.cpp

// G_SightTrace: hit = 0 when the line start->end is clear (engine.cpp thunk).
int SightTraceHit(const float* start, const float* end, int passEnt, int passEnt2, int mask);

inline int KeyCatchers() { return *reinterpret_cast<int*>(addr::keyCatchers); }

inline int Cmd_Argc() { return *reinterpret_cast<int*>(addr::cmd_argc); }
inline const char* Cmd_Argv(int i) {
    return i < Cmd_Argc() ? reinterpret_cast<const char**>(addr::cmd_argv)[i] : "";
}

inline void Menu_Close(void* dc, void* menu) {
    uintptr_t fn = addr::Menu_Close;
    __asm__ volatile(
        "push %%esi\n\t"
        "mov %%ecx, %%esi\n\t"
        "call *%%edx\n\t"
        "pop %%esi\n\t"
        : "+a"(menu), "+c"(dc), "+d"(fn)
        :
        : "memory", "cc");
}

inline bool UI_CloseMenu(const char* name) {
    void* dc = reinterpret_cast<void*>(addr::uiDC);
    void* menu = Menus_FindByName(dc, name);
    if (!menu) return false;
    Menu_Close(dc, menu);
    return true;
}

// Opens a main-menu UI menu by name (menuDef name). Returns false if unknown.
inline bool UI_OpenMenu(const char* name) {
    void* dc = reinterpret_cast<void*>(addr::uiDC);
    void* menu = Menus_FindByName(dc, name);
    if (!menu) return false;
    Menus_Open(dc, menu);
    return true;
}

} // namespace qol::engine
