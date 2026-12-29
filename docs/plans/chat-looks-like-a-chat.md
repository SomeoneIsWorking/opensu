---
id: 622
title: The conversation with a friend looks and works like a chat
status: in-progress
created: 2026-12-29
---

# The conversation with a friend looks and works like a chat

Asked 2026-12-29: the chat in Friends ([100](friends.md)) should be more like a chat.

Today the page is a list of cards, newest first, each with a name and a time, and writing opens a card of its own over them.

- Messages read downwards, the newest at the bottom, where the page opens. A new one keeps it there unless the player has
  scrolled up; then a "New messages" button leads down.
- Bubbles: the friend's on the left on the card colour, the player's on the right in the theme's accent, each as wide as its
  text up to three quarters of the chat. Messages of one person within a few minutes stand close together, with one time under
  the last. A line with the day stands between days.
- The writing line is always at the bottom with Send beside it. The on-screen keyboard opens for it under the chat, which stays
  in view, and stays open after a message is sent. What is half written is kept for each friend.
- A message on its way stands in the chat at once, paler. One Steam did not take stays there with Try again.
- Friend, game and Join are a slim header on a narrow screen and a side column on a wide one.
- Up from the writing line, or the right stick, scrolls the messages.
- Pictures and stickers ([618](pictures-in-steam-chat.md)) and Join buttons ([617](online-invites-in-steam-chat.md)) go in
  bubbles of the same kind.

## Progress

Built 2026-12-29 and looked at in hidden runs with a stand-in fumarole and made-up friends, wide and tall: the bubbles,
days and times, sending, a lost message with Try again, scrolling back, New messages, and the keyboard under the writing line (gpu2d's
`Screen::clearsKeyboard`). Not looked at: a real Steam conversation, a phone's own keyboard, the right stick.
