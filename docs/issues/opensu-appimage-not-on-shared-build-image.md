---
id: 370
title: The AppImage build is not on the shared Ubuntu 22.04 build image
status: open
created: 2026-12-19
---

# The AppImage build is not on the shared Ubuntu 22.04 build image

The release skill wants every Ubuntu AppImage build in `SomeoneIsWorking/ubuntu-build-image` (22.04).
`packaging/appimage/Containerfile` is still its own 24.04 image.

## Blocker

The Gamescope fork and wlroots 0.20 already build wayland, wayland-protocols, xkbcommon, pixman and
libdrm from source on 24.04. On 22.04 meson (0.61 there), libinput, PipeWire, libdisplay-info and
libliftoff would join them, libei/libeis and nanosvg have no packages, and Rust 1.90 and clang-22 must
be added to the shared image.

2026-12-23: Gamescope's libdrm, libxkbcommon, pixman, seatd, wayland and wayland-protocols are now built from pinned
sources on every host ([407](gamescope-libraries-unpinned.md)), so 22.04 no longer adds those. The rest stands.
