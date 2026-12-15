---
id: 288
title: Hosting from the Ally on opensu-os aborts openSU when the GPU's video encoder hangs
status: open
created: 2026-12-15
updated: 2026-12-15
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
