#include "input/glyphs.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/localization.h"
#include "core/log.h"
#include "core/settings.h"
#include "input/gamepad.h"
#include <SDL3/SDL.h>
#include <windows.h>
#include <cstdio>
#include <cstring>
#include <string>
#include <unordered_map>

namespace qol::glyphs {
namespace {
using namespace engine;

dvar_t* g_style = nullptr;  // qol_padGlyphs: 0 auto, 1 Xbox, 2 PlayStation, 3 Nintendo, 4 Steam Deck

enum Family { XBOX, STEAMDECK, PLAYSTATION, NINTENDO };

Family family() {
    int forced = g_style ? g_style->current.integer : 0;
    if (forced == 1) return XBOX;
    if (forced == 2) return PLAYSTATION;
    if (forced == 3) return NINTENDO;
    if (forced == 4) return STEAMDECK;
    switch (gamepad::padType()) {
    case SDL_GAMEPAD_TYPE_PS3: case SDL_GAMEPAD_TYPE_PS4: case SDL_GAMEPAD_TYPE_PS5: return PLAYSTATION;
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_PRO: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_LEFT:
    case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_RIGHT: case SDL_GAMEPAD_TYPE_NINTENDO_SWITCH_JOYCON_PAIR:
    case SDL_GAMEPAD_TYPE_GAMECUBE: return NINTENDO;
    case SDL_GAMEPAD_TYPE_STEAM: return STEAMDECK;
    default: return XBOX;
    }
}

const char* tr(const char* key) {  // our localized words (D-pad, PlayStation shapes)
    const char* s = loc::get(key);
    return s ? s : key;
}

// Face button (aux 1..4) by its printed label; positions differ per family.
std::string faceLabel(int aux, Family f) {
    // automatic: what is printed on the connected pad; forced style or no pad: the family's layout
    bool forced = g_style && g_style->current.integer != 0;
    int label = forced ? 0 : gamepad::faceLabel(aux - 1);
    if (!label) {
        static const int xbox[4] = {SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_LABEL_X,
                                    SDL_GAMEPAD_BUTTON_LABEL_Y};
        static const int ps[4] = {SDL_GAMEPAD_BUTTON_LABEL_CROSS, SDL_GAMEPAD_BUTTON_LABEL_CIRCLE,
                                  SDL_GAMEPAD_BUTTON_LABEL_SQUARE, SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE};
        static const int nin[4] = {SDL_GAMEPAD_BUTTON_LABEL_B, SDL_GAMEPAD_BUTTON_LABEL_A, SDL_GAMEPAD_BUTTON_LABEL_Y,
                                   SDL_GAMEPAD_BUTTON_LABEL_X};
        label = (f == PLAYSTATION ? ps : f == NINTENDO ? nin : xbox)[aux - 1];
    }
    bool colour = f != NINTENDO;  // Nintendo buttons are not colour-coded
    switch (label) {
    case SDL_GAMEPAD_BUTTON_LABEL_A: return colour ? "^2A^7" : "A";
    case SDL_GAMEPAD_BUTTON_LABEL_B: return colour ? "^1B^7" : "B";
    case SDL_GAMEPAD_BUTTON_LABEL_X: return colour ? "^4X^7" : "X";
    case SDL_GAMEPAD_BUTTON_LABEL_Y: return colour ? "^3Y^7" : "Y";
    case SDL_GAMEPAD_BUTTON_LABEL_CROSS: return std::string("^4") + tr("COD2QOL_PS_CROSS") + "^7";
    case SDL_GAMEPAD_BUTTON_LABEL_CIRCLE: return std::string("^1") + tr("COD2QOL_PS_CIRCLE") + "^7";
    case SDL_GAMEPAD_BUTTON_LABEL_SQUARE: return std::string("^6") + tr("COD2QOL_PS_SQUARE") + "^7";
    case SDL_GAMEPAD_BUTTON_LABEL_TRIANGLE: return std::string("^2") + tr("COD2QOL_PS_TRIANGLE") + "^7";
    default: return "?";
    }
}

std::string label(int aux) {
    Family f = family();
    if (aux >= 1 && aux <= 4) return faceLabel(aux, f);
    static const char* const kXbox[] = {"LB", "RB", "LT", "RT", "View", "Menu", "LS", "RS"};
    static const char* const kDeck[] = {"L1", "R1", "L2", "R2", "View", "Menu", "L3", "R3"};
    static const char* const kPs[] = {"L1", "R1", "L2", "R2", "Share", "Options", "L3", "R3"};
    static const char* const kNin[] = {"L", "R", "ZL", "ZR", "-", "+", "LS", "RS"};
    if (aux >= 5 && aux <= 12) {
        const char* const* t = f == PLAYSTATION ? kPs : f == NINTENDO ? kNin : f == STEAMDECK ? kDeck : kXbox;
        std::string s = t[aux - 5];
        if (f == PLAYSTATION && aux == 9 && gamepad::padType() == SDL_GAMEPAD_TYPE_PS5) s = "Create";
        return s;
    }
    static const char* const kDpad[] = {"COD2QOL_DPAD_UP", "COD2QOL_DPAD_DOWN", "COD2QOL_DPAD_LEFT", "COD2QOL_DPAD_RIGHT"};
    if (aux >= 13 && aux <= 16) return tr(kDpad[aux - 13]);
    return "?";
}

// Commands whose hint placeholders should also accept the pad's binding.
const char* const kAliases[][2] = {
    {"toggleads", "+qol_ads"}, {"+speed", "+qol_ads"}, {"+toggleads", "+qol_ads"},
    {"+melee", "+melee_breath"}, {"+holdbreath", "+melee_breath"}, {"+breath_sprint", "+melee_breath"},
    {"+reload", "+usereload"}, {"+activate", "+usereload"}, {"gocrouch", "+stance"}, {"togglecrouch", "+stance"},
    {"lowerstance", "+stance"}, {"goprone", "toggleprone"}, {"+moveup", "+gostand"}, {"raisestance", "+gostand"},
};

const char* binding(int key) { return *reinterpret_cast<const char* const*>(addr::keyBindings + key * 12); }

int padKeyFor(const char* cmd, size_t len) {
    auto match = [](const char* a, const char* b, size_t n) { return a && strlen(a) == n && !_strnicmp(a, b, n); };
    if (match("+activate", cmd, len))  // USE: name the console's use/reload button when the pad has one
        for (int aux = 1; aux <= 16; ++aux)
            if (const char* b = binding(206 + aux); b && !_stricmp(b, "+usereload")) return aux;
    for (int aux = 1; aux <= 16; ++aux)
        if (match(binding(206 + aux), cmd, len)) return aux;
    for (auto& al : kAliases) {
        if (strlen(al[0]) != len || _strnicmp(al[0], cmd, len)) continue;
        for (int aux = 1; aux <= 16; ++aux)
            if (const char* b = binding(206 + aux); b && !_stricmp(b, al[1])) return aux;
    }
    return 0;
}

// Sticks after the layout option (qol_padSticks, see gamepad.cpp): which one moves
// forward/back, which strafes, which looks around. "LS + RS" where the two are split.
int stickLayout() {
    static dvar_t* s_sticks = nullptr;
    if (!s_sticks) s_sticks = Dvar_FindVar("qol_padSticks");
    return s_sticks ? s_sticks->current.integer : 0;
}
const char* stickFor(char what) {  // 'f' forward/back, 's' strafe, 'm' move, 'l' look
    int l = stickLayout();
    bool fwdRight = l == 1 || l == 3, strafeRight = l == 1 || l == 2;
    switch (what) {
    case 'f': return fwdRight ? "RS" : "LS";
    case 's': return strafeRight ? "RS" : "LS";
    case 'm': return fwdRight == strafeRight ? (fwdRight ? "RS" : "LS") : "LS + RS";
    default: return l == 0 ? "RS" : l == 1 ? "LS" : "LS + RS";
    }
}

// The pad's name for a command: its button, or the stick for the movement commands.
std::string padLabel(const char* cmd, size_t len) {
    if (int aux = padKeyFor(cmd, len)) return label(aux);
    static const char* const kMove[][2] = {{"+forward", "f"}, {"+back", "f"}, {"+moveleft", "s"}, {"+moveright", "s"}};
    for (auto& m : kMove)
        if (strlen(m[0]) == len && !_strnicmp(m[0], cmd, len)) return stickFor(m[1][0]);
    return {};
}

uint32_t bindingStamp() {  // changes whenever a pad binding or the label family changes
    uint32_t h = 2166136261u ^ uint32_t(family()) ^ (uint32_t(gamepad::padType()) << 8) ^ (uint32_t(stickLayout()) << 16);
    for (int aux = 1; aux <= 16; ++aux)
        for (const char* s = binding(206 + aux); s && *s; ++s) h = (h ^ uint8_t(*s)) * 16777619u;
    return h;
}

std::unordered_map<std::string, std::string> g_cache;  // node-based: c_str() stays valid
char g_auxNames[17][48];

void registerAll() {
    g_style = settings::registerInt("qol_padGlyphs", 0, 0, 4);
    settings::watch(&g_style, nullptr);
}
} // namespace

const char* auxKeyName(int aux) {
    if (aux < 1 || aux > 16) return nullptr;
    snprintf(g_auxNames[aux], sizeof(g_auxNames[aux]), "%s", label(aux).c_str());
    return g_auxNames[aux];
}

const char* substitute(const char* text) {
    if (!text || gamepad::lastDevice() != gamepad::Device::Gamepad || !strstr(text, "[{")) return text;
    char stamp[16];
    snprintf(stamp, sizeof(stamp), "%08X|", bindingStamp());
    std::string key = std::string(stamp) + text;
    if (auto it = g_cache.find(key); it != g_cache.end()) return it->second.c_str();

    std::string out;
    bool changed = false;
    for (const char* p = text; *p;) {
        const char* open = strstr(p, "[{");
        const char* close = open ? strstr(open + 2, "}]") : nullptr;
        if (!open || !close) { out += p; break; }
        out.append(p, open);
        std::string pad = padLabel(open + 2, size_t(close - open - 2));
        if (!pad.empty()) { out += pad; changed = true; }
        else out.append(open, close + 2);
        p = close + 2;
    }
    if (!changed) out = text;
    return g_cache.emplace(std::move(key), std::move(out)).first->second.c_str();
}

// Two engine paths name the keys of a command, both through CL_GetKeyBindingNames
// (first two keys of the command):
//  - getKeyBinding() in level scripts: hints like "Sehen Sie mit [&&1] durch Ihr Fernglas"
//    (demolition) take key1, the keyboard key when both are bound. With the pad in use, key1
//    becomes the pad's name for it (button or stick) and the keyboard key moves to key2.
//  - the HUD prompts of the engine (pick up a weapon, hold breath, mantle; 0x4CDBF0) show
//    "key1 or key2": with the pad in use, only the pad's name.
using GetKeyBindingNamesFn = int(__cdecl*)(const char*, char*);
int padBindingNames(const char* cmd, char* out, bool keepKeyboard) {
    int n = reinterpret_cast<GetKeyBindingNamesFn>(addr::CL_GetKeyBindingNames)(cmd, out);
    if (!cmd || gamepad::lastDevice() != gamepad::Device::Gamepad) return n;
    std::string pad = padLabel(cmd, strlen(cmd));
    if (pad.empty()) return n;
    if (!keepKeyboard) {
        out[0x80] = 0;
        n = 1;
    } else if (n >= 1 && !strstr(out, "AUX")) {
        memmove(out + 0x80, out, 0x7F);
        out[0xFF] = 0;
        n = 2;
    } else if (n < 1) {
        n = 1;
    }
    snprintf(out, 0x80, "%s", pad.c_str());
    return n;
}
int __cdecl scriptKeyBindingNames(const char* cmd, char* out) { return padBindingNames(cmd, out, true); }
int __cdecl hudKeyBindingNames(const char* cmd, char* out) { return padBindingNames(cmd, out, false); }

void install() {
    game_hooks::onInitDvars(registerAll);
    hooks::call(addr::GScr_GetKeyBinding_call, reinterpret_cast<const void*>(&scriptKeyBindingNames));
    hooks::call(addr::CL_GetKeyBindingLocalized_call, reinterpret_cast<const void*>(&hudKeyBindingNames));
}

const char* padText(const char* ref) {
    if (!ref || gamepad::lastDevice() != gamepad::Device::Gamepad || strncmp(ref, "MOSCOW_PLATFORM_", 16) != 0)
        return nullptr;
    // Moscow tutorial texts that name the mouse or WASD (no command placeholder to replace)
    static const struct { const char* ref; const char* ours; char stick; } kTexts[] = {
        {"USE_TO_MOVE", "COD2QOL_HINT_MOVE", 'm'},         {"USE_TO_LOOK_AROUND", "COD2QOL_HINT_LOOK", 'l'},
        {"MOVE_FORWARD", "COD2QOL_HINT_MOVE_FORWARD", 'f'}, {"MOVE_BACKWARD", "COD2QOL_HINT_MOVE_BACKWARD", 'f'},
        {"MOVE_LEFT", "COD2QOL_HINT_MOVE_LEFT", 's'},       {"MOVE_RIGHT", "COD2QOL_HINT_MOVE_RIGHT", 's'},
        {"TOGGLE_ADS", "COD2QOL_HINT_HOLD_ADS", 'a'},
    };
    for (auto& t : kTexts) {
        if (strcmp(ref + 16, t.ref) != 0) continue;
        std::string arg;
        if (t.stick == 'a') {  // "press again to stop": only true when LT toggles
            static dvar_t* s_hold = nullptr;
            if (!s_hold) s_hold = Dvar_FindVar("qol_padHoldAds");
            if (s_hold && !s_hold->current.enabled) return nullptr;
            arg = padLabel("+qol_ads", 8);
            if (arg.empty()) return nullptr;
        } else {
            arg = stickFor(t.stick);
        }
        const char* fmt = loc::get(t.ours);
        if (!fmt) return nullptr;
        char buf[256];
        snprintf(buf, sizeof(buf), fmt, arg.c_str());
        std::string key = std::to_string(bindingStamp()) + "|" + t.ours;
        auto it = g_cache.find(key);
        if (it == g_cache.end()) it = g_cache.emplace(std::move(key), buf).first;
        return it->second.c_str();
    }
    return nullptr;
}
} // namespace qol::glyphs
