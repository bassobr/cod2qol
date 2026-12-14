// Phase 5: native gamepad support through SDL3.
//
// CoD2's PC build has no joystick code at all. We read the pad with SDL3 on
// the main thread (start of Com_Frame) and feed the engine:
//  - buttons as real key events (AUX1..AUX16, bindable like any key) via
//    Sys_QueEvent; while a menu has the keyboard, D-pad/stick/A/B become
//    arrow keys/ENTER/ESCAPE so menus are navigable
//  - analog movement and look in CL_FinishMove (usercmd forward/rightmove and
//    cl.viewangles), scaled like the mouse while aiming down sights
// A virtual SDL pad driven by console commands allows remote testing.
#include "input/gamepad.h"
#include "input/pad_assist.h"
#include "input/pad_menu.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include <SDL3/SDL.h>
#include <windows.h>
#include <cmath>
#include <cstdio>
#include <cstdlib>
#include <cstring>
#include <initializer_list>

namespace qol::gamepad {
namespace {
using namespace engine;

// ------------------------------------------------------------------ config
dvar_t* g_enabled = nullptr;    // qol_pad
dvar_t* g_sens = nullptr;       // qol_padSens      look speed multiplier
dvar_t* g_invert = nullptr;     // qol_padInvert    invert vertical look
dvar_t* g_deadzone = nullptr;   // qol_padDeadzone  radial stick deadzone
dvar_t* g_holdAds = nullptr;    // qol_padHoldAds   LT: hold (1) or toggle (0)
dvar_t* g_adsSens = nullptr;    // qol_padAdsSens   look speed while aiming down the sights
dvar_t* g_rumble = nullptr;     // qol_padRumble
dvar_t* g_gyro = nullptr;       // qol_padGyro      0 off, 1 always, 2 while aiming down sights
dvar_t* g_gyroSens = nullptr;   // qol_padGyroSens
dvar_t* g_status = nullptr;     // qol_padName (display only)

constexpr float kYawSpeed = 220.0f;    // deg/s at full deflection, sens 1
constexpr float kPitchSpeed = 160.0f;
constexpr float kTriggerDown = 0.35f, kTriggerUp = 0.25f;

// ------------------------------------------------------------------ keys
constexpr int K_TAB = 9, K_ENTER = 13, K_ESCAPE = 27, K_BACKSPACE = 127;
constexpr int K_UP = 154, K_DOWN = 155, K_LEFT = 156, K_RIGHT = 157;
constexpr int K_AUX1 = 207;

enum PadInput {  // index == AUX number - 1
    P_A, P_B, P_X, P_Y, P_LB, P_RB, P_LT, P_RT, P_BACK, P_START, P_LS, P_RS,
    P_DUP, P_DDOWN, P_DLEFT, P_DRIGHT, P_COUNT
};
const SDL_GamepadButton kSdlButton[P_COUNT] = {
    SDL_GAMEPAD_BUTTON_SOUTH, SDL_GAMEPAD_BUTTON_EAST, SDL_GAMEPAD_BUTTON_WEST, SDL_GAMEPAD_BUTTON_NORTH,
    SDL_GAMEPAD_BUTTON_LEFT_SHOULDER, SDL_GAMEPAD_BUTTON_RIGHT_SHOULDER, SDL_GAMEPAD_BUTTON_INVALID,
    SDL_GAMEPAD_BUTTON_INVALID, SDL_GAMEPAD_BUTTON_BACK, SDL_GAMEPAD_BUTTON_START,
    SDL_GAMEPAD_BUTTON_LEFT_STICK, SDL_GAMEPAD_BUTTON_RIGHT_STICK, SDL_GAMEPAD_BUTTON_DPAD_UP,
    SDL_GAMEPAD_BUTTON_DPAD_DOWN, SDL_GAMEPAD_BUTTON_DPAD_LEFT, SDL_GAMEPAD_BUTTON_DPAD_RIGHT,
};
// key while a menu/console has the keyboard (0 = send the AUX key)
const int kMenuKey[P_COUNT] = {K_ENTER, K_ESCAPE, 0, 0, 0, 0, 0, 0, K_TAB, K_ESCAPE, 0, 0,
                               K_UP, K_DOWN, K_LEFT, K_RIGHT};
// Button layouts (qol_padButtons). Order: A B X Y LB RB LT RT BACK START LS RS DUP DDOWN DLEFT DRIGHT.
// 0 Standard: the Xbox 360 version's default (manual: LS click binoculars/hold breath, RS click melee).
// 1 Finest Hour: the layout of Call of Duty: Finest Hour (Xbox manual): Y jump, A melee, X grenade,
//   White -> LB reload, Black -> RB use, D-pad weapon switch / item / lean. CoD2 actions without an
//   equivalent there (smoke, stance) take the remaining buttons.
constexpr int kButtonLayouts = 2;
const char* const kLayoutBind[kButtonLayouts][P_COUNT] = {
    {"+gostand", "+stance", "+usereload", "weapnext", "+smoke", "+frag", "+qol_ads", "+attack",
     "+scores", nullptr /* START = ESCAPE */, "+binoculars", "+melee_breath",
     "+activate", "toggleprone", "+leanleft", "+leanright"},
    {"+melee", "+stance", "+frag", "+gostand", "+reload", "+activate", "+qol_ads", "+attack",
     "+scores", nullptr, "+binoculars", "+holdbreath",
     "weapnext", "+smoke", "+leanleft", "+leanright"},
};

// ------------------------------------------------------------------ state
bool g_sdlReady = false, g_sdlFailed = false;
SDL_Gamepad* g_pad = nullptr;
SDL_JoystickID g_virtualId = 0;
SDL_Joystick* g_virtual = nullptr;
bool g_down[P_COUNT] = {};
int g_sentKey[P_COUNT] = {};  // key sent on press -> same key on release
float g_lx, g_ly, g_rx, g_ry, g_lt, g_rt;
dvar_t* g_sticks = nullptr;   // qol_padSticks: 0 default, 1 southpaw, 2 legacy, 3 legacy southpaw
dvar_t* g_buttons = nullptr;  // qol_padButtons: 0 standard (360), 1 finest hour
float g_gyroYaw = 0, g_gyroPitch = 0;   // accumulated degrees since the last usercmd
bool g_hasGyro = false;
// menu navigation with the left stick (auto-repeat)
int g_stickKey = 0;
int g_stickRepeatAt = 0;
bool g_adsActive = false;
Device g_lastDevice = Device::KeyboardMouse;
bool g_injecting = false;  // our own Sys_QueEvent calls
bool g_kbmSeen = false;    // keyboard/mouse used since the game started

bool inMenu() { return KeyCatchers() != 0; }

void sendKey(int key, bool down) {
    g_injecting = true;
    Sys_QueEvent(Sys_Milliseconds(), SE_KEY, key, down ? 1 : 0);
    g_injecting = false;
}

float axis(SDL_GamepadAxis a) {
    float v = float(SDL_GetGamepadAxis(g_pad, a)) / 32767.0f;
    return v < -1 ? -1 : (v > 1 ? 1 : v);
}

// Radial deadzone + quadratic response curve, keeps direction.
void shapeStick(float& x, float& y) {
    float dz = g_deadzone ? g_deadzone->current.value : 0.15f;
    float mag = std::sqrt(x * x + y * y);
    if (mag <= dz) { x = y = 0; return; }
    float n = (std::fmin(mag, 1.0f) - dz) / (1.0f - dz);
    float scale = (n * n) / mag;
    x *= scale;
    y *= scale;
}

void openPad(SDL_JoystickID id) {
    if (g_pad) return;
    g_pad = SDL_OpenGamepad(id);
    if (!g_pad) { QOL_LOG("gamepad: open %u failed: %s", unsigned(id), SDL_GetError()); return; }
    const char* name = SDL_GetGamepadName(g_pad);
    QOL_LOG("gamepad: connected '%s' (type %d, vid %04X pid %04X)", name ? name : "?", int(SDL_GetGamepadType(g_pad)),
            SDL_GetGamepadVendor(g_pad), SDL_GetGamepadProduct(g_pad));
    if (g_status) Dvar_SetCommand("qol_padName", name ? name : "?");
    g_hasGyro = SDL_GamepadHasSensor(g_pad, SDL_SENSOR_GYRO) && SDL_SetGamepadSensorEnabled(g_pad, SDL_SENSOR_GYRO, true);
    QOL_LOG("gamepad: gyro %s", g_hasGyro ? "available" : "not available");
    // handhelds (Steam Deck, Ally) and pad-only setups: prompts start in controller mode
    // until the keyboard or mouse is actually used
    if (!g_kbmSeen) g_lastDevice = Device::Gamepad;
}

void closePad() {
    for (int i = 0; i < P_COUNT; ++i)
        if (g_down[i]) { sendKey(g_sentKey[i], false); g_down[i] = false; }
    if (g_stickKey) { sendKey(g_stickKey, false); g_stickKey = 0; }
    SDL_CloseGamepad(g_pad);
    g_pad = nullptr;
    g_lx = g_ly = g_rx = g_ry = g_lt = g_rt = 0;
    if (g_status) Dvar_SetCommand("qol_padName", "-");
}

void openFirstPad() {
    int count = 0;
    SDL_JoystickID* ids = SDL_GetGamepads(&count);
    for (int i = 0; ids && i < count && !g_pad; ++i) openPad(ids[i]);
    SDL_free(ids);
}

bool initSdl() {
    if (g_sdlReady || g_sdlFailed) return g_sdlReady;
    SDL_SetHint(SDL_HINT_JOYSTICK_ALLOW_BACKGROUND_EVENTS, "1");
    if (!SDL_Init(SDL_INIT_GAMEPAD | SDL_INIT_HAPTIC | SDL_INIT_SENSOR)) {
        QOL_LOG("gamepad: SDL_Init failed: %s", SDL_GetError());
        g_sdlFailed = true;
        return false;
    }
    int v = SDL_GetVersion();
    QOL_LOG("gamepad: SDL %d.%d.%d initialised", SDL_VERSIONNUM_MAJOR(v), SDL_VERSIONNUM_MINOR(v),
            SDL_VERSIONNUM_MICRO(v));
    int count = 0;
    if (SDL_JoystickID* ids = SDL_GetGamepads(&count)) {
        for (int i = 0; i < count; ++i)
            QOL_LOG("gamepad: found #%d '%s' (type %d, %s)", i, SDL_GetGamepadNameForID(ids[i]),
                    int(SDL_GetGamepadTypeForID(ids[i])), SDL_IsJoystickVirtual(ids[i]) ? "virtual" : "device");
        SDL_free(ids);
    }
    g_sdlReady = true;
    openFirstPad();
    return true;
}

// Bind the AUX keys on a profile that has none of them bound yet.
const char* keyBinding(int key) {
    auto entry = reinterpret_cast<const char* const*>(addr::keyBindings + key * 12);
    return *entry;
}

void applyDefaultBinds(bool force) {
    if (!force)
        for (int i = 0; i < P_COUNT; ++i)
            if (const char* b = keyBinding(K_AUX1 + i); b && *b) return;  // profile already has pad binds
    int layout = g_buttons ? g_buttons->current.integer : 0;
    if (layout < 0 || layout >= kButtonLayouts) layout = 0;
    char cmd[128];
    for (int i = 0; i < P_COUNT; ++i) {
        if (!kLayoutBind[layout][i]) continue;
        snprintf(cmd, sizeof(cmd), "bind AUX%d \"%s\"\n", i + 1, kLayoutBind[layout][i]);
        Cbuf_AddText(cmd);
    }
    QOL_LOG("gamepad: button layout %d bindings applied%s", layout, force ? " (forced)" : "");
}

void handleButton(int i, bool down) {
    if (down == g_down[i]) return;
    g_down[i] = down;
    if (down) {
        g_lastDevice = Device::Gamepad;
        if ((i == P_A || i == P_START) && inMenu() && pad_menu::pregameStart()) {  // "click to start"
            g_sentKey[i] = 0;
            return;
        }
        if (pad_menu::oskActive()) {  // on-screen keyboard takes the pad
            g_sentKey[i] = 0;
            pad_menu::oskButton(i);
            return;
        }
        int key = K_AUX1 + i;
        if (i == P_START) key = K_ESCAPE;                // always the menu key
        else if (pad_menu::bindWaiting()) {              // binding: the pad button itself
            if (i == P_BACK) key = K_BACKSPACE;          // View/Back clears the binding
        } else if (inMenu() && kMenuKey[i]) key = kMenuKey[i];
        g_sentKey[i] = key;
        sendKey(key, true);
        if (i == P_LT && !inMenu()) pad_assist::onAimPressed();
        if (i == P_RT && !inMenu() && g_rumble && g_rumble->current.enabled)
            SDL_RumbleGamepad(g_pad, 0x5000, 0x9000, 90);
    } else if (g_sentKey[i]) {
        sendKey(g_sentKey[i], false);
        g_sentKey[i] = 0;
    }
}

void menuStick() {
    int key = 0;
    if (pad_menu::oskActive() || pad_menu::bindWaiting()) {
        // keyboard grid navigation / no arrow keys while a bind waits for a button
        if (g_stickKey) { sendKey(g_stickKey, false); g_stickKey = 0; }
        static int s_dir = 0, s_repeatAt = 0;
        int dir = 0;
        if (pad_menu::oskActive()) {
            if (g_ly < -0.6f) dir = 1;
            else if (g_ly > 0.6f) dir = 2;
            else if (g_lx < -0.6f) dir = 3;
            else if (g_lx > 0.6f) dir = 4;
        }
        int now = Sys_Milliseconds();
        if (dir && (dir != s_dir || now - s_repeatAt >= 0)) {
            pad_menu::oskMove(dir == 3 ? -1 : dir == 4 ? 1 : 0, dir == 1 ? -1 : dir == 2 ? 1 : 0);
            s_repeatAt = now + (dir != s_dir ? 400 : 130);
        }
        s_dir = dir;
        return;
    }
    if (inMenu()) {
        if (g_ly < -0.6f) key = K_UP;
        else if (g_ly > 0.6f) key = K_DOWN;
        else if (g_lx < -0.6f) key = K_LEFT;
        else if (g_lx > 0.6f) key = K_RIGHT;
    }
    int now = Sys_Milliseconds();
    if (key != g_stickKey) {
        if (g_stickKey) sendKey(g_stickKey, false);
        g_stickKey = key;
        if (key) { sendKey(key, true); g_stickRepeatAt = now + 400; }
    } else if (key && now - g_stickRepeatAt >= 0) {
        sendKey(key, false);
        sendKey(key, true);
        g_stickRepeatAt = now + 130;
    }
}

void frame() {
    static bool s_wasOff = false;
    if (!g_enabled || !g_enabled->current.enabled) {
        // switched off: release everything still held (keys would stay down in the engine)
        if (g_pad) { QOL_LOG("gamepad: disabled - releasing pad"); closePad(); }
        s_wasOff = true;
        return;
    }
    if (!initSdl()) return;
    if (s_wasOff) {  // switched back on: no hotplug event will come for pads already present
        s_wasOff = false;
        openFirstPad();
    }
    SDL_PumpEvents();
    SDL_Event ev;
    while (SDL_PollEvent(&ev)) {
        if (ev.type == SDL_EVENT_GAMEPAD_SENSOR_UPDATE && g_pad && ev.gsensor.sensor == SDL_SENSOR_GYRO &&
            ev.gsensor.which == SDL_GetGamepadID(g_pad)) {
            // data: rad/s around x (pitch), y (yaw), z (roll); integrate over the sample period
            static Uint64 s_last = 0;
            Uint64 t = ev.gsensor.sensor_timestamp;
            if (s_last && t > s_last && t - s_last < 100000000ULL && !inMenu()) {  // no aiming while a menu is open
                float dt = float(t - s_last) / 1e9f;
                g_gyroPitch += ev.gsensor.data[0] * dt * 57.29578f;
                g_gyroYaw += ev.gsensor.data[1] * dt * 57.29578f;
            }
            s_last = t;
        } else if (ev.type == SDL_EVENT_GAMEPAD_ADDED) {
            openPad(ev.gdevice.which);
        } else if (ev.type == SDL_EVENT_GAMEPAD_REMOVED && g_pad && SDL_GetGamepadID(g_pad) == ev.gdevice.which) {
            QOL_LOG("gamepad: disconnected");
            closePad();
            openFirstPad();
        }
    }
    if (!g_pad) return;

    g_lx = axis(SDL_GAMEPAD_AXIS_LEFTX);
    g_ly = axis(SDL_GAMEPAD_AXIS_LEFTY);
    g_rx = axis(SDL_GAMEPAD_AXIS_RIGHTX);
    g_ry = axis(SDL_GAMEPAD_AXIS_RIGHTY);
    g_lt = axis(SDL_GAMEPAD_AXIS_LEFT_TRIGGER);
    g_rt = axis(SDL_GAMEPAD_AXIS_RIGHT_TRIGGER);

    static bool s_bindsChecked = false;
    if (!s_bindsChecked) { s_bindsChecked = true; applyDefaultBinds(false); }

    for (int i = 0; i < P_COUNT; ++i) {
        bool down;
        if (i == P_LT) down = g_lt > (g_down[i] ? kTriggerUp : kTriggerDown);
        else if (i == P_RT) down = g_rt > (g_down[i] ? kTriggerUp : kTriggerDown);
        else down = SDL_GetGamepadButton(g_pad, kSdlButton[i]);
        handleButton(i, down);
    }
    menuStick();
}
} // namespace
} // namespace qol::gamepad

