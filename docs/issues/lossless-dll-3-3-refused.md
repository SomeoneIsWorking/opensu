---
id: 418
title: Frame generation refuses the Ally's Lossless.dll 3.3.0.0
status: resolved
symptom: Frame generation never runs on the Ally; Gamescope logs "resource 303 (Copy) missing"
state_items: []
tags: [frame-generation, gamescope]
created: 2026-12-22
updated: 2026-12-23
---

# Frame generation refuses the Ally's Lossless.dll 3.3.0.0

Seen 2026-12-22 in the Ally's Gamescope log, for every game started: `Lossless.dll 3.3.0.0: resource 303
(Copy): missing`. Found while tracing issue 416; not reported by the player.

Next: list that file's resources against the ones the reader expects, and see whether openSU tells the player
that frame generation is off.

2026-12-23: traced. Lossless Scaling 3.2.2 carries its shaders as SPIR-V, which the generator reads; 3.2.1 and
3.3.0 carry only Direct3D's (`src/library/lossless_scaling.cpp:lacksReadableShaders`). openSU now says so
where frame generation is set, instead of naming the file as usable. Left: reading Direct3D's shaders (DXBC to
SPIR-V) in the Gamescope fork; until then frame generation needs 3.2.2.

2026-12-23: fixed. Lossless Scaling only ever loads Direct3D's shaders; 3.2.2 happened to carry SPIR-V twins
as well, which is all the generator read. The Gamescope fork's framegen library now translates the Direct3D
ones with dxbc-spirv (cb2be8c2, `framegen/src/DxbcTranslation.*`), for Gamescope, the built-in runner and the
remote play guest alike; the device needs Vulkan 1.3. Fedora's own copy is 3.2.1 and was refused the same way.

Shown 2026-12-23 on Fedora (RX 6700 XT): with the Ally's 3.3.0.0 a game drawing 32.5 frames a second under the
headless Gamescope was shown at 59 to 60, its log reading "Lossless.dll 3.3.0.0 loaded: balanced, FP16".
Through `opensu-framegen-pairs` 3.3.0.0 and 3.2.1.0 both remade the left-out frames of a moving scene at 35.8
dB, where a blend of the two neighbours gives 15.8.
