#pragma once
// Phase 5: SDL3 gamepad -> engine key events, analog move/look, menu navigation.
namespace qol::gamepad {
void install();

enum class Device { KeyboardMouse, Gamepad };
Device lastDevice();          // device that produced the last button press
int padType();                // SDL_GamepadType of the active pad (0 = none)
int faceLabel(int auxIndex);  // SDL_GamepadButtonLabel for A/B/X/Y (aux index 0..3), else 0
void noteKeyboardMouse();     // called for real keyboard/mouse key events
void injectKey(int key);      // key down + up, not counted as keyboard use
void injectChar(int ch);      // character event (text fields), not counted as keyboard use
}
