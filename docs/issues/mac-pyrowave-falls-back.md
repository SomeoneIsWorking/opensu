# PyroWave gives way to HEVC on the Mac guest

Status: open.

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
