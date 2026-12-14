// Controller-only menu use.
//  - list boxes (profiles, save games) take arrow keys without the mouse
//    cursor over them; Enter / A on a list runs its double-click action
//  - bind items: while one waits for a key, pad buttons bind themselves
//    (handled in gamepad.cpp via bindWaiting())
//  - on-screen keyboard for text fields (profile and save names), drawn by
//    the mod on top of all menus and typing through real char events, so the
//    engine still applies the field's own character filter and length limit
#include "input/pad_menu.h"
#include "core/addresses_steam13.h"
#include "core/engine.h"
#include "core/game_hooks.h"
#include "core/hooks.h"
#include "core/localization.h"
#include "core/log.h"
#include "input/gamepad.h"
#include "input/glyphs.h"
#include <cctype>
#include <cstdint>
#include <cstdio>
#include <cstring>

// ----------------------------------------------------------------- engine glue
extern "C" {
// Item_HandleKey -> Item_ListBox_HandleKey: the call site jumps here and we
// decide via qol_listBoxKey (cdecl dc, item, key); 'add esp,8' after the
// original call needs two dummy dwords on the stack.
int qol_listBoxKey(void* dc, uint8_t* item, int key);
__attribute__((naked)) void qol_listBoxKeyStub() {
    __asm__ volatile(
        "push %ebx\n\t"   // key
        "push %esi\n\t"   // item
        "push %edi\n\t"   // dc
        "call _qol_listBoxKey\n\t"
        "add $12, %esp\n\t"
        "push $0\n\t"
        "push $0\n\t"
        "push $0x4CB3B5\n\t"  // back to 'add esp,8'
        "ret\n\t");
}

// Item_ListBox_HandleKey: usercall EAX = key, ECX = item; cdecl (dc, force)
__attribute__((naked)) int qol_callListBoxKey(void* /*dc*/, void* /*item*/, int /*key*/, int /*force*/) {
    __asm__ volatile(
        "mov 0xc(%esp), %eax\n\t"
        "mov 0x8(%esp), %ecx\n\t"
        "push 0x10(%esp)\n\t"  // force
        "push 0x8(%esp)\n\t"   // dc
        "mov $0x4C9C60, %edx\n\t"
        "call *%edx\n\t"
        "add $8, %esp\n\t"
        "ret\n\t");
}

// UI_MouseEvent: usercall EAX = dx, EDX = dy -> note real mouse use, then the original
void* qol_orig_UIMouseEvent = nullptr;
void qol_noteMouse(int dx, int dy);
__attribute__((naked)) void qol_hk_UIMouseEvent() {
    __asm__ volatile(
        "pushal\n\t"
        "push %edx\n\t"
        "push %eax\n\t"
        "call _qol_noteMouse\n\t"
        "add $8, %esp\n\t"
        "popal\n\t"
        "jmp *_qol_orig_UIMouseEvent\n\t");
}

// CL_MouseEvent (0x4096D0): usercall EAX = dx, EDX = dy - test entry for qol_mousesim
__attribute__((naked)) void qol_CL_MouseEvent(int /*dx*/, int /*dy*/) {
    __asm__ volatile(
        "mov 0x4(%esp), %eax\n\t"
        "mov 0x8(%esp), %edx\n\t"
        "push %ebx\n\t"
        "push %esi\n\t"
        "push %edi\n\t"
        "mov $0x4096D0, %ecx\n\t"
        "call *%ecx\n\t"
        "pop %edi\n\t"
        "pop %esi\n\t"
        "pop %ebx\n\t"
        "ret\n\t");
}

// UI_DrawText / UI_DrawHandlePic pass EDI (horizontal) and EBX (vertical) through
// to the screen placement (ScrPlace 0x440E60) as alignment modes - 0/0 is the
// menus' default (640x480 centred in the 4:3 area), as the engine's own calls use.
// UI_DrawText: usercall ESI = font; cdecl (text, maxChars, x, y, scale, color, style)
__attribute__((naked)) void qol_UI_DrawText(int /*font*/, const char* /*text*/, int /*maxChars*/, float /*x*/,
                                            float /*y*/, float /*scale*/, const float* /*color*/, int /*style*/) {
    __asm__ volatile(
        "push %esi\n\t"
        "push %edi\n\t"
        "push %ebx\n\t"
        "mov 0x10(%esp), %esi\n\t"  // font
        "xor %edi, %edi\n\t"
        "xor %ebx, %ebx\n\t"
        "push 0x2c(%esp)\n\t"       // style
        "push 0x2c(%esp)\n\t"       // color
        "push 0x2c(%esp)\n\t"       // scale
        "push 0x2c(%esp)\n\t"       // y
        "push 0x2c(%esp)\n\t"       // x
        "push 0x2c(%esp)\n\t"       // maxChars
        "push 0x2c(%esp)\n\t"       // text
        "mov $0x4C3790, %eax\n\t"
        "call *%eax\n\t"
        "add $28, %esp\n\t"
        "pop %ebx\n\t"
        "pop %edi\n\t"
        "pop %esi\n\t"
        "ret\n\t");
}

// UI_DrawHandlePic: cdecl (x, y, w, h, color, material) + EDI/EBX alignment
__attribute__((naked)) void qol_UI_DrawHandlePic(float /*x*/, float /*y*/, float /*w*/, float /*h*/,
                                                 const float* /*color*/, int /*material*/) {
    __asm__ volatile(
        "push %edi\n\t"
        "push %ebx\n\t"
        "xor %edi, %edi\n\t"
        "xor %ebx, %ebx\n\t"
        "push 0x20(%esp)\n\t"       // material
        "push 0x20(%esp)\n\t"       // color
        "push 0x20(%esp)\n\t"       // h
        "push 0x20(%esp)\n\t"       // w
        "push 0x20(%esp)\n\t"       // y
        "push 0x20(%esp)\n\t"       // x
        "mov $0x4D4790, %eax\n\t"
        "call *%eax\n\t"
        "add $24, %esp\n\t"
        "pop %ebx\n\t"
        "pop %edi\n\t"
        "ret\n\t");
}
}

