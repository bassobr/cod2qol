# Changelog

## 1.0.3 - 2026-12-14

- Controller prompts in more hints:
  - the engine's own prompts (pick up a weapon, hold breath, climb over, use) named "keyboard key or pad button" -
    now only the pad button, e.g. "USE [X]"; grenades named mouse and keyboard only
  - level-script hints for movement (rope climbing in Pointe du Hoc, tutorials) name the stick
  - the Moscow tutorial's look and move hints ("[MOUSE]", WASD) and the aim hint ("press again to stop" while LT is
    held) have controller versions
  - USE prompts name the use/reload button (X) instead of a second use binding

## 1.0.2 - 2026-12-14

- Fix: level hints that ask the script for a key (`getKeyBinding`), such as "Look through your binoculars by pressing
  ..." in Demolition, named the keyboard key (B) while playing with a controller. With the controller in use they now
  name its button (e.g. LS / L3); the keyboard key stays the second binding.

## 1.0.1 - 2026-12-14

- Fix: a crash after *Apply* on the Display or Graphics page (or any `vid_restart`) when the renderer DLL came back at
  another address. The game keeps its render backend thread across a renderer restart and only works when the
  renderer returns to the same address - without the mod, too. The mod now keeps the renderer at its address.
- The installers remove `main/zz_cod2qol.iwd` of earlier test builds.

## 1.0.0 - 2026-12-14

The first public release.

- Display: native aspect ratio with Hor+ field of view up to 32:9, every adapter mode plus the desktop resolution and a
  custom mode (up to 5120x2160), borderless window for non-native modes, FOV slider; survives `vid_restart`.
- Frame rate: a precise limiter (high-resolution waitable timer) instead of the engine's millisecond sleep - 30 to 240
  fps exact, unlimited, or the display's refresh rate (gamescope's limits on the Steam Deck); `qol_fpsstats`.
- Graphics: "Override graphics quality" with the presets Original, High and Maximum (16x anisotropy, 8x MSAA - the
  renderer's 4x limit raised -, supersampled alpha, up to 32 dynamic lights, full model detail at any distance). The
  options a preset controls are greyed out and locked in the game's graphics menu; the game keeps writing your own
  values to its config.
- Sound: EAX 3 through DSOAL + OpenAL Soft 1.25.2 shipped beside the mod (no system overrides, also under Proton),
  optional HRTF.
- Controller (SDL3 3.4.22): buttons as bindable keys (AUX1-16) with the Xbox 360 default layout, analog movement and
  look, separate aiming sensitivity, hold or toggle aiming, rumble, gyro aiming, the stick layouts (Default, Southpaw,
  Legacy, Legacy Southpaw) and the Finest Hour button layout of the console versions, button prompts for Xbox,
  PlayStation, Nintendo and Steam Deck controllers in every hint.
- Controller-only menus: list boxes, key binding with the pad's own buttons, an on-screen keyboard for profile and save
  names, dialogs focus their first button, "Press A to start the mission"; the mouse takes over again as soon as it
  moves.
- Controller assist (Off / Light / Strong, only while playing with a pad): enemy accuracy, health and grace period,
  weapon kick, aim slowdown near visible enemies, aim snap when aiming down the sights.
- Menus: Options > Modern Options in the game's language (English, German, French, Italian, Spanish, Polish and
  Russian translated). The game's own menu files are patched while they load - none of them is shipped.
- Comfort: intro videos skipped, settings in `cod2qol/cod2qol.cfg`, log, crash dumps, a build check that leaves other
  game versions alone.
- Tested on a Steam Deck OLED (SteamOS, Proton) and a ROG Xbox Ally X (Windows 11).

Known limitations:

- Only the Steam release with patch 1.3 is supported; other builds are detected and left unchanged.
- The Classic, Lefty and Diver button layouts of the Xbox 360 version are not reproduced: their bindings are not
  documented anywhere.
