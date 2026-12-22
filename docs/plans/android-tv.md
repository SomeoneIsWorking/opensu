---
id: 371
title: openSU runs as an Android TV app
status: in-progress
created: 2026-12-19
updated: 2026-12-23
---

# openSU runs as an Android TV app

Asked 2026-12-19 (Fedora): the user installed openSU on their TV from Google Play, which avoids adb, and
wants openSU made properly compatible with Android TV. Started 2026-12-22 at the user's word, the
Google Play part included.

Later on 2026-12-22 the user settled that openSU is not on Google Play yet and that putting it there,
from creating the app on, is this plan's work.

## The app on a TV

- **Home screen.** `ShellActivity` has `LEANBACK_LAUNCHER` beside `LAUNCHER`; the application's
  `android:banner` is openSU's mark and name (320x180 at xhdpi, 640x360 at xxxhdpi), drawn by
  `tools.package.android.art` from `assets/icons/opensu.svg` and Cal Sans. `port-assets` has no TV
  banner frame, and a mark with a name beside it needs none. Leanback, touch and gamepad are optional.
- **Remote.** Android reports many remotes as a D-pad device, which SDL opens as a gamepad: Back became the
  pad's Select button and the remote took a player's place. On a television `SdlPads` sets
  `SDL_TV_REMOTE_AS_JOYSTICK` to 0, so a device with fewer than two axes and no hat is keys: the arrows,
  and Select, which is OK. `LandscapeActivity.dispatchKeyEvent` sends such a remote's Back as
  Android's Back, which is back in the shell and the Guide menu in a game; SDL alone would make it
  Escape, a key games take. A remote has no Guide button, so Back on openSU's Home opens the Guide menu, as
  everywhere, and Back in that menu leaves for the TV's home screen (TV-DB). Home never reaches an app. A gamepad with sticks or a hat stays a gamepad;
  one with neither works as keys on a TV. A remote is an input kind of its own: OK, Back and OK held for what
  a page does beyond those (issue 410).
- **Screen.** `titleSafe` keeps 5% clear at every edge on a television (`ShellWindow::contentInsets`); the
  background still fills the screen. `sensorLandscape` was there.
- **No folder picker.** Some TVs ship without Android's Files app, where Add a ROM folder crashed the
  shell; it now says that the device has no folder picker. ROMs cannot be added on such a TV.

What counts as a television is SDL's `SDL_IsTV`: the television UI mode and a few boxes that hide it. `OPENSU_TELEVISION=1`
makes one of any screen for a test run.

## Web pages

Nothing in the Android package opens a web page (`app::defaultBrowser` is empty, `hasWebBrowser` is false), so what
leads to one is not offered: Choose artwork has no Search the web, and Settings > Artwork has Enter a key without
Connect SteamGridDB (both seen on the tablet, 0.7.2-498). Giveaways has no tile on Android, which offers no store.

## Seen on the tablet (0.7.2-498, 2026-12-22, the GitHub APK)

Left for the launcher and reopened five times, openSU drew a whole, live frame each time (the lost surface), and About
shows the policy's address in full. Wrong there, most of it for a TV too, and fixed since (not seen running yet):

- A remote's keys turned the prompts into a keyboard's (Esc, Enter), and Choose artwork put Match a different game on
  F and Connect SteamGridDB on Y, which a remote has not: issue 410.
- About's Updates row named the system and Flatpaks, and its data folder GOG installs, which Android has not. The row
  now names what the Updates screen has tabs for (`UpdatesController::covers`), the folder GOG only where the stores'
  tools run (`library::cliStoresRun`).
- With three rows on Home, the scroll bar ran into the Search prompt. `Hud::bottomInset` kept room for the dock alone, and
  the start corner's three prompts stand taller; it now keeps room for them, and for a fourth on a
  folder's page that has folders in it (Back; `Hud::setStartPromptRoom`).

