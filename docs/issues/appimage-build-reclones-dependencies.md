# The AppImage build re-clones every dependency from GitHub

Status: open.

Asked 2026-12-01 (fedora): "What were you even hammering GitHub for?"

`tools.package appimage build` keeps its own third-party prefix inside the container home
(`build/appimage/home/.local/share/opensu-thirdparty/`), apart from the shared prefix `build/agent`
uses. A new prefix key (a pin bump, such as the Gamescope fork pin in e28890cf) starts a new prefix
from nothing, so every `cmake/thirdparty/*.cmake` source is cloned again; four prefixes sit there
now (29 MB to 519 MB). No `ExternalProject_Add` sets `GIT_SHALLOW`, so each clone takes the
repository's whole history (the SDL fork alone resolves 156,952 deltas). Two runs that day failed
on the second clone (`SomeoneIsWorking/Granite`, then volk) with "could not read Username"; the repo
is public and an anonymous `git ls-remote` answered afterwards, so the cause of the 401 was not
established.

Wanted: a pin bump fetches only the source that changed, at its pinned commit, and the AppImage
build reuses sources already on this machine instead of fetching them from GitHub again.
