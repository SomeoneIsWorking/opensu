# The shell on SDL3 GPU

Status: steps 1 to 5 are done. The shell draws with gpu2d (`gpu2d::render`, `gpu2d::image`, its own
repository, consumed like Lucent) and takes its window, keys, mouse and sound from SDL3; raylib is
gone from the shell and the build. Open: the player's check of the overlay over a game in nested
Gamescope (§5.4).

The window's alpha: SDL 3.4.18's `SDL_ClaimWindowForGPUDevice` refuses any window created with
`SDL_WINDOW_TRANSPARENT` ("The GPU API doesn't support transparent windows", `SDL_gpu.c`), and
without that flag SDL's X11 backend gives a non-GL window the default 24-bit visual. gpu2d's
`GpuWindow` therefore picks a 32-bit TrueColor visual itself and hands it to SDL through
`SDL_HINT_VIDEO_X11_WINDOW_VISUALID`; on such a visual Mesa's X11 swapchain offers only INHERIT and
PRE_MULTIPLIED composite alpha, and SDL takes INHERIT, so Xwayland gives Gamescope an ARGB buffer and
the window's premultiplied alpha is what Gamescope blends. That holds only through Xwayland. The
Gamescope WSI layer, which Gamescope enables for its children, moves the swapchain to a Wayland
surface, where Mesa offers OPAQUE and PRE_MULTIPLIED, SDL takes OPAQUE (it looks further only for
`SDL_WINDOW_TRANSPARENT`), and Mesa makes the buffer XRGB: Gamescope then draws the overlay opaque
and the game turns black under it. So `CompositorSession` runs the shell with
`DISABLE_GAMESCOPE_WSI=1`, and `launch::ChildEnvironment` keeps that variable from every program the
shell starts, so games keep the layer (`docs/issues/overlay-blacks-out-game.md`). gpu2d's
`tests/canvas_test` checks the depth; the blend over a game is verified in a headless Gamescope,
not yet by the player on the desktop (§5.4).

## 1. Goal

The shell draws with SDL3 GPU (Vulkan on Linux) instead of raylib's OpenGL, and takes its window,
keyboard, mouse and sound from SDL3. What the player sees does not change: every screen renders
the same as before within a small per-pixel tolerance.

Non-goals: new visuals, a Windows build (SDL3 GPU keeps that possible), sharing a renderer with
`opensu-retro`, which keeps raw Vulkan so phase 3 cores can draw on its device.

## 2. What raylib did for the shell

| Area | raylib use | Owners |
| --- | --- | --- |
| Window | `InitWindow`, hidden and transparent flags, resize, monitor size and refresh, the X11 window id for the Gamescope overlay | `app/shell_app`, `app/game_screen`, `session/monitor` |
| Drawing | rectangles, rounded rectangles and outlines, circles, rings, lines, triangles, textured quads, `rlgl` transforms and immediate quads, scissor, blend modes | the `ui/*_painter`, `ui/round_shape`, `ui/glass`, `ui/clip_stack`, `ui/vector_icon` |
| Offscreen | render textures for the dock blur and `--render`/`/frame.png`, read back, `/frame.png` encoded on the request's thread | `ui/backdrop_blur`, `app/shell_frame` |
| Shaders | the blur's two GLSL 330 passes and the capsule mask | `ui/backdrop_blur` |
| Text | `LoadFontEx` atlas of Cal Sans, `DrawTextCodepoint`, `MeasureTextCodepoints` | `ui/interface_text` |
| Images | `LoadImage`, `ImageResize`, `ImageFormat`, textures from images (WebP through libwebp already) | `gpu2d::ImageLoader` (decoded on its workers, landed by `ui/shell`), `ui/tile_artwork`, `ui/screen_images` |
| Input | keys pressed, released and repeated, typed text, mouse position, buttons, wheel | `input/keyboard_bindings`, `input/key_names`, `app/shell_window` (`PointerFrame`) |
| Sound | the audio device, WAV and OGG UI sounds | `audio/sound_player` |

