# Hall-effect correction pulls LS right when it is all the way left and LT is pulled

Status: fix landed (2f87b56d), installed on the Ally; not yet seen at full left on its Check screen.

Reported by the player (2026-11-27, ROG Ally): hall effect correction works but over-applies
when LS is fully left and LT is pulled, pulling LS slightly right, as
the live inputs show.

Observed: LS held fully left with LT pulled reads a little right of full left after the
correction. Expected: full left stays full left whatever LT does.

## Cause

The Ally's pad reported `ABS_X -32768` (its end) with `ABS_Z 255` while held so.
`gamepad/hall_correction.cpp:corrected` took the trigger's pull out as a plain shift
(`- triggerPullX * trigger`, +0.28 at a full pull by default), but a reading the pull moves toward
an end stops there, so a stick at the left end came out at about -0.72.

## Fix

`withoutPull` shifts only the side the pull moves away from; the side it moves toward, which the
end cuts short, is stretched from the shifted centre back to the end. The rest offset is taken out
after it, as before. `pad_translator_test` checks a full left with the trigger pulled.

The player (2026-11-27, ROG Ally): the effect can scale with the distance from fully
pulled to the left. `withoutPull` does that on the left of the shifted centre: the amount
taken out is `-pull * (1 + x) / (1 + pull)`, nothing at the left end and the whole pull at the
shifted centre. Right of it the whole pull is taken out. Unmeasured: whether the magnet pulls by the
same amount across the right half; readings with the trigger held at rest, half and full right
would show it.
