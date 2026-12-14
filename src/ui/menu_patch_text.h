#pragma once
// Run-time patches of the game's own menu files (see menu_patch_text.cpp).
#include <string>
namespace qol::menu_patch {
std::string normalizeNewlines(const std::string& in);  // CRLF -> LF
bool patchOptionsMenu(std::string& text);
bool patchGraphicsMenu(std::string& text);
}
