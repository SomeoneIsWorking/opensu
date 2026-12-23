---
id: 465
title: openSU crashes when a tile's menu closes
status: resolved
symptom: closing a game tile's menu ends openSU with a segfault
state_items: []
tags: [ui, crash]
created: 2026-12-23
updated: 2026-12-23
---

# openSU crashes when a tile's menu closes

Found 2026-12-23 by `library_tools`, which segfaulted on every run of main from b1952ea1f on. No installed openSU had
that commit.

## Cause

b1952ea1f added a second class named `opensu::ui::PictureHeader`, a page's ground in `src/ui/image_view.hpp`, beside the
menu card's head in `src/ui/picture_header.hpp`. The linker keeps one destructor of the two, so closing a card ran the
other class's over it.

## Fix

The ground is `WideBackdrop` (b12707035). `library_tools`, which opens and closes the menu, passes with the two apart.
