---
id: 411
title: MAKO FG as a frame generator that needs no Lossless Scaling
status: planned
created: 2026-12-22
---

# MAKO FG as a frame generator that needs no Lossless Scaling

Raised by the player 2026-12-22 as something to look at and maybe integrate: https://mako-fg.app/
(source `eugeniosegala/MAKO`, model `huggingface.co/eugeniosegala/MAKO-FG`).

## What it is (read 2026-12-22, renderer 5.9.0, model V1.34)

- MAKO is a Vulkan layer (GPL-3.0-or-later, from lsfg-vk) and a Decky plugin: frame generation,
  scaling and shaders inside each game's process. openSU does all of this in its Gamescope fork
  (24), so the layer itself brings nothing it lacks and its code cannot go into the fork.
- MAKO FG is its own model: a small learned blend over fixed motion estimation. It needs no
  `Lossless.dll`. Its host, `mako-fg-host` (x86-64 Linux), is a separate program: over a socket it takes two
  shared Vulkan images and a timeline semaphore, and makes frames at any list of times between
  them. That is the fork's `IFrameSynthesizer::Generate(previous, current, t, output)`.
- Its own figures, not checked here: 0.5 to 0.8 ms a generated frame at 800p, 1.4 to 2.1 ms at 1440p on a
  Steam Machine; at most 3840 x 2160.

## Terms

The model is CC BY-NC 4.0, narrowed to non-commercial research and educational use; the host is a
closed binary, free to pass on unmodified without charge. The model card allows integrating it into an
app without separate permission under those terms, and names games as its intended use, so the author is not
asked (2026-12-22). To be looked at again if openSU ever charges money.

openSU does not ship or link it. A Download button in the frame generation setting fetches it from the
author's release, checked by its hash, with its licence and credit shown and "MAKO FG" as its name there. No
Android or ARM build of the host exists.

## Safety

The player asked on 2026-12-22 whether it can be known to be safe. It cannot: the host's source is private, and
a hash only proves which file it is. In order of preference:

- openSU's own code runs the published model (SPIR-V shaders and weights, which the licence allows porting to
  another runtime), as the fork does with Lossless Scaling's shaders. No closed program runs on the CPU. How the
  passes are ordered and what the fixed motion stages expect has to be worked out from the shaders.
- Else the host runs only in a sandbox: no network, no home folder, the GPU and the passed frames alone.
  The GPU driver stays reachable from it. The setting says that it is closed software.

Either way openSU runs only files whose SHA-256 is on its list of approved versions, so a file replaced later on
the author's page is never run. The player wants to be able to update it (2026-12-22), so the list is not
built into openSU: it is a small signed file in openSU's own repository, read when the setting is opened and at
the update check. A new version is looked at as the first one was, then added, and openSU offers Update; one taken
off the list is no longer used. An unsigned or older list than the last one seen is refused. The player left the
rest of the choice to the project.

## Steps

1. Read the host in Ghidra before it runs anywhere: what it opens, whether it uses the network or starts
   programs. Anything it has no need for ends the plan.
2. Compare without building anything into the product: MAKO FG (its host in that sandbox), the Lossless
   generator and `flow` on the same recorded frames (`tools/framegen_quality`), for picture and GPU time, on the
   Ally and Fedora.
3. If it is clearly better than `flow` for a player without Lossless Scaling: find out whether our own code can
   run the model, then a synthesizer in the fork, the fork's pacing unchanged.
4. A third choice in the frame generation setting, with its Download and Update buttons.
