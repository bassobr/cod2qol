# Legal notes

This is not legal advice; it describes how cod2qol is set up.

## No game files

- The repository and the release packages contain **no** files from Call of Duty 2: no executable, DLLs, `.iwd`
  archives, menu files, scripts, textures, sounds or extracted data.
- The game's menus that the mod extends (`ui/options.menu`, `ui/options_graphics.menu`) are read from the player's own
  installation and changed in memory while the game loads them; the repository holds only the rules of those changes
  and the mod's own menu, which is compiled into the DLL.
- Users supply their own legally acquired copy (Steam, patch 1.3). The installer keeps the game's `mss32.dll` as
  `mss32_orig.dll` and puts the mod in its place; the uninstaller restores it. No other game file is changed on disk;
  the mod's changes exist only in memory while the game runs.
- The build check rejects other versions of the game; it does not grant any rights.

## The mod itself

- cod2qol is its author's own code under the MIT licence (`LICENSE`). Its hooks name addresses of the game's functions
  and data (`docs/RE_NOTES.md`) - the usual model of fix and enhancement mods for older PC games.
- Reverse engineering and the distribution of mods may be restricted by the game's licence and by local law; users and
  contributors are responsible for their own use.
- Not affiliated with or endorsed by Activision or Infinity Ward. "Call of Duty" is named only to identify the game the
  mod works with; no logos, cover art or other marks of the game are used. The in-game menu uses the game's own
  localised strings where it shows the game's own options.

## Third-party components

- SDL3 (zlib) and MinHook (BSD 2-Clause): statically linked into the mod.
- DSOAL (LGPL-2.1) and OpenAL Soft 1.25.2 (LGPL-2.0): the separate, replaceable `dsoal-dsound.dll` and
  `dsoal-aldrv.dll`. Their complete corresponding source is attached to every GitHub release.
- Details: `THIRD_PARTY_NOTICES.md`, licence texts in `licenses/`.
