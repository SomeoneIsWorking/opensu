---
id: 619
title: A friend's new message is a notification, over a game too, that opens and answers it
status: in-progress
created: 2026-12-29
---

# A friend's new message is a notification, over a game too, that opens and answers it

Asked 2026-12-29: new messages notify, also over a game, can be opened and answered from there, and can be silenced (do not
disturb, while streaming).

Today a message is a toast only while the friends session runs, which ends ten minutes after the Friends screen closes
([100](friends.md)), so most messages are never seen.

- **The session stays** while openSU runs, when the player has turned notifications on; Settings asks once, as it keeps the
  account signed in. The account stays shown as chosen, Invisible at first. Its cost in memory and wake-ups is measured first.
- **The notification** has the friend's picture, name and the message's start, above the game as other notices are. It takes no
  input from the game. The Guide menu leads with the message while it is new: open the conversation, or answer on the keyboard
  over the game.
- **Unread** shows on Friends, and is taken from Steam (`GetActiveMessageSessions`, `AckMessage`), so a message read on the
  phone is read here.
- **Silence**: off, on, or do not disturb from Quick settings; by itself while somebody watches the screen's stream, so a
  message is not shown to them; and whether the text or only the name is shown. A friend can be silenced alone.
- The same friend's messages in a row are one notification.
- A remote game's guest does not get the host's messages.

## Built (2026-12-31)

`FriendsService::stay`, `MessageNotices`, `NotificationSettings`, `ui::Notices`; fumarole c3ff495 (`unread`, `read`, `seen`).

- Off until it is turned on in Settings › System › Notifications, which Friends has a button to: name only, or name and
  message. The session then stays while openSU runs. A lost one is tried again after 15 s, doubled up to 15 minutes, and
  after 15 minutes when Steam refuses sign-ins.
- The card is the one of achievements, with two lines of the message. A friend's further message takes its place.
- The Guide leads with the latest message that waits: Answer, Mark as read.
- Do not disturb shows no card and keeps the message in the Guide. While a guest's stream has the screen there is no card,
  and the Guide names the friend without the words.
- A conversation counts as read only while somebody can see it: not with the screen off, in the background or at rest.
- With an older fumarole messages are notified, and what was read elsewhere is not known.
- Measured on the real account over 5 minutes on Fedora: 9 MB of memory (3.5 MB its own), 0.6 s of processor time and
  5 wake-ups a second.

To show: a real friend's message on a real device, over a game, and what was read on the phone.