The first column stands 8 dp from the edge, as the title pill and the prompts do; a television adds its 5%.

## The Vulkan floor

The manifest's `0x400003` is Vulkan **1.0.3**, not 1.3 (`0x403000`): the encoding is major << 22, minor
<< 12, patch. The MatePad reports `0x401000` for
its Vulkan 1.1. So Play would not filter out Vulkan 1.1 TVs, and the number stays, for this reason in the code:

- SDL's GPU device asks for an instance of Vulkan 1.0 unless given options (`SDL_gpu_vulkan.c`,
  `VULKAN_INTERNAL_CreateInstance`), with `VK_KHR_swapchain` and `VK_KHR_maintenance1`. gpu2d gives options
  only for DMA-BUF import, which the Android SDL does not have.
- The runner asks for a 1.1 instance, which the loader of Android 9 (the least openSU installs on) has,
  and calls only 1.0 functions on its device. A core that negotiates its own device may need more.
- Frame generation needs Vulkan 1.1 and is offered only where it is found.

There is no GLES path: a TV without Vulkan cannot run openSU, and Play does not offer it there.

**Features SDL asks for.** SDL also demands `depthClamp`, `shaderClipDistance`,
`drawIndirectFirstInstance` and `samplerAnisotropy` unless told otherwise, and refuses the GPU when one is
missing; SDL's own documentation names this as what keeps some Android devices out. gpu2d uses none of
them. gpu2d's commit 00c2cac turns them off (`openDevice`
sets the four `SDL_PROP_GPU_DEVICE_CREATE_FEATURE_*` properties false, `PipelineSet::get` sets
`enable_depth_clip`, which SDL then requires), and openSU's pin has it. No device without them has run it yet.

## The Google Play build

`tools.package.android build --store play` makes `openSU-<version>-play.aab`. The store is one Gradle
product flavor, `direct` (GitHub's APK, the default) or `play`:

| | direct | play |
| --- | --- | --- |
| Updates | openSU's own (`src/direct`: `SelfUpdate`, its receiver) | Google Play; no updater, no release check (`updatesItself` false, so no `PackageInstaller`) |
| `REQUEST_INSTALL_PACKAGES` | yes | no |
| Libretro cores | downloaded, run by `opensu-retro` | none: no runner in the bundle, so nothing that needs one is offered |
| Emulator, shader pack and preset art downloads | yes | no |
| Adult-only games in Giveaways and in searches of Steam's store | yes | left out |
| Target API | 35 | 36 |
| Signed with | the release key | an upload key; Google signs what players get |
| File | APK | app bundle |

**No cores.** The play flavor leaves `libopensu-retro.so`, `librashader.so`, `RetroActivity` and
`RetroService` out. `installLayout` then has no runner, and `EmulatorSetup::standard` keeps only the
standalone emulators, none of them downloadable. Everything else follows from that catalog: no core to pick,
download or update, no core, BIOS, shader preset or Embedded settings, no Play online or linked play (both
run on the runner), no BIOS copied from another openSU. `EmulatorDownloads::start` refuses any id. Remote
play and installed emulator apps are untouched; installed emulators are used once Standalone emulators is
added from Library's Add tile, as on every openSU.

The tool refuses a bundle that lacks a library, an asset, the leanback entries or the banner; that holds any
program or library beyond openSU's own four (and their symbols, which Google Play keeps for crash reports), the
runner first of all; whose manifest has the install
permission, the update receiver or the runner's components; whose libraries are not aligned for 16 KB pages;
or that the upload key did not sign.

**No adult-only games.** Google Play forbids sexual content, so each flavor has a resource `shows_adult_games`, which the
shell reads as `library::adultGames`. Without them, the giveaway read sends Steam no mature-content preference, and drops what
Steam's content descriptors or GOG's tag call adult. Steam's store search (`identify::searchStore`, for Match a different
game) returns adult-only apps to anyone, so what it finds is checked by the same descriptors, and a search that cannot be
checked fails. SteamGridDB leaves such covers out unless asked for them, which openSU never does.

