---
id: 371
title: openSU runs as an Android TV app
status: in-progress
created: 2026-12-19
---

# openSU runs as an Android TV app

Asked 2026-12-19 (Fedora): the user installed openSU on their TV from Google Play, which avoids adb, and
wants openSU made properly compatible with Android TV.

Started 2026-12-22 at the user's word, the Google Play part included. Later that day the user
settled that openSU is not on Google Play yet and that putting it there, from creating the app on, is this
plan's work. Read the same day: the Play
Developer API answers "Package not found" for `io.github.someoneisworking.opensu` on the account the
tools use, so whether the console holds the app at all comes first.

## What blocks it today

- `packaging/android/app/src/main/AndroidManifest.xml`: `ShellActivity` has only the `LAUNCHER`
  category, so the TV home screen shows no tile; the app has no `android:banner`.
- `android.hardware.vulkan.version` `0x400003` (Vulkan 1.3) is `required="true"`. Many TV SoCs (Amlogic,
  MediaTek) ship Vulkan 1.1 or none; Play filters those TVs out and the shell cannot start on them.
- `REQUEST_INSTALL_PACKAGES` needs its declared purpose in Play Console for the TV listing too.
- Touch and gamepad are already optional (`required="false"`).

## Design

1. Manifest: `android.intent.category.LEANBACK_LAUNCHER` on `ShellActivity` beside `LAUNCHER`;
   `android:banner` on the application, a 320×180 `xhdpi` banner drawn from the openSU mark (from
   `port-assets` if it has a TV banner frame, else added there); `android.software.leanback`
   `required="false"` so phones still install it.
2. Renderer floor: the shell's GPU path states the lowest Vulkan it needs; where the device has less,
   it falls back to the GLES path if the shell has one, else the requirement stays and the plan records
   which TVs are excluded. Decided by reading the renderer owner, not by lowering the number.
3. Input: a TV remote's D-pad, Select (`KEYCODE_DPAD_CENTER`) and Back reach the shell as the menu's
   directions, confirm and back (`input` owner), and Home/Menu keys are left to the system. A gamepad
   paired to the TV keeps working as now.
4. Screen: the TV is landscape only and has overscan-safe margins; `sensorLandscape` stays, and the
   shell keeps its content inside the 5% title-safe area on a TV (`uiMode` television).
5. Play Console (`play-console` skill): add the Android TV form factor, its screenshots (1920×1080) and
   banner, and send it through TV review on the internal track first.

## Check

On the user's TV: openSU's banner on the home screen's app row, the shell opens, the remote moves
through Home, Library and Settings and starts a game, Back leaves each screen, and an update arrives
from Play.
