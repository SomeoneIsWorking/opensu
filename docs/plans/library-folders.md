---
id: 255
title: Folders in the library, made by the player and automatic
status: in-progress
created: 2026-12-08
updated: 2026-12-08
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

A folder is a named set of games with an icon, and can sit inside another folder. Because a game can
be in several folders, a folder works like a tag that is shown as a folder. Favourites and the
automatic folders are folders of the same kind. Each one is filled by a rule as well as by hand.

### The folder

- `library::PlayerFolder` (`src/library/player_folders.*`) has:
  - `id`, made when the folder is created and never reused;
  - `name`;
  - `icon`;
  - `parent`, a folder id, empty at the top;
  - `rule`, empty for a folder made by hand;
  - `added`, the games the player put in;
  - `removed`, the games the player took out of what the rule holds.
  
  `added` and `removed` hold each game's `choiceKey`, the key `HomeChoices` already keys games by,
  so every copy of a title counts as one game.
- The folder holds `rule's games + added - removed`, as each game's preferred copy, in the
  library's sort. A folder made by hand has no rule, so it holds `added`.
- `PlayerFolders` owns the list and is the one place that changes it: `create`, `rename`, `setIcon`,
  `setParent`, `remove`, `add(game)`, `take(game)`, `foldersOf(game)`, `children(parent)`. It refuses
  to set a folder's parent to the folder itself or to one of its own subfolders.
- Deleting a folder deletes only the folder. Its games stay in the library, and its subfolders move
  up to its parent.
- The folders are saved in `settings.json` beside `home`, through the settings owner as
  `HomeChoices` is. A hidden run writes its copy (`player_files`).

### Icons

- A folder's icon is one of Painted Wall's own 24 px stroke drawings, kept in
  `assets/icons/folder/`. The set covers the common kinds of folder: folder, star, heart, pad,
  people (co-op), trophy, sword, car, ball, puzzle, ghost, rocket, music, clock and book.
  `icon_catalogue` names the drawings.
- "Change icon" opens a page listing the set, each icon drawn before its name. A new folder gets
  the folder drawing.
- The tile draws the icon the way a launcher's tile draws its logo (`Tile::logo`). The tile shows
  the folder's name and a count, for example "12 games" or "3 folders · 12 games".

### Where folders show

- Library: the top-level folders come first, before the stores, in the order they were made. An
  empty folder still shows, because the player made it.
- Inside a folder: its subfolders first, then its games.
- Home: a folder goes on Home through the context menu's Add to Home. Its key is `folder:<id>`.
  A folder is not on Home until the player adds it (`libraryOnHomeByDefault`).
- `ShelfBrowser` keeps a stack of open folders, so folders can nest:
  - Opening a folder pushes it.
  - Back pops one, back to the slot that folder was entered from.
  - The breadcrumbs show the path.
  - A player's folder that empties stays open and shows the empty shelf's heading ("Nothing here
    yet"). Consoles and launchers still close when they empty, as they do now.
- Search finds folders by name as well as games.

### The context menu

- On a game:
  - Add to Favourites, or Remove from Favourites.
  - Add to folder… opens a page with every folder, each shown by its path (`Parent / Child`) as a
    checkbox row, ticked when the game is in it. Ticking adds the game and unticking takes it out,
    so one game can be in several folders. The last row is "New folder…", which asks for a name,
    makes the folder and adds the game to it.
  - Inside a folder: Remove from <folder>.
  - Go to folder… where the game is in a folder: one folder opens it with the game focused;
    several list the folders to pick from.
- On a folder's tile: Open, Rename, Change icon, New folder inside, Move to… (another folder or the
  top), Show as a tab or Remove the tab, Add to Home or Remove from Home, and Delete folder. Delete
  asks first and names what happens: "Its games stay in your library".
- Library's Add page gets "New folder", which makes a top-level folder after asking for its name.

### Favourites

