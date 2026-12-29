# Frame cost on an openSU device

`tools/frame_cost` measures the graphics cost of a game's frame at a known spot on an openSU device. The Vulkan layer it
puts into the game and the reports on what it wrote are re-harness' `frame_cost.py`, which works for any Vulkan game: its
`docs/frame-cost.md` says how it measures, what an answer rests on and how it was proven. `tools/install_skills.py` there
puts it on PATH. Plan: `docs/plans/frame-cost-tool.md` (509).

`uv run --frozen python -m tools.frame_cost SPOT --host H --queue Q --out DIR` starts the game at a known spot there and
measures it; with `--b FILES`, twice with the game's own files and twice with those, in the order A B B A.
FILES is laid out as the game's data folder, with its subfolders; a file the game does not have is added, and gone again
at the end. A spot
(`tools/frame_cost/spots/`) names the game, its saves and the steps to the place: `draws LOW HIGH` waits until three
batches draw that much, `settle` until the boost a chip may take for some minutes is over (its draw is down to the lasting
limit) and clock and power hold still, and `wait`, `picture` and `measure` do what they say. No step presses anything, so a
spot is what the game shows by itself after its start. There is none in the repository now: the one of I Am Fish walked its menus.

Every start waits until the graphics chip is down to 55 °C, since openSU holds the power of a warm device and the clock
with it. `on_device.py` does the run there and refuses while the screen is lit, a game runs, somebody streams or agents
are switched off. It gives way when somebody turns the screen on, and stops a chip that stays above 88 °C. Every end, a
failed one too, closes the game and puts back the sound, the game's files (by hash) and the layer's manifest, then says
whether a save changed. `--queue` keeps the device's other agents' jobs out during each start and
lets them in between two.

Each start's folder in `DIR` (`a1`, `b2`, ...) is a run for `frame_cost.py hotspots RUN` and
`frame_cost.py compare --a RUN.. --b RUN..`; `frame_cost.py names RUN --data DIR` names a Unity game's shaders in it.

`uv run --frozen pytest tools/frame_cost` checks what the device's half reads from a running game, and that the
placed files leave nothing behind.
