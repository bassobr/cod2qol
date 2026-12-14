# cod2qol

A modernisation mod for **Call of Duty 2** (singleplayer, Steam, patch 1.3): one DLL that the unchanged original game
loads from its folder. Any resolution with the right field of view, a precise frame limiter, EAX sound without EAX
hardware, native controller support with the game playable and its menus usable on a gamepad alone, graphics beyond the
original menus - all configured in a native in-game menu (Options > Modern Options) in the game's own language.

**cod2qol contains no game files. You need your own copy of Call of Duty 2.**

## Features

- **Display:** native aspect ratio with Hor+ field of view up to 32:9, every adapter mode plus the desktop resolution
  and a free custom mode, borderless window, FOV slider.
- **Frame rate:** a high-resolution frame limiter instead of the engine's millisecond sleep - 30 to 240 fps exact,
  unlimited, or automatically the display's refresh rate (gamescope aware on the Steam Deck).
- **Graphics:** "Override graphics quality" with the presets Original (every option of the game's graphics menu at its
  maximum), High and Maximum (16x anisotropy, 8x MSAA, supersampled foliage, 32 dynamic lights, full model detail). The
  options a preset controls are greyed out in the game's graphics menu; your own settings are never overwritten.
- **Sound:** EAX 3 environmental audio without EAX hardware through DSOAL + OpenAL Soft, optional HRTF for headphones.
- **Controller:** SDL3 gamepad support (Xbox, PlayStation, Nintendo, Steam Deck) on the game's own bindings: analog
  movement and aiming with a separate aiming sensitivity, rumble, gyro aiming, the stick and button layouts of the Xbox
  360 version, controller button prompts in all hints.
- **Controller-only menus:** every menu works without mouse and keyboard - lists, key binding with the pad's own
  buttons, an on-screen keyboard for profile and save names, "Press A to start the mission".
- **Controller assist** (Off / Light / Strong, only while playing with a pad): lower enemy accuracy, more health, less
  weapon kick, aim slowdown near enemies, aim snap when aiming down the sights.
- **Comfort:** intro videos skipped, settings in `cod2qol/cod2qol.cfg`, a log, crash dumps.
- **Languages:** the mod's menus follow the game language (English, German, French, Italian, Spanish, Polish, Russian
  translated; every other language of the game falls back to English).

## Requirements

- Call of Duty 2 from **Steam, patch 1.3** (`CoD2SP_s.exe`). The mod checks the build at start; with another one it
  stays off and the game runs unchanged. Only the singleplayer is changed, never the multiplayer.
- Windows 10/11, or a Steam Deck / Linux with Proton - no launch options or Proton settings needed.

## Install

Download `cod2qol-v<version>-win32.zip` from the [releases](../../releases), extract it into the game folder and run
the installer - see [INSTALL.md](INSTALL.md). In short:

- **Windows:** extract into `...\steamapps\common\Call of Duty 2`, double-click `install-cod2qol.cmd`.
- **Steam Deck / Linux:** extract into `~/.local/share/Steam/steamapps/common/Call of Duty 2`, run
  `./install-cod2qol.sh`.

The installer keeps the game's `mss32.dll` (the Miles sound library) as `mss32_orig.dll`; `uninstall-cod2qol` puts it
back. "Verify integrity of game files" in Steam restores the original DLL - run the installer again afterwards.

The binaries are **not code-signed**. Each release lists the SHA-256 of its files (`SHA256SUMS`) and the zip carries a
build provenance attestation (`gh attestation verify cod2qol-v<version>-win32.zip -R bassobr/cod2qol`) - see
[SECURITY.md](SECURITY.md).

## Build from source

The mod is a 32-bit Windows DLL, cross-compiled with MinGW-w64 (GCC) on macOS or Linux. The third-party libraries are
git submodules.

```sh
brew install mingw-w64 cmake ninja             # or your distribution's mingw-w64 (i686), cmake, ninja
git submodule update --init --recursive
tools/build_sdl.sh                             # SDL3, static, input subsystems only
tools/build_audio.sh                           # OpenAL Soft + DSOAL (the two LGPL DLLs)
python3 tools/assets.py build                  # menu, translations, generated headers
cmake -S . -B build -G Ninja -DCMAKE_TOOLCHAIN_FILE=$PWD/cmake/toolchain-i686-mingw.cmake
cmake --build build
tools/package.sh                               # dist/cod2qol-v<version>-win32.zip
```

Development on test devices runs over SSH: `cp tools/devices.env.example tools/devices.env`, then
`tools/run_test.sh deck|ally <test>` deploys the build, runs `assets/autotest/<test>.cfg` in the game (console commands
with waits, a virtual gamepad through `qol_padsim_*`) and fetches the log and screenshots. See
[CONTRIBUTING.md](CONTRIBUTING.md).

## Documentation

- [INSTALL.md](INSTALL.md): installation, settings, Steam Deck, troubleshooting.
- [docs/SETTINGS.md](docs/SETTINGS.md): every setting and console command.
- [docs/RE_NOTES.md](docs/RE_NOTES.md): every address the mod hooks or patches and what was found there.
- [CHANGELOG.md](CHANGELOG.md), [docs/ROADMAP.md](docs/ROADMAP.md): releases and what is next.
- [docs/RELEASE_CHECKLIST.md](docs/RELEASE_CHECKLIST.md), `packaging/`: how a release is made.
- [CONTRIBUTING.md](CONTRIBUTING.md): bug reports, the ground rules for changes, building and testing.

## Licence and legal

cod2qol is released under the [MIT licence](LICENSE). Third-party components keep their own licences
([THIRD_PARTY_NOTICES.md](THIRD_PARTY_NOTICES.md), `licenses/`); the sources of the LGPL audio DLLs are attached to
every release.

Not affiliated with or endorsed by Activision or Infinity Ward. "Call of Duty" is named only to identify the game the
mod works with. See [docs/LEGAL.md](docs/LEGAL.md); security reports: [SECURITY.md](SECURITY.md).
