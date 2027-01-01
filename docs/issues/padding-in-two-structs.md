---
id: 679
title: The release lint finds loosely packed fields in two structs
status: open
symptom: clang-tidy with its clang-analyzer checks fails with "Excessive padding" on library::Game and ui::SettingsRow
state_items: []
tags: [lint, release]
created: 2026-12-31
updated: 2026-12-31
---

# The release lint finds loosely packed fields in two structs

Seen 2026-12-31 on the ROG Ally's build box, whose `clang-tidy` runs the `clang-analyzer-*` checks a daily lint leaves out: 42 bytes of padding in
`src/library/game.hpp` (`Game`), 34 in `src/app/shell_window.hpp` (`ShellWindow`, seen 2027-01-01) and 32 in `src/ui/setting_row.hpp` (`SettingsRow`). Nothing a player sees, but a release lint stops on it.

To do before the next release: order the fields of both by size, and the designated initializers that name them.