The layout model (`ui/home_layout`, `list_layout`, `dock_metrics`, ...) used its own `Rect` and
did not change.

## 3. Shape after the port

The 2D layer is gpu2d (`$GPU2D_ROOT`, pinned in `tools/check/pins.py`), title-neutral: nothing in it
knows openSU, the fonts and the face options come from the caller. Its paths below are in that
repository.

| Owner | Owns |
| --- | --- |
| gpu2d `gpu_window` | The SDL window and `SDL_GPUDevice` (Vulkan driver), claimed together; hidden, an ARGB visual for the alpha, resize, present mode (vsync, or immediate when hidden); the X11 window number for the overlay |
| gpu2d `canvas` | The 2D drawing API the painters call: filled and outlined rounded rectangles, circles, rings and arcs, lines, triangles, vertex-coloured meshes (`round_shape`'s gradients), textured quads with tint, a transform stack, a scissor stack, blend modes, render targets, the backdrop blur. Recorded per frame, drawn in as few passes as possible |
| gpu2d `mesh_pipeline`, `blur_pipeline`, `pipeline` | Textured vertex-coloured triangles; the dock blur's two passes (`ui/backdrop_blur`'s GLSL 330 ported); pipelines per target format and blend |
| gpu2d `shape_pipeline` | One SDF pipeline for every shape; per-shape data in a storage buffer (uniform pushes over 4 KB read 0 in SDL3 GPU) |
| gpu2d `texture` | GPU textures from RGBA pixels, uploads through transfer buffers, sampler choice |
| gpu2d `render_target` | Offscreen colour targets and their read-back to RGBA |
| gpu2d `text` | A face file through SDL3_ttf (FreeType, HarfBuzz) and its GPU text engine: glyph atlas, measure, draw. The shell draws Cal Sans hinted and kerned through `ui/interface_text` |
| gpu2d `src/shaders/`, `cmake/Gpu2dShaders.cmake` | GLSL compiled to SPIR-V by `glslc` at build time, embedded as headers; `gpu2d_compile_shaders` also builds `opensu-retro`'s |
| `gpu2d::image` | Decoding PNG with libpng, JPEG and WebP with SDL3_image, cubic resizing (Mitchell down, Catmull-Rom up, as stb_image_resize2 defaults), and the one PNG encoder (`opensu-retro` uses it already), encoding to memory so `/frame.png` stops writing a temporary file under `/tmp`; no GPU |
| `src/audio/sdl_sound_player.*`, `sound_clip.*` | UI sounds on SDL audio streams, one per effect; WAV through `SDL_LoadWAV`, OGG through libvorbisfile, decoded without a device |
| `src/input/keyboard_bindings.*`, `app/shell_window.*` | SDL keyboard, text and mouse events into the existing raylib-free key names and the frame's pointer |

`ui/` painters keep their structure and switch their calls to `gpu2d::Canvas`. In openSU nothing
outside `src/audio`, `src/retro` and the window owner includes SDL; the rest reaches it only
through gpu2d.

## 4. Contracts kept

- Pace: a vsync swapchain holds the loop to the display (`ShellWindow::displayPaces`), and the
  loop waits out `presentEvery` itself otherwise, including while the window is occluded, whose
  presents macOS stops holding to vsync (a covered Mac window presented 85 to 114 times a second).
- `--hidden`: an unmapped window on the player's session, no vsync, no sound device unless `--sound`, errors logged.
  Its frames depend on no display: the window is `OPENSU_WIDTH` x `OPENSU_HEIGHT` pixels at
  `OPENSU_DISPLAY_SCALE` pixels per dp, or the recommended scale for that size when none is
  stated (section 4.1), never the desktop's scale, so the same command draws the same frame on any
  machine and a phone or tablet screen is drawn by naming its size and density.
  It reads the player's files and writes none: `settings.json`, `game-settings.json`,
  `mappings.json`, `own-games.json`, the chosen covers and the built-in runner's saves are copied
  at start into `<runtime dir>/hidden-<pid>` and the run saves to the copies, removed at its end
  (`app/player_files`); the machine's services are read-only (`app/host_services`). A standalone
  emulator or store game keeps its own saves where it always does. Check: hash the files, change a
  setting and launch a game over the control channel, hash again.
