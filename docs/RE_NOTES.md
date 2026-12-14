# Reverse-engineering notes – CoD2SP_s.exe (Steam, 1.3)

Every address cod2qol hooks or patches, and what was found there. Game build: Steam release, version.inf
ExtVersion=1.3 QA=4216. Test devices: Steam Deck OLED (Proton) and ROG Xbox Ally X (Windows 11).

## Identity
| File | SHA-256 | PE timestamp | SizeOfImage | Notes |
|---|---|---|---|---|
| CoD2SP_s.exe | ab17a89c…062281 | 0x442CA3F7 | 0x018CA000 | **packed** (entropy 7.99, imports only LoadLibraryA/GetProcAddress/VirtualAlloc/VirtualFree). Not SteamStub. |
| CoD2SP_s.unpacked.exe (our dump) | f59efff4…fe6356 | – | – | written by cod2qol dumper at gfx dll load |
| gfx_d3d_x86_s.dll | 5b364adc…a584 | 0x4456A390 (export dir 0x4456A389) | 0x00763000 | not packed, base 0x10000000, has .reloc (relocated at runtime, seen @0x10D70000 under Proton) |
| mss32.dll (Miles) | 7855b8fb…60ea | 0x3E76732B | 0x00064000 | 364 named exports, all forwarded by our proxy |

