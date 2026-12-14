#pragma once
// Controller-only menu use: list boxes without mouse, Enter = double-click on
// lists, pad buttons in bind items, on-screen keyboard for text fields.
namespace qol::pad_menu {
void install();
bool oskActive();               // a text field is edited and the pad is the active device
bool bindWaiting();
bool pregameStart();            // "click to start" screen open: start the mission (true if done)             // a bind item waits for a key
void oskButton(int aux);        // pad button index (AUX number - 1) pressed while oskActive()
void oskMove(int dx, int dy);   // move the selection
}
