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
Android finished, since the release needs the AppImage. Three causes, each from the month since
v0.6.0:

- **AppImage on Fedora 44**: `--help` fails to start. The AppImage carries its own
  `libssl.so.3`, older than the system `libcurl.so.4` and `libngtcp2_crypto_ossl.so.0` it does not
  carry need (`OPENSSL_3.2.0`, `OPENSSL_3.5.0` not found).
- **AppImage on Ubuntu 24.04**: `usr/bin/opensu-browser` (the sign-in browser) needs
  `libwebkit2gtk-4.1.so.0` and `libgtk-3.so.0`, which the AppImage does not carry and the smoke
  image does not install, while it carries `libjavascriptcoregtk-4.1.so.0`.
- **Windows**: Granite (PyroWave's dependency) does not compile: the runner's Visual Studio 18
  STL (MSVC 14.52) refuses the runner's clang-cl ("expected Clang 22 or newer").

The AppImage's smoke runs locally in the same containers (`tools.package appimage all`), so the
two Linux causes are checked here before another tag.
