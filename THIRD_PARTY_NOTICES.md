# Third-party notices

cod2qol (`mss32-cod2qol.dll`, installed as `mss32.dll`) is built with, or ships beside it, the following third-party
components. They are git submodules in `third_party/`; the full licence texts are in `licenses/`.

## MinHook

- Upstream: <https://github.com/TsudaKageyu/minhook>, commit `6c159f4e551edaff1bc00b4dd267fa53bfabca74`.
- Licence: BSD 2-Clause (`licenses/MinHook-BSD-2.txt`), statically linked into the mod DLL.

## SDL3 3.4.22

- Upstream: <https://github.com/libsdl-org/SDL>, release 3.4.22 (`4efb4a0d95e8187a77f2574d197e6843e483c5bf`).
- Licence: zlib (`licenses/SDL3-zlib.txt`), statically linked into the mod DLL, input subsystems only
  (`tools/build_sdl.sh`). No SDL source changes are made by this repository.

## DSOAL (pinned commit)

- Upstream: <https://github.com/kcat/dsoal>, commit `7ce0fbd4a2f40a8417af0a1e418b44e0c29c7bdf`.
- Licence: LGPL-2.1 (`licenses/DSOAL-LGPL-2.1.txt`), shipped as the separate, replaceable
  `cod2qol/dsoal/dsoal-dsound.dll`.
- Built unmodified from the pinned source (`tools/build_audio.sh`). The complete corresponding source is attached to
  every GitHub release of cod2qol as `dsoal-<commit>-source.tar.gz`.

## OpenAL Soft 1.25.2

- Upstream: <https://github.com/kcat/openal-soft>, release 1.25.2 (`b2c48f7718ef3fcf67921a8b6534c4914e328970`).
- Licence: GNU Library General Public License version 2 (`licenses/OpenAL-Soft-LGPL-2.0.txt`), shipped as the separate,
  replaceable `cod2qol/dsoal/dsoal-aldrv.dll`.
- Built unmodified from the release (`tools/build_audio.sh`; only build options, no source changes). The complete
  corresponding source is attached to every GitHub release as `openal-soft-1.25.2-source.tar.gz`.
