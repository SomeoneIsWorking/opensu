# Agents in this repo

- Drive a running openSU through the control channel's probes (`/game/launch`, `/game/close`, `/game/front`, `/game/setting`,
  `/screen/pick`, `/details/open`, `/details/settings`, `/devices/open`, `/search`, `/search/close`, `/settings/open`, `/updates/open`, `/themes/open`, `/friends/open`, `/library/add`, `/library/configure`, `/wizard/pick`, `/quick/open`, `/quick/row`, `/guide/pick`, `/keyboard/type`, `/keyboard/settings`, `/mapping/open`, `/mapping/pick`, `/browser/open`, `/browser/close`, `/covers/web`, `/install/on`, `/install/cancel`, `/install/games`, `GET`/`POST /settings`, `GET`/`POST /folders`, `/folder/open`, `/folder/pick`, `GET`/`POST /files/request`, `/menu/pick`, `/tab`, `/idle`, `/screen/off`, `/screen/on`; the list is in
  [docs/guide/environment.md](docs/guide/environment.md#control-channel)), not by walking its
  screens with `/input`. A probe that is missing gets added to `src/app/shell_probes.cpp`.
  `/input`, `/key`, `/text` and `/pointer` are for testing input itself. Outside a hidden run they need the player's
  token (`X-OpenSU-Token`, [environment.md](docs/guide/environment.md#control-channel)).
- [docs/codemap.md](docs/codemap.md) says where everything lives.
- The openSU on Fedora and on the Ally is the family's, in use. After installing a build there,
  restart it only through `tools/deploy/restart_if_idle.sh`
  (`ssh <host> 'bash -s' < tools/deploy/restart_if_idle.sh`), never with `systemctl` directly: a
  restart closes the game it runs. When the script refuses, leave the new build installed and say
  it takes effect at openSU's next start.
- The Ally does not host remote play: its library sharing stays off (0 games shared), as the user
  decided on 2026-12-16. Remote play proofs host from Fedora and use the Ally, the tablet or Fedora
  as the guest.
- fumarole (`~/repo/fumarole`) is openSU's Steam layer and belongs to openSU: its work is done from
  this repo's coordinator session or a subagent of it, never a standalone fumarole session
  (decided 2026-12-16). openSU features on Steam data (friends, plan 100) build on it.
- openSU OS (`~/repo/opensu-os`) belongs to openSU's agent as well (decided 2026-12-22): its issues, plans and
  image are worked from here, and it has no agent of its own.
- The user's phone and tablet are put to sleep when an agent is done with them (user, 2026-12-26): stay-awake
  settings the agent made undone, then `adb shell input keyevent 223`; `dumpsys power` then says
  `mWakefulness=Asleep`, or `Dozing` with an always-on display.