### Policy (Google's pages, read 2026-12-22)

- **Self-update**: an app from Play "may not modify, replace, or update itself using any method other than
  Google Play's update mechanism" ([Device and Network
  Abuse](https://support.google.com/googleplay/android-developer/answer/16273414)). Settled by the flavor.
- **`REQUEST_INSTALL_PACKAGES`** is for apps whose main purpose is sending, receiving or installing
  packages ([its policy](https://support.google.com/googleplay/android-developer/answer/12085295)); openSU's
  is not. Settled by the flavor; no declaration is needed.
- **Cores**: the same Device and Network Abuse page: an app "may not download executable code (such as dex,
  JAR, .so files) from a source other than Google Play". A libretro core from the buildbot is such a file.
  Settled by the flavor, above.
- **Lua plugins** are interpreted code, which that page allows as long as it cannot be used to break
  Play's policies.
- **Target API**: 36 for new apps, 34 for TV apps
  ([requirement](https://developer.android.com/google/play/requirements/target-sdk)). One bundle serves
  phones and TVs, so 36.
- **TV quality** ([list](https://developer.android.com/docs/quality-guidelines/tv-app-quality)): an app bundle
  (TV-G1), the name in the banner (TV-BN), nothing cut off at the edges (TV-OV), everything reachable by
  D-pad (TV-DP), no need for a Menu button (TV-DM), Back leading to the TV's home screen (TV-DB).
  TV-G6: since 2026-08-01 TV apps "must support both 32- and 64-bit architectures" and 16 KB pages.
  Both packages hold armeabi-v7a beside arm64-v8a, for the TVs whose Android is 32-bit; those have 4 KB pages, so the
  16 KB check is for the 64-bit libraries alone.
- **Production**: a personal account made after 2023-11-13 needs 12 testers in a closed test for 14 days
  first ([requirement](https://support.google.com/googleplay/android-developer/answer/14151465)). Internal
  testing does not.

### Decisions (the user, 2026-12-22)

- **Cores**: none in the Play build. Cores as Play feature modules would make openSU distribute each core
  under its own licence; the GitHub APK keeps them.
- **Signing key**: Google generates the app signing key. The release key is never given to Google. Bundles
  are signed with an upload key of openSU's own (certificate `BB626109…FD0C15`, `config.UPLOAD_CERT_SHA256`),
  kept outside every repository. Play's openSU and the GitHub APK therefore share a package name and differ in
  signature: neither installs over the other, and moving between them means uninstalling, which deletes the
  app's settings, saves and pairings.
- **32-bit**: armeabi-v7a (android-port prefix, gpu2d, PyroWave) is built too, before the TV form factor is
  sent for review. The 32-bit build ran on the tablet on 2026-12-23 (issue 410), not on a 32-bit system yet.

## Google Play's side

Read 2026-12-22, nothing changed: the console's account lists three apps, Nebula Reset, Tazoru and Devoid.
openSU is not among them, the Developer API answers "Package not found", and
`play.google.com/store/apps/details?id=io.github.someoneisworking.opensu` is 404. So openSU had never been
on Google Play under this account.

Ready in `packaging/android/play/`: `icon.png` (512x512), `feature-graphic.png` (1024x500), `tv-banner.png`
(1280x720) and `en-US/` (title, short and full description), and
`privacy-policy.md`, whose address on `main` the console has and Settings > About shows on Android
(`app::privacyPolicy`), since Google asks for it in both places.

Screenshots still to take, 1920x1080, on a television UI with the Play build, showing only homebrew or
public domain games:

1. Home with a row of games.
2. Library with its console tiles.
3. A game's details page.
4. A paired PC's games.
5. A remote game with the Guide menu over it.
6. Settings.

Phones need at least two of their own.

Done in the console on 2026-12-22 (draft, nothing uploaded or sent for review): the app created as openSU,
English (US), an App (it lists, streams and starts games and is none), Free, category Entertainment, with Google's installer check off; Google's own
signing key generated on creation; the listing's text, icon and feature graphic; the declarations Ads (none), Advertising ID (none), Government, Financial and Health (none),
Sign in details (remote play needs a second openSU, with the steps to pair one), Target audience (13 and over)
and the privacy policy's address.

The Developer API reads the app but may not change it (403 on commit): its service account holds release, store presence,
policy and deep link rights for every app, but not "Create, edit, and delete draft apps", and openSU is a draft until
its first release. Ticking that one right is the likely cure; until then the console does the same work.

Internal testing has version code 702498 (0.7.2-498-g12d940e29) since 2026-12-22, released to the account's existing
testers list, not reviewed. Its manifest still makes Google Play require Wi-Fi hardware; the next upload does not.
Closed testing, open testing and production are empty.

Also done 2026-12-22, the player leaving the answers to the agent (saved, not sent for review):

- **Contact details**: the address the account's other apps show, and the GitHub repository as website.
- **Content rating**: All Other App Types; ESRB Teen, PEGI Parental guidance, USK 16+, ClassInd 16+, others 12+.
- **Data safety**: App activity > Other actions, collected and shared, required, for app functionality: game
  titles go to the cover databases. Encrypted in transit, no account. A build that sends more changes this form.
  **To correct before any public track** (read in the code on 2026-12-22, no traffic captured): the build also
  sends Steam app ids and GOG product ids to those stores for covers and details; the player's own SteamGridDB
  key to SteamGridDB, only once they connect it; and saves to the player's own WebDAV server, only once they
  set one up. The form names game titles alone.

Left before review: the store listing's screenshots (the dashboard's last open item), Android TV as a form
factor, and a closed test, which production needs with 12 testers for 14 days. The rating answers rule
adult-only games out of the Play build, which leaves them out from the next upload on (No adult-only games, above).

Reported 2026-12-22: Google Play on the phone, signed in with the television's account, does not offer the
television as a place to install openSU. Measured on the television on 2026-12-23: **it has no Vulkan**, which the
manifest requires (`android.hardware.vulkan.version`), so Play has to leave it out. A small test app read, on the
set itself: Vestel "Cosmos" (board Cosmos170, hardware m7322), Android 11, `armeabi-v7a` only, 1336 MB of
memory, OpenGL ES 2.0; `vkCreateInstance` succeeds and `vkEnumeratePhysicalDevices` finds no device. openSU
0.7.2-532 installed from its APK closes at once there (issue 423).

openSU on this television needs a second renderer on OpenGL ES 2.0, which SDL's GPU API does not have. Not decided.

**Waiting (2026-12-23)**: the user has set television aside. The television screenshots, Android TV as a form factor
in the console and any further upload made for the television wait until they come back to it.

Whether Play offers openSU to a television with Vulkan before the Android TV form factor is added is still unknown:
Google asks for a TV screenshot before it can be, then reviews the app for televisions.

```sh
# OPENSU_ANDROID_KEYSTORE_FILE, _KEYSTORE_PASSWORD, _KEY_ALIAS and _KEY_PASSWORD name the upload key here
uv run --directory build/agent-src --frozen python -m tools.package.android build --store play --build-dir ../android
play_api.py upload io.github.someoneisworking.opensu build/android/out/openSU-<version>-play.aab \
    --track internal --name "<version>" --notes "First build for Google Play."
play_console.py open io.github.someoneisworking.opensu advanced-distribution         # add Android TV
play_console.py join-link io.github.someoneisworking.opensu                          # opened once per tester
```

## Check

On the user's TV: openSU's banner on the home screen's app row, the shell opens, the remote moves
through Home, Library and Settings and starts a game, Back leaves each screen, and an update arrives
from Play. No Android TV emulator image is on the Fedora machine (only the phone image folder, empty).
