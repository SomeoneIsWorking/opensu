---
id: 282
title: Installing session mode removed what it had just placed
status: resolved
created: 2026-12-10
updated: 2026-12-10
---

# Installing session mode removed what it had just placed

Found by `session_scripts_test` in the v0.7.1 CI run (2026-12-10): "the session entry is installed
where SDDM reads it" failed in CI and here.

Cause: `packaging/install-session.sh` ends by removing what an earlier name's installer placed.
When the code name went from paintedwall back to opensu (43809b16, 2026-12-09) every name in the
script was swapped, so that cleanup named the files the script had just installed: the session
entry, the selector and its sudoers rule were placed and then deleted. Since that commit, Install
session mode reported success and left nothing behind. `packaging/install-root-helper.sh` had the
same swap without the loss: it removed the opensu ring-lights files twice and left the Painted
Wall root helper and its sudoers rule in place.

Fix: both cleanups name the Painted Wall-era paths (`paintedwall-session-select`,
`paintedwall.desktop`, `zz-paintedwall-session-select`, `paintedwall-root-helper`,
`paintedwall-ring-lights` and their rules). `session_scripts_test`, `root_helper_scripts_test` and
`root_install_controller_test` pass. A machine that ran Install session mode since 2026-12-09 needs
it run once more.
