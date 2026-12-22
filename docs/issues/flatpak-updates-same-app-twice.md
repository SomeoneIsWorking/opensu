---
id: 372
title: Flatpak updates lists one app twice with no way to tell the rows apart
status: open
created: 2026-12-19
updated: 2026-12-22
---

# Flatpak updates lists one app twice with no way to tell the rows apart

Reported 2026-12-19 on the Ally: the Flatpaks tab of Updates shows gamescope twice, each with
another version.

## Cause

`update::FlatpakUpdates::listed` asks `flatpak remote-ls --updates` for application, name and version
only. The Ally holds `org.freedesktop.Platform.VulkanLayer.gamescope` on branches 24.08, 25.08 and 26.08;
25.08 (3.16.31) and 26.08 (3.17.1) both have updates, so two rows carry the same name and id, and
`UpdatesController::flatpaksTab` gives both the row id `flatpak.<id>`.

## Fix

List the branch as well, key each row by id and branch, and show the branch beside the id.

Landed: the branch is listed and shown as `id · branch`, rows keyed
`flatpak.<id>//<branch>`; `update_jobs_test` covers it. Landed in 1eef25018.

No Flatpak app on the Ally uses gamescope (Protontricks on 26.08, Parsec on 25.08, the rest on
GNOME or KDE runtimes); its three branches are extensions of the Freedesktop runtimes that
openSU neither installs nor runs (it runs its own Gamescope). What installed them is not known.

Removed from the Ally on 2026-12-19 at the user's request (all three branches); no Flatpak update is pending there now.

Left to show in the product: two branches of one ref with updates at once, which no device here has
now. When one does, `POST /updates/open` `Flatpaks` and `GET /frame.png` show a row per branch.
