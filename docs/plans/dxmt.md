# Direct3D on the Mac through DXMT

Status: planned.

Asked by the player (2026-12-01, Mac):

> I want to also start the work on DXMT, I think we can make one thing that is DXMT+DXVK
> although not necessary, I installed Xcode on Mac and there is a mac-rc agent you can talk to.

What it is: Windows games on macOS run through openSU's Wine runner; DXMT translates Direct3D
10/11 to Metal directly, where DXVK goes through Vulkan and MoltenVK. The "one thing" is a single
Direct3D layer openSU ships as a download (never bundled), DXMT where it covers the game and DXVK
where it does not; one combined build is optional.

Work runs on the Mac through the `mac-rc` session; Xcode is installed there.

To settle first: which Wine the Mac runner uses and how its D3D is provided now, DXMT's licence
and build (Xcode, its Wine requirement), and which games prove it ([Dust: An Elysian
Tail](../issues/mac-dust-elysian-tail-does-not-run.md) is the first candidate if it is a D3D
game, and the D3D11 game [mac-wine-embed](mac-wine-embed.md) asks for).