namespace qol::pad_menu {
namespace {
using namespace engine;

constexpr int K_TAB = 9, K_ENTER = 13, K_ESCAPE = 27, K_LEFT = 156, K_RIGHT = 157, K_END = 0xA6, K_KP_ENTER = 0xBF;

template <typename T> T& at(void* p, int ofs) { return *reinterpret_cast<T*>(static_cast<uint8_t*>(p) + ofs); }

int editing() { return *reinterpret_cast<int*>(addr::ui_editingField); }
uint8_t* editItem() { return *reinterpret_cast<uint8_t**>(addr::ui_editItem); }
bool padDriven() { return gamepad::padType() != 0 && gamepad::lastDevice() == gamepad::Device::Gamepad; }
int g_mouseAccum = 0;
constexpr int kParked = -100;
int g_savedX = 320, g_savedY = 240;

using TextWidth_t = int (*)(const char*, int, int);
using TextScale_t = float (*)(int, float);
using TextHeight_t = int (*)(int);
using RunScript_t = void (*)(void* dc, void* item, const char* script);

void fill(float x, float y, float w, float h, const float* c) {
    qol_UI_DrawHandlePic(x, y, w, h, c, *reinterpret_cast<int*>(addr::ui_whiteMaterial));
}
int font() { return *reinterpret_cast<int*>(addr::ui_fontNormal); }
float textWidth(const char* s, float scale) {
    auto tw = *reinterpret_cast<TextWidth_t*>(addr::re_TextWidth);
    auto ts = *reinterpret_cast<TextScale_t*>(addr::re_NormalizedTextScale);
    return (tw && ts) ? float(tw(s, 256, font())) * ts(font(), scale) : 0.f;
}
float textHeight(float scale) {
    auto th = *reinterpret_cast<TextHeight_t*>(addr::re_TextHeight);
    auto ts = *reinterpret_cast<TextScale_t*>(addr::re_NormalizedTextScale);
    return (th && ts) ? float(th(font())) * ts(font(), scale) : 10.f;
}
void text(const char* s, float x, float y, float scale, const float* c) { qol_UI_DrawText(font(), s, 256, x, y, scale, c, 0); }
void textCentered(const char* s, float cx, float cy, float scale, const float* c) {
    text(s, cx - textWidth(s, scale) * 0.5f, cy + textHeight(scale) * 0.5f, scale, c);
}
const char* L(const char* key, const char* fallback) {
    const char* s = loc::get(key);
    return s ? s : fallback;
}

// ------------------------------------------------------------- list boxes
void* (*oMenu_HandleKey)(void*, uint8_t*, int, int) = nullptr;

uint8_t* focusedItem(uint8_t* menu) {
    int n = at<int>(menu, 0x218);
    auto items = at<uint8_t**>(menu, 0x27C);
    for (int i = 0; items && i < n; ++i) {
        uint32_t f = at<uint32_t>(items[i], 0xE8);
        if ((f & 0x4) && (f & 0x2)) return items[i];
    }
    return nullptr;
}

} // namespace
} // namespace qol::pad_menu

