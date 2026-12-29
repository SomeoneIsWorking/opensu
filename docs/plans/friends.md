---
id: 100
title: Friends
status: in-progress
created: 2026-11-26
---

# Friends

In progress. Asked by the player (2026-11-24): friends too (Steam and Epic friends, chat, joining
friends' games, showing what friends are playing).

## Scope

- Steam and Epic friends lists, with what each is playing.
- Chat.
- Joining a friend's game where the store allows it.
- `docs/ideas.md` "Friends on the LAN without pairing" waits for this.

## Games see Steam friends (2026-12-16)

The player, relayed by the Fedora coordinator (2026-12-16): Steam friends support is openSU's work.
First element: games run through fumarole see the player's Steam friends. fumarole's steamclient
answered `ISteamFriends::GetFriendCount` with 0 and `HasFriend` with false, so a game saw no
friends. fumarole already receives persona names from Steam (`ClientRequestFriendData` /
`ClientPersonaState`, fumarole 0d13763, for DMC5's leaderboards). The owner is fumarole's
steamclient: the friend list (count, `HasFriend`, enumeration by index and flags, persona name and
state, relationship) from the Steam connection it already holds. openSU's own friends screen comes
after, built on the same data.

Built in fumarole 2026-12-16 (6b64499): its probe reads the account's 13 friends with their names. No
game has been seen showing them yet (fumarole `docs/plans/friends.md`).

## The Friends screen (design, 2026-12-23)

Asked through the coordinator 2026-12-23: openSU's own screen of the player's Steam friends, each with picture, name,
state and the game they play, live while it is open, opened from Home's places beside Giveaways; then joining a
friend's game; then chat.

### What the player sees

- **Friends** is a place beside Giveaways, there when Steam comes through fumarole and an account is signed in. With
  the Steam client as the source of games, Steam's own friends list does this and the place is not shown.
- The screen has three groups, in this order: Playing, Online (away and busy too), Offline. In a group, friends are in
  order of name. A card has the picture, the name, and a line: the game and what the friend does in it, or the state,
  or when an offline friend was last seen.
- The list changes by itself. The focus stays on the friend it is on when that friend moves to another group.
- A opens the friend: picture, name, state, the game with its art, Join, the game's page when it is in the library,
  and the conversation.
- **Join** shows only when Steam gives a way in and the game is installed. A game not installed says so and offers its
  page when it is in the library.
- **Friends see you as**: Online, Away or Invisible. The first is Invisible: opening a screen tells nobody anything
  until the player chooses to. Steam sends friends' states and messages to an invisible account too.
- Empty, loading, no connection, no sign-in and refused sign-ins each say so in a sentence, as on the Workshop page.

### Joining

Steam gives a friend's game one of two ways in, both in the friend's persona state:

1. the `connect` value of the game's rich presence: words the game takes on its command line;
2. a lobby: `+connect_lobby <id>`.

fumarole gives either as `join`, a list of words. openSU starts the game through its ordinary start (Workshop sync,
launch question, cover, session) with those words after `--`. They come from another person, so they are passed as
separate arguments, never through a shell, and never read as options of fumarole, Wine or a wrapper; words with
control characters are dropped and the friend counts as not joinable. A game that already runs is not started again:
Steam tells the running game with `GameRichPresenceJoinRequested_t` or `GameLobbyJoinRequested_t`, which is a later
step in fumarole's steamclient.

### Chat

One conversation per friend, plain text: the recent messages Steam keeps, then what comes in, with a line to type on
the on-screen or a real keyboard. A message that comes while openSU is open elsewhere is a toast only when the friends
session runs. No history is written to disk. Pictures, stickers and invites show as their text. Groups are not built.

### The session

`fumarole friends session` is a process like `fumarole workshop session`: words in, JSON lines out, one sign-in made at
its start. It answers commands and says each change by itself.

| Said to it | Answer |
|---|---|
| `["list"]` | `friends`: all of them |
| `["show","online\|away\|invisible"]` | `shown` |
| `["messages",id]` | `messages`: the recent ones |
| `["send",id,text]` | `sent`, with Steam's time and text |
| by itself | `friend` for a change, `gone` for one no longer a friend, `message` for one that came |

A friend is `id`, `name`, `avatar` (a web address), `state`, `app_id`, `game` (its name, from Steam's app information),
`doing` (the rich presence's plain `status`), `join`, `last_seen`.

A session of its own, not a part of the Workshop's: that one answers strictly in order and lives as long as its
downloads, this one speaks by itself and lives as long as the player is with friends. It stays for ten minutes after
the screen closes, so going back costs no second sign-in.

### Owners

| Part | Owner |
|---|---|
| friends, personas, messages from Steam | fumarole `account/friends`, `account/personas`, new `account/messages` |
| the commands and their JSON | fumarole `cli/friends_command`; the stdin lines shared with the Workshop's in `cli/session_input` |
| the process | openSU `fumarole_session`: `workshop_session` under a name that fits both |
| parsing | `library/fumarole_friends` |
| the friends as they stand, and the ten minutes | `friends_service`, an observable list |
| the screens | `friends_controller`, `friends_screen`, `friend_screen` |
| pictures | `artwork::WebPictures` |
| the place on Home | `library::Friends` beside `library::Giveaways` in the shelf |

### Order

1. fumarole: `list`, changes, `show`, `join`. Shown by a run on the account.
2. openSU: the place, the list and a friend's page.
3. Join.
4. Chat, in fumarole and then here.

Proof runs use a stand-in fumarole with made-up friends, so no friend's name or picture lands in a frame or a doc; a run
on the account reports counts only.

Epic friends are not part of this design.

## Built (2026-12-23)

fumarole 5881d45 (`docs/friends.md` there) and openSU: the place, the list, a friend's page, Join, messages.

- The place is `library::Place`, one tile kind for Giveaways and Friends, instead of a type for each.
- Messages stand newest first, so the last one is read without scrolling.
- The real session, one sign-in on this account: 13 friends listed after 1.4 s, 12 with a picture, two turning online
  in a game by themselves.
- With a stand-in and made-up friends, in a hidden run: the groups, a friend coming online into a game, a message's
  notice and badge, a friend's page, a message written and sent, Join starting fumarole with the friend's words after
  `--`, a failed request, refused sign-ins; at 1280x800 and, for the list and a friend's page, 800x1280.

Not shown yet: a real message sent or received, a real Join, and how the account looks from another Steam client while
openSU shows it as Invisible. A game that already runs does not hear a Join.

## Asked 2026-12-29

Invitations to online play in chat ([617](online-invites-in-steam-chat.md)), pictures and stickers
([618](pictures-in-steam-chat.md)), notifications for messages ([619](message-notifications.md)), voice
([620](voice-chat.md), a question). First 619, then 618; 617 comes with the port SDK. All after 601.
