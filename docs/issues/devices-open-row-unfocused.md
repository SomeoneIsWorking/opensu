---
id: 104
title: `/devices/open Tab/Row` leaves the focus on the tabs
status: resolved
created: 2026-11-27
updated: 2026-12-23
---

# `/devices/open Tab/Row` leaves the focus on the tabs

Seen 2026-11-27 on the Ally (b949272a): with Devices closed, or open on another tab,
`POST /devices/open` with `Controllers/check:/dev/input/event17` answered
`{"devices":"controllers","row":"check:/dev/input/event17"}` but `/state` showed
`screenFocus: tabs/bluetooth`, so the next `a` started the calibration card instead of the check.
Opening `Controllers` first and then the row a second later focuses the row. Suspect
`DevicesController::openAt`: `navigator_.focus(row)` runs before the chosen tab's rows are built.

## Fixed (2026-12-23)

Cause: `DevicesController::openAt` asked the navigator for the row whatever it was, and a row that
only informs (`audio.volume`, `display.scale`) takes no focus, so the focus stayed on the tab open
before. It now stays on the tab the row is in.

Shown: `tests/app/devices_controller_test.cpp` `opensAtARowOfAnotherTab`; the hidden run that had
the focus on `tabs/bluetooth` with Audio showing has it on `tabs/audio`.
