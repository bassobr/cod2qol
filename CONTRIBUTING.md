# Contributing to cod2qol

Thanks for your interest. Bug reports with a `cod2qol/cod2qol.log` help the most - please use the issue templates.

## Ground rules

- **No game files.** Do not add or attach anything from Call of Duty 2 (executables, DLLs, `.iwd` archives, menu files,
  scripts, textures, sounds, extracted data). The game's menus are patched at run time from the player's own copy
  (`src/ui/menu_patch_text.cpp`); keep it that way.
- **The original stays the default.** A feature that changes the game's behaviour is a setting with the original
  behaviour as its default, unless it only fixes something (frame limiter, aspect ratio). Name it `qol_*`, register it
  through `settings::register*` and describe it in `docs/SETTINGS.md`; translations go to
  `assets/strings/cod2qol.json` (`tools/assets.py build`).
- **Hooks are documented.** A new hook or byte patch gets its address and findings in `docs/RE_NOTES.md` and its
  constant in `src/core/addresses_steam13.h`. Byte patches check the bytes they expect before writing.
- **Tested in the game.** Changes are checked with an autotest (`assets/autotest/*.cfg`, run by `tools/run_test.sh`)
  on Windows and, where it matters, under Proton.
- **English** in code, comments, documentation and commit messages.
- **Licences.** Your contribution is under the MIT licence (`LICENSE`). Third-party code only under a licence that
  allows this (zlib / MIT / BSD; LGPL only as a separate DLL), listed in `THIRD_PARTY_NOTICES.md` with its text in
  `licenses/`.

## Building and testing

See "Build from source" in `README.md`. Before a pull request:

```sh
cmake --build build && python3 tools/assets.py build
tools/run_test.sh ally release          # a Windows device (tools/devices.env)
tools/run_test.sh deck release          # a Steam Deck
```

Say in the pull request what you tested it on (device, GPU, resolution, Proton version).