## Runtime facts (Proton 11.0-3, Deck)
- mss32.dll proxy loads from game dir **without WINEDLLOVERRIDES**. DllMain runs after unpack (exe's real IAT is resolved by the stub).
- Real IAT at 0x56A000..0x56A444 (names applied in REA as imp_*). Copy of import names at ~0x596D00.
- Load order: d3d9 → steam.dll → steamclient → gfx_d3d_x86_s.dll → miles/*.m3d/*.asi/*.flt → **DSOUND.DLL via LoadLibraryW** (redirect point for DSOAL).
- No DirectInput, no joystick API: mouse = GetCursorPos/SetCursorPos. Controller input must be injected completely.
- Timing: timeGetTime (+ timeBeginPeriod), Sleep, QPC present.
- Only German localized iwds installed on the Deck (Steam language = German): localized_german_iw00..11.iwd.

## Functions (exe)
| Name | Address | Notes |
|---|---|---|
| Com_Frame | 0x42ED20 | limiter: minMsec = 1000/com_maxfps (int), busy loop `Sleep(0)` until Sys_Milliseconds delta >= minMsec; reads dvar ptr at 0x42ED57 (`mov eax,[0x74A910]`) |
| Sys_Milliseconds | 0x42CFB0 | |
| Com_ModifyMsec | 0x42EB70 | takes msec |
| Com_Printf | 0x42C130 | (fmt, ...) cdecl |
| Com_Error | 0x42C7F0 | (code, fmt, ...) |
| Cmd_AddCommand | 0x41BB00 | (name, func) cdecl; cmd_function_t 0x14 bytes, list head 0x6B2E18 |
| Cmd_AddServerCommand | 0x41B310 | |
| Cmd_RemoveCommand? | 0x41BB80 | (name) – to verify |
| Dvar_FindVar | 0x431260 | (name) cdecl |
| Dvar_Reregister | 0x431BF0 | (dvar, name, type, flags, value, min, max) |
| Dvar_RegisterNew | 0x431D00 | (name, type, flags, value, min, max) cdecl; max 0x500 dvars |
| CopyString | 0x426830 | |
| Com_Init | 0x42E240 | order: Cmd_Init … Com_InitDvars (0x42DF10) … com_introPlayed check → "cinematic atvi" … "Common Initialization Complete" |
| Com_InitDvars | 0x42DF10 | registers com_* dvars; **cod2qol registration hook** |
| Dvar_RegisterBool | 0x431F60 | (name, bool, flags) |
| Dvar_RegisterInt | 0x431FC0 | (name, value, min, max, flags) |
| Dvar_RegisterFloat | 0x432020 | (name, value, min, max, flags) |
| Dvar_RegisterString | 0x432260 | (name, value, flags) |
| Dvar_RegisterEnum | 0x4322C0 | (name, const char** NULL-terminated, defaultIndex, flags) |
| Cbuf_AddText | 0x41AFC0 | **usercall EAX = text** |
| Cbuf_InsertText? | 0x41B020 | usercall EAX – to verify |
| cmd_argc / cmd_argv | 0x6C0280 / 0x6BB680 | int / const char*[] |
| Key_StringToKeynum | 0x40B880 | usercall EDI = string |
| keys[] | 0x5D2730 | 12 bytes per key, binding char* at +0 (to verify) |
| SEH_StringEd_GetString | 0x498A20 | **usercall EAX = ref (no '@') → EAX text/NULL**; hooked for @COD2QOL_* |
| .str line parser | 0x498340 | stores every LANG_ line → last one wins |
| Menus_FindByName | 0x4C7EF0 | (UiContext*, name); dc+0x12C menuCount, dc+0x2C menus[], menu+0xC0 name |
| Menus_Open | 0x4CB760 | (UiContext*, menu) |
| Menu_Close | 0x4C7F90 | **usercall EAX = menu, ESI = UiContext**; dc+0x170 openMenuCount, dc+0x130 menuStack[] |
| menu script commands | table 0x5A4DB8 | {name, handler}: open 0x4C81F0, close 0x4C8240, setdvar 0x4C8A10, exec 0x4C8AF0 … |

## Data
| Name | Address | Notes |
|---|---|---|
| dvar pool | 0x7809D0 | 0x24 bytes each: +0 name, +4 flags u16, +6 type u8, +7 modified, +8 current, +0xC latched, +0x10 reset, +0x14 min, +0x18 max, +0x1C next(sorted), +0x20 hashNext |
| dvar count | 0x780584 | |
| com_maxfps (dvar*) | 0x74A910 | type 5 (int), flags 0x1001, range 0..1000 |
| com_introPlayed (dvar*) | 0x74A920 | bool; checked in Com_Init after Com_InitDvars |
| UiContext main menus | 0x10FEC30 | cgame/HUD context: 0xF48B60 |
| language table | 0x5A4BA0 | {name, available} ×15: english, french, german, italian, spanish, british, russian, polish, korean, taiwanese, japanese, chinese, thai, leet, czech. "available" = localized_<lang>_*.iwd found |
| loc_language | | int 0..14, flags 0x1021 |
| dvar types | | 0 bool, 1 float, 2 vec2, 3 vec3, 4 vec4, 5 int, 6 enum, 7 string, 8 color (to confirm 0/1/6/8) |
| dvar flags | | 0x1 archive, 0x4000 user-created (name copied) |

## Display / FOV (phase 2)
| Name | Address | Notes |
|---|---|---|
| R_RegisterModes (gfx) | RVA 0x12470 | r_mode enum = adapter modes ≥640x480 (max 256); Deck/gamescope reports 14 modes up to 1280x800 |
| R_CreateWindow (gfx) | RVA 0x12AC0 | usercall ESI=parms; fullscreen WS_POPUP+TOPMOST, windowed 0xC80000; class "CoD2"; runs **before** R_SetVidConfig |
| R_SetVidConfig (gfx) | RVA 0x11670 | usercall EAX=parms; aspect auto → nearest of 4:3/16:10/16:9 (**ultrawide capped at 16:9**); pixelFactor = h*aspect/w |
| window parms | | +4 refresh, +8 fullscreen u8, +0xC x, +0x10 y, +0x14 w, +0x18 h, +0x20 aaSamples |
| gfx vidConfig | RVA 0x1D4CA8 | w, h, refresh, fullscreen, aspect(+0x10), pixelFactor(+0x14); client copy at 0x617E1C |
| gfx engine import table | RVA 0x1D4A40.. | Dvar_RegisterBool/Int/Float/…/Enum(+0x10), Com_Printf … |
| CG_CalcFov | 0x4AE8C0 | fov_y = 2atan(0.75·tan(cg_fov/2)), fov_x = 2atan(aspect·0.75·tan(cg_fov/2)) → **Hor+**, cg_fov = 4:3 fov |
| CG_GetViewFov | 0x4AE7B0 | cg_fov or ADS lerp |
| cg_fov | 0x1040C6C | float 1..160 default 80, flags 0x1400; registered by cgame at level load |
| ScrPlace_SetupViewport | 0x440B70 | ScreenPlacement @0x793940: scale4:3 x, scale y, scaleFull x/y, realAdjustableMin x (+0x44) |
| ScrPlace_ApplyRect | 0x440E60 | horz modes: 0 centred 4:3, 1 left, 2 centre, 3 right, 4 fullscreen(stretch), 5 noscale, 6 to640, 7 centre-safe |
| letterbox viewport | 0x49E330 | fits content aspect into screen (cinematics) |
| UI menu limits | 0x4D0276 / 0x4D382A | **64 menuDefs per UiContext**, 128 global. Stock SP main menu uses 54, a level adds ~7 → mods may add at most ~2 menuDefs |
| vid_restart | | **unloads + reloads gfx_d3d_x86_s.dll** (same base) – hooks into it must be re-created |
| com_introPlayed | | read at 0x42DEEA and 0x42E7D5; profile config (exec'd after Com_InitDvars, before R_Init/intro) stores "0" |

## Frame rate (phase 3)
| Name | Address | Notes |
|---|---|---|
| Com_Frame limiter | 0x42ED20 | minMsec = 1000/com_maxfps (int), Sleep(0) spin; com_maxfps ≤ 0 → waits 1 ms tick only. cod2qol patches the dvar read at 0x42ED57 to a constant-0 dvar and paces with QPC + high-res waitable timer |
| Com_ModifyMsec | 0x42EB70 | timescale/fixedtime, clamps msec to 1..5000 – no fps limits |
| Com_Quit_f | 0x42C9B0 | "quit" handler; dvars still intact (strings are cleared later during shutdown) |

Measurements on the Steam Deck OLED (moscow, 1280x800, 10 s each):

| limiter | target | result | 1% low | stddev | CPU |
|---|---|---|---|---|---|
| stock com_maxfps 60 | 60 | 62.50 fps (16 ms steps) | 59.9 | 0.285 ms | 119% |
| cod2qol | 60 | 60.00 fps | 60.0 | 0.000 ms | 43% |
| stock com_maxfps 90 | 90 | 90.01 fps | 79.3 | 0.491 ms | 128% |
| cod2qol | 90 | 90.00 fps | 89.9 | 0.005 ms | 122% |

gamescope caps presentation at the panel refresh (90 Hz OLED) regardless of r_swapInterval; Wine reports 60 Hz,
the real range is in STEAM_DISPLAY_REFRESH_LIMITS ("45,90"). >90 fps must be verified on the Ally X (120 Hz).

## Sound / EAX (phase 4)
| Name | Address | Notes |
|---|---|---|
| S_OpenMiles3DProvider | 0x49EBD0 | cdecl(const char* name), AL = verbose; caller 0x49EF97 passes mss_3d_provider->current; falls back to "Miles Fast 2D Positional Audio" |
| mss_3d_provider (dvar*) | 0xF489E0 | latched string; stock menu offers EAX 3 / EAX 2 / EAX / Miles 2D |
| Dvar_SetCommand | 0x4330B0 | usercall EDI = name, EBX = value (core of "set") |
| Miles DirectSound load | | LoadLibraryW("DSOUND.DLL") after the miles/*.m3d providers |

Findings:
- LoadLibraryExA forwards to LoadLibraryExW internally – a redirecting hook on both must pass the forwarded call through (else infinite recursion / silent stack overflow) but still handle loads nested in DllMain (DSOAL loads dsoal-aldrv.dll there).
- Wine/Proton loads its builtin dsound for any file named dsound.dll, even from a full path → DSOAL ships as dsoal-dsound.dll.
- DSOAL/OpenAL Soft read DSOAL_*/ALSOFT_* via the UCRT environment copy → set with _putenv_s as well.
- Verified on Deck: "using 3D provider 'Creative Labs EAX 3 (TM)'", OpenAL Soft exposes EAX5.0 + ALC_EXT_EFX, Miles creates 16 DSBCAPS_LOCHARDWARE|CTRL3D buffers and sets DSPROPSETID_EAX30_ListenerProperties ENVIRONMENT plus per-buffer EAX30 room/occlusion properties. HRTF via alsoft.ini "stereo-encoding = hrtf" (built-in HRTF).

## Input (phase 5)
| Name | Address | Notes |
|---|---|---|
| key name table | 0x59A0E0 | {name, keynum}; AUX1..AUX16 = 207..222 (no JOY keys) – used for pad buttons |
| keys[] | 0x5D272C | 12 bytes per key: +0 down, +4 binding (char*) → binding = *(char**)(0x5D2730 + k*12) |
| Sys_QueEvent | 0x4500D0 | usercall EAX = time; (type, value, value2, ptrLen, ptr); SE_KEY = 1; WndProc 0x452164 |
| Com_EventLoop | 0x42CFB8 | SE_KEY → CL_KeyEvent 0x40C0E0 |
| keyCatchers | 0x617F04 | 0 in game, 0x1 console, 0x8 UI (main menu) |
| CL_CreateCmd | 0x409DA0 | AdjustAngles 0x409400, buttons 0x409AF0, KeyMove 0x409500, MouseMove 0x409720 (EDI=cmd), FinishMove 0x409D00 (EBX=cmd) |
| cl.viewangles | 0x621584 | float pitch, yaw (degrees; yaw decreases turning right) |
| mouse accum | 0x621538/0x621540 | dx[2], dy[2], index 0x621548 |
| cl frame msec | 0x617D90 | int |
| cgame sensitivity | 0x621564 | float, fov_x/cg_fov (1.13 at 16:10, smaller while zoomed) |
| usercmd_t | | +0x0C angles, +0x18 forwardmove s8, +0x19 rightmove s8 |

Deck/Proton: SDL3 sees the built-in controller via HIDAPI ("Steam Deck Controller", 28DE:1205); no gyro sensor
exposed there. Steam's default config for CoD2 is controller_neptune_gamepad_fps (gyro → mouse), which does
not emulate keyboard keys, so there is no double input.

## Button prompts (phase 6)
- Key display names are localized references "KEY_<name>" (key.str, e.g. KEY_AUX9) – the SEH_StringEd_GetString hook answers KEY_AUX1..16 with controller labels.
- Hint texts contain "[[{command}]]" (e.g. moscow_platform.str USE_TO_FIRE "Press [[{+attack}]] to fire."); the inner "[{cmd}]" is replaced by the engine with the first bound key. The engine helper Key_GetKey (0x40BAB0, EBX = binding) is dead code; cgame/UI walk keys[] themselves (UI bind list 0x4CD7B0.., CL helpers 0x40FF20/0x40FF40 via import table). cod2qol substitutes "[{cmd}]" in the GetString result instead when the gamepad was used last.
- Real keyboard/mouse key events are told apart from injected ones in a Sys_QueEvent hook.

## Windows specifics (ROG Ally X, Win 11)
- Binaries identical to the Deck (same SHA-256). Main-thread stack ~250 KB.
- On Windows, lstrcmpiA / WideCharToMultiByte can load DLLs (NLS) on first use: calling them inside a LoadLibrary hook recursed until stack overflow → loader callbacks use namesEqual() and a per-thread busy guard.
- AMD 890M exposes VSR modes up to 3840x2160; 800x600 is not a native mode there.
- Frame pacing: 120/144/240 exact, unlimited ~390 fps; jump height (jump_height 39) identical at 60/120/250/333 fps.

## Key names in hints
- CL_GetKeyBindingNames 0x4CDB30 (cdecl: command, out[2][128] -> count): the first two keys of a command, from the
  controls-menu binding table. Two callers:
  - GScr_GetKeyBinding 0x4ECD60 (script `getKeyBinding()`, call at 0x4ECDAA). Scripts take `["key1"]` (demolition and
    decoytown/libya binoculars, rhine, toujane_ride, duhoc rope/thermite, downtown_sniper) or test `["count"]` to pick
    a text variant (moscow_str, hill400_defend_str).
  - 0x4CDBF0 (usercall ECX = command, ESI = out[256], call at 0x4CDBFE): "key1 KEY_OR key2" for the engine's HUD
    prompts (PLATFORM_PICKUPNEWWEAPON, PLATFORM_HOLD_BREATH, PLATFORM_MANTLE, use prompts; callers 0x4A3769..0x4AA009).
- cod2qol redirects both calls: with the pad in use the script gets the pad name as key1 (keyboard key as key2), the HUD
  only the pad name. Movement commands (+forward/+back/+moveleft/+moveright) are named by their stick (qol_padSticks).
- Texts without a command placeholder (moscow: USE_TO_LOOK_AROUND "[MOUSE]", USE_TO_MOVE / MOVE_* with WASD,
  TOGGLE_ADS when LT holds) are replaced by cod2qol texts while the pad is in use (glyphs::padText).
- Not changed: `weaponslot grenade` (_load.gsc, CoD 1 leftover), `cycleoffhand` (moscow SWITCH_GRENADES, unbound in the
  default keyboard config as well), multiplayer strings.

## Renderer restart and the render thread
- Sys_SpawnRenderThread 0x44C9E0: CreateThread(0x44C9B0, backend function of the renderer); the handle (0x825A64) is
  never joined or closed, and the thread is started only once: vid_restart unloads gfx_d3d_x86_s.dll and loads it
  again while the thread stays in the old backend loop. Same address: it runs on in the new, identical code. Another
  address (a lower free region appeared, e.g. from released D3D memory): it runs into unmapped memory - crash at
  old base + 0x243D9 / 0x343D9 (also without the mod; ending the thread instead leaves the game without a backend and
  it hangs).
- cod2qol keeps the renderer at its address: the old range is reserved after the unload, and right before the reload
  every other free region the DLL would fit into is reserved for the moment of the load (src/render/display.cpp,
  pinGfx). Test: cod2qol/test_gfxbase.flag + `qol_test_regfxbase` frees a low block before a vid_restart.

## Menu files patched at load time
| Name | Address | Notes |
|---|---|---|
| FS_ReadFile | 0x41D800 | cdecl int (name, void** buffer); -1 when missing |
| FS_FreeFile | 0x41D8C0 | cdecl (buffer) |
| LoadScriptFile | 0x43B1F0 | cdecl script_t* (name) - the menu parser's (precompiler) file loader; every .menu goes through it |
| UI_LoadMenus | 0x4D3A80 | reads ui/menus.txt itself (FS_FOpenFileRead + FS_Read into 0x11082E0, max 0x8000), then UI_ParseMenu 0x4D3860 (usercall EAX = file) per loadMenu - not through LoadScriptFile |
| LoadScriptMemory | 0x43B2D0 | usercall EAX = name, ECX = length; cdecl (text) - copies the text into a new script_t |
- cod2qol hooks LoadScriptFile: ui/options.menu and ui/options_graphics.menu are read from the game's own files,
  patched in memory (src/ui/menu_patch_text.cpp) and handed to LoadScriptMemory; if a file does not look as expected
  it is loaded unchanged. The mod's own menu (qol_options) is appended to options.menu as a further menuDef (a .menu
  file may hold several), so menus.txt is not touched and no game file or .iwd is shipped.

