# Installing openSU

Every [release](https://github.com/SomeoneIsWorking/opensu/releases) carries one package per
platform whose build passed, each with a `.sha256`; the release notes name any platform missing
from it. Check a download with `sha256sum -c <file>.sha256`. There is a Linux AppImage, a Windows
installer, an Android APK and an early macOS app.

## What each platform gets

| | Linux | Windows | macOS | Android |
| --- | --- | --- | --- | --- |
| Home, Library, search, details, Settings, sounds | yes | yes | yes | yes, plus touch |
| ROMs on the built-in libretro runner, shaders, setting layers, save states | yes | yes | yes | yes, the runner in its own Activity with touch controls |
| Standalone emulators | PATH, AppImages (downloadable), Flatpaks | found and launched | found in `/Applications` and launched | launched by intent |
| Steam | Normal, Managed, Isolated | Normal | Normal | no |
| Epic ([its plugin](stores.md#epic)) | yes, Windows builds under Wine | not tried | not tried | no |
| GOG (gogdl) | yes, Windows builds under Wine | yes, native builds | yes, Mac builds | no |
| Lua plugins | yes | yes | yes | yes |
| Program plugins | yes | yes | yes | no |
| LAN: pairing, shared games, ROMs and saves | yes | yes | yes | yes |
| Remote play | host and guest | guest | guest | guest |
| Netplay for the built-in runner, on the LAN or online | yes | yes | yes | yes |
| Profiles, giveaways, SteamGridDB covers, interface themes | yes | yes | yes | yes |
| Button mappings for other programs' pads (virtual pads) | yes | no | no | no |
| Gamescope: nested and login session, FSR, frame generation, Alt+F4 | yes | no | no | no |
| Power list, Bluetooth and brightness tabs | yes | no | no | no |

Elsewhere than Linux openSU acts as a launcher: it lowers its window when a game starts and raises
it for the Guide menu or when the game ends.

## Linux: the AppImage

`OpenSU-<version>-x86_64.AppImage`, with its `.sha256`, a `.zsync` for AppImageUpdate and the
sign-in extension `opensu-signin.xpi`:

```sh
sha256sum -c OpenSU-<version>-x86_64.AppImage.sha256
chmod +x OpenSU-<version>-x86_64.AppImage
./OpenSU-<version>-x86_64.AppImage
```

The AppImage holds openSU, its assets, the sign-in extension (`usr/share/opensu/opensu-signin.xpi`)
and the pinned Gamescope fork. It is signed with the key in
[`packaging/appimage/signing-key.asc`](../../packaging/appimage/signing-key.asc) (fingerprint
`0604 E249 E180 039C 3BA2 FEF3 419F 535F 9867 0291`);
`./OpenSU-<version>-x86_64.AppImage --appimage-signature` prints the signature. Session mode
(Power › Install session mode) works from the AppImage too: its session entry names the
AppImage file, not its mount.

Requirements, which a desktop install of a current distribution already has:

- x86_64 Linux with glibc 2.39 or newer
- OpenGL and Vulkan drivers for the GPU (Mesa or the vendor's), and Xwayland
- FUSE 3 (`fusermount3`); libfuse2 is not needed, the runtime is the static type 2 one
- libcurl, OpenSSL 3, the PipeWire, ALSA and PulseAudio client libraries and a systemd user
  session
- for signing in to stores inside openSU, WebKitGTK 4.1 and GTK 3; without them the sign-in
  browser does not start and the rest of openSU runs

On Fedora: `sudo dnf install fuse3 libcurl openssl-libs pipewire-libs alsa-lib pulseaudio-libs
mesa-vulkan-drivers xorg-x11-server-Xwayland webkit2gtk4.1`. On Ubuntu: `sudo apt install fuse3 libcurl4t64
libssl3t64 libpipewire-0.3-0t64 libasound2t64 libpulse0 mesa-vulkan-drivers xwayland
libwebkit2gtk-4.1-0`.

Tested on Fedora 44 and Ubuntu 24.04 (clean containers with only the runtime libraries above: the
AppImage mounts, every bundled library resolves, the Gamescope binary loads and openSU renders a
frame; a Gamescope session itself is not run there). Other distributions with glibc 2.39 or newer
should work but are untested. On Fedora the dynamic loader prints "no version information
available" for libcurl on every start, since Fedora's libcurl has no symbol versions; it is
harmless.

`uv run --frozen python -m tools.package appimage all` builds it in a podman container (Ubuntu
24.04, the glibc floor) and runs the same checks; the AppImage lands in `build/appimage/out/`.

To build and install from source instead, see [building.md](building.md).

## Windows

`OpenSU-<version>-x86_64-setup.exe`: a per-user installer (no administrator rights) for Windows 10
or newer on x64, with a Start-menu entry. It is not code-signed, so SmartScreen asks once before it
runs.

## macOS (early, little tested)

`OpenSU-<version>-macos-arm64.zip`: `openSU.app` for Apple silicon, macOS 14 or newer. It is signed
ad hoc, not notarised, so macOS blocks the first start: try to open it once, then choose System Settings › Privacy &
Security › Open Anyway. MoltenVK and librashader are inside the app. Wine is not offered on macOS; a store's Mac builds are installed and run.

## Android

`OpenSU-<version>-android.apk` for arm64-v8a, armeabi-v7a and x86_64, Android 9 or newer, signed with the
certificate whose SHA-256 is
`BDC838D582DDC695CDAB431D2053B636EB93A0C2E1C3F468DD002D1011E43238`. Install it with the system
installer (allow installs from your browser or file manager when asked). To point openSU at your
ROMs, open Library (the controller icon in the dock) and tap Add a ROM folder: Android's folder
picker opens; pick the folder that holds one folder per console (`gb`, `snes`, `nes`, ...) and
allow access, and each console's tile appears in Library with its games. Settings › Library › Add
a ROM folder does the same. Games run on the built-in
cores, downloaded from the buildbot's `android/latest/<abi>` folder; the runner draws touch
controls that hide when a controller is used and come back at a touch (Touch controls in a game's settings: Dynamic, Always, Never), and Back or the pause button opens the Guide menu. Standalone
emulators that are installed are started by intent with the game. Steam's Windows games install and
play on 64-bit ARM devices with Android 12 or newer ([stores.md](stores.md#windows-games-on-android)); Epic, GOG and
the sign-in extension are not on Android.

An openSU from Google Play is a separate build with the same package name and another signature, so neither
installs over the other: moving between them means uninstalling, which deletes openSU's settings, saves and
pairings on that device. Google Play's build has no built-in cores and downloads no emulators; it plays games from
a paired PC and starts the emulator apps you install.

On Android TV openSU has its banner in the home screen's apps. The remote's arrows move, its Select
button confirms and Back goes back, or opens the Guide menu in a game; a gamepad works as everywhere. The TV
needs Vulkan and a 64-bit Android. Adding a ROM folder needs Android's Files app, which some TVs lack.

## Where openSU keeps your files

| | Settings and data | Cache |
| --- | --- | --- |
| Linux | `$XDG_CONFIG_HOME/opensu`, `$XDG_DATA_HOME/opensu` (`~/.config/opensu`, `~/.local/share/opensu`) | `$XDG_CACHE_HOME/opensu` (`~/.cache/opensu`) |
| Windows | `%APPDATA%\openSU` | `%LOCALAPPDATA%\openSU\cache` |
| macOS | `~/Library/Application Support/openSU` | `~/Library/Caches/openSU` |
| Android | the app's own files folder | the app's cache folder |

Nothing is kept inside the AppImage or the app.
