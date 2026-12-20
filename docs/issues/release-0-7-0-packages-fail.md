---
id: 281
title: The v0.7.0 release built no packages
status: resolved
created: 2026-12-10
updated: 2026-12-11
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

CI on the same tag (run 48634207406) failed on Linux in two tests and on macOS in lint:

- `session_scripts_test`: Install session mode removed what it placed (issue 282).
- `process_launcher_test`, "a command that moves to its own scope starts": `SystemdScope::start`
  waited for the child's cgroup to name the launcher's scope, but a program that moves itself on
  at once (a nested `systemd-run --scope`, Flatpak's bwrap) can be past it before the first look,
  and the start was refused after 5 s. The scope is up once the child has left the launcher's own
  cgroup, which is what it now waits for. A race, so it passed here before and after; the next CI
  run is its check.
- macOS lint: LLVM 22's clang-tidy over the whole tree reports 127 findings that accumulated since
  the last tagged run (2026-11-17), mostly `bugprone-unchecked-optional-access` and
  `bugprone-exception-escape`. The release job lints before it packs, so no macOS app was built;
  the run was cancelled before it published anything.

### Lint debt (2026-12-10)

The full lint here (clang-tidy 23) and the macOS run (22) together reported 128 findings, now
fixed in the code:

- An optional the code relies on being set is read with `value()`, the checked access, which
  `.clang-tidy` now names as such (`IgnoreValueCalls`); a test reads its results the same way.
- Lambdas captured `const` copies (a `Game`, a name, a path), so moving the lambda copied them;
  they take init-captures and move. `~LoopCost` builds its two names up front; `Hud` is no longer
  `noexcept`; `GuestFit`'s steps index their arrays, which their stepping keeps in range.
- The padding of `ShellApp`, `ShellSnapshot`, `Game` and `Settings` closes by grouping their flags.
- The rest one each: string building with `append`, a `reserve` before a loop, constant
  references, single-character overloads, a dead store, float loop counters in tests as counts,
  `EmulatorSetup::cacheDir` and `gamepad::Event`'s strings with default initializers, a null pixel
  buffer from VideoToolbox thrown as an error, and the 16.16 colour sums divided rather than shifted
  (the same result once clamped).

The lambda findings only show against libc++, so the macOS run is their check; clang-tidy 22 here,
against libstdc++, reports nothing for them before or after.

CI dispatched for macOS and Windows on fff811ea: macOS's lint was down to two (a lambda in
`lan_roms.cpp` still capturing `const` picks; `iconMark` returning a `std::function` the analyzer
read as holding stack memory, now an `IconMark` callable converted where it is used). Windows
stopped on `steam_tags_test` including `unistd.h` for `getpid`; it takes the tests' `ScratchDir`
like the rest.
The next Windows run stopped on `flatpak_watch_test`, the same `getpid` for its scratch folder; it
takes `ScratchDir` too, and `virtual_dualshock4_test` (uinput, Linux headers), whose test Windows
already disabled, is left unbuilt there as on macOS. No other test Windows builds includes a POSIX
header.
Then `pcsx2_config_test` passed a path's `c_str()` to `fopen`, which on Windows is a wide string;
it and `steam_tags_test` write their files with `std::ofstream`. macOS passed whole on 67c971bf
(run 48674858819).
Windows then built and failed 8 of 175 tests, all on Linux fixtures: `steam`, `integration_flow`
(shell scripts standing in for fumarole), `ring_lights`, `ring_light_settings` (sysfs names with
`:`) and `own_games_command` (a runnable Linux binary) join the tests Windows leaves unbuilt;
`game_identify`'s extensionless binary and `lan_node`'s execute bits are checked off Windows only,
where files carry that bit; `pcsx2_config` writes an absolute folder from the scratch folder's root.
On 0b967c24 (run 48693498300) Windows failed only `lan_node`, on a product bug: a guest copying
another openSU's game folder wrote each file's part under the host's path, which starts with the
game id (`own:cave/…`), and Windows refuses `:` in a name, so no game folder could be copied to a
Windows openSU. `lan/rom_import.cpp:RomImport::partOf` now names a part by the file's local place,
under `install/` for a game folder.
On 72429018 (run 48698476047) Windows passed all 170 tests; its clang-tidy found two more:
`DetailsListScreen::build` read the game's title on a path the analyzer could reach without one,
and `guide_stand_in_test` narrowed a count to `long` (32 bits on Windows).

v0.7.2 (6c864e84, release run 48703233790) published every package: the signed AppImage with
its `.zsync`, the signed APK, the Windows installer and the macOS app, each with a `.sha256` that
matches the download.
