#pragma once
#include <cstdint>

// Addresses / identity for CoD2SP_s.exe, Steam build of patch 1.3
// (version.inf QA=4216). Image base 0x400000 (no relocations).
// See docs/RE_NOTES.md for how each address was found.
namespace qol::addr {
// Identity of the (packed) on-disk PE header.
constexpr uint32_t kExpectedTimeDateStamp = 0x442CA3F7;
constexpr uint32_t kExpectedSizeOfImage = 0x018CA000;

// --- common ---
constexpr uintptr_t Com_Printf = 0x42C130;        // void(const char* fmt, ...)
constexpr uintptr_t Com_Error = 0x42C7F0;         // void(int code, const char* fmt, ...)
constexpr uintptr_t Com_Frame = 0x42ED20;         // void()
constexpr uintptr_t Com_Quit_f = 0x42C9B0;        // "quit" command handler (before engine shutdown)
constexpr uintptr_t Com_Frame_maxfpsRef = 0x42ED57;  // mov eax,[com_maxfps]  (A1 imm32)
constexpr uintptr_t Sys_Milliseconds = 0x42CFB0;  // int()
constexpr uintptr_t Cmd_AddCommand = 0x41BB00;    // void(const char*, void(*)())
constexpr uintptr_t Cbuf_AddText = 0x41AFC0;      // usercall: EAX = text
constexpr uintptr_t cmd_argc = 0x6C0280;          // int
constexpr uintptr_t cmd_argv = 0x6BB680;          // const char*[]

// --- localization ---
constexpr uintptr_t SEH_StringEd_GetString = 0x498A20;  // usercall: EAX = reference (no '@') -> EAX = text or NULL

// --- UI (menus) ---
constexpr uintptr_t uiDC = 0x10FEC30;             // UiContext for main menus (cgame HUD uses 0xF48B60)
constexpr uintptr_t Menus_FindByName = 0x4C7EF0;  // menuDef_t*(UiContext*, const char*)
constexpr uintptr_t Menus_Open = 0x4CB760;        // void(UiContext*, menuDef_t*)
constexpr uintptr_t Menu_Close = 0x4C7F90;        // usercall: EAX = menu, ESI = UiContext

// --- dvars ---
constexpr uintptr_t Dvar_FindVar = 0x431260;      // dvar_t*(const char*)
constexpr uintptr_t Dvar_Reregister = 0x431BF0;   // void(dvar_t*, name, type, flags, value, min, max)
constexpr uintptr_t Dvar_RegisterNew = 0x431D00;  // dvar_t*(name, type, flags, value, min, max)
constexpr uintptr_t Dvar_RegisterBool = 0x431F60;   // (name, bool, flags)
constexpr uintptr_t Dvar_RegisterInt = 0x431FC0;    // (name, value, min, max, flags)
constexpr uintptr_t Dvar_RegisterFloat = 0x432020;  // (name, value, min, max, flags)
constexpr uintptr_t Dvar_RegisterString = 0x432260; // (name, value, flags)
constexpr uintptr_t Dvar_RegisterEnum = 0x4322C0;   // (name, const char** list, defaultIndex, flags)
constexpr uintptr_t com_maxfps = 0x74A910;        // dvar_t**

// --- input ---
constexpr uintptr_t Sys_QueEvent = 0x4500D0;     // usercall EAX = time; (type, value, value2, ptrLength, ptr); SE_KEY = 1
constexpr uintptr_t CL_KeyEvent = 0x40C0E0;
constexpr uintptr_t CL_CreateCmd = 0x409DA0;
constexpr uintptr_t CL_FinishMove = 0x409D00;    // usercall EBX = usercmd_t*; copies cl.viewangles into the cmd
constexpr uintptr_t CL_MouseMove = 0x409720;     // usercall EDI = usercmd_t*
constexpr uintptr_t keyCatchers = 0x617F04;      // int; 0 = in game, bit 0x1 = console
constexpr uintptr_t BG_WeaponFireRecoil = 0x4DFEA0;  // usercall EDI=ps, EBX=cg.kickAVel (set); cdecl (float* gunKickSpeed, +=); weaponDef view kick hip 0x4E8.., ads 0x4A0..
constexpr uintptr_t cg_kickAngles = 0xF798C8;     // float[3] camera kick (added to the rendered view only)
constexpr uintptr_t cg_weaponPosFrac = 0xF709A0;  // float: aim-down-sight fraction (0 hip .. 1 ADS), cg.predictedPlayerState (CG_DrawCrosshair 0x4BD760)
constexpr uintptr_t cl_viewangles = 0x621584;    // float[2]: pitch, yaw (degrees)
constexpr uintptr_t cl_frameMsec = 0x617D90;     // int
constexpr uintptr_t cl_cgameSensitivity = 0x621564; // float, < 1 while zoomed (ADS/scope)
constexpr uintptr_t keyNames = 0x59A0E0;         // {const char* name, int keynum}[]
constexpr uintptr_t CL_GetKeyBindingNames = 0x4CDB30;  // cdecl (cmd, out[2][128]) -> count; first two keys of a command
constexpr uintptr_t GScr_GetKeyBinding_call = 0x4ECDAA;  // its call in the getKeyBinding() script builtin
constexpr uintptr_t CL_GetKeyBindingLocalized_call = 0x4CDBFE;  // its call in 0x4CDBF0 ("key1 or key2", HUD prompts)
constexpr uintptr_t keyBindings = 0x5D2730;      // keys[k]: 12 bytes, k*12 -> const char* binding (down flag at -4)
// usercmd_t: +0x0C angles[3] (int16 in int), +0x18 forwardmove (s8), +0x19 rightmove (s8)
// key numbers: AUX1..AUX16 = 207..222 (used for gamepad buttons)

// --- render backend thread (r_smp_backend) ---
constexpr uintptr_t renderThreadHandle = 0x825A64;  // HANDLE from Sys_SpawnRenderThread 0x44C9E0 (thread 0x44C9B0); never closed or joined by the game

// --- files / scripts (menus are patched while loading) ---
constexpr uintptr_t FS_ReadFile = 0x41D800;       // cdecl int (const char* name, void** buffer), -1 if missing
constexpr uintptr_t FS_FreeFile = 0x41D8C0;       // cdecl (void* buffer)
constexpr uintptr_t LoadScriptFile = 0x43B1F0;    // cdecl script_t* (const char* name) - the menu parser's file loader
constexpr uintptr_t LoadScriptMemory = 0x43B2D0;  // usercall EAX = name, ECX = length; cdecl (const char* text)

// --- config / graphics override ---
constexpr uintptr_t Dvar_WriteVariables = 0x434270;  // cdecl (int fileHandle): "seta name value" from each archived dvar's latched value
constexpr uintptr_t Dvar_ValueToString = 0x42FE80;   // usercall ECX = dvar; cdecl (DvarValue) -> const char*

// --- menu (ui_shared) internals for controller-only use ---
constexpr uintptr_t Menu_HandleKey = 0x4CBC70;     // cdecl (UiContext*, menuDef_t*, int key, int down)
constexpr uintptr_t Menu_PaintAll = 0x4CFAC0;      // cdecl (UiContext*)
constexpr uintptr_t Menu_HandleMouseMove = 0x4CF6E0;  // cdecl (UiContext*, menuDef_t*, float x, float y); clears item focus when the cursor is outside the menu
constexpr uintptr_t UI_MouseEvent = 0x4C6470;      // usercall EAX = dx, EDX = dy (real mouse movement, from CL_MouseEvent 0x4096D0)
constexpr uintptr_t Dvar_GetString = 0x4314B0;     // cdecl const char*(const char* name), "" if unknown
constexpr uintptr_t Item_RunScript = 0x4C8FF0;     // cdecl (UiContext*, itemDef_t*, const char* script)
constexpr uintptr_t ListBoxKeyCall = 0x4CB3AA;     // Item_HandleKey: push ecx(force=0); push edi; mov eax,ebx; mov ecx,esi; call 0x4C9C60
constexpr uintptr_t ListBoxKeyCallRet = 0x4CB3B5;  // add esp,8 after that call
constexpr uintptr_t Item_ListBox_HandleKey = 0x4C9C60;  // usercall EAX=key, ECX=item; cdecl (UiContext*, int force)
constexpr uintptr_t ui_editingField = 0x1CBAD88;   // int: a text field is being edited
constexpr uintptr_t ui_editItem = 0x1CBAD90;       // itemDef_t* being edited
constexpr uintptr_t ui_waitingForKey = 0x1CBAD84;  // int: bind item waits for a key
constexpr uintptr_t UI_DrawText = 0x4C3790;        // usercall ESI=font; cdecl (text, maxChars, x, y, scale, color*, style)
constexpr uintptr_t UI_DrawHandlePic = 0x4D4790;   // cdecl (x, y, w, h, color*, material)  (640x480 virtual)
constexpr uintptr_t ui_whiteMaterial = 0x1107440;  // "white"
constexpr uintptr_t ui_fontNormal = 0x1107458;     // "$font" (bigfont 0x1107448, smallfont 0x110744C)
constexpr uintptr_t re_TextWidth = 0x617BDC;       // int (*)(const char*, int maxChars, font)
constexpr uintptr_t re_NormalizedTextScale = 0x617BD8;  // float (*)(font, float scale)
constexpr uintptr_t re_TextHeight = 0x617BE0;      // int (*)(font)
// itemDef_t: +0xE8 window flags (0x4 visible, 0x2 focus), +0x270 type, +0x2C0 dvar name, +0x2DC cursorPos, +0x2EC typeData
// menuDef_t: +0x218 itemCount, +0x27C items; listBoxDef_t +0x104 doubleClick script; editFieldDef_t +0x10 maxChars

// --- AI / world (server side, same process in SP) ---
constexpr uintptr_t actorPool = 0x1C6051C;        // actor_t* (32 x 0x21A4): +0 gentity*, +4 sentient* (team at +4: 1 axis, 2 allies, 3 neutral), +0x25C alive, +0x2110 inUse (u8)
constexpr int actorCount = 32, actorSize = 0x21A4;
// gentity_t: +0x08 entity number (u16), +0xDC origin[3], +0x13C health
constexpr uintptr_t G_SightTrace = 0x44C3C0;      // usercall EBX = end, ESI = mins, EDI = maxs; cdecl (int* hit, float* start, passEnt, passEnt2, mask)
constexpr uintptr_t vec3_origin = 0x56CE9C;
constexpr uintptr_t cg_refdefViewOrg = 0xF79150;  // float[3] camera position
constexpr uintptr_t cg_refdefViewAngles = 0xF79914; // float pitch, yaw (rendered view)

// --- sound (Miles) ---
constexpr uintptr_t S_OpenMiles3DProvider = 0x49EBD0;  // cdecl(const char* name) + AL = verbose; caller passes mss_3d_provider->current
constexpr uintptr_t Dvar_SetCommand = 0x4330B0;        // usercall EDI = name, EBX = value ("set" command core)

// --- intro videos ---
constexpr uintptr_t com_introPlayed = 0x74A920;           // dvar_t**
constexpr uintptr_t introCheck1_imm = 0x42DEEB;           // A1 <imm32>      mov eax,[com_introPlayed]
constexpr uintptr_t introCheck2_imm = 0x42E7D7;           // 8B 15 <imm32>   mov edx,[com_introPlayed] (Com_Init)

// --- init ---
constexpr uintptr_t Com_Init = 0x42E240;
constexpr uintptr_t Com_InitDvars = 0x42DF10;     // registers com_* dvars; called once from Com_Init
// --- client / cgame (exe) ---
constexpr uintptr_t cls_vidConfig = 0x617E1C;     // width, height, refresh, fullscreen, aspectRatio(+0x10), pixelFactor(+0x14)
constexpr uintptr_t cg_fov = 0x1040C6C;           // dvar_t** (float 1..160, default 80 = 4:3 horizontal fov)
constexpr uintptr_t CG_CalcFov = 0x4AE8C0;        // fov_x = 2atan(aspect*0.75*tan(fov/2)), fov_y = 2atan(0.75*tan(fov/2))
constexpr uintptr_t cg_refdef_fovX = 0xF79148;    // float
constexpr uintptr_t cg_refdef_fovY = 0xF7914C;    // float
constexpr uintptr_t cg_aspect = 0xF56A90;         // cgs copy of vidConfig aspect

// --- gfx_d3d_x86_s.dll (RVAs; the DLL is relocated at load time) ---
namespace gfx {
constexpr uint32_t kTimeDateStamp = 0x4456A390;  // PE header (export dir says 0x4456A389)
constexpr uintptr_t R_SetVidConfig = 0x11670;     // usercall EAX = window parms
constexpr uintptr_t aaSamplesMaxPush = 0xB20C;     // R_RegisterDvars: "push 4" = r_aaSamples maximum (6A 04)
constexpr uintptr_t R_RegisterModes = 0x12470;    // builds r_mode / r_displayRefresh enums from adapter modes
constexpr uintptr_t R_CreateWindow = 0x12AC0;     // usercall ESI = window parms; fullscreen WS_POPUP|TOPMOST, windowed 0xC80000
// window parms: +0x04 refresh, +0x08 fullscreen (u8), +0x0C x, +0x10 y, +0x14 width, +0x18 height, +0x20 aaSamples
constexpr uintptr_t vidConfig = 0x1D4CA8;         // width, height, refresh, fullscreen, aspectRatio(+0x10), pixelFactor(+0x14)
constexpr uintptr_t r_mode = 0x1CE688;            // dvar_t**
constexpr uintptr_t r_aspectRatio = 0x1CE80C;     // dvar_t** enum: auto, standard, wide 16:10, wide 16:9
constexpr uintptr_t r_fullscreen = 0x1CE60C;      // dvar_t**
} // namespace gfx
} // namespace qol::addr