- `--render FILE` and `GET /frame.png`: one frame drawn offscreen and read back, same size.
- Inside Gamescope the window is the overlay: SDL is told to use X11 there (the overlay is an X11
  property on the window) and the window is created with alpha so the game shows through.
- The dock blur radius, fonts and colours are unchanged.

### 4.1 Display scale

openSU draws at the output's own pixels and one factor maps dp to pixels, as a desktop does:
`dp = display scale x Interface size` (`Shell::dp`; Interface size is the player's multiplier, 100%
by default, `settings::uiScaleFactor`). Layouts are computed from the logical size, so 3840 x 2160
at 2.5 is a 1536 x 864 dp screen. Touch targets never go under the display's own dp
(`ui::fingerDp`).

`display::DisplayScale` (`src/display/scale.*`) is the one decision, for the shell's window
(`ShellWindow::displayDp`, `touchSurface`) and the runner's (`SdlRunnerWindow::surface`). In order:

1. A stated scale, `OPENSU_DISPLAY_SCALE` (`Config::displayScale`): a tool's, the player's, or
   the desktop's own, which openSU passes to its nested Gamescope (`display::Output::scale`,
   `CompositorSession`), because a window inside Gamescope sees no desktop.
2. The window system's scale where there is one (`SDL_GetWindowDisplayScale`: KDE and other X11 or
   Wayland desktops, Windows, macOS, Android's density). On an Android phone or tablet it is at most
   what gives the display's short side the 600 dp the layouts need (`roomyScale`,
   `ScaleSource::leastShortSideDp`): a phone's own density leaves about 420.
3. Where there is none, a hidden window or one inside Gamescope with nothing stated (the login
   session, a headless Gamescope): the recommended scale for the screen, `recommendedScale`
   (`src/display/recommended_scale.hpp`). Inside Gamescope on a screen the glass comes from the
   shown DRM connector's EDID (`shownScreen`, `/sys/class/drm`), and is read again when another screen is shown.

The recommended scale is KWin's rule (`OutputConfigurationStore::chooseScale`, kwin
`src/outputconfigurationstore.cpp`, read 2026-11-11), rounded to Windows' 25% steps, 1 to 3, and 1
below 1.2 as KWin has it:

