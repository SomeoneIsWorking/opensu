# PyroWave gives way to HEVC on the Mac guest

Status: open: the scale steps are in; the Mac check is pending.

Reported 2026-12-02 by the user (MacBook Air M2 as guest of the Fedora host): "PyroWave can't
decode on macOS".

Observed by the Mac session on 2026-12-01 (tree at 6ad00928, MoltenVK 1.4.2, fullscreen
2940x1846, Roboquest): PyroWave decoded with no lost frames, but its pictures were taken 63 ms
after their send, so the guest asked for a hardware codec after about 4 s and switched to HEVC on
VideoToolbox. HEVC then averaged 46.9 ms from capture to screen (decode 6.6 ms).

PyroWave ran at 2940x1846 while HEVC settled at 1920x1206, the game's own frame, so PyroWave was
measured at about 2.3 times the pixels.

Cause of the size: `src/stream/host_video.cpp` `HostVideo::fit` sizes PyroWave's picture to the
guest's whole shown size, while a hardware codec's is capped at 1920 on its longest side. Roboquest
draws 1720x1080, so Gamescope scales it up to 2940x1846 before PyroWave codes it, and the Mac
decodes 2.3 times the pixels with no added detail. The 2026-12-02 rerun windowed at 2560x1552 fell
back the same way.

Next: cap the coded picture at the game window's own size for every codec (no upscaling before
coding), then measure PyroWave's send-to-decode time on the Mac at that size.

Done 2026-12-02: `HostVideo::fit` caps every codec's picture at the focused game window's size
(`stream::GameWindow::size`), and uses that window for the size until the guest's first report.
Before that, the first seconds went out at the host's full screen. Hidden host and guest on Fedora,
guest 2940x1846, test game 1720x1080: before the fix PyroWave came at 3840x2160, then 1720x1079,
decoded 117 ms after send, and fell back to HEVC. After it, PyroWave runs at 1720x1080 from frame
3, decodes in 8.9 ms on average, and doesn't fall back (`switches=0`).

Mac check of the cap, 2026-12-02: Roboquest in Borderless sizes its own window to the guest's
screen (2940x1846), so the cap doesn't apply there. PyroWave at 2940x1846 and 200 Mbit/s decoded
59 ms after its send and fell back to HEVC as before. HEVC at 1920x1206 then took 32 ms from capture
to screen. The fix is the picture scale steps (`docs/plans/remote-adaptive-stream.md`, step 2).
