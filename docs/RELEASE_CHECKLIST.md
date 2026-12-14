# Release checklist

1. `VERSION` holds the new version; `CHANGELOG.md` has a section `## <version> - <date>` (the release notes come from
   it - no release without one).
2. Build and package locally (`README.md`, "Build from source"); run the release autotest on both kinds of device:
   `tools/run_test.sh ally release` and `tools/run_test.sh deck release` (the log names the version, the frame limiter,
   EAX and the controller; no `CRASH`).
3. Check the menus once by eye (Options > Modern Options, the game's graphics menu with and without a preset).
4. Commit, then tag: `git tag -a v<version> -m "cod2qol <version>"` and `git push origin main v<version>`.
5. The release workflow builds the package from the tagged sources, checks it (`packaging/verify-package.sh`), adds the
   LGPL sources (`packaging/lgpl-sources.sh`) and `SHA256SUMS`, attests the zip and creates a **draft** release with
   the CHANGELOG section as notes.
6. Review the draft on GitHub (files, notes), then publish it.
7. Optionally verify a download: `sha256sum -c SHA256SUMS` and
   `gh attestation verify cod2qol-v<version>-win32.zip -R bassobr/cod2qol`.