// Keyboard/pad keys work without the mouse over the list (force = 1); mouse keys
// keep the original behaviour. Up/down that cannot move the selection any more
// (end of list, empty list) return 0, so the menu moves the focus on instead.
extern "C" int qol_listBoxKey(void* dc, uint8_t* item, int key) {
    using qol::pad_menu::at;
    bool mouse = key >= 0xC8 && key <= 0xCE;
    int before = at<int>(item, 0x2DC);
    int r = qol_callListBoxKey(dc, item, key, mouse ? 0 : 1);
    if (!mouse && r && (key == 154 || key == 155) && at<int>(item, 0x2DC) == before) return 0;
    return r;
}

// Real mouse movement (a few pixels, so sensor noise does not count) hands the
// menus back to the mouse and restores the parked cursor.
extern "C" void qol_noteMouse(int dx, int dy) {
    using namespace qol::pad_menu;
    if (!padDriven()) return;
    g_mouseAccum += (dx < 0 ? -dx : dx) + (dy < 0 ? -dy : dy);
    if (g_mouseAccum < 3) return;
    g_mouseAccum = 0;
    auto dc = reinterpret_cast<uint8_t*>(qol::addr::uiDC);
    if (at<int>(dc, 0xC) == kParked) at<int>(dc, 0xC) = g_savedX, at<int>(dc, 0x10) = g_savedY;
    qol::gamepad::noteKeyboardMouse();
}

