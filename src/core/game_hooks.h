#pragma once
// Engine lifecycle hooks shared by all feature modules.
namespace qol::game_hooks {
using Callback = void (*)();
void onInitDvars(Callback cb);  // after Com_InitDvars: register dvars/commands here
void onFrame(Callback cb);      // start of every Com_Frame (main thread)
bool install();
} // namespace qol::game_hooks
