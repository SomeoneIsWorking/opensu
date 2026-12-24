# Building openSU from source

openSU is C++20 on SDL3 and [gpu2d](https://github.com/SomeoneIsWorking/gpu2d), a 2D canvas on SDL3
GPU (Vulkan on Linux). The shell is drawn from geometry rather than composed from images, so the
layout is resolution independent and every size is derived from the window.

## Dependencies

openSU needs checkouts of [Lucent](https://github.com/SomeoneIsWorking/lucent), its logger, and
[gpu2d](https://github.com/SomeoneIsWorking/gpu2d), its renderer, image codecs and text, and
[nanosvg](https://github.com/memononen/nanosvg) for its icons: the distribution's package
(`nanosvg-devel` on Fedora), else a checkout at `NANOSVG_ROOT`, by default `$HOME/dev/nanosvg`.
The store logos are from [Simple Icons](https://simpleicons.org) (CC0), in `assets/icons/`.

The window, keyboard, mouse and sound are SDL3's; gpu2d draws with SDL3 GPU and reads faces and
images through HarfBuzz, SDL3_ttf and SDL3_image (`SDL3-devel SDL3_ttf-devel harfbuzz-devel
SDL3_image-devel libpng-devel` on Fedora), and the UI sounds are Ogg Vorbis (`libvorbis-devel`).
libcurl (`libcurl-devel`) downloads missing artwork; libcrypto (`openssl-devel`) decrypts a Switch
game's own title and icon with the player's keys; zlib (`zlib-devel`) inflates zips, nlohmann/json
(`json-devel`) reads and writes the settings, SQLite (`sqlite-devel`) reads Lutris's game list for
Add a game, libX11 and libXi (`libX11-devel libXi-devel`) read the in-game shortcut keys, and on
Linux sd-bus from libsystemd (`systemd-devel`) serves openSU's own polkit agent, libfuse
(`fuse3-devel`; Debian and Ubuntu `libfuse3-dev`) shows a paired openSU's game as a folder, and
WebKitGTK 4.1 (`webkit2gtk4.1-devel`; Debian and Ubuntu `libwebkit2gtk-4.1-dev`) is openSU's
browser, `opensu-browser`.

Remote play on Linux captures Gamescope and the game's sound through PipeWire (`pipewire-devel`),
codes the sound with Opus (`opus-devel`) and plays the guest's keys and pointer through
Gamescope's input emulation (`libei-devel`; the Gamescope fork needs `libeis`); Debian and Ubuntu
name them `libpipewire-0.3-dev libopus-dev libei-dev libeis-dev`. Its
video codec is PyroWave, from the pinned [fork](https://github.com/SomeoneIsWorking/pyrowave) and
pinned Granite (`-DOPENSU_BUILD_PYROWAVE=OFF`, `tools.check --pyrowave off`, builds without it). For links too slow for PyroWave
it codes H.264, HEVC or AV1 through libavcodec on VA-API (`libavcodec-free-devel
libavutil-free-devel libva-devel` on Fedora, `libavcodec-dev libavutil-dev libva-dev` on Debian and
Ubuntu; `-DOPENSU_BUILD_VAAPI=OFF` builds without them). Which hardware codecs work is the VA-API
driver's: Fedora's own Mesa encodes none, RPM Fusion's `mesa-va-drivers-freeworld` encodes H.264
and HEVC. Built with neither, remote play has no codec to stream with.

`opensu-retro`, the built-in libretro runner, also needs the Vulkan loader and glslc
(`vulkan-loader-devel glslc` on Fedora), and Rust (`cargo`) for librashader, the shader preset
library, from the pinned [fork](https://github.com/SomeoneIsWorking/librashader). Its tests and the shell's draw on any Vulkan driver, lavapipe
(`mesa-vulkan-drivers`) included, and use the validation layers (`vulkan-validation-layers`) when
installed.

## The checked build

`uv run --frozen python -m tools.check all` checks out Lucent and gpu2d at the commits
`tools/check/pins.py` pins into `build/check/deps`, then configures, builds, lints (clang-format,
clang-tidy, ruff) and tests openSU with Clang in `build/check`, as CI does (`--gamescope off` leaves
the fork out of the tree; `--pyrowave off` builds neither PyroWave nor Granite and configures
`OPENSU_BUILD_PYROWAVE=OFF`, so remote play codes video with the hardware codecs alone). Each step also runs on its own (`deps`, `configure`, `build`, `lint`, `test`, `install`), and
does what it needs first: `install` builds, `build` configures, `configure` fetches the pinned
sources; what is current is left alone.
`--build-dir` names another tree (`build/agent`, `build/player`). `--platform windows` builds on a
Windows host with clang-cl (22 or newer, which Visual Studio 18's STL needs) and vcpkg,
`--platform macos` on an Apple silicon Mac with Xcode's
Clang (21 or newer) and vcpkg; its `lint` runs Homebrew's `llvm@22` clang-tidy, the Linux gate's, or one
on PATH. `--jobs N` caps the compilers, clang-tidy processes and tests that run at once, the fork's
ninja included (one per core by default). A Linux tree links with lld, which the build image has
(missing, configure is refused with the install command), and its RelWithDebInfo objects keep line
tables only, zstd-compressed (`-gline-tables-only -gz=zstd`), enough for backtraces and profiles at
a fraction of the disk and link memory; `--debug-info full` builds a tree for a debugger with
CMake's own `-g`. Packages keep their own flags and linker.

One build, lint, test or package run goes at a time on a machine, across every agent, always at full
width: a run takes 4 to 5 GB, and several at once run the machine out of memory. Work in parallel is
edits only, in source-only worktrees with no build tree of their own. To check a commit, put it in
the one shared checkout and tree when no other run is going:

```
git -C build/agent-src switch --detach <commit>
uv run --directory build/agent-src --frozen python -m tools.check build --build-dir ../agent
uv run --directory build/agent-src --frozen python -m tools.package.android build --build-dir ../android
```

## Updating an installed copy

`uv run --frozen python -m tools.deploy.update` moves its checkout to `origin/main`, builds and
installs it, and restarts openSU when nobody is using it (`tools/deploy/restart_if_idle.sh`). A
checkout with uncommitted changes is refused. What differs on a machine is in
`~/.config/opensu-build.toml`, every key optional:

```
build_dir = "build/player"                   # the build tree, from the checkout
options = ["--pyrowave", "off", "--jobs", "3"]  # for `tools.check install`
through = ["nice"]                           # the command the build runs through
```

Each tool builds under its own checkout's `build/` unless `--build-dir` says otherwise, so a run in
the clone without it nests a second tree inside the clone; both refuse a tree configured from
another checkout.

Hidden proof runs use the same tree's binaries. Whoever coordinates the agents gives out the turns;
no `--jobs` cap, memory guard or queue stands in for that.

On Linux the host needs podman and none of the build tools or dev packages: `deps`, `configure`,
`build` and `lint` run in the build image, `packaging/ci/Containerfile` on the host's own Fedora
release (from `/etc/os-release`), so the binaries link against runtime libraries the host already
has. The image has Clang, CMake, Ninja, Rust and every package openSU and the fork build against;
it is tagged by the Containerfile's hash and the release, built on the first run (a few GB, several
minutes) and reused until either changes. The steps run as the calling user with the checkout, its
git common dir and the shared third-party prefix mounted at their own paths, so the tree configured
inside is the same tree outside, and everything they write stays in the build directory (Cargo's
and uv's caches too). The fork builds natively inside it. `test` runs on the host, where openSU
runs. The container is always used rather than only when the host lacks a package: one environment,
the one CI uses, builds every tree, so a tree never changes compiler or headers because the host's
packages did. A host without a working rootless podman is refused with the install command per
distribution; a host other than Fedora is refused, since the image's binaries need Fedora's
libraries, and builds by hand instead. CI's `tools.check ci` runs `all` in the same image on the
pinned Fedora 44, with systemd as PID 1 for the tests.

PyroWave, librashader and the Gamescope and SDL forks are not built in a build tree. `deps` builds
each `cmake/thirdparty` component the platform needs (`COMPONENTS` in `tools/check/thirdparty.py`)
once per pinned revision, toolchain and build image into a prefix of its own,
`~/.local/share/opensu-thirdparty/<platform>-<component>-<digest>` (the digest covers the
component's own file with the shared `CMakeLists.txt` and `PinnedSource.cmake`, its own pins in
`cmake/ThirdParty.cmake`, `cmake/toolchains`, the compiler arguments and versions, the build
image's tag, which each image's run names in `OPENSU_BUILD_IMAGE`, and for librashader
`rustc -vV`), so a pin bump rebuilds only the components that pin names, while a new build image
rebuilds them all. `configure` hands the prefixes to CMake as `CMAKE_PREFIX_PATH`, where
`find_package(OpenSUPyroWave)`, `find_package(OpenSULibrashader)`,
`find_package(OpenSUGamescope)` and `find_package(OpenSUSDL)` find them; every build tree
and checkout with the same pins, compilers and image shares them. An Android build does the same per
ABI with the NDK's toolchain, and the AppImage's container mounts this root over its own. Each pinned
commit is fetched once, at depth 1 with only the submodules it needs, into the root's `sources/`
(`cmake/thirdparty/PinnedSource.cmake`), and every prefix copies its sources from there, so a pin
bump fetches only the source that changed. Once `deps` has a component's prefix, the superseded ones
that no tree asked for in two days are removed, and the sources only they were built from
(`drop_unused`). `configure` starts a tree's cache afresh when the
third-party prefixes or the vcpkg triplet it was configured against have changed, so no find
result points into the old ones.

The tool checks the checkout its own code is in, which `python -m` takes from the current
directory, so another checkout is named with `uv run --frozen --directory <checkout> python -m
tools.check ...`. It refuses a run in another checkout's environment (`uv run --project`), a build
tree configured from another checkout, and a lint whose file lists come out empty.

On Linux lint also compiles, without output, every `*_none.cpp` the build leaves out, since only the other systems build them.
`tools.check lint --changed [--base origin/main]` is the quick lint while working; plain `lint` stays
the full check, which CI runs. It takes the files that differ from the merge base with `--base`,
uncommitted and untracked ones included. clang-format and ruff get those files, clang-tidy the
changed translation units and, for a changed header none of them reads, one that does (its own `.cpp`
first), from `ninja -t deps`, so build first; a header nothing built reads is named and skipped.
Nothing changed is a clean pass. On a host whose `~/.local/bin/clang-tidy` is the caching front end,
the image runs that one with the host's `~/.cache/tidy-cache`, so an unchanged file answers at once.

## By hand

Building outside `tools.check` needs every package listed under Dependencies installed; a missing
one stops configure with the distribution's package names.

```sh
git clone https://github.com/SomeoneIsWorking/lucent.git
git clone https://github.com/SomeoneIsWorking/gpu2d.git
```

Then point openSU at both (`LUCENT_ROOT` defaults to `$HOME/repo/lucent`, `GPU2D_ROOT` to
`$HOME/repo/gpu2d`)

and at a prefix holding PyroWave, librashader and the Gamescope and SDL forks, which
`cmake/thirdparty` builds (the forks need Gamescope's, SDL3's, SDL3_ttf's and SDL3_image's build dependencies,
`sudo dnf builddep gamescope SDL3 SDL3_ttf SDL3_image` on Fedora):

```sh
cmake -S cmake/thirdparty -B build/thirdparty -G Ninja -DCMAKE_C_COMPILER=clang \
      -DCMAKE_CXX_COMPILER=clang++ -DCMAKE_INSTALL_PREFIX="$PWD/thirdparty"
cmake --build build/thirdparty && cmake --install build/thirdparty
cmake -S . -B build/cmake -G Ninja -DCMAKE_CXX_COMPILER=clang++ \
      -DLUCENT_ROOT="$PWD/lucent" -DGPU2D_ROOT="$PWD/gpu2d" -DCMAKE_PREFIX_PATH="$PWD/thirdparty"
cmake --build build/cmake
```

The build stages the assets beside the binary, so it runs from any directory:

```sh
./build/cmake/src/opensu                  # the shell
./build/cmake/src/opensu --render out.png # one frame to a file, no window shown
./build/cmake/src/opensu --hidden         # maintainer run: unmapped window, no pads, free control port
./build/cmake/src/opensu --session        # openSU is the login session, not an app on a desktop
```

`opensu --help` lists every flag; [environment.md](environment.md) has the environment and the
control channel.

`OPENSU_PRODUCT` says what a tree builds: `shell` (the default: openSU, `opensu-retro`, the browser,
`opensu-input-method`, `opensu-pads` and the tests; the last two built for coverage, never installed)
or `os`, opensu-os's programs alone (`opensu-input-method` and `opensu-pads`, the only tree that
installs them), which need only SDL3 (the fork's prefix, or the system's
with `-DOPENSU_BUILD_SDL_FORK=OFF`), nlohmann/json, xkbcommon, Wayland's client library, scanner and
protocols, Lucent and gpu2d, none of the shell's dependencies or third-party prefixes:

```sh
cmake -S . -B build/os -G Ninja -DCMAKE_CXX_COMPILER=clang++ -DOPENSU_PRODUCT=os
cmake --build build/os --target opensu-input-method opensu-pads
```

A CMake file holding both products' parts puts opensu-os's first and stops for them at
`opensu_shell_part()`.

On macOS the build tree has the Vulkan loader on its rpath but not MoltenVK's driver file, which
only the packaged app carries. Run from the tree, a libretro game's window fails with "Installed
Vulkan Portability library doesn't implement the VK_KHR_surface extension". Point the loader at
the staged app's driver, as `tools.check test` does (`tools/check/macos.py`):

```sh
icd=build/macos/package/stage/openSU.app/Contents/Resources/vulkan/icd.d/MoltenVK_icd.json
VK_DRIVER_FILES=$icd VK_ICD_FILENAMES=$icd ./build/macos/cmake/src/opensu
```

`uv run --frozen python -m tools.package macos --build-dir build/macos` makes the staged app first.

The user's own openSUs are built without PyroWave (the user, 2026-12-14, on the Mac: no PyroWave in
the build, then and the same for Fedora): the Mac's with
`tools.package macos --pyrowave off`, Fedora's with `--pyrowave off` on every `tools.check` step
(`configure`, `build`, `lint`, `install`). Remote play between them codes HEVC or H.264.

## The Gamescope fork

The nested session (openSU started on a desktop) runs openSU's own pinned
[Gamescope fork](https://github.com/SomeoneIsWorking/gamescope) (branch `opensu`), pinned in
`cmake/ThirdParty.cmake`. It adds `--close-focused-window`, so Alt+F4 in KDE closes the game
instead of ending the session, and openSU's frame generation. The shared third-party prefix builds
it (`cmake/thirdparty/Gamescope.cmake`: meson, release, Clang, only `src/gamescope`) in the build
image, which has its build dependencies, with `--jobs` capping the fork's ninja; a build tree only
copies the binary (`cmake/Gamescope.cmake`), so a second tree builds none of it and a pin or image
change builds it once more in a new prefix. The staged binary's runtime libraries are checked with
`ldd`; `sudo dnf install gamescope` installs any that are missing.

To work on the rest of openSU without the fork, configure with `-DOPENSU_BUILD_GAMESCOPE=OFF`; the
nested session then refuses to start and says so. `cmake --install` puts the binary at
`<prefix>/libexec/opensu/gamescope`, where an installed openSU looks; a build-tree openSU looks at
`<build>/libexec/opensu/gamescope`. There is no `PATH` lookup and no fallback to the distribution's
Gamescope.

## The SDL fork

On Linux the shell and the runner use openSU's pinned
[SDL fork](https://github.com/SomeoneIsWorking/SDL) (branch `opensu/release-3.4.18`): SDL 3.4.18
whose GPU API also wraps a DMA-BUF plane as a Vulkan texture, so remote play's guest draws the
hardware decoder's picture, and the shell the stage's picture (`app/hosted_picture`), without
copying it through the CPU. Its swapchain acquire also waits in 100 ms slices and fails once the
window's display connection has hung up, so a shell whose Gamescope dies ends instead of waiting
for an image the dead compositor holds (issue 326). The shared third-party prefix builds
it (`cmake/thirdparty/SDL.cmake`) under `opensu-sdl/`, with the pinned SDL_ttf and SDL_image fork
built against it, so no library openSU links brings the system's SDL3 with it;
`cmake/SDL.cmake` puts their pkg-config directory first and installs `libSDL3.so.0`,
`libSDL3_ttf.so.0` and `libSDL3_image.so.0` into `<prefix>/lib64/opensu`, which the executables'
RPATH names. A build-tree
executable loads it from the prefix. `-DOPENSU_BUILD_SDL_FORK=OFF` builds against the system's
SDL3; the guest then reads each picture back, and games cannot show inside the shell's window. The
AppImage bundles the fork.

On macOS vcpkg builds the same commit, from `packaging/macos/ports/sdl3` in place of its own port:
there the fork wraps an IOSurface plane as a Metal texture, so the guest draws VideoToolbox's picture
without a copy. `tools/check/macos.py` puts the pin of `cmake/ThirdParty.cmake` beside the port, so a
new pin builds it again.

## Installing from source

`uv run --frozen python -m tools.check install --build-dir build/player` installs a built tree
into `~/.local` (`--prefix` for another) from the build image: the binaries, the fork, the assets,
the icon and the application menu entry (`share/applications/opensu.desktop`), then copies that
entry to the desktop (`xdg-user-dir DESKTOP`) as the desktop shortcut, so both run the installed
`<prefix>/bin/opensu`. It writes the shortcut again on every install; `--destdir` stages an install
under another root and writes none. On Linux it also removes the copies of the shipped assets an
install of the old unversioned layout left in `<prefix>/share/opensu`, which is openSU's data
folder; files the build does not ship, such as the player's own themes, stay.

By hand, install the tree with `cmake --install build/cmake --prefix "$HOME/.local"`. The menu
entry is written at install time, so its `Exec` names the prefix the install went to, whatever the
tree was configured with (`-DOPENSU_DESKTOP_EXEC` replaces it, as the AppImage's `opensu` does).
For a desktop icon as well, copy the entry to the desktop and mark it executable:
`cp "$HOME/.local/share/applications/opensu.desktop" "$(xdg-user-dir DESKTOP)/" && chmod +x
"$(xdg-user-dir DESKTOP)/opensu.desktop"`.

Session mode needs nothing from the install: openSU stages its root step itself, wherever it
runs from; see [session.md](session.md).

## Packages

Before a `v*` tag is pushed, the Linux lint passes on this machine over everything since the last release:
`tools.check lint --changed --base <last tag>`. `release.yml` does not wait for `ci.yml`'s Linux run, which would
hold a finished release for up to two hours.

A release is made and published under the owner's own account, since GitHub notifies everyone who watches the
repository of one the workflow makes. Right after the tag's push:

    gh release create v<version> --draft --verify-tag --title "openSU <version>" --notes-file <notes>

The notes are what changed, then `packaging/release-notes.md`. The workflow uploads its files to that draft and fails
without one (run that job again once it is there). With the files of every platform in it, or its line taken out of the
notes, `gh release edit v<version> --draft=false` publishes it.

`tools.package` builds each release package: `appimage` (in an Ubuntu 24.04 podman container),
`windows` (the Inno Setup installer), `macos` (the zipped app) and `android` (the signed APK through
the pinned android-port project), each into an `out/` folder of its build tree.

`tools.package.android build --store play` makes Google Play's app bundle (`openSU-<version>-play.aab`)
instead of the APK: the same app without its own updater and the permission to install packages, since
Google Play updates it, and without the libretro runner, since Google Play forbids fetched code. It is signed
with the upload key, named by the same `OPENSU_ANDROID_*` variables. To try it on a device, bundletool turns it into an APK
(`java -jar bundletool.jar build-apks --mode=universal`, signed with any key). The TV banner and the
listing's graphics are drawn by `uv run --frozen --group art python -m tools.package.android.art`.

The AppImage carries every library its programs need except what the system provides
(`tools/package/appimage/bundle.py`, `HOST_PROVIDED`). The browser (`opensu-browser`) takes
WebKitGTK 4.1 and GTK 3 from the system, since WebKit starts helper processes from the system's own
paths; on a system without them, the browser does not start and the rest of openSU runs.
