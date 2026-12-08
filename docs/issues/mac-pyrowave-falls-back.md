---
id: 142
title: PyroWave gives way to HEVC on the Mac guest
status: wontfix
created: 2026-12-02
updated: 2026-12-05
---

# PyroWave gives way to HEVC on the Mac guest

Status: closed 2026-12-02: on this Mac's Wi-Fi, HEVC is the faster codec, and falling back to it is correct.

Reported 2026-12-02 by the user (MacBook Air M2 as guest of the Fedora host): PyroWave cannot
decode on macOS.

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

Mac check of the scale steps, 2026-12-02 (5ed9da84, Roboquest, M2 Air): late at 2940x1846 (64 ms),
at 2206x1384 (46 ms) and at 1470x924 (31 ms), then fell back to HEVC as designed. A quarter of
the pixels only halved the delay. Two suspects, next to measure with `LUCENT_DEBUG=videotrace`:
PyroWave's rate stays at 200 Mbit/s (about 417 KB a frame) whatever the picture's size, so its wire
time doesn't shrink, and the judged number is the playout delay's 98th percentile, which carries
Wi-Fi stalls too.

Traced on the Mac (videotrace, 2026-12-02): at 1470x924 decode took 6.3 ms median, but the wire
took 15.4 ms (107 of 172 frames over 15 ms), because each frame was still about 417 KB at
200 Mbit/s. Cause: `src/stream/host_video.cpp` `codedBits` gave PyroWave the whole plan whatever
the picture's size. Fix: PyroWave is coded at no more than 1.5 bits a pixel. Fedora's log now reads
"coding 1470x924 pictures, at most 254 KB each", against 416 KB at 2206x1384. The Mac check is
pending.

Mac check of the cap, 2026-12-02 (host e6a1ff5b): at 50 % the wire fell from 15.4 to 13.6 ms
(frames over 15 ms went from 107 of 172 to 26 of 132), but sent to decoded was 24.6 ms median and
33.9 ms at p98, so it still fell back. On the same link HEVC takes 0.4 ms to send, 6.6 on the
network and 4.4 to decode, about 11.4 ms from send to decoded and 26 ms from capture to screen.
PyroWave at half size is no faster than HEVC at 1920x1206, and looks worse. So falling back is the
right outcome on this Mac over Wi-Fi. PyroWave's lower latency needs a link with more headroom
than this one has. The scale steps still help a guest whose PyroWave cost is decode, not wire, as
on Fedora, where 50 % decoded on time. Not chased: frames at 50 % arrived about every 24.5 ms
(around 40 a second) in that run, against 17 ms in the one before.

The player asked, 2026-12-05 (Mac, streaming from Fedora): why is there an HEVC fallback at all, if
PyroWave is simply better? Answer from the measurements above: PyroWave has the lower delay only
where the link has room for it. At about 1.5 bits a pixel each frame is hundreds of KB against tens
for HEVC, so over this Mac's Wi-Fi its frames reach the Mac later than HEVC's whole frames do. That
day's runs fell back after about 12 s each, as designed.