- Favourites is the built-in folder `favourites`, with the star icon.
- Its rule holds the games Steam marks favourite (`Game::favourite`: `localconfig.vdf`'s categories,
  and current clients' Favorites collection in `config/cloudstorage/cloud-storage-namespace-1.json`,
  which the Ally's Steam account was found to use with 25 games on 2026-12-08). What the player adds or takes
  out in Painted Wall is kept in `games` and `removed`, so taking a Steam favourite out sticks.
- It cannot be deleted or renamed. Its icon can change.
- It is a tab from the start, as asked.

### Tabs

- The dock holds Home, Library and then each folder pinned as a tab, in the order pinned.
  `Sections` becomes that list:
  - `Section` keeps Home and Library and gains `Folder`, which carries the pinned folder's id.
  - L1 and R1 cycle through all of them.
  - Where each tab was left is kept by its key.
- A tab's shelf is its folder's shelf. Its subfolders open inside the tab.
- The dock draws a folder's tab with its icon.
- A folder shown as a tab still has its tile in Library, which is where its menu (Remove the tab)
  is reached.
- A folder becomes a tab through "Show as a tab" in its context menu and stops being one through
  "Remove the tab". Home and Library cannot be removed.
- Deleting a pinned folder removes its tab.

### Automatic folders

- A rule is `tag:<id>`, which holds every game carrying that tag, or `favourite`, Favourites' rule.
- Tags:
  - Steam games: the store tags `SteamTags` already fetches. Their names come from Steam's public
    tag list (`IStoreService/GetTagList`), fetched and kept by the same owner.
  - Other games: the tags the game manifest gives them, once the manifest exists
    (`docs/ideas.md`, the manifest).
- "New automatic folder" lists the tags the library's games carry, most common first, for example
  "Local Co-Op (14)". Picking one makes a folder with the tag's name, that rule and the people icon
  for the co-op tags, or the folder icon otherwise.
- An automatic folder updates itself as tags arrive. The player can still add a game to it or take
  one out.

### Control channel

- `GET /folders` lists every folder with its id, name, icon, parent, rule, pinned flag and games.
- `POST /folders` takes one change, as the context menu would make it: `create`, `rename`, `icon`,
  `parent`, `delete`, `add`, `take`, `pin` and `unpin`.
- `/folder/open <id>` opens a folder.
- The dock's tabs are listed in `/state`.

### Phases

1. Folders made by hand: the model and its file, Library's tiles, nesting, the context menu, the
   icon set, the Add page's New folder and the probes.
2. Favourites and tabs.
3. Automatic folders from Steam's tags, then from the manifest's tags once the manifest exists.

### Phase 1, shown 2026-12-08 (Fedora, hidden run)

Built as above for folders made by hand (`library::PlayerFolders`, `app::FolderController`, the
probes). Through `/folders` a hidden run made Co-op (people icon) and Couch inside it, and put
Roboquest in both. The frames showed:

- Library starting with Co-op, its icon and "1 folder · 1 game";
- Co-op open with Couch first, then Roboquest; Couch open inside it under the trail
  `Library > Co-op > Couch`;
- Roboquest's Add to folder… with both folders ticked by path, then New folder…;
- Go to folder… listing both folders;
- Couch's Change icon with the drawn set, Folder chosen;
- Delete folder asking "Delete Couch?" and saying its games stay in the library.

### Phase 2, shown 2026-12-08 (Fedora, hidden run)

Built as above (`library::Tab`, `PlayerFolders` rules and tabs, the dock's `DockTab`, the `/tab`
probe, `tabs` in `/state`). On a hidden run:

- `/folders` held Favourites alone, as a tab; the dock showed Home, Library and a star;
- Roboquest's menu inside Co-op said "Roboquest added to Favourites";
- Co-op's Show as a tab put a people icon after the star; R1 from Library reached Favourites with
  Roboquest in it, R1 again Co-op (the people icon blue, the trail "Co-op");
- Library showed Favourites (star, "0 games" once Roboquest was taken out) and Co-op first;
- Go to folder… on Roboquest in the Co-op tab listed both folders;
- Favourites' Remove the tab and Show as a tab took it off the dock and back.

### Phase 3, shown 2026-12-08 (Fedora, hidden run)

Built from Steam's store tags: `GetItems` is asked for 20 tags a game (8 left Local Co-Op out of
many co-op games), `GetTagList` names them (`SteamTags`), `Game::tags` carries them and each is a
`tag:<id>` rule of the game's slot. Library's Add page has New automatic folder; the `/folder/pick`
probe picks a row of a folder page. On a hidden run on this PC's library:

- the page listed the tags the library's games carry, most first: Singleplayer (358), Action (304) …;
- `folder-tag:3841` made Local Co-Op with the people icon and rule `tag:3841`;
- Library showed it under Favourites, "59 games", and opened it on Guacamelee!, Castle Crashers,
  Cuphead, Broforce and the rest.

The manifest's tags wait on the manifest.

### How to check it

On a hidden run:

1. Make a folder and a subfolder inside it, and add one game to both, through `/folders`.
2. `/frame.png` shows Library with the folder first, carrying its icon and its count.
3. Open the folder, then the subfolder; Back returns to each slot in turn.
4. The game's Go to folder… lists both folders.
5. Pin the folder: the dock shows it as a tab, and R1 reaches it.
6. Favourites holds the Steam favourites.
7. `/library/add new-auto-folder`, then `/folder/pick folder-tag:3841`: Library shows Local Co-Op
   with the people icon and the co-op games in it.