## Graphics menu lock (1.3.1)
- Item dvar tests: item+0x2C4 dvar name, +0x2CC value list, +0x2D0 flags (1 enable, 2 disable, 4 show,
  8 hide), checked by 0x4D4070. One list per item; lists with more than one value did not evaluate as
  expected in practice -> single values only. disableDvar keeps an item from getting focus but multi/text
  items ignore the menu's disablecolor -> the patched menu uses greyed duplicates (showDvar + disableDvar
  with the same single value) next to the normal items.
- Multi items show nothing for values outside their dvarFloatList (r_dlightlimit 16/32, r_aasamples 8).

## Graphics override (1.3)
- options_graphics.menu: ui_* mirrors applied on "Apply": picmip/bump/spec 3..0 (Extra = 0), texture mode,
  r_aaSamples 1/2/4, r_dlightLimit 0/2/4/8, ui_lod -> r_lodScale 4/2/1 + r_lodBias -200/-100/0 (0 = most
  detail!), ui_zfeather -> r_zFeather + r_depthPrepassModels, ai_corpseCount 3..64. r_glow / r_distortion
  are in no menu (engine default 1).
- gfx RVA 0xB20C: "push 4" = r_aaSamples max in R_RegisterDvars (flags 0x2021); raised to 8 at load.
- r_aaAlpha: off / dither (fast) / supersample (nice); r_anisotropy 2..16.
- r_highLodDist / medium / low / lowest (cheat, 0x2080): gfx 0x10022210 (per frame) passes them to the exe's
  per-LOD test distance (-1 = off); r_forceLod overrides.
