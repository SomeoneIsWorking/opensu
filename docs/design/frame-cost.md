# Frame cost

`tools/frame_cost` says where a Vulkan game's frame time goes and whether a change made the frame cheaper. DXVK and
vkd3d games are Vulkan games. Plan: `docs/plans/frame-cost-tool.md` (509).

## Measuring

`uv run --frozen python -m tools.frame_cost build` builds the layer into `build/frame_cost`. The game runs with:

- `VK_LAYER_PATH=build/frame_cost` and `VK_INSTANCE_LAYERS=VK_LAYER_opensu_frame_cost`;
- `FRAME_COST_DIR`: a folder with a file `settings`, and where `batches.jsonl` and `shaders/` are written. Without it,
  `~/.cache/frame-cost`.

`settings` holds one `key=value` a line:

| Key | Meaning |
|---|---|
| `program=NAME` | The process to measure; any other is left alone |
| `batch=N` | Frames in a batch |
| `alternate=1` | Batches take turns: A is the game as it is, B has the changes below |
| `skip=HASH` | B leaves this compute shader out |
| `replace=HASH:FILE` | B runs this SPIR-V file in its place |
| `untimed=1` | B's passes are not timed: the difference is the tool's own cost |
| `counts=1` | Vertices, triangles and shaded pixels of each pass are counted too |

A file `picture` holding a name makes the layer save the game's next frame as `NAME.ppm`, whatever covers it.

Then `hotspots RUN`, `switched RUN`, or `compare --a RUN.. --b RUN..`.

`names RUN --data DIR` names a Unity game's compute shaders from its data folder.

## On an openSU device

`device SPOT --host H --queue Q --out DIR` starts the game at a known spot there and measures it; with `--b FILES`, once
with the game's own files and once with those, in the order A B B A. A spot (`tools/frame_cost/spots/`) names the game,
its saves and the steps to the place: `draws LOW HIGH` waits until three batches draw that much, `settle` until the boost
a chip may take for some minutes is over (its draw is down to the lasting limit) and clock and power hold still, and
`key`, `click`, `wait`, `picture` and `measure` do what they say. Keys and clicks go to the X display the game itself runs
on, since openSU takes injected input for itself while the screen is dark.

Every start waits until the graphics chip is down to 55 °C, since openSU holds the power of a warm device and the clock
with it. `on_device.py` does the run there and refuses while the screen is lit, a game runs, somebody streams or agents
are switched off. It gives way when somebody turns the screen on, and stops a chip that stays above 88 °C. Every end, a
failed one too, closes the game and puts back the sound, the game's files (by hash) and the layer's manifest, then says
whether a save changed. `--queue` keeps the device's other agents' jobs out during each start and
lets them in between two.

## How it works

- A timestamp is written after each render pass and each dispatch, once all earlier work is done. The time between two
  belongs to the work recorded between them; the time before a command buffer's first stamp is `waiting`.
- Compute shaders are named by the hash of their SPIR-V, which is kept in `shaders/`; passes by size and formats.
- Work that overlaps on the chip is counted where it ends, so a single pass can look cheaper than it is; the whole
  frame's sum cannot.
- `waiting` holds other programs' use of the chip as well: the compositor's, for one.

## What an answer rests on

- **Switched runs** are judged by threes of batches (A B A, B A B), the middle one against the mean of its neighbours.
- **Separate runs** count once each, at least two of each variant. They are refused when A's and B's
  mean core clocks differ by more than 3 %, their memory clocks by more than 10 % or their draws by more than 5 %.
- The interval is 95 % for the whole frame. The passes share one 5 % risk, so a frame of fifty passes does not report
  two false changes each time.
- A run that lost timestamps, or is too short, is refused (exit status 2).

## The limit

The graphics chip when it is busy more than 95 % of the time, with the share other programs took. Else a thread that is
running, or ready with no core free, for 90 % of the frame. Else another program's graphics work, a thread at more than
60 %, or a cap.

## Proof

On `tools/stage_bench` (RX 6700 XT, 6.1 ms of graphics work a frame, ten seconds each):

| Change | Reported |
|---|---|
| None | +0.001 ± 0.003 ms: no difference |
| Compute shader (0.73 ms) with 5 % more iterations | that shader +0.036 ± 0.002 ms, nothing else |
| Pixel shader with 3 % more iterations, three separate runs of each | that pass +0.155 ± 0.047 ms (3 % of it is 0.161) |
| Compute shader left out | that shader −0.725 ms ± less than 0.001 ms |
| Passes not timed | +0.002 ± 0.007 ms: the tool costs nothing that can be measured here |
| 20 ms of work on the main thread | that thread limits the frame |

`uv run --frozen pytest tools/frame_cost` checks the reports on made-up runs whose true costs are known.
