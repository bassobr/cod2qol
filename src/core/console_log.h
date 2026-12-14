#pragma once
// Mirrors the game console (Com_Printf) into cod2qol.log while an autotest
// runs or qol_debug is set - the only way to see engine messages remotely.
namespace qol::console_log {
bool install();
void setForced(bool on);  // autotest forces mirroring regardless of qol_debug
// Called for every console line (colour codes stripped). Keep it cheap and do
// not call back into the engine from it - defer work to a frame callback.
using Listener = void (*)(const char* line);
void addListener(Listener fn);
}
