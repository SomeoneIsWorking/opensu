# Player-facing text

How openSU talks to the player: toasts, notices, dialogs, settings rows and their help lines, and
the reasons jobs give when they fail. Log lines (`lucent::info` and the rest) are for developers
and are not held to it.

## Wording

- Talk to the player plainly and warmly, in everyday words, the way a person would say it. No
  clipped, telegraphic or formal phrasing: not "ends", "refused", "not permitted", "is still
  updating". "This closes openSU and any game that's running." rather than "openSU closes; a
  running game ends."
- Every message is one or more simple sentences. Each starts with a capital letter and ends with a
  full stop (or a question mark).
- The name openSU keeps its lowercase "o", even at the start of a sentence.
- Clauses join with commas and "and", "so", "but". No semicolons, and no chains of colons or dashes
  ("cannot update X: Y is still updating").
- A failure says what did not happen, then why, as two sentences: "Couldn't update Celeste. Steam
  isn't running." A reason that comes from another program or job is made a sentence with
  `ui::sentence` (`src/ui/message_text.*`) before it is joined.
- Short labels (buttons, row titles, states such as Queued or Downloading) are capitalised and have
  no full stop.

## Errors

A toast is shown as an error (red) only when something the player asked for failed. A choice the
player made (disconnecting a controller, stopping a download, removing a queued job) and news
about something that happened on its own (a controller dropping) are plain toasts.
