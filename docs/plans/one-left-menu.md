---
id: 564
title: One menu at the left, the Guide menu, in every home style
status: done
created: 2026-12-25
---

# One menu at the left, the Guide menu, in every home style

Asked for on 2026-12-25, on the phone: the menu Wall opens at the left should be the Guide menu
itself, on that style or in all of them. Decided: in all of them.

What the player ran into with two menus:

- Wall's open sidebar does not close on a tap beside the covers, only on a cover.
- Its names are smaller than the names in Settings' list.
- A tap on the rail's three lines opens the sidebar and the Guide menu together: `Wall::focus` opens
  the sidebar for any place the finger lands on, and the press then opens the Guide menu.
- In Split, Library in the Guide menu shows every game. The consoles and stores are in another menu,
  and nothing says so.

## Design

- The Guide menu lists the places: Home, Library, the player's folders, Consoles and Stores, each of
  the last two a page of its own over the menu, as Power is. A style that shows Library as every game (`listsFolders`) has it
  named All games. After them come Search, Now playing, Devices, Downloads, Settings and Power. The
  place shown is marked, and the focus starts on it when no game runs.
- Over a game the game's own actions stay first, and the places stand as before under them.
- Wall keeps its rail of icons and nothing opens over it but the Guide menu: Left from the covers
  and the three lines open the menu, an icon goes straight to its place, and Consoles and Stores
  open their lists by themselves (587). A narrow window has the three lines alone.
- Split's place name and Left from its list open the Guide menu; its own list of places goes.
- A tap beside the menu closes it, and so does Right.

## Shown

2026-12-25, pictures of Wall and Split at 2728x1264 (3 per dp) and 1280x800, and of the tiles: Left opens the menu
on the place shown, Consoles its page, Right closes it. A press beside it closes it in
`guide_menu_controller_test`.

2026-12-26: the screenshot tool opens Settings and Devices by their own commands instead of counting the menu's
rows, which moved with this plan; its guide, settings and devices scenes ran.

2026-12-29: the player's own folders move behind one Folders entry, as Consoles and Stores are; a folder shown as a tab
(Favourites) keeps its place beside Home and Library ([610](../issues/folder-in-the-main-menu.md)).
