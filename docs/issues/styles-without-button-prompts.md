---
id: 581
title: Only Tiles shows what each button does
status: resolved
symptom: Home in Showcase, Wall or Split has no row of button prompts, while Tiles shows one
state_items: []
tags: [ui, showcase, wall, split]
created: 2026-12-26
updated: 2026-12-26
---

# Only Tiles shows what each button does

Reported 2026-12-26 on the Mac with a picture of Home in Showcase, the Steam folder chosen: Tiles names the buttons
and what they do, Showcase names none. The user wanted the page flat (X, F on a keyboard) and could not tell how.
Asked the same day: Wall and every other interface show the prompts too.

## Cause and fix

`Shell` drew the corner prompts only in a style with the top bar and the dock, which is Tiles (`HomeStyle::drawsBars`).
They're drawn in every style now. Showcase, Wall and Split keep the focused game clear of them, A is named for what it does
where the focus is (Details, Play, Install or Select), and Flat is named only on a page that has folders to flatten.

Shown 2026-12-26 on the Mac at 1280x769 with the demo library: Home in all four styles has the prompts, and F makes the
page flat in Showcase, Wall and Split, where the prompt then reads Folders.
