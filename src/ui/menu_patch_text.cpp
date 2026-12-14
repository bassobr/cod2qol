// Text transformations of the game's own menu files (no Windows or engine code, so the
// host test tools/test_menu_patch.sh can check them against the expected output).
//  - ui/options.menu:          "Modern Options" section, close our page with the originals, and the
//                              mod's own menu (qol_options) appended as a further menuDef
//  - ui/options_graphics.menu: greyed, locked copies of the options a graphics preset controls
#include "ui/menu_patch_text.h"
#include "ui/menu_patch.gen.h"
#include <cctype>
#include <cstring>

namespace qol::menu_patch {
namespace {
bool isSpace(char c) { return c == ' ' || c == '\t' || c == '\n' || c == '\r'; }
bool isWordChar(char c) { return isalnum(static_cast<unsigned char>(c)) || c == '_'; }

std::string closeLine(const std::string& indent) { return indent + "close " + gen::kMenuName + ";\n"; }

// the block's end: index after the brace that closes the '{' at 'open'
size_t matchBrace(const std::string& s, size_t open) {
    int depth = 0;
    for (size_t i = open; i < s.size(); ++i) {
        if (s[i] == '{') ++depth;
        else if (s[i] == '}' && --depth == 0) return i + 1;
    }
    return std::string::npos;
}

// removes every "\n<ws>dvar[Tt]est "..." <ws> (show|hide)[Dd]var { ... }"
std::string removeConditions(std::string b) {
    for (size_t i = 0; (i = b.find('\n', i)) != std::string::npos;) {
        size_t p = i + 1;
        while (p < b.size() && isSpace(b[p])) ++p;
        bool ok = b.compare(p, 4, "dvar") == 0 && (b.compare(p + 4, 4, "Test") == 0 || b.compare(p + 4, 4, "test") == 0);
        if (ok) {
            p += 8;
            size_t q = p;
            while (q < b.size() && isSpace(b[q])) ++q;
            ok = q < b.size() && b[q] == '"';
            if (ok) {
                q = b.find('"', q + 1);
                ok = q != std::string::npos;
            }
            if (ok) {
                ++q;
                size_t ws = q;
                while (q < b.size() && (b[q] == ' ' || b[q] == '\t' || b[q] == '\r')) ++q;
                ok = q < b.size() && b[q] == '\n' && q >= ws;
                if (ok) {
                    ++q;
                    while (q < b.size() && isSpace(b[q])) ++q;
                    ok = (b.compare(q, 4, "show") == 0 || b.compare(q, 4, "hide") == 0) &&
                         (b.compare(q + 4, 4, "Dvar") == 0 || b.compare(q + 4, 4, "dvar") == 0);
                    if (ok) {
                        q += 8;
                        while (q < b.size() && isSpace(b[q])) ++q;
                        ok = q < b.size() && b[q] == '{';
                        if (ok) {
                            size_t close = b.find('}', q);
                            ok = close != std::string::npos;
                            if (ok) {
                                b.erase(i, close + 1 - i);
                                continue;
                            }
                        }
                    }
                }
            }
        }
        ++i;
    }
    return b;
}

std::string rstrip(std::string s) {
    while (!s.empty() && isSpace(s.back())) s.pop_back();
    return s;
}

// value of the first `name "..."` keyword in the block ("" if none)
std::string keywordString(const std::string& b, const char* keyword) {
    size_t n = strlen(keyword);
    for (size_t i = 0; (i = b.find(keyword, i)) != std::string::npos; i += n) {
        if (i > 0 && isWordChar(b[i - 1])) continue;
        size_t p = i + n;
        if (p >= b.size() || !isSpace(b[p])) continue;
        while (p < b.size() && isSpace(b[p])) ++p;
        if (p >= b.size() || b[p] != '"') continue;
        size_t e = b.find('"', p + 1);
        if (e == std::string::npos) return "";
        return b.substr(p + 1, e - p - 1);
    }
    return "";
}

std::string lowered(std::string s) {
    for (char& c : s) c = char(tolower(static_cast<unsigned char>(c)));
    return s;
}

const gen::Lock* findLock(int half, const std::string& block) {
    std::string dvar = lowered(keywordString(block, "dvar"));
    std::string text = keywordString(block, "text");
    for (const auto& l : gen::kLocks) {
        if (l.half != half) continue;
        if (!dvar.empty() ? dvar == l.key : (text == l.key && text[0] == '@')) return &l;
    }
    return nullptr;
}

std::string lockItem(const std::string& block, const gen::Lock& l) {
    std::string base = rstrip(block);
    base.pop_back();  // the closing brace
    base = removeConditions(rstrip(base));
    std::string normal = base + "\n\t\tdvarTest \"" + l.test + "\"\n\t\tshowDvar { " + l.normal + " }\n\t}";
    std::string grey = base;
    bool hadFore = false;
    for (size_t i = 0; (i = grey.find("forecolor", i)) != std::string::npos;) {
        if ((i > 0 && isWordChar(grey[i - 1])) || (i + 9 < grey.size() && isWordChar(grey[i + 9]))) { i += 9; continue; }
        size_t e = grey.find('\n', i);
        if (e == std::string::npos) e = grey.size();
        grey.replace(i, e - i, "forecolor GLOBAL_DISABLED_COLOR");
        i += 31;
        hadFore = true;
    }
    if (!hadFore) grey += "\n\t\tforecolor GLOBAL_DISABLED_COLOR";
    if (*l.extra) {
        size_t list = grey.find("dvarFloatList");
        if (list != std::string::npos) {
            size_t open = grey.find('{', list);
            size_t close = open == std::string::npos ? open : grey.find('}', open);
            if (close != std::string::npos) {
                size_t end = close;
                while (end > open + 1 && isSpace(grey[end - 1])) --end;
                grey.replace(end, close + 1 - end, std::string(" ") + l.extra + " }");
            }
        }
    }
    grey += std::string("\n\t\tdvarTest \"") + l.test + "\"\n\t\tshowDvar { " + l.locked + " }\n\t\tdisableDvar { " +
            l.locked + " }\n\t}";
    return normal + "\n\titemDef\n" + grey.substr(grey.find('{'));
}

std::string hintItem(int y) {
    return std::string("\n\titemDef\n\t{\n\t\tname qol_gfxlock_hint\n\t\ttext \"@COD2QOL_GFX_LOCKED\"\n"
                       "\t\ttype ITEM_TYPE_TEXT\n\t\trect 0 ") +
           std::to_string(y) +
           " OPTIONS_BIND_SIZE\n\t\torigin OPTIONS_ITEM_ORIGIN\n\t\ttextstyle OPTIONS_ITEM_TEXT_STYLE\n"
           "\t\ttextalign OPTIONS_ITEM_ALIGN\n\t\ttextalignx OPTIONS_ITEM_ALIGN_X\n\t\ttextaligny OPTIONS_ITEM_ALIGN_Y\n"
           "\t\ttextscale OPTIONS_CONTROL_TXTSCALE\n\t\tforecolor .9 .75 .35 1\n\t\tvisible 1\n\t\tdecoration\n"
           "\t\tdvarTest \"ui_qol_gfxlock\"\n\t\tshowDvar { \"1\" }\n\t}\n";
}
} // namespace

std::string normalizeNewlines(const std::string& in) {
    std::string out;
    out.reserve(in.size());
    for (size_t i = 0; i < in.size(); ++i)
        if (!(in[i] == '\r' && i + 1 < in.size() && in[i + 1] == '\n')) out += in[i];
    return out;
}

bool patchOptionsMenu(std::string& s) {
    if (s.find("qol_section") != std::string::npos) return false;  // already patched (an old copy): leave it
    // 1) every "\n<tabs>open options_<page>;" also closes our page
    for (size_t i = 0; (i = s.find("open options_", i)) != std::string::npos;) {
        size_t lineStart = s.rfind('\n', i);
        bool tabsOnly = lineStart != std::string::npos && lineStart + 1 < i;
        for (size_t k = lineStart + 1; tabsOnly && k < i; ++k) tabsOnly = s[k] == '\t';
        size_t p = i + 13;
        while (p < s.size() && (islower(static_cast<unsigned char>(s[p])) || s[p] == '_')) ++p;
        if (!tabsOnly || p == i + 13 || p >= s.size() || s[p] != ';') { i += 13; continue; }
        std::string close = "\n" + s.substr(lineStart + 1, i - lineStart - 1) + "close " + gen::kMenuName + ";";
        s.insert(lineStart, close);
        i += close.size() + 13;
    }
    // 2) closing the options menu closes our page (first "onClose<ws>{\n")
    size_t onClose = s.find("onClose");
    if (onClose == std::string::npos) return false;
    size_t brace = onClose + 7;
    while (brace < s.size() && isSpace(s[brace])) ++brace;
    if (brace + 1 >= s.size() || s[brace] != '{' || s[brace + 1] != '\n') return false;
    s.insert(brace + 2, closeLine("\t\t\t"));
    // 3) the section right before the Back button
    size_t back = s.find("text \"@MENU_BACK\"");
    if (back == std::string::npos) return false;
    size_t item = s.rfind("itemDef", back);
    if (item == std::string::npos) return false;
    size_t line = s.rfind('\n', item);
    line = line == std::string::npos ? 0 : line + 1;
    s.insert(line, gen::kSectionItems);
    // 4) the Back button a little further down
    const char* rectOld = "rect 385 380 130 13";
    size_t r = s.find(rectOld);
    if (r == std::string::npos || s.find(rectOld, r + 1) != std::string::npos) return false;
    s.replace(r, strlen(rectOld), "rect 385 388 130 13");
    // 5) the mod's own menu, as a further menuDef of this file (before its closing brace)
    size_t last = s.rfind('}');
    if (last == std::string::npos) return false;
    s.insert(last, std::string(gen::kOwnMenu) + "\n");
    return true;
}

bool patchGraphicsMenu(std::string& s) {
    if (s.find("ui_qol_gfxlock") != std::string::npos) return false;  // already patched (an old copy)
    size_t first = s.find("menuDef");
    size_t second = first == std::string::npos ? first : s.find("menuDef", first + 7);
    if (second == std::string::npos) return false;
    std::string out;
    size_t last = 0;
    for (size_t i = 0; (i = s.find("itemDef", i)) != std::string::npos;) {
        size_t open = i + 7;
        while (open < s.size() && isSpace(s[open])) ++open;
        if (open >= s.size() || s[open] != '{') { i += 7; continue; }
        size_t end = matchBrace(s, open);
        if (end == std::string::npos) return false;
        std::string block = s.substr(i, end - i);
        const gen::Lock* l = findLock(i < second ? 1 : 2, block);
        out += s.substr(last, i - last);
        out += l ? lockItem(block, *l) : block;
        last = i = end;
    }
    out += s.substr(last);
    s.swap(out);
    // greyed text colour for disabled items in both menus
    for (size_t i = 0; (i = s.find("name", i)) != std::string::npos; i += 4) {
        size_t ls = s.rfind('\n', i);
        if (ls == std::string::npos) continue;
        bool ws = true;
        for (size_t k = ls + 1; k < i; ++k) ws &= isSpace(s[k]);
        if (!ws) continue;
        size_t p = i + 4;
        if (p >= s.size() || !isSpace(s[p])) continue;
        while (p < s.size() && isSpace(s[p]) && s[p] != '\n') ++p;
        bool texture = s.compare(p, 24, "options_graphics_texture") == 0;
        bool main = s.compare(p, 16, "options_graphics") == 0 && !texture;
        size_t after = p + (texture ? 24 : 16);
        if (!(main || texture) || (after < s.size() && isWordChar(s[after]))) continue;
        size_t eol = s.find('\n', p);
        if (eol == std::string::npos) continue;
        std::string indent = s.substr(ls + 1, i - ls - 1);
        s.insert(eol, "\n" + indent + "disablecolor GLOBAL_DISABLED_COLOR");
    }
    // hints while locked: above the graphics page's first row, below the popup's rows
    first = s.find("menuDef");
    second = s.find("menuDef", first + 7);
    size_t lastBrace = s.rfind('}');
    size_t close2 = lastBrace == std::string::npos ? lastBrace : s.rfind('}', lastBrace - 1);
    size_t close1 = s.rfind('}', second);
    if (close1 == std::string::npos || close2 == std::string::npos) return false;
    s.insert(close2, hintItem(85));
    s.insert(close1, hintItem(-18));
    return true;
}
} // namespace qol::menu_patch
