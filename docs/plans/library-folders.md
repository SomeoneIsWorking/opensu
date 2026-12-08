---
id: 255
title: Folders in the library, made by the player and automatic
status: planned
created: 2026-12-08
---

# Folders in the library, made by the player and automatic

The player, 2026-12-08 (Fedora desktop):

> I think I want folders, we can create folders, give them an icon and place things in them
>
> Also auto-folders like Steam's auto-categories like let's say all local co-op games
>
> Tags added to the game manifest plan
>
> Folders can be nested, you can select a game and context menu, move to folder, navigate to it
>
> Ability to favorite games and they appear in favorites (let's make this another tab)
>
> Now that I think about it, we have home and library, we can add custom tabs there
>
> Okay I rushed into this, what I had in mind was originally just folders, or maybe tags and tags as
> folders

## Asked for

- Folders the player creates, each with an icon, holding games; folders nest.
- A game's context menu: Move to folder, and navigating to the folder.
- Automatic folders, as Steam's automatic categories (all local co-op games), from tags; tags also
  go into the game manifest.
- Favourites as a tab of their own; custom tabs beside Home and Library.
- Open: the player's first intent was folders alone, or tags with tags shown as folders.

## What exists

- `Game::favourite` (`src/library/game.hpp`).
- Steam store tags for Steam games (`src/library/steam_tags.*`), most voted first.

## Decided

Asked whether a game sits in one folder at a time (moved between folders) or in several (tags shown
as folders), the player answered 2026-12-08 (Fedora desktop): "Several".

## Design

To be written.
