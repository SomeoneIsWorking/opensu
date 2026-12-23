---
id: 508
title: A stage that comes back under another name is not found by remote play, input and the window list
status: resolved
symptom: the display gamescope-0 is not back yet; cannot reach Gamescope's input emulation at gamescope-0-ei
created: 2026-12-23
updated: 2026-12-23
---

# A stage that comes back under another name is not found

Seen 2026-12-23 on Fedora (0.7.2-740): the stage was stopped (507) and came back as `gamescope-1`, then `gamescope-3`.
The window list and remote play's input kept asking for `gamescope-0`: a stream to the MacBook was refused until openSU
restarted, and while another program's Gamescope held `gamescope-0`, openSU connected to that one.

Cause: `ShellSession` and `ShellApp` copied the stage's `display::GameDisplay` once at start (`gameDisplay_`), and every
holder, `session::Reconnecting` among them, opened the name it was given then.

Fix: `session::GameStage` is the one owner of the stage's names. Holders keep a `display::GameDisplaySource`, which asks
it at each use, never the names. `Reconnecting` opens a connection again when it is lost or the name it was opened under
is no longer the stage's, and tries and logs nothing while the stage is away; `session::EiInput` reconnects through it
too. Launches, Steam's client and its sandbox, the browser and the stage's capture ask as they start, and a launch while
the stage is away is refused.

The test showed one more: under openSU's own keeper (no systemd user manager) a Gamescope that crashed was not noticed,
as its `--stage-keeper` child kept the group alive. `GameStage::runOnce` now watches the started process.

Checked by `tests/session/stage_return_test.cpp`: the stage's Gamescope is killed, another takes `gamescope-0`, and the
stage comes back as `gamescope-1`; the window list, a key and a launch's environment follow, and the other Gamescope is
asked nothing.

Shown 2026-12-23 on Fedora with `--hidden --stage`, the run's own stage scope stopped and another Gamescope taking
`gamescope-3` at once, the stage back as `gamescope-4` on `:6`:

- before (0.7.2-740): the game launched next ran on `gamescope-3`, the other Gamescope, and got its click and keys there;
- after: vkcube was in game with its picture in the shell, and a window that logs its input ran on `:6`, `gamescope-4`
  and got the click and the keys. One line was logged while the stage was away.

Not run: a stream to a guest after the stage's return. Its input and window go through the same `EiInput` and
`GamescopeWindows`.