namespace qol::pad_menu {
namespace {
void* hkMenu_HandleKey(void* dc, uint8_t* menu, int key, int down) {
    if (menu && down && (key == K_ENTER || key == K_KP_ENTER) && !editing() &&
        !*reinterpret_cast<int*>(addr::ui_waitingForKey)) {
        uint8_t* item = focusedItem(menu);
        if (!item && gamepad::lastDevice() == gamepad::Device::Gamepad) {
            // dialogs open without a focused item: A focuses the first one instead of doing nothing
            return oMenu_HandleKey(dc, menu, 155 /* K_DOWNARROW */, down);
        }
        if (item && at<int>(item, 0x270) == 6 /* ITEM_TYPE_LISTBOX */) {
            uint8_t* list = at<uint8_t*>(item, 0x2EC);
            const char* script = list ? at<const char*>(list, 0x104) : nullptr;
            if (script && *script) {
                QOL_LOG("pad_menu: Enter on list box -> double-click action");
                reinterpret_cast<RunScript_t>(addr::Item_RunScript)(dc, item, script);
                return nullptr;
            }
        }
    }
    return oMenu_HandleKey(dc, menu, key, down);
}

// --------------------------------------------------------- on-screen keyboard
enum KeyKind { KChar, KBack, KShift, KSpace, KDone };
struct Key { KeyKind kind; char ch; int units; };
constexpr int kCols = 12, kRows = 5, kMaxKeys = 14;
Key g_keys[kRows][kMaxKeys];
int g_rowLen[kRows];
int g_layoutLang = -1;
int g_row = 1, g_col = 0;
bool g_shift = false;
bool g_wasActive = false;

void buildLayout() {
    int lang = loc::language();
    if (lang == g_layoutLang) return;
    g_layoutLang = lang;
    // engine language indices: 1 french, 2 german (QWERTZ also suits polish users less; keep QWERTY there)
    const char* rows[3];
    if (lang == 2) rows[0] = "qwertzuiop", rows[1] = "asdfghjkl", rows[2] = "yxcvbnm";
    else if (lang == 1) rows[0] = "azertyuiop", rows[1] = "qsdfghjklm", rows[2] = "wxcvbn";
    else rows[0] = "qwertyuiop", rows[1] = "asdfghjkl", rows[2] = "zxcvbnm";
    const char fill[] = "-_.,'!?@#";
    auto add = [](int r, Key k) { g_keys[r][g_rowLen[r]++] = k; };
    auto units = [](int r) { int u = 0; for (int i = 0; i < g_rowLen[r]; ++i) u += g_keys[r][i].units; return u; };
    for (int r = 0; r < kRows; ++r) g_rowLen[r] = 0;
    for (const char* d = "1234567890"; *d; ++d) add(0, {KChar, *d, 1});
    add(0, {KBack, 0, 2});
    for (int r = 1; r <= 3; ++r) {
        if (r == 3) add(r, {KShift, 0, 2});
        for (const char* c = rows[r - 1]; *c; ++c) add(r, {KChar, *c, 1});
    }
    // fill rows 1..3 to kCols with punctuation not used yet
    int fi = 0;
    for (int r = 1; r <= 3; ++r)
        while (units(r) < kCols && fill[fi]) add(r, {KChar, fill[fi++], 1});
    add(4, {KSpace, ' ', 8});
    add(4, {KDone, 0, 4});
}

// characters the field being edited accepts (mirrors the engine's checks)
bool allowed(char c) {
    uint8_t* item = editItem();
    int type = item ? at<int>(item, 0x270) : 4;
    bool alnum = std::isalnum(static_cast<unsigned char>(c)) != 0;
    switch (type) {
    case 0x10: return alnum || c == '_' || c == '-';   // ITEM_TYPE_VALIDFILEFIELD
    case 9: return std::isdigit(static_cast<unsigned char>(c)) != 0;  // numeric
    case 0x11: return std::isdigit(static_cast<unsigned char>(c)) || c == '.' || c == '-';  // decimal
    default: return c >= 0x20;
    }
}
bool keyEnabled(const Key& k) {
    if (k.kind == KChar || k.kind == KSpace) return allowed(k.ch);
    return true;
}
char charOf(const Key& k) {
    return (g_shift && k.kind == KChar) ? char(std::toupper(static_cast<unsigned char>(k.ch))) : k.ch;
}
const char* labelOf(const Key& k, char* buf) {
    switch (k.kind) {
    case KBack: return "<--";
    case KShift: return g_shift ? "abc" : "ABC";
    case KSpace: return L("COD2QOL_OSK_SPACE", "Space");
    case KDone: return L("COD2QOL_OSK_DONE", "Done");
    default: buf[0] = charOf(k); buf[1] = 0; return buf;
    }
}

// key centre in units (for up/down moves keep the column position)
float keyCenter(int r, int i) {
    float u = 0;
    for (int j = 0; j < i; ++j) u += float(g_keys[r][j].units);
    return u + float(g_keys[r][i].units) * 0.5f;
}

void pressKey(const Key& k) {
    switch (k.kind) {
    case KChar:
    case KSpace: {
        char c = charOf(k);
        if (allowed(c)) gamepad::injectChar(static_cast<unsigned char>(c));
        break;
    }
    case KBack: gamepad::injectChar(8); break;
    case KShift: g_shift = !g_shift; break;
    case KDone: gamepad::injectKey(K_ENTER); break;
    }
}

void drawKeyboard() {
    buildLayout();
    const float x0 = 104, unitW = 36, keyH = 26, gap = 3, y0 = 300;
    static const float cPanel[4] = {0.f, 0.f, 0.f, 0.88f};
    static const float cLine[4] = {0.75f, 0.62f, 0.30f, 1.f};
    static const float cKey[4] = {0.22f, 0.22f, 0.22f, 0.95f};
    static const float cSel[4] = {0.80f, 0.66f, 0.28f, 1.f};
    static const float cText[4] = {0.95f, 0.95f, 0.95f, 1.f};
    static const float cDark[4] = {0.05f, 0.05f, 0.05f, 1.f};
    static const float cDim[4] = {0.45f, 0.45f, 0.45f, 1.f};
    fill(x0 - 14, y0 - 42, kCols * unitW + 28, 5 * (keyH + gap) + 72, cPanel);
    fill(x0 - 14, y0 - 42, kCols * unitW + 28, 2, cLine);

    // current text with cursor
    uint8_t* item = editItem();
    const char* dvarName = item ? at<const char*>(item, 0x2C0) : nullptr;
    using GetString_t = const char* (*)(const char*);
    const char* value = dvarName ? reinterpret_cast<GetString_t>(addr::Dvar_GetString)(dvarName) : "";
    char shown[300];
    snprintf(shown, sizeof(shown), "%s_", value ? value : "");
    fill(x0, y0 - 34, kCols * unitW - gap, 24, cKey);
    text(shown, x0 + 6, y0 - 34 + 12 + textHeight(0.32f) * 0.5f, 0.32f, cText);

    char buf[2];
    for (int r = 0; r < kRows; ++r) {
        float x = x0, y = y0 + r * (keyH + gap);
        for (int i = 0; i < g_rowLen[r]; ++i) {
            const Key& k = g_keys[r][i];
            float w = k.units * unitW - gap;
            bool sel = (r == g_row && i == g_col);
            fill(x, y, w, keyH, sel ? cSel : cKey);
            textCentered(labelOf(k, buf), x + w * 0.5f, y + keyH * 0.5f, 0.30f,
                         !keyEnabled(k) ? cDim : (sel ? cDark : cText));
            x += k.units * unitW;
        }
    }
    // button hints
    char hint[300];
    snprintf(hint, sizeof(hint), "%s %s    %s %s    %s %s    %s %s    %s/%s %s    %s %s", glyphs::auxKeyName(1),
             L("COD2QOL_OSK_TYPE", "Type"), glyphs::auxKeyName(3), L("COD2QOL_OSK_DELETE", "Delete"),
             glyphs::auxKeyName(4), L("COD2QOL_OSK_SHIFT", "Shift"), glyphs::auxKeyName(10),
             L("COD2QOL_OSK_DONE", "Done"), glyphs::auxKeyName(5), glyphs::auxKeyName(6),
             L("COD2QOL_OSK_CURSOR", "Cursor"), glyphs::auxKeyName(2), L("COD2QOL_OSK_CANCEL", "Cancel"));
    textCentered(hint, x0 + kCols * unitW * 0.5f, y0 + 5 * (keyH + gap) + 12, 0.24f, cText);
}

void (*oMenu_PaintAll)(void*) = nullptr;
void hkMenu_PaintAll(void* dc) {
    oMenu_PaintAll(dc);
    if (reinterpret_cast<uintptr_t>(dc) == addr::uiDC && oskActive()) drawKeyboard();
}

// While the pad drives a menu, park the UI mouse cursor off screen: Item_SetFocus
// refuses focus while the cursor hovers another open menu, and the cursor would
// only be in the way. Real mouse movement brings it back where it was.
void parkCursor() {
    auto dc = reinterpret_cast<uint8_t*>(addr::uiDC);
    if (KeyCatchers() == 0 || !padDriven()) return;
    if (at<int>(dc, 0xC) != kParked) g_savedX = at<int>(dc, 0xC), g_savedY = at<int>(dc, 0x10);
    at<int>(dc, 0xC) = kParked;
    at<int>(dc, 0x10) = kParked;
}

// Menu_HandleMouseMove re-applies mouse hover and clears the item focus when the
// cursor is outside the menu - skipped while the pad drives the menus.
int (*oMenu_HandleMouseMove)(void*, void*, float, float) = nullptr;
int hkMenu_HandleMouseMove(void* dc, void* menu, float x, float y) {
    if (padDriven()) return 0;
    return oMenu_HandleMouseMove(dc, menu, x, y);
}

void frame() {
    parkCursor();
    bool a = oskActive();
    if (a && !g_wasActive) {
        buildLayout();
        g_row = 1, g_col = 0, g_shift = false;
        gamepad::injectKey(K_END);  // type at the end of existing text
        QOL_LOG("pad_menu: on-screen keyboard opened");
    } else if (!a && g_wasActive) {
        QOL_LOG("pad_menu: on-screen keyboard closed");
    }
    g_wasActive = a;
}

void cmdStatus() {
    uint8_t* item = editItem();
    auto dc = reinterpret_cast<uint8_t*>(addr::uiDC);
    int open = at<int>(dc, 0x170);  // menu stack: dc+0x130, count dc+0x170
    uint8_t* top = open > 0 ? reinterpret_cast<uint8_t**>(dc + 0x130)[open - 1] : nullptr;
    uint8_t* focus = top ? focusedItem(top) : nullptr;
    const char* fdvar = focus ? at<const char*>(focus, 0x2C0) : nullptr;
    const char* fname = focus ? at<const char*>(focus, 0xC0) : nullptr;
    const char* mname = top ? at<const char*>(top, 0xC0) : nullptr;
    Com_Printf("pad_menu: menu '%s' focus '%s' type %d dvar '%s' cursor %d | editing %d osk %d bindWait %d\n",
               mname ? mname : "", fname ? fname : "", focus ? at<int>(focus, 0x270) : -1, fdvar ? fdvar : "",
               focus ? at<int>(focus, 0x2DC) : -1, editing(), oskActive(), bindWaiting());
    (void)item;
    char line[512];
    int n = snprintf(line, sizeof(line), "pad_menu: device %s cursor %d,%d open:",
                     gamepad::lastDevice() == gamepad::Device::Gamepad ? "pad" : "kbm", at<int>(dc, 0xC), at<int>(dc, 0x10));
    for (int i = 0; i < open && n < 480; ++i) {
        uint8_t* m = reinterpret_cast<uint8_t**>(dc + 0x130)[i];
        const char* nm = at<const char*>(m, 0xC0);
        n += snprintf(line + n, sizeof(line) - n, " %s[f%X c%d]", nm ? nm : "?", at<uint32_t>(m, 0xE8) & 0xF,
                      at<int>(m, 0x220));
    }
    Com_Printf("%s\n", line);
}
} // namespace

bool oskActive() {
    return editing() && editItem() && gamepad::padType() != 0 &&
           gamepad::lastDevice() == gamepad::Device::Gamepad && KeyCatchers() != 0;
}

// The screen after loading a level ("pregame": click to start the mission) is one
// invisible full-screen button whose action runs "uiScript playerstart". A / Start
// run that action directly.
bool pregameStart() {
    auto dc = reinterpret_cast<uint8_t*>(addr::uiDC);
    int open = at<int>(dc, 0x170);
    if (open <= 0 || KeyCatchers() == 0) return false;
    uint8_t* menu = reinterpret_cast<uint8_t**>(dc + 0x130)[open - 1];
    const char* mname = at<const char*>(menu, 0xC0);
    if (!mname || strcmp(mname, "pregame") != 0) return false;
    int n = at<int>(menu, 0x218);
    auto items = at<uint8_t**>(menu, 0x27C);
    for (int i = 0; items && i < n; ++i) {
        const char* iname = at<const char*>(items[i], 0xC0);
        const char* action = at<const char*>(items[i], 0x2B0);
        if (iname && strcmp(iname, "butn") == 0 && action && *action) {
            QOL_LOG("pad_menu: start mission (pregame)");
            reinterpret_cast<RunScript_t>(addr::Item_RunScript)(dc, items[i], action);
            return true;
        }
    }
    return false;
}

bool bindWaiting() { return *reinterpret_cast<int*>(addr::ui_waitingForKey) != 0 && KeyCatchers() != 0; }

void oskButton(int aux) {
    buildLayout();
    switch (aux) {
    case 0: pressKey(g_keys[g_row][g_col]); break;            // A
    case 1: gamepad::injectKey(K_ESCAPE); break;               // B: stop editing
    case 2: gamepad::injectChar(8); break;                     // X: backspace
    case 3: g_shift = !g_shift; break;                         // Y
    case 4: gamepad::injectKey(K_LEFT); break;                 // LB: cursor left
    case 5: gamepad::injectKey(K_RIGHT); break;                // RB: cursor right
    case 9: gamepad::injectKey(K_ENTER); break;                // START: done
    case 12: oskMove(0, -1); break;
    case 13: oskMove(0, 1); break;
    case 14: oskMove(-1, 0); break;
    case 15: oskMove(1, 0); break;
    default: break;
    }
}

void oskMove(int dx, int dy) {
    buildLayout();
    if (dx) {
        g_col = (g_col + dx + g_rowLen[g_row]) % g_rowLen[g_row];
    } else if (dy) {
        float c = keyCenter(g_row, g_col);
        g_row = (g_row + dy + kRows) % kRows;
        int best = 0;
        float bestD = 1e9f;
        for (int i = 0; i < g_rowLen[g_row]; ++i) {
            float dd = keyCenter(g_row, i) - c;
            if (dd < 0) dd = -dd;
            if (dd < bestD) bestD = dd, best = i;
        }
        g_col = best;
    }
}

void install() {
    // list box: verify the call sequence before patching it
    static const uint8_t kExpect[] = {0x51, 0x57, 0x8B, 0xC3, 0x8B, 0xCE, 0xE8};
    if (std::memcmp(reinterpret_cast<void*>(addr::ListBoxKeyCall), kExpect, sizeof(kExpect)) == 0) {
        hooks::jmp(addr::ListBoxKeyCall, reinterpret_cast<void*>(&qol_listBoxKeyStub));
        hooks::nop(addr::ListBoxKeyCall + 5, 1);
        QOL_LOG("pad_menu: list boxes accept keys without the mouse");
    } else {
        QOL_LOG("pad_menu: list box call site differs - not patched");
    }
    hooks::create(reinterpret_cast<void*>(addr::Menu_HandleKey), reinterpret_cast<void*>(&hkMenu_HandleKey),
                  reinterpret_cast<void**>(&oMenu_HandleKey), "Menu_HandleKey");
    hooks::create(reinterpret_cast<void*>(addr::Menu_HandleMouseMove),
                  reinterpret_cast<void*>(&hkMenu_HandleMouseMove), reinterpret_cast<void**>(&oMenu_HandleMouseMove),
                  "Menu_HandleMouseMove");
    hooks::create(reinterpret_cast<void*>(addr::UI_MouseEvent), reinterpret_cast<void*>(&qol_hk_UIMouseEvent),
                  &qol_orig_UIMouseEvent, "UI_MouseEvent");
    hooks::create(reinterpret_cast<void*>(addr::Menu_PaintAll), reinterpret_cast<void*>(&hkMenu_PaintAll),
                  reinterpret_cast<void**>(&oMenu_PaintAll), "Menu_PaintAll");
    game_hooks::onFrame(frame);
    game_hooks::onInitDvars([] {
        Cmd_AddCommand("qol_menustatus", cmdStatus);
        // test helper: feed a mouse movement into the engine's mouse path
        Cmd_AddCommand("qol_mousesim", [] { qol_CL_MouseEvent(8, 4); });
    });
}
} // namespace qol::pad_menu