- vid_restart unregisters renderer dvars (type 7, flag 0x4000) before the gfx dll reloads; R_Init registers
  them again from those strings -> set them at gfx load, cheat-protected ones directly after registration.
- Dvar_WriteVariables 0x434270 (cdecl file): "seta" from the latched value; Dvar_ValueToString 0x42FE80
  (ECX = dvar, DvarValue). Dvar types: 0 bool, 1 float, 5 int, 6 enum, 7 string.

## Weapon kick (1.2.3)
- weaponDef view kick: ads 0x4A0 pitchMin, 0x4A4 pitchMax, 0x4A8 yawMin, 0x4AC yawMax, 0x4B0 centerSpeed;
  hip 0x4E8..0x4F8; gun kick (model) ads 0x480.., hip 0x4C8..; autoAimRange 0x24C, lockonAimRange 0x258/0x25C.
- BG_WeaponFireRecoil 0x4DFEA0: usercall EDI = ps, EBX = cg.kickAVel 0xF798BC (set per shot), cdecl
  (float* gunKickSpeed 0xF79934, +=); called from 0x4B787D.
- CG kick integration 0x4ADE00: kickAVel braked by ViewKickCenterSpeed into cg.kickAngles 0xF798C8, which is
  added to the camera (0xF79190) and subtracted from the gun model (0x4B64BC). cl.viewangles never change -
  measured: no aim climb during sustained fire. Visible kick ~ speed^2 (Light 0.74 -> 67 %, Strong 0.58 -> 51 %
  with sqrt scaling of the speed).
