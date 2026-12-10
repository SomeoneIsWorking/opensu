---
id: 281
title: The v0.7.0 release built no packages
status: open
created: 2026-12-10
updated: 2026-12-10
---

# The v0.7.0 release built no packages

Tag `v0.7.0` (c40b3d4d, 2026-12-10) ran `release.yml` (run 48605136051). The AppImage job failed,
so nothing was published; the Windows job failed too, and the run was cancelled before macOS and
Android finished, since the release needs the AppImage. Four causes, each from the month since
v0.6.0:

- **AppImage on Fedora 44**: `--help` fails to start. The AppImage carries its own
  `libssl.so.3`, older than the system `libcurl.so.4` and `libngtcp2_crypto_ossl.so.0` it does not
  carry need (`OPENSSL_3.2.0`, `OPENSSL_3.5.0` not found).
- **AppImage on Ubuntu 24.04**: `usr/bin/opensu-browser` (the sign-in browser) needs
  `libwebkit2gtk-4.1.so.0` and `libgtk-3.so.0`, which the AppImage does not carry and the smoke
  image does not install, while it carries `libjavascriptcoregtk-4.1.so.0`.
- **Windows**: Granite (PyroWave's dependency) does not compile: the runner's Visual Studio 18
  STL (MSVC 14.52) refuses the runner's clang-cl ("expected Clang 22 or newer").
- **AppImage `--render` in the smoke containers**: openSU stops with "the game stage did not come
  up". Since c63242ee (2026-12-03) every run that is not `--hidden` opens the Gamescope stage at
  start, a one-frame render included, and the container has no runtime dir for Gamescope.

## Fixes (2026-12-10)

- `tools/package/appimage/bundle.py`: `libssl.so.3` comes from the system with `libcrypto.so.3`
  and libcurl, and `libjavascriptcoregtk-4.1.so.0` with the WebKitGTK it belongs to.
- `docs/guide/install.md` and the smoke images: WebKitGTK 4.1 is the sign-in browser's optional
  requirement; the smoke installs it so the browser's libraries are checked to resolve.
- `src/main.cpp`: a `--render` run is a maintainer run, as `--hidden` is (no stage, no ports, the
  player's files copied).
- Both Windows jobs install LLVM 22.1.8 from its checksummed release in place of the image's.

The AppImage's smoke runs locally in the same containers (`tools.package appimage all`); the
Windows step is checked by the next tag.

## Second run (48622391171)

The re-tagged `v0.7.0` (d0fccc3a) published the AppImage (Release created 2026-12-10, notes say
the other packages are missing). LLVM 22 compiled Granite; three more causes:

- **Windows**: `src/net/kept_listings.cpp` and `src/gamepad/calibration_log.cpp` called
  `localtime_r`, which the Windows CRT lacks. Both now take `clock::localTime`, the one owner that
  wraps `localtime_r`/`localtime_s`.
- **macOS**: `own_games_test` expected Lutris games and `.desktop` shortcuts found by the folder
  scan, which only Linux's scan reads (the Mac scan finds `.app` bundles). Those two cases run on
  Linux only.
- **Android**: AGP 9.2 leaves `resValues` off, and `app_name` is a `resValue`; Gradle refused to
  configure. `app/build.gradle` turns the feature on (checked by configuring the project locally
  with and without it).

The missing packages ship with the next tag.

## v0.7.1 (run 48634207367)

The AppImage and the signed Android APK built. Windows stopped once more on code GCC's library
accepts and MSVC's does not: `std::ranges::find` over a `std::array` held as `const auto*`
(`src/touch/shooter_keys.cpp`, `src/app/system_controls.cpp`); an array's iterator is a pointer
only in libstdc++. Both take `const auto`.
