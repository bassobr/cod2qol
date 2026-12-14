#pragma once
// Difficulty scaling for gamepad play: enemy accuracy, player health, aim
// slowdown and aim snap (qol_padAssist 0 off / 1 light / 2 strong).
namespace qol::pad_assist {
void install();
float lookScale();                              // right-stick multiplier (aim slowdown)
void onAimPressed();                            // LT pressed in game
void updateSnap(float* viewangles, float dt);   // cl.viewangles[pitch, yaw]
}
