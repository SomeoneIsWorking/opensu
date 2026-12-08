---
id: 154
title: The tablet decodes at 48 frames a second: each picture is turned into RGBA on the CPU
status: resolved
created: 2026-12-02
updated: 2026-12-02
---

# The tablet decodes at 48 frames a second: each picture is turned into RGBA on the CPU

Status: fixed 2026-12-02 for 60 frames a second; the GPU path below would take the rest.

Seen 2026-12-02, BKY-W09 (Kirin T90A, Android 12) playing Roboquest from Fedora over remote play,
HEVC 1920x1262 at 33 to 40 Mbit/s, no link cap: the guest's decode stage took 49.5 ms at the median
and 68 ms at p95 against 6 ms on the network; 531 frames decoded in 10.2 s; no frame was counted
dropped or late, so nothing asked the host for less.

Cause: `hardware_codec_mediacodec.cpp`'s `Decoder::read` converts each picture MediaCodec gives
to RGBA on the decoding thread (`rgbaFromYcbcr`): 14.7 ms at the median, 19.4 ms at p95, measured
with a temporary trace. The thread takes pictures out at 48 a second, and 1 to 4 frames wait in
MediaCodec meanwhile, which is the decode stage's 50 ms.

The whole conversion is work a GPU path removes: MediaCodec's pictures as AHardwareBuffers
sampled through Vulkan's YCbCr conversion, as a Linux guest samples VA-API's DMA-BUFs.

Fix: `picture_colour.cpp`'s `rgbaFromYcbcr` works out each pixel's chroma terms once for the two
rows that share them and converts a row in one straight pass with shifts, which the compiler
vectorises; its output is the same byte for byte (every Y, Cb, Cr value, and random NV12 and
separate planes of odd sizes). On the tablet, same session: the conversion 8.4 ms at the median
(11.9 at p95), pictures out at 59.7 a second, the decode stage 32 ms (42 at p95) and capture to
screen 79 ms (81 at p95), from 117. Copying MediaCodec's buffer out costs 0.5 ms, so the rest is
the arithmetic and the decoder's own latency.