| Screen | Scale before rounding |
|--------|-----------------------|
| A desk monitor (glass up to 500 mm on its short side) | its dpi over 96, keeping 800 dp a side (KWin) |
| A built-in panel (eDP, LVDS, DSI) | its dpi over 130 (KWin's tablet), keeping 853 x 480 dp, the screen iiSU lays a handheld out for, where KWin keeps 720 |
| A TV (short side over 500 mm), or a size nobody states | its short side over 864 dp |

KWin reads a TV at 30.5 dpi, which is 864 dp of height on a 58-inch 16:9 screen. openSU leaves
the TV's size out: a TV's EDID size is often a placeholder (the 4K TV this was written on states
1210 x 680 mm in one field and 1872 x 1053 mm in another, which KWin's rule turns into 2.65 or
1.7), and a larger TV is watched from farther. So 3840 x 2160 is 2.5, 2560 x 1440 is 1.75,
1920 x 1080 is 1.25 and 1280 x 800 is 1. Windows documents no table: it also derives its
recommended scale from the EDID size and an assumed viewing distance, in 25% steps. Examples:
a 27-inch 4K monitor 1.75, a 27-inch 1440p monitor 1, a 7-inch 1280 x 800 handheld 1.5 (853 x 533
dp), a 15.6-inch 4K laptop 2.25. `ctest -R recommended_scale` holds them.

Check in the product: the log line `[display] <scale> pixels per dp on <W>x<H>: stated |
recommended | the window system's`, preceded for a recommended one by the glass read.

Layouts for the larger logical sizes: Home and Library add rows past 220 dp a cell
(`HomeLayout`), a set page adds columns past 360 dp a cell and the rows that then fit, and a page's
body (`ui::pageFrame`: Settings, Devices, Downloads, Giveaways, a game's details) stops at 1280 dp,
centred.

## 5. Proving the look

1. Before any change, the current build renders a fixed set of screens to PNG
   (`tools.screenshots --parity DIR`: the README scenes plus a console shelf, Settings pages, the
   Guide menu over Library, search, the dock glass over artwork, the volume OSD, the session dialog and the
   Downloads page, in a run of its own with a stand-in for Epic's plugin), driven
   through `--hidden` and the control channel with the demo library; each frame is taken once
   `/state` reports `artworkPending` 0, so covers still decoding never read as a difference. These are the references, kept
   under `scratch/`, never committed.
2. After the port the same tool renders the same screens and compares them: mean and maximum
   per-channel difference per screen, and a difference image. Antialiased edges and text may move by
   a pixel; anything above the threshold is a defect to fix, not to accept.
3. Unit tests for the canvas render primitives offscreen and check pixels (a rounded rectangle's
   inside, edge and outside; a ring's gap; scissor; blend).
4. The overlay over a game in nested Gamescope is checked on the player's desktop by the player;
   agents cannot open a visible Gamescope. Agents check the blend in a headless Gamescope
   (`--backend headless`) from its own full-composition screenshot (`gamescope_control`
   `take_screenshot`), as in `docs/issues/overlay-blacks-out-game.md`.

## 6. Order

1. Spike: an SDL3 GPU window, transparent, as the overlay inside nested Gamescope, with a rounded
   rectangle and text. This is the one risk the rest depends on.
2. Capture the reference screens (§5.1).
3. Build gpu2d and the SDL sound player with their tests. Done: gpu2d's `canvas_test` (primitives,
   scissor, blend, transform, texture tint, blur, read-back), `text_test` and `image_test`, and
   openSU's `tests/audio/sdl_sound_player_test`, on RADV and lavapipe. `opensu-retro` already
   uses `gpu2d::image`.
4. Move every painter, the window, input and sound to them, delete raylib from the shell and the
   build, in one change; compare against the references. Sound: `app/shell_app` holds an
   `audio::SdlSoundPlayer` (same calls: `open`, `load`, `setMuted`, `play`) instead of
   `audio::SoundPlayer`, `opensu_audio_sdl` is folded into `opensu_audio`, and the raylib
   `sound_player.*` and its test are deleted. Known deltas for the comparison: the canvas
   antialiases shape edges where raylib drew them aliased; a render target drawn back is treated as
   premultiplied (raylib multiplied its colour by alpha a second time); text is unhinted and
   unkerned as stb_truetype drew it (`gpu2d::FaceOptions{.hinted = false, .kerned = false}`), but
   rasterised by FreeType. The shell logs what gpu2d reports (`GpuWindow::deviceName`, `driver`,
   `translucent`; `Text::draw` false; decode and encode error strings), since gpu2d never logs.
   Done. `ui/text_grid` keeps stb_truetype's whole-pixel line box and baseline but exact advances
   (whole-pixel advances dropped Cal Sans's under-two-pixel space in small text), and `gpu2d::image` resizes covers with stb_image_resize2's
   cubic filters (SDL's bilinear changed the point-sampled covers). An unmapped window gets no
   swapchain image, so the loop streams artwork itself rather than from the draw. The raylib
   `Typeface` kept 16 sizes and drew any further size from the first one's atlas; the reference
   frames show this at the Settings values and the breadcrumb, which the port draws at their own
   size, so those scenes are compared against a reference with that cache widened.
5. Update `docs/codemap.md` and the owners' docs, and CI and AppImage dependencies (SDL3_ttf,
   SDL3_image; raylib and the raylib fork pin go). Done.