// CL_FinishMove(usercmd_t* in EBX): add analog movement and look right before
// the view angles are copied into the command.
extern "C" {
void* qol_orig_FinishMove = nullptr;
void qol_padMove(uint8_t* cmd);
}

void qol_padMove(uint8_t* cmd) {
    using namespace qol::gamepad;
    using namespace qol;
    if (!g_pad || !g_enabled || !g_enabled->current.enabled || engine::KeyCatchers()) {
        g_gyroYaw = g_gyroPitch = 0;  // never apply motion collected while not in game
        return;
    }
    float lx = g_lx, ly = g_ly, rx = g_rx, ry = g_ry;
    shapeStick(lx, ly);
    shapeStick(rx, ry);
    if (lx || ly || rx || ry) g_lastDevice = Device::Gamepad;
    {
        // Stick layouts of the Xbox 360 version. After this: lx strafe, ly forward/back,
        // rx turn (yaw), ry look up/down (pitch).
        float pl[2] = {lx, ly}, pr[2] = {rx, ry};
        switch (g_sticks ? g_sticks->current.integer : 0) {
        case 1:  // Southpaw: sticks swapped
            lx = pr[0], ly = pr[1], rx = pl[0], ry = pl[1];
            break;
        case 2:  // Legacy: left stick moves and turns, right stick strafes and looks up/down
            lx = pr[0], ly = pl[1], rx = pl[0], ry = pr[1];
            break;
        case 3:  // Legacy Southpaw: mirrored legacy
            lx = pl[0], ly = pr[1], rx = pr[0], ry = pl[1];
            break;
        default: break;
        }
    }

    auto addMove = [](int8_t& v, float amount) {
        int r = int(v) + int(std::lround(amount * 127.0f));
        v = int8_t(r < -127 ? -127 : (r > 127 ? 127 : r));
    };
    addMove(*reinterpret_cast<int8_t*>(cmd + 0x18), -ly);
    addMove(*reinterpret_cast<int8_t*>(cmd + 0x19), lx);

    int msec = *reinterpret_cast<int*>(addr::cl_frameMsec);
    if (msec <= 0 || msec > 200) { g_gyroYaw = g_gyroPitch = 0; return; }
    float dt = float(msec) / 1000.0f;
    float sens = g_sens ? g_sens->current.value : 1.0f;
    float ads = *reinterpret_cast<float*>(addr::cl_cgameSensitivity);  // < 1 while zoomed
    if (!(ads > 0.01f && ads <= 1.5f)) ads = 1.0f;
    auto view = reinterpret_cast<float*>(addr::cl_viewangles);  // [0] pitch, [1] yaw
    float assist = (rx || ry) ? pad_assist::lookScale() : 1.0f;  // aim slowdown near enemies
    // slower look while aiming down the sights, blended with the ADS fraction (console style);
    // scopes additionally keep the engine's zoom scaling in 'ads'
    float posFrac = *reinterpret_cast<float*>(addr::cg_weaponPosFrac);
    if (!(posFrac >= 0.0f && posFrac <= 1.0f)) posFrac = 0.0f;
    float adsSens = g_adsSens ? g_adsSens->current.value : 1.0f;
    float adsMul = 1.0f + (adsSens - 1.0f) * posFrac;
    view[1] -= rx * kYawSpeed * sens * ads * adsMul * assist * dt;
    view[0] += ry * kPitchSpeed * sens * ads * adsMul * assist * dt *
               ((g_invert && g_invert->current.enabled) ? -1.0f : 1.0f);
    pad_assist::updateSnap(view, dt);

    // gyro aiming: 1 = always, 2 = only while zoomed (ADS / scope)
    int gyroMode = g_gyro ? g_gyro->current.integer : 0;
    bool zoomed = ads < 0.95f;
    if (g_hasGyro && (gyroMode == 1 || (gyroMode == 2 && zoomed))) {
        float gs = g_gyroSens ? g_gyroSens->current.value : 1.0f;
        view[1] += g_gyroYaw * gs * ads;
        view[0] -= g_gyroPitch * gs * ads;
    }
    g_gyroYaw = g_gyroPitch = 0;
}