- 360 version: reviews describe LT locking onto the nearest enemy (aim assist), no recoil comparison found.

## Aiming (1.2.2)
- cg.predictedPlayerState.fWeaponPosFrac at 0xF709A0 (0 hip .. 1 ADS; read by CG_DrawCrosshair 0x4BD760).
- "+speed"/"-speed" is the game's hold-to-aim command (options_shoot "Aim down the sight"); "toggleads" toggles.
  A toggleads pair for hold mode desyncs when one is ignored during a reload.

## Pregame screen (1.2.1)
- ui/pregame.menu: one invisible full-screen button "butn", action { uiScript playerstart }; prompt texts
  MENU_CLICK_TO_START_THE_MISSION / MENU_CLICK_TO_CONTINUE (looked up every frame).
- Item_Action 0x4CB460: Item_RunScript(dc, item, item+0x2B0) - pad_menu runs butn's action on A / Start.

## Xbox 360 control layouts (1.2)
- menu.str (all PC languages checked: german pack) still holds the console option strings:
  MENU_THUMBSTICK_LAYOUT, MENU_BUTTON_LAYOUT, MENU_CLASSIC, MENU_LEFTY, MENU_FINEST_HOUR, MENU_DIVER,
  MENU_SOUTHPAW, MENU_LEGACY, MENU_LEGACY_SOUTHPAW, MENU_CONTROLLER_VIBRATION.
