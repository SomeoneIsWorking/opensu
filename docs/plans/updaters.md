---
id: 111
title: openSU updater, and a system updater for the openSU distro
status: in-progress
created: 2026-11-27
---

# openSU updater, and a system updater for the openSU distro

The player (2026-11-27, Ally): openSU needs an updater, and a system updater too if the openSU distro
is made.

- openSU updates itself: it finds a newer release of its own package (AppImage, the platform
  installers, the APK) and installs it, the running copy replaced at the next start.
- The openSU distro (`docs/ideas.md`, "An openSU distro"), if it is made, gets a system updater in
  openSU for the OS image itself.

The player again, 2026-12-15 (Fedora), asking whether it exists yet: one updater with several jobs.
openSU updates itself as an app; running on the openSU OS image (`opensu-os`, now booted on the
Ally) it also updates the OS (bootc); and it may update the player's Flatpak apps as well.
The same day: the player's phone runs a very old openSU build; with the updater it updates from
openSU itself instead of an install over wireless adb, so the Android APK's self-update comes first.
Also that day: one Updates screen lists every available update, games' and the system's, split
into tabs so each kind stays apart (games, openSU, the OS, Flatpaks).
The player, 2026-12-16 (PC): pending updates want a way in from the top right, either an icon of
their own or the downloads icon reused, showing that updates wait and opening them when picked; a
reused downloads icon makes its screen tabbed. Decided: the downloads icon is reused. Its badge
counts pending updates together with active downloads, and it opens a tabbed screen, Downloads |
Updates, whose Updates tab is the same Updates screen Settings › About › Updates opens (one
implementation reached two ways).

## Design (2026-12-15)