extern "C" __attribute__((naked)) void qol_hk_FinishMove() {
    __asm__ volatile(
        "pushal\n\t"
        "push %ebx\n\t"
        "call _qol_padMove\n\t"
        "add $4, %esp\n\t"
        "popal\n\t"
        "jmp *_qol_orig_FinishMove\n\t");
}

namespace qol::gamepad {
namespace {
// ------------------------------------------------------------------ commands
// Hold mode uses the engine's state-based "+speed" (hold to aim): a pair of toggleads
// got out of step whenever the game ignored one of them (e.g. during a reload),
// after which LT worked the wrong way round. Toggle mode keeps toggleads.
bool g_holdSent = false;
void cmdAdsDown() {
    if (g_adsActive) return;
    g_adsActive = true;
    if (g_holdAds && g_holdAds->current.enabled) {
        Cbuf_AddText("+speed\n");
        g_holdSent = true;
    } else {
        Cbuf_AddText("toggleads\n");
    }
}
void cmdAdsUp() {
    if (g_holdSent) {
        Cbuf_AddText("-speed\n");
        g_holdSent = false;
    }
    g_adsActive = false;
}

void cmdStatus() {
    if (!g_pad) { Com_Printf("qol_padstatus: no gamepad (SDL %s)\n", g_sdlReady ? "ready" : "not initialised"); return; }
    char line[256];
    snprintf(line, sizeof(line), "pad '%s': L %.2f %.2f R %.2f %.2f LT %.2f RT %.2f catchers %d ads %.3f posfrac %.2f view %.2f %.2f",
             SDL_GetGamepadName(g_pad), g_lx, g_ly, g_rx, g_ry, g_lt, g_rt, KeyCatchers(),
             *reinterpret_cast<float*>(addr::cl_cgameSensitivity), *reinterpret_cast<float*>(addr::cg_weaponPosFrac),
             reinterpret_cast<float*>(addr::cl_viewangles)[0], reinterpret_cast<float*>(addr::cl_viewangles)[1]);
    Com_Printf("%s\n", line);
    QOL_LOG("%s", line);
}

// --- virtual pad (remote testing) ---
int parseButton(const char* s) {
    static const char* names[] = {"a", "b", "x", "y", "lb", "rb", "lt", "rt", "back", "start", "ls", "rs",
                                  "up", "down", "left", "right"};
    for (int i = 0; i < P_COUNT; ++i) if (!SDL_strcasecmp(s, names[i])) return i;
    return -1;
}

void cmdSimConnect() {
    if (!initSdl() || g_virtual) return;
    SDL_VirtualJoystickDesc desc;
    SDL_INIT_INTERFACE(&desc);
    desc.type = SDL_JOYSTICK_TYPE_GAMEPAD;
    desc.naxes = SDL_GAMEPAD_AXIS_COUNT;
    desc.nbuttons = SDL_GAMEPAD_BUTTON_COUNT;
    desc.name = "cod2qol virtual pad";
    g_virtualId = SDL_AttachVirtualJoystick(&desc);
    g_virtual = g_virtualId ? SDL_OpenJoystick(g_virtualId) : nullptr;
    QOL_LOG("padsim: virtual pad %s (id %u)", g_virtual ? "attached" : SDL_GetError(), unsigned(g_virtualId));
    if (g_pad) closePad();  // prefer the virtual pad while testing
    openPad(g_virtualId);
}

void cmdSimButton() {
    int b = parseButton(Cmd_Argv(1));
    if (!g_virtual || b < 0) { Com_Printf("usage: qol_padsim_button <a|b|x|y|lb|rb|lt|rt|back|start|ls|rs|up|down|left|right> <0|1>\n"); return; }
    bool down = atoi(Cmd_Argv(2)) != 0;
    if (b == P_LT || b == P_RT)
        SDL_SetJoystickVirtualAxis(g_virtual, b == P_LT ? SDL_GAMEPAD_AXIS_LEFT_TRIGGER : SDL_GAMEPAD_AXIS_RIGHT_TRIGGER,
                                   down ? 32767 : -32768);
    else
        SDL_SetJoystickVirtualButton(g_virtual, kSdlButton[b], down);
    QOL_LOG("padsim: %s %d", Cmd_Argv(1), down);
}

void cmdSimAxis() {
    static const char* names[] = {"lx", "ly", "rx", "ry"};
    int a = -1;
    for (int i = 0; i < 4; ++i) if (!SDL_strcasecmp(Cmd_Argv(1), names[i])) a = i;
    if (!g_virtual || a < 0) { Com_Printf("usage: qol_padsim_axis <lx|ly|rx|ry> <-1..1>\n"); return; }
    float v = float(atof(Cmd_Argv(2)));
    v = v < -1 ? -1 : (v > 1 ? 1 : v);
    SDL_SetJoystickVirtualAxis(g_virtual, SDL_GamepadAxis(a), Sint16(v * 32767.0f));
    QOL_LOG("padsim: %s %.2f", Cmd_Argv(1), v);
}

void registerAll() {
    g_enabled = settings::registerBool("qol_pad", true);
    g_sens = settings::registerFloat("qol_padSens", 1.0f, 0.2f, 3.0f);
    g_invert = settings::registerBool("qol_padInvert", false);
    g_deadzone = settings::registerFloat("qol_padDeadzone", 0.15f, 0.0f, 0.5f);
    g_holdAds = settings::registerBool("qol_padHoldAds", true);
    g_adsSens = settings::registerFloat("qol_padAdsSens", 0.6f, 0.2f, 1.0f);
    g_rumble = settings::registerBool("qol_padRumble", true);
    g_gyro = settings::registerInt("qol_padGyro", 0, 0, 2);
    g_gyroSens = settings::registerFloat("qol_padGyroSens", 1.0f, 0.2f, 4.0f);
    g_sticks = settings::registerInt("qol_padSticks", 0, 0, 3);
    g_buttons = settings::registerInt("qol_padButtons", 0, 0, kButtonLayouts - 1);
    for (dvar_t** d : {&g_enabled, &g_sens, &g_invert, &g_deadzone, &g_holdAds, &g_adsSens, &g_rumble, &g_gyro, &g_gyroSens,
                       &g_sticks})
        settings::watch(d, nullptr);
    // choosing a button layout rebinds the controller buttons (like the console's controls menu)
    settings::watch(&g_buttons, [](dvar_t*) { applyDefaultBinds(true); });
    g_status = Dvar_RegisterString("qol_padName", "-", DVAR_CODE);

    Cmd_AddCommand("+qol_ads", cmdAdsDown);
    Cmd_AddCommand("-qol_ads", cmdAdsUp);
    Cmd_AddCommand("qol_padstatus", cmdStatus);
    Cmd_AddCommand("qol_paddefaults", [] { applyDefaultBinds(true); });
    Cmd_AddCommand("qol_padsim_connect", cmdSimConnect);
    Cmd_AddCommand("qol_padsim_button", cmdSimButton);
    Cmd_AddCommand("qol_padsim_axis", cmdSimAxis);
}
} // namespace

// Real keyboard/mouse key events (from the window procedure) switch the
// prompts back to keyboard names.
extern "C" {
void* qol_orig_SysQueEvent = nullptr;
void qol_noteEvent(int type);
}
} // namespace qol::gamepad