- 360 manual (archive.org, xbox-360-marketplace-game-manuals, "Call of Duty 2 (415607D1)"): Controls menu
  changes "stick and button layout, as well as look sensitivity and inversion"; preset contents not listed.
- iw_00.iwd developer cfgs (geoff/joel/mark/nate.cfg) bind BUTTON_*/DPAD_* of an early original-Xbox build
  (BLACK/WHITE buttons) - not the shipped 360 presets.
- Finest Hour (Xbox manual, archive.org xboxmanual_Call_of_Duty_Finest_Hour): Y jump, A melee, X grenade /
  inventory item, White reload, Black use, RT fire, LT aim, D-pad weapon switch / items / lean (with ADS).

## Menus with a controller only (1.1)
| Name | Address | Notes |
|---|---|---|
| Menu_HandleKey | 0x4CBC70 | cdecl (dc, menu, key, down); TAB/DOWN/RIGHT next item, UP/LEFT prev, ENTER item action or start editing (sets 0x1CBAD88/0x1CBAD90), ESC onESC |
| Item_HandleKey | 0x4CB340 | focused item gets keys first; keyboard keys never need the cursor, mouse keys do |
| Item_ListBox_HandleKey | 0x4C9C60 | usercall EAX key, ECX item; (dc, force) - force=0 requires the cursor over the list -> call site 0x4CB3AA patched |
| Item_SetFocus | 0x4C9100 | refuses focus while the cursor is over another menu's item; type 0 items need the cursor |
| Menu_HandleMouseMove | 0x4CF6E0 | cdecl (dc, menu, x, y); clears all item focus when the cursor is outside the menu rect; also called by Menu_SetNextCursorItem 0x4CB560 |
| UI_MouseEvent | 0x4C6470 | usercall EAX dx, EDX dy; cursor ints at dc+0xC/+0x10 (0..640/0..480); from CL_MouseEvent 0x4096D0 |
| Item_TextField_HandleKey | 0x4CA820 | chars as key\|0x400, 8 = backspace; ENTER runs 'accept' and stops editing, ESC stops; overstrike flag 0x5D21D4 |
| Item_Bind_HandleKey | 0x4CE100 | waiting flag 0x1CBAD84: ESC cancels, 127 (backspace) clears, any other key binds |
| valid file chars | 0x43F670 | a-z A-Z 0-9 _ - (ITEM_TYPE_VALIDFILEFIELD = 16) |
| Item_RunScript | 0x4C8FF0 | cdecl (dc, item, script); listBoxDef +0x104 doubleClick |
| Menu_PaintAll | 0x4CFAC0 | cdecl (dc); dc+0x130 menu stack, dc+0x170 open count |
| UI_DrawText | 0x4C3790 | usercall ESI font; (text, maxChars, x, y, scale, color, style) |
| UI_DrawHandlePic | 0x4D4790 | (x, y, w, h, color, material), 640x480 virtual |
| UI assets | 0x1107440.. | white 0x1107440, bigfont 0x1107448, smallfont 0x110744C, consolefont 0x1107450, boldfont 0x1107454, font 0x1107458, extrabigfont 0x110745C |
| renderer text | 0x617BD8/DC/E0 | NormalizedTextScale(font, scale), TextWidth(text, max, font), TextHeight(font) |
| item/menu layout | | window name +0xC0, flags +0xE8 (4 visible, 2 focus); item type +0x270, dvar +0x2C0, cursorPos +0x2DC, typeData +0x2EC; menu items +0x27C, count +0x218, cursorItem +0x220 |

