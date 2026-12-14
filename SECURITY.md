# Security Policy

cod2qol contains no game files, no telemetry and no network service. It is a DLL that the user's own copy of
Call of Duty 2 loads in place of its sound library `mss32.dll` (which it forwards to), plus two audio DLLs (DSOAL,
OpenAL Soft) and installers. At run time the mod reads its settings (`cod2qol/cod2qol.cfg`) and writes its log, the
settings file and crash dumps into the `cod2qol` folder next to the game.

## Reporting a vulnerability

Please use GitHub's private vulnerability reporting:

https://github.com/bassobr/cod2qol/security/advisories/new

Do not open public issues for security problems. This is a solo-maintained project; reports are handled on a
best-effort basis. Include the version (`VERSION`, or `qol_version` in the game) or the commit
(`git describe --tags --always`), the operating system (or the Proton version) and the relevant part of
`cod2qol/cod2qol.log`.

## Scope

- The mod DLL, the installers (`install-cod2qol.cmd` / `.sh`, `uninstall-cod2qol.cmd` / `.sh`), the release packaging
  and workflows, and the files shipped beside them.
- The game itself (`CoD2SP_s.exe` and its files) is supplied by the user and is out of scope.
- Third-party components (SDL3, MinHook, DSOAL, OpenAL Soft) should be reported upstream as well; see
  `THIRD_PARTY_NOTICES.md`.

## Supported versions

Only the latest release and `main` are supported. There is no warranty; see `LICENSE`.

## Verifying a download

Every release lists `SHA256SUMS` of its files and the zip carries a build provenance attestation:

```sh
sha256sum -c SHA256SUMS
gh attestation verify cod2qol-v<version>-win32.zip -R bassobr/cod2qol
```