extern "C" void qol_noteEvent(int type) {
    if (type == qol::engine::SE_KEY && !qol::gamepad::g_injecting) qol::gamepad::noteKeyboardMouse();
}

extern "C" __attribute__((naked)) void qol_hk_SysQueEvent() {
    __asm__ volatile(
        "pushal\n\t"
        "push 0x24(%esp)\n\t"   // type (first stack argument)
        "call _qol_noteEvent\n\t"
        "add $4, %esp\n\t"
        "popal\n\t"
        "jmp *_qol_orig_SysQueEvent\n\t");
}

namespace qol::gamepad {
Device lastDevice() { return g_lastDevice; }
void noteKeyboardMouse() {
    g_lastDevice = Device::KeyboardMouse;
    g_kbmSeen = true;
}
void injectKey(int key) {
    sendKey(key, true);
    sendKey(key, false);
}
void injectChar(int ch) {
    g_injecting = true;
    engine::Sys_QueEvent(engine::Sys_Milliseconds(), engine::SE_CHAR, ch, 0);
    g_injecting = false;
}
int padType() { return g_pad ? int(SDL_GetGamepadType(g_pad)) : 0; }
int faceLabel(int auxIndex) {
    if (!g_pad || auxIndex < 0 || auxIndex > 3) return 0;
    return int(SDL_GetGamepadButtonLabel(g_pad, kSdlButton[auxIndex]));
}

void install() {
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(frame);
    hooks::create(addr::Sys_QueEvent, reinterpret_cast<void*>(&qol_hk_SysQueEvent), &qol_orig_SysQueEvent,
                  "Sys_QueEvent");
    hooks::create(addr::CL_FinishMove, reinterpret_cast<void*>(&qol_hk_FinishMove), &qol_orig_FinishMove,
                  "CL_FinishMove");
}
} // namespace qol::gamepad
