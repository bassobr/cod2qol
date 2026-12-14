#pragma once
// cod2qol's own translations. Strings live in loc_strings.gen.h (generated
// from assets/strings/*.json) and are served through a hook on the engine's
// string lookup, so menus can use "@COD2QOL_<KEY>" like any game string.
namespace qol::loc {
bool install();
int language();                   // current loc_language index (0 = english)
const char* get(const char* key); // e.g. "COD2QOL_SECTION"; nullptr if unknown
}