## Controller assist (0.10)
| Name | Address | Notes |
|---|---|---|
| actor pool | *(0x1C6051C) | 32 × 0x21A4: +0 gentity*, +4 sentient* (team at +4: 1 axis, 2 allies, 3 neutral), +0x25C alive, +0x2110 inUse |
| getaiarray | 0x4EC9F0 | iterates actors (first 0x4FE2C0 ESI=mask, next 0x4FE310 EAX=actor EDI=mask); team mask bits axis 0x2, allies 0x4, neutral 0x8 |
| gentity_t | | +0x08 number (u16), +0xDC origin, +0x13C health, +0x118 classname (script field table 0x56F4A8..) |
| G_SightTrace | 0x44C3C0 | usercall EBX=end, ESI=mins, EDI=maxs; (int* hit, start, passEnt, passEnt2, mask); sighttracepassed uses mask 0x280D803 |
| cg.refdef | 0xF79148.. | fov_x, fov_y, vieworg (0xF79150), viewaxis (0xF7915C); view angles 0xF79914 (pitch, yaw) |
| AI accuracy dvars | | ai_playerNearAccuracy 0.5 (≤800), ai_playerFarAccuracy 0.1 (≥2000) |
| player health | | player_healthEasy/Medium/Hard/Fu 500/275/165/115; player_deathInvulnerableTime 1000 ms |
| _gameskill.gsc | | xenonGame switches console values but also console paths in >20 scripts – not used |

