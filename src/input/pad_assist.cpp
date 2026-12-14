// Difficulty scaling for gamepad play ("qol_padAssist": 0 off, 1 light, 2 strong).
// Only active while the gamepad is the last used input device:
//  - enemy accuracy vs the player (ai_playerNear/FarAccuracy) lowered
//  - player health (player_health<skill>) and the near-death grace period raised
//  - aim slowdown: right stick turns slower while a visible enemy is close to
//    the crosshair
//  - aim snap: pressing LT (aim down sights) eases the view onto the chest of
//    the nearest visible enemy inside a small cone
// Enemy data comes from the server-side actor pool (SP runs client and server
// in one process); visibility uses the engine's G_SightTrace.
#include "input/pad_assist.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/log.h"
#include "core/settings.h"
#include "input/gamepad.h"
#include <cmath>
#include <cstdio>
#include <cstring>

// BG_WeaponFireRecoil (0x4DFEA0): usercall EDI = playerState, EBX = cg.kickAVel (written,
// view kick per shot), cdecl (float* gunKickSpeed, added to). The kick is a camera
// effect that recentres by itself (aim angles are unaffected), but at full strength it
// makes tracking with a stick hard - the assist scales both parts.
extern "C" {
void* qol_orig_FireRecoil = nullptr;
float* g_recoilKick = nullptr;
float g_recoilGunBefore[2];
void qol_recoilPre(float* kick, float* gun) {
    g_recoilKick = kick;
    if (gun) g_recoilGunBefore[0] = gun[0], g_recoilGunBefore[1] = gun[1];
}
float qol_recoilScale();
void qol_recoilPost(float* gun) {
    // the game sets a kick *speed* that is braked at a constant rate, so the visible
    // kick grows with the square of it: scale the speed by sqrt to scale the kick linearly
    float k = std::sqrt(qol_recoilScale());
    if (k >= 1.0f) return;
    if (g_recoilKick) for (int i = 0; i < 3; ++i) g_recoilKick[i] *= k;
    if (gun) {
        gun[0] = g_recoilGunBefore[0] + (gun[0] - g_recoilGunBefore[0]) * k;
        gun[1] = g_recoilGunBefore[1] + (gun[1] - g_recoilGunBefore[1]) * k;
    }
}
__attribute__((naked)) void qol_hk_FireRecoil() {
    __asm__ volatile(
        "pushal\n\t"
        "push 0x24(%esp)\n\t"     // gun kick speed
        "push %ebx\n\t"           // view kick (cg.kickAVel)
        "call _qol_recoilPre\n\t"
        "add $8, %esp\n\t"
        "popal\n\t"
        "push 0x4(%esp)\n\t"      // same stack argument for the original
        "call *_qol_orig_FireRecoil\n\t"
        "add $4, %esp\n\t"
        "pushal\n\t"
        "push 0x24(%esp)\n\t"
        "call _qol_recoilPost\n\t"
        "add $4, %esp\n\t"
        "popal\n\t"
        "ret\n\t");
}
}

namespace qol::pad_assist {
namespace {
using namespace engine;

dvar_t* g_level = nullptr;  // qol_padAssist

struct Preset {
    float accuracy;   // multiplier for AI accuracy vs player
    float health;     // multiplier for player max health
    int invulAddMs;   // added to player_deathInvulnerableTime
    float slowdown;   // look speed reduction near an enemy (0..1)
    float slowCone;   // degrees (at 65 deg vertical fov; scaled with zoom)
    float snapCone;   // degrees for the ADS snap
    float recoil;     // weapon kick multiplier (view kick + gun kick)
};
const Preset kPresets[3] = {
    {1.00f, 1.00f, 0, 0.00f, 0.0f, 0.0f, 1.00f},
    {0.85f, 1.20f, 1000, 0.30f, 4.0f, 7.0f, 0.74f},   // light: ~30 % less visible kick (measured)
    {0.70f, 1.40f, 2000, 0.50f, 6.0f, 11.0f, 0.58f},  // strong: ~50 % less
};

bool active() {
    return g_level && g_level->current.integer > 0 && gamepad::padType() != 0 &&
           gamepad::lastDevice() == gamepad::Device::Gamepad;
}
const Preset& preset() { return kPresets[active() ? g_level->current.integer : 0]; }

} // namespace
} // namespace qol::pad_assist

extern "C" float qol_recoilScale() { return qol::pad_assist::preset().recoil; }

