# Installing cod2qol

cod2qol works with **Call of Duty 2 from Steam, patch 1.3**. It changes only the singleplayer (`CoD2SP_s.exe`); the
multiplayer is untouched. It contains no game files - you need your own copy of the game.

## Windows

1. In Steam: *Call of Duty 2* > right click > *Manage* > *Browse local files*. That folder is the game folder
   (usually `C:\Program Files (x86)\Steam\steamapps\common\Call of Duty 2`).
2. Extract `cod2qol-v<version>-win32.zip` into the game folder, so that `install-cod2qol.cmd` sits next to
   `CoD2SP_s.exe`.
3. Double-click `install-cod2qol.cmd`. It keeps the game's `mss32.dll` as `mss32_orig.dll` and puts the mod in its
   place. If Windows reports "Access denied": right click > *Run as administrator*.
4. Start the game from Steam as usual (singleplayer).

## Steam Deck / Linux (Proton)

1. Switch to Desktop Mode.
2. Extract the archive into `~/.local/share/Steam/steamapps/common/Call of Duty 2` (or the game's folder in your Steam
   library on the SD card).
3. Run `install-cod2qol.sh` there (file manager: right click > *Run*, or `./install-cod2qol.sh` in a terminal).
4. Back to Gaming Mode and start the game normally - no launch options and no Proton settings are needed.

**Steam Input:** the game now has native controller support. Steam's suggested gamepad template is fine; templates
that map the sticks to keyboard keys (WASD) cause doubled input.

## After "Verify integrity of game files" or a Steam update

Steam restores the game's own `mss32.dll` and the mod is inactive. Run the installer again; it recognises the restored
DLL and keeps it as `mss32_orig.dll` once more.

## Uninstall

Run `uninstall-cod2qol.cmd` (Windows) or `./uninstall-cod2qol.sh` (Linux). It puts the original `mss32.dll` back and
removes the mod's files, including its folder `cod2qol` with the mod's own settings. The game's settings in your player
profile are not touched - the mod never writes its graphics presets there.

## Settings

Everything is in the game: *Options* > *Modern Options* with the pages Display, Graphics, Audio, Controller and Misc.
The settings are stored in `cod2qol/cod2qol.cfg` next to the game (delete it to return to the defaults). Every setting
and console command is described in [docs/SETTINGS.md](docs/SETTINGS.md).

Some starting points:

- **Display:** the aspect ratio follows your screen; on 21:9 and 32:9 the view is widened (Hor+). Resolutions beyond
  the game's list (desktop resolution, a custom mode) appear in the game's own resolution list.
- **Frame rate:** *Auto* matches the display's refresh rate (90 Hz on the Steam Deck OLED, 120 Hz on a ROG Ally).
- **Graphics:** with *Override graphics quality* on, the preset decides the options it controls and those options are
  greyed out in the game's graphics menu. With it off, the game's graphics menu applies unchanged. *Apply* restarts the
  renderer.
- **Controller:** the gamepad works in every menu (D-pad / left stick to move, A to select, B to go back, Start for the
  menu). Text fields open an on-screen keyboard (A type, X delete, Y shift, LB/RB move the cursor, Start done,
  B cancel). In key binding, press the pad button you want; Start cancels, View clears the binding.

## Troubleshooting

- **Log:** `cod2qol/cod2qol.log` in the game folder. It names the game build and every feature that was switched on.
- **Crash dumps:** `cod2qol/crash/`.
- **A different game build:** the mod writes "executable not recognised" to the log and stays off.
- **Console** (`~`): `qol_status`, `qol_display`, `qol_padstatus`, `qol_gfx`, `qol_fpsstats`.
- **No sound or crackling:** turn EAX off on the Audio page (the game then uses its normal 3D sound).
- **"Run in safe mode?"** after a crash: answer *No*; the mod is not the cause of that question.

Please attach the log when you open an issue.
