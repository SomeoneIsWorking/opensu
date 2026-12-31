---
id: 618
title: Pictures, emoticons and stickers in Steam chat
status: in-progress
created: 2026-12-29
---

# Pictures, emoticons and stickers in Steam chat

Asked 2026-12-29: Steam chat in openSU shows and sends pictures, and what Steam has besides, such as emoticons and stickers.
Today messages are plain text ([100](friends.md)).

What Steam offers, read 2026-12-29 and not tried:

- **Showing.** Steam gives a message with its markup when `bbcode_format` is asked for, and `IncomingMessage` carries both
  forms; fumarole asks for the plain one. Pictures, emoticons and stickers are tags in it that name something on Steam's servers.
- **Emoticons and stickers** the account owns are sent as text with a name.
- **Sending a picture** is not in the message service. Community programs do it as Steam's web chat does: a request to
  `steamcommunity.com/chat/beginfileupload`, the file to the server it names, then `commitfileupload` with the friend. That
  needs the account's web login, which fumarole already makes (`account/web_login`). Undocumented, so it can stop working.

Shape:

1. fumarole gives a message as parts (text, picture, emoticon, sticker, link), parsed there with caps, unknown tags as text.
2. openSU draws them. Pictures come only from Steam's own hosts, within a size cap; any other address stays text.
3. Emoticons and stickers in the on-screen keyboard while a message is written.
4. A picture is picked from the player's captures or files, and is sent after a look at it.
5. Reactions, after these.

## Progress

- 2026-12-31: step 1 in fumarole 30d6540: a message that is more than words has `parts` (`docs/friends.md` there), a
  picture only at Steam's own hosts. Its test uses the markup as it is known; the account here has no message with any.
- An emoticon's picture is at `https://community.fastly.steamstatic.com/economy/emoticonlarge/<name>` without a sign-in
  (tried 2026-12-31). Where a sticker's is has yet to be found: `economy/sticker/<name>` answered 404 for a guessed name.
- 2026-12-31: the design was drawn and sent to the player, nothing of it is built. A + left of the writing line opens a panel over the
  lower chat with the tabs Pictures, Emoticons and Stickers (LB and RB change them). An emoticon goes into the message, a sticker and a picture are
  messages of their own without a bubble, and a picture is shown once more, with Send and Cancel, before it goes out.