One updater, `update::Updater`, owned by `src/update/`, with one job per thing it updates. Every
job answers the same three questions: what runs now, what is newer, and Update. One Updates screen
lists every update there is, in tabs by kind: Games, openSU, the OS and Flatpaks. A tab shows
only when its kind applies here. The Games tab reads the game updates the stores already report
(S036, Downloads' update rows); it starts no check of its own, and its Update is the one Downloads
runs.

### Jobs

- **openSU (every platform).** The source is GitHub Releases: `GET
  /repos/SomeoneIsWorking/opensu/releases/latest`, its `tag_name` against the running version
  (`OPENSU_VERSION`, compared as dotted numbers), and the asset this platform installs from: the
  APK on Android, the AppImage on Linux, the setup `.exe` on Windows. The `.sha256` asset beside it
  is checked once the download ends. A missing asset or checksum is an error shown on the row, and
  nothing is installed.
  - **Android first.** The APK downloads into the cache. `SelfUpdate.java` then reads the archive's
    signing certificates (`getPackageArchiveInfo`, `GET_SIGNING_CERTIFICATES`) and refuses unless
    they equal the installed app's and its `versionCode` is higher. Without
    `canRequestPackageInstalls`, it opens the system's "Install unknown apps" page for openSU
    (`ACTION_MANAGE_UNKNOWN_APP_SOURCES`) and the row says to allow it and press Update again.
    The install is a `PackageInstaller` session: the APK is written in, then committed with a
    `PendingIntent`. On `STATUS_PENDING_USER_ACTION` the system's own confirmation is started, and
    the player confirms there. Android then replaces the app and restarts it. The manifest gains
    `REQUEST_INSTALL_PACKAGES`.
  - **Linux.** An install from `tools.package` or `tools.check install` gets a versioned folder
    (`~/.local/lib/opensu/<version>`) and a `current` link, with the previous version kept
    (opensu-os G004). The new folder is unpacked from the AppImage and the link moves at the next
    start, so a running game is never pulled from under the player. An AppImage run updates its
    own file through its zsync asset.
  - **Windows** runs the downloaded setup at the next start; macOS is abandoned.
- **The OS image (opensu-os only).** It applies when `bootc status --json` answers, which is the
  opensu-os image. It shows the booted and staged image digests, and Update stages the next one
  (`bootc upgrade`). The new image takes effect at the next boot; openSU never reboots by itself.
  bootc needs root: the image ships a polkit rule or a oneshot unit that lets the seat's user run
  exactly `bootc upgrade` and `bootc status` (asked of opensu-os in its own records).
- **Flatpaks (optional).** `flatpak update --user --noninteractive` lists the updates first
  (`--no-deploy`), then applies them. Only the player's user installation is touched.

### When it runs

A check runs once a day while openSU idles on Home, and also when the Updates page opens. It never
runs during a game or while hosting a guest. Finding an update shows a toast and a badge on the
About row. Nothing installs without the player pressing Update, except an OS image the player
set to apply on its own.

### Proof

- **Android:** on the tablet, install an older release that has the updater, then update it to a
  newer release from the Updates screen's openSU tab. Show the installed `versionName` before and after
  (`dumpsys package`), and frames of the confirmation and of the new version's About page.
- **Linux:** the Ally's install moves to a new versioned folder at the next start.
- **OS:** on the opensu-os Ally, the staged digest before and after Update.

Blocked 2026-12-15:
- The tablet is not on adb.
- The release signing key exists only in GitHub secrets, so a local build cannot install over a
  release copy. The Android proof therefore needs two CI releases that carry the updater, or the
  keystore on this machine.

## Progress

- 2026-12-16: the Updates screen (Settings › About › Updates, `app::UpdatesController`) with its
  Games tab, and the openSU job for Android (`update::SelfUpdate`, `SelfUpdate.java`): the latest
  release read against the running version, the APK downloaded into the cache and checked against
  its `.sha256`, then a PackageInstaller session after the archive's signer and versionCode are
  checked against the installed app. A check runs once a day while openSU idles on Home and when
  the screen opens; About's Updates row says what is newer. `OPENSU_RELEASE_API`, also read from
  the debuggable APK's private `files/environment`, points a test run at a stand-in release.
  Shown on Fedora (hidden run): About's row read "4 games have an update", and Updates opened as
  Settings › About › Updates on the Games tab with those four; Linux shows no openSU tab, since it
  has no installer yet. The Linux, OS and Flatpak jobs are not built.
- Shown 2026-12-16 on the tablet (BKY-W09, Android 12): 0.7.2-153 installed, a stand-in release
  v0.7.2-154 on Fedora reached over `adb reverse`, both APKs release-signed. The openSU tab showed
  this build and the newer release; Update downloaded the APK, then asked to allow installs;
  allowed, Update again said to confirm on the system's screen, the system's (Huawei's) install
  page took it, and `dumpsys package` then read 0.7.2-154-g1a746a2f6, whose openSU tab says the
  newest release is the one running. The tablet sat in its closed cover, so a loop kept waking it
  and bringing openSU forward, and the system's page was found behind openSU; whether it opens in
  front on an open tablet is not yet seen.
- 2026-12-16, the rest of the jobs and the way in. The Updates pane is now the Downloads screen's
  Updates tab (`DownloadsPane`), one pane that the downloads badge, Downloads and Settings › About ›
  Updates all open; its tab reads "Updates (N)" and the trail Downloads › Updates. The downloads
  badge counts live downloads plus waiting updates in a blue bubble, and waiting updates alone show
  it still, without a ring. The Updates pane's kinds form a strip along its top: Games, openSU,
  System (the OS image) and Flatpaks.
  - Linux openSU: `tools.check install` now installs a versioned folder,
    `<prefix>/lib/opensu/<version>`, with `current`, or `next` when another version is current. The
    commands in `<prefix>/bin` link through `current`, and the menu entry starts
    `<prefix>/bin/opensu`. The update unpacks the release AppImage's `usr` tree (`--appimage-extract`
    in a staging folder) as the next version. Every top-level start makes a staged version current,
    keeps the previous one, removes older ones and execs the new one. An AppImage run gets its file
    replaced by rename. The AppImage's zsync delta is not built: the whole AppImage is downloaded
    and checked against the release's SHA-256.
  - The OS image (System), against opensu-os 4d54381: it applies where
    `/usr/libexec/opensu-os/update` exists. It reads `/run/opensu-os/update.json`. Check starts
    `opensu-os-update-check.service` and waits; Update starts `opensu-os-update.service` and reads
    the state until a newer one ends the staging. The transport is one class (`OsImageTransport`).
  - Flatpaks: `flatpak remote-ls --user --updates` lists the refs without downloading (in place of
    the `--no-deploy` pull the design named), and Update all runs
    `flatpak update --user --noninteractive`, after a check under way when pressed during one.
  - The daily check and the pane's opening check every job.
  - Emulator and core updates stay as rows on the Downloads tab and are not in the count.
  - Shown on Fedora in hidden runs, with a stand-in release on loopback serving the published
    v0.7.2 AppImage as `v0.7.3`:
    - The badge read 7 with nothing downloading (4 games, openSU, 2 Flatpaks), and a click on it
      opened Downloads on its Downloads tab beside "Updates (7)". R1 opened the Updates tab on
      Games; the Flatpaks kind listed Haruna and LocalSend.
    - From a scratch versioned install, openSU's Update staged `0.7.3` beside `current`, and the
      tab read Installed, runs from the next start. The next start logged "0.7.3 is current;
      0.7.2-162-… is kept", the same process now ran `lib/opensu/0.7.3/bin/opensu`, and About read
      0.7.2, the bytes served.
    - As an AppImage run (APPIMAGE at a copy of the 0.7.0 AppImage), Update replaced the file,
      whose SHA-256 then matched the release's.
    - Update all updated LocalSend to 1.19.1 and the kind read "Every Flatpak is up to date". The
      badge then read 4.
  - On the Ally (2026-12-16, booted on the `oci:/home/bazzite/opensu-os.oci` origin), the System
    kind read Running 45.20261215.0 with its digest and Newest image "The one running"; Check now
    ran `opensu-os-update-check.service` as the player and the tab read the new file. With a newer image (sha256:edb7fbae) written to the
    origin, Check now showed it found and Update staged it: the file read `staged` edb7fbae, and the tab read Staged,
    runs from the next restart. Both images carried the version 45.20261215.0, so the Newest and
    Staged rows now show their digests too; that is not yet shown with an image waiting.
