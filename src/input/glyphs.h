#pragma once
// Phase 6: controller button prompts.
//  - display names for the pad keys (KEY_AUX1..16) matching the controller
//    family (Xbox / Steam Deck / PlayStation / Nintendo), coloured like the
//    real buttons
//  - "[{command}]" placeholders in hint texts are replaced by the pad button
//    bound to that command while the gamepad was the last device used
namespace qol::glyphs {
void install();
const char* auxKeyName(int aux);           // aux = 1..16
const char* substitute(const char* text);  // returns text itself when nothing changes
const char* padText(const char* ref);      // a controller version of a tutorial text, or nullptr
}
