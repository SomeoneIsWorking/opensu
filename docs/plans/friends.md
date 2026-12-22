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
game has been seen showing them yet (fumarole `docs/plans/friends.md`). openSU's own friends screen,
Epic friends, chat and joining are not started.
