---
id: 288
title: Hosting from the Ally on opensu-os aborts openSU when the GPU's video encoder hangs
status: investigating
created: 2026-12-15
updated: 2026-12-30
---

# Hosting from the Ally on opensu-os aborts openSU when the GPU's video encoder hangs

Seen 2026-12-15 on the Ally (opensu-os, Fedora 45, mesa-va-drivers-freeworld 26.2.8): a paired
guest started Tomba! Classic Collection on the Ally. The Ally coded the stage with `av1_vaapi`
at 1920x1080 and 33 Mbit/s. About 4 s later the kernel logged "ring vcn_unified_0 timeout,
signaled seq=17, emitted seq=18", then reset the ring. radeonsi's VA driver then aborted openSU
(`amdgpu_ctx_set_sw_reset_status` → `abort`, in its submit thread). The guest received no picture.
The game and the stage keeper kept running, without openSU.

Two problems:
- The VCN hang on AV1 encode with this kernel and driver. Not yet known whether HEVC or H.264
  hangs too, or whether bazzite's driver did the same.
- A GPU reset in the encoder's context takes down the whole shell (the driver's default abort on
  a lost context), not only the stream.

Reproduce: the Ally hosting (Settings › Streaming › Host games for other devices on), a guest
playing one of its games; `scratch/fsr/ally_host.py` does this from Fedora.

Image side (opensu-os, 2026-12-15):
- opensu-os: Fedora mesa 26.2.8 with RPM Fusion's mesa-va-drivers-freeworld 26.2.8, libva 2.24.1-2,
  kernel 7.3.8-ogc4.1. Bazzite: Terra's mesa 26.3.1 (VA built into libgallium), libva 2.24.1-1,
  kernel 7.3.6-ogc4.1. Both use the same GPU firmware (20261124; VCN ENC 1.24, DEC 9).
- The hang came about 7 minutes after an s2idle suspend and resume that was run for another
  test. It is not yet known whether it happens from a fresh boot.
- Encode test from a fresh boot (2026-12-15 18:49, image 6810715f, kernel 7.3.8-ogc4.1): ffmpeg
  `testsrc2` 1080p60 at 33 Mbit/s for 30 s each with av1, hevc and h264 vaapi, once with the image's
  mesa 26.2.8 and once with Bazzite's 26.3.1 (its libgallium from the kept deployment, through
  `LIBVA_DRIVERS_PATH`; `vainfo` showed each). All six exited 0 with no VCN ring timeout. So
  neither the driver nor the codec hangs the encoder alone on a fresh boot. What is left to tell
  apart: the s2idle cycle before the hang, and openSU's own encode (its settings, frames from the
  stage, decode running alongside). The script is opensu-os `scratch/vcn-encode-test.sh`.

It hung again on 2026-12-30 (kernel 7.3.8-ogc4.1.opensu5, mesa 26.3.2 in the build container), with no game, no stream and no
suspend since the boot 14 hours before: `stream_test` coding 320x192 pictures with `av1_vaapi` at 20 Mbit/s and decoding them
beside it. "ring vcn_unified_0 timeout", the encoder's "internal encoding error", then the driver's abort of the test's process. The
ring reset succeeded and openSU, idle, went on. The same test has passed on the Ally before, so it is now and then.

So a suspend is not needed, nor a driver as old as the first one's. Both hangs were openSU's own AV1 encode; ffmpeg's alone never hung.
The Ally hosts since 2026-12-29 (600): a guest that decodes AV1, such as the PC, gets AV1 from it and can meet this, which ends
openSU there. The Mac decodes HEVC and H.264 only.

The second problem is mended 2026-12-30: a hardware codec's encoder runs in a process of its own
(`src/stream/video_coder.hpp`; openSU started again as `opensu --video-coder CODEC`), so the driver's abort ends that process. The
stream then goes on in the next codec both ends have, on a key frame; a coder that only hangs costs the frames it is late for and is
given up after 15 s. Before, any failure while coding ended the guest's stream. Shown on the PC by `stream_test`, which stops the
coder and then aborts it in mid-stream, and by a streamed game (`tools.nat_lab online-stream`) whose HEVC coder was aborted by hand: H.264
went on a tenth of a second later and the friend stayed in. The process costs 28 MB. Not shown: a real hang of the Ally's encoder.

Left: what openSU's AV1 encode does that ffmpeg's does not (linear DMA-BUF pictures, decode on the same ring, the low-delay
settings), tried on the Ally only while nobody uses it, and whether HEVC ever hangs.
