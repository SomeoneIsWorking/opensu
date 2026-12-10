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
