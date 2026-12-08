# Agents in this repo

- Drive a running Painted Wall through the control channel's probes (`/game/launch`, `/game/close`,
  `/details/open`, `/details/settings`, `/devices/open`, `/search`, `/search/close`, `/settings/open`, `/library/add`, `/library/configure`, `/wizard/pick`, `/quick/open`, `/quick/row`, `/guide/pick`, `/keyboard/type`, `/mapping/open`, `/mapping/pick`, `/browser/open`, `/browser/close`, `GET`/`POST /settings`, `GET`/`POST /folders`, `/folder/open`, `/folder/pick`, `/menu/pick`, `/tab`; the list is in
  [docs/guide/environment.md](docs/guide/environment.md#control-channel)), not by walking its
  screens with `/input`. A probe that is missing gets added to `src/app/shell_probes.cpp`.
  `/input`, `/key`, `/text` and `/pointer` are for testing input itself.
- [docs/codemap.md](docs/codemap.md) says where everything lives.