## Dvars of interest
- exe: com_maxfps, cg_fov, r_mode, r_fullscreen, vid_xpos/ypos, in_mouse, sensitivity, m_pitch/m_yaw, cl_yawspeed/cl_pitchspeed, loc_language, loc_forceEnglish, ui_language, snd_* (snd_enable3D, snd_enableReverb, snd_khz …), **mss_3d_provider** (Miles 3D provider name → EAX).
- gfx dll: r_mode, r_aspectRatio, r_displayRefresh, r_swapInterval (vsync), r_aaSamples, r_anisotropy, r_lodScale/r_lodBias, r_zfar, r_picmip*, r_monitor.
- Sound strings: "using 3D provider '%s'", fallback "Miles Fast 2D Positional Audio".

## Checklist
- [x] Proxy entry point works on Proton (mss32 loaded from game dir)
- [x] How Miles loads dsound.dll → LoadLibraryW("DSOUND.DLL")
- [x] Dvar register/find, Cmd_AddCommand, Com_Printf
- [x] Com_Frame / com_maxfps limiter
- [x] Hook point for qol_* dvars: Com_InitDvars (before player profile config, which loads later via profile menu)
- [x] Localization: shipping localized_<lang>_*.iwd changes language detection → DLL serves @COD2QOL_* via SEH_StringEd_GetString hook
- [ ] r_mode enumeration, window creation, D3D present params (gfx dll)
- [ ] CG_CalcFov, cg_fov limits, viewmodel fov, r_aspectRatio handling
- [ ] 2D scaling (640x480 virtual), menu/HUD alignment, cinematics
- [x] CL_KeyEvent, key catchers, K_AUX* key table 
- [x] CL_CreateCmd / mouse move, usercmd layout
- [x] Binding substitution "[{+cmd}]" in hint strings (done in the GetString result)
- [ ] R_AddCmdDrawText, R_AddCmdDrawStretchPic, Material_RegisterHandle
- [x] Sound init: mss_3d_provider values, EAX provider via DSOAL
- [x] Languages: 15 engine languages (see language table)