namespace qol::pad_assist {
namespace {
// ------------------------------------------------------------ dvar scaling
struct Scaled {
    const char* name;
    bool isInt;
    int kind;  // 0 accuracy, 1 health, 2 invul time
    dvar_t* d = nullptr;
    float base = 0, written = 0;
    bool have = false;
};
Scaled g_scaled[] = {
    {"ai_playerNearAccuracy", false, 0}, {"ai_playerFarAccuracy", false, 0},
    {"player_healthEasy", true, 1},      {"player_healthMedium", true, 1},
    {"player_healthHard", true, 1},      {"player_healthFu", true, 1},
    {"player_deathInvulnerableTime", true, 2},
};

float readDvar(const Scaled& s) { return s.isInt ? float(s.d->current.integer) : s.d->current.value; }
void writeDvar(Scaled& s, float v) {
    if (s.isInt) {
        int iv = int(std::lround(v));
        s.d->current.integer = s.d->latched.integer = iv;
        s.written = float(iv);
    } else {
        s.d->current.value = s.d->latched.value = v;
        s.written = v;
    }
}

void updateDvars() {
    const Preset& p = preset();
    for (auto& s : g_scaled) {
        if (!s.d) s.d = Dvar_FindVar(s.name);
        if (!s.d) continue;
        float cur = readDvar(s);
        if (!s.have || cur != s.written) { s.base = cur; s.have = true; }  // first time or changed by the game
        float want = s.base;
        if (s.kind == 0) want = s.base * p.accuracy;
        else if (s.kind == 1) want = s.base * p.health;
        else want = s.base + float(p.invulAddMs);
        if (want != cur) writeDvar(s, want);
        else s.written = cur;
    }
}

// ------------------------------------------------------------ enemies
struct Target { float pos[3]; float yawDelta, pitchDelta, angle; int ent; };

float angleNorm(float a) {
    while (a > 180.f) a -= 360.f;
    while (a < -180.f) a += 360.f;
    return a;
}

// Nearest visible living axis actor within `cone` degrees of the view; false if none.
bool findTarget(float cone, Target& out) {
    auto pool = *reinterpret_cast<uint8_t* const*>(addr::actorPool);
    if (!pool) return false;
    auto eye = reinterpret_cast<const float*>(addr::cg_refdefViewOrg);
    auto ang = reinterpret_cast<const float*>(addr::cg_refdefViewAngles);  // pitch, yaw
    bool found = false;
    for (int i = 0; i < addr::actorCount; ++i) {
        uint8_t* actor = pool + i * addr::actorSize;
        if (!actor[0x2110] || !*reinterpret_cast<int*>(actor + 0x25C)) continue;
        uint8_t* sentient = *reinterpret_cast<uint8_t**>(actor + 4);
        uint8_t* gent = *reinterpret_cast<uint8_t**>(actor);
        if (!sentient || !gent || *reinterpret_cast<int*>(sentient + 4) != 1) continue;  // axis only
        if (*reinterpret_cast<int*>(gent + 0x13C) <= 0) continue;
        const float* org = reinterpret_cast<const float*>(gent + 0xDC);
        float chest[3] = {org[0], org[1], org[2] + 44.0f};
        float d[3] = {chest[0] - eye[0], chest[1] - eye[1], chest[2] - eye[2]};
        float flat = std::sqrt(d[0] * d[0] + d[1] * d[1]);
        if (flat < 1.0f || flat > 6000.0f) continue;
        float yaw = std::atan2(d[1], d[0]) * 57.29578f;
        float pitch = -std::atan2(d[2], flat) * 57.29578f;
        float dy = angleNorm(yaw - ang[1]), dp = angleNorm(pitch - ang[0]);
        float a = std::sqrt(dy * dy + dp * dp);
        if (a > cone || (found && a >= out.angle)) continue;
        int ent = *reinterpret_cast<uint16_t*>(gent + 8);
        if (SightTraceHit(eye, chest, 0, ent, 0x280D803)) continue;  // blocked
        out = {{chest[0], chest[1], chest[2]}, dy, dp, a, ent};
        found = true;
    }
    return found;
}

// zoom factor from the engine's fov sensitivity scale (1.13 at 16:10 hip, lower when zoomed)
float zoomScale() {
    float s = *reinterpret_cast<float*>(addr::cl_cgameSensitivity);
    return (s > 0.05f && s < 3.0f) ? s : 1.0f;
}

// ------------------------------------------------------------ snap state
bool g_snapRequested = false;
int g_snapEnt = -1;
float g_snapLeft = 0;  // seconds of easing left
int g_lastTargetCheck = 0;
bool g_nearTarget = false;
} // namespace

float lookScale() {
    if (!active()) return 1.0f;
    int now = Sys_Milliseconds();
    if (now - g_lastTargetCheck >= 40) {  // ~25 checks per second is plenty
        g_lastTargetCheck = now;
        Target t;
        g_nearTarget = findTarget(preset().slowCone * zoomScale(), t);
    }
    return g_nearTarget ? 1.0f - preset().slowdown : 1.0f;
}

void onAimPressed() {
    if (active()) g_snapRequested = true;
}

void updateSnap(float* viewangles, float dt) {
    if (g_snapRequested) {
        g_snapRequested = false;
        Target t;
        if (findTarget(preset().snapCone, t)) {
            g_snapEnt = t.ent;
            g_snapLeft = 0.12f;
        }
    }
    if (g_snapLeft <= 0) return;
    Target t;
    // re-aim every frame at the same target while easing (it may move)
    if (!findTarget(preset().snapCone * 1.5f, t) || t.ent != g_snapEnt) { g_snapLeft = 0; return; }
    float k = dt >= g_snapLeft ? 1.0f : dt / g_snapLeft;
    viewangles[1] += t.yawDelta * k;
    viewangles[0] += t.pitchDelta * k;
    g_snapLeft -= dt;
}

namespace {
int countAxis() {
    auto pool = *reinterpret_cast<uint8_t* const*>(addr::actorPool);
    int n = 0;
    for (int i = 0; pool && i < addr::actorCount; ++i) {
        uint8_t* actor = pool + i * addr::actorSize;
        uint8_t* sentient = *reinterpret_cast<uint8_t**>(actor + 4);
        if (actor[0x2110] && *reinterpret_cast<int*>(actor + 0x25C) && sentient && *reinterpret_cast<int*>(sentient + 4) == 1) ++n;
    }
    return n;
}

void cmdStatus() {
    QOL_LOG("padassist: %d living axis actors", countAxis());
    Target t;
    bool f = findTarget(180.0f, t);
    char line[200];
    snprintf(line, sizeof(line), "padassist level %d active %d near %d | nearest visible enemy: %s ent %d at %.1f deg (yaw %.1f pitch %.1f)",
             g_level ? g_level->current.integer : -1, active(), g_nearTarget, f ? "yes" : "no", f ? t.ent : -1,
             f ? t.angle : 0.f, f ? t.yawDelta : 0.f, f ? t.pitchDelta : 0.f);
    Com_Printf("%s\n", line);
    QOL_LOG("%s", line);
    for (auto& s : g_scaled)
        if (s.d) QOL_LOG("  %s = %g (base %g)", s.name, readDvar(s), s.base);
}

// diagnostics: largest camera kick (pitch) since the last qol_kickstat
float g_kickMax = 0;
void trackKick() {
    float p = reinterpret_cast<float*>(addr::cg_kickAngles)[0];
    if (p < 0) p = -p;
    if (p > g_kickMax) g_kickMax = p;
}
void cmdKickStat() {
    char line[96];
    snprintf(line, sizeof(line), "kickstat: max camera kick %.3f deg (assist %d, active %d, x%.2f)", g_kickMax,
             g_level ? g_level->current.integer : -1, active(), preset().recoil);
    Com_Printf("%s\n", line);
    QOL_LOG("%s", line);
    g_kickMax = 0;
}

void registerAll() {
    g_level = settings::registerInt("qol_padAssist", 0, 0, 2);
    settings::watch(&g_level, [](dvar_t* d) { QOL_LOG("qol_padAssist = %d", d->current.integer); });
    Cmd_AddCommand("qol_padassist", cmdStatus);
    Cmd_AddCommand("qol_kickstat", cmdKickStat);
}
} // namespace

void install() {
    hooks::create(reinterpret_cast<void*>(addr::BG_WeaponFireRecoil), reinterpret_cast<void*>(&qol_hk_FireRecoil),
                  &qol_orig_FireRecoil, "BG_WeaponFireRecoil");
    game_hooks::onInitDvars(registerAll);
    game_hooks::onFrame(updateDvars);
    game_hooks::onFrame(trackKick);
}
} // namespace qol::pad_assist
