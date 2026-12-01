# Godot games and the PSX ports have no controller when started from openSU

Status: open.

Reported by the player (2026-12-01, Ally):

> My Godot games and PSX revamped games on Ally, when launched from openSU, controller doesn't
> work, you should also get in contact with the PSX agent because it also uses guide keys to show
> RmlUi, I don't know how it can be solved, maybe we can add a guide passthrough chord like
> Guide + Y? Anyway

The PSX ports open their own RmlUi menu on the Guide button, which openSU takes for its Guide
menu. The player suggests a chord, such as Guide + Y, that passes Guide on to the game.
