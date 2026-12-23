Linux x86_64 AppImage (glibc 2.39 or newer; tested on Fedora 44 and Ubuntu 24.04), verified with the signing key in packaging/appimage/signing-key.asc.

Android APK for arm64-v8a, armeabi-v7a and x86_64 (Android 9 or newer), certificate SHA-256 BDC838D582DDC695CDAB431D2053B636EB93A0C2E1C3F468DD002D1011E43238.

Windows x64 per-user installer (Windows 10 or newer; unsigned, so SmartScreen asks once).

macOS app for Apple silicon (macOS 14 or newer; signed ad hoc, so macOS blocks the first start: allow it in System Settings, Privacy & Security, Open Anyway).

Verify each file with `sha256sum -c`.
