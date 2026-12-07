# Painted Wall hovers under the pointer while another app has focus

Status: open.

The player, 2026-12-07 (MacBook Air): "[quote removed]"

.

macOS (and KDE) send pointer motion to the window under the pointer whether or not it has keyboard
focus. `ShellWindow` (`src/app/shell_window.cpp`) turns every `SDL_EVENT_MOUSE_MOTION` into a pointer
move, so the menus hover and play their hover sound while the player works in another app.
