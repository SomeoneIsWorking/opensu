---
id: 415
title: A launcher's own variables reached the games openSU starts
status: resolved
symptom: openSU started from RecompLauncher or Quiver would hand RECOMPLAUNCHER on to a port
state_items: []
tags: [launch]
created: 2026-12-22
updated: 2026-12-22
---

# A launcher's own variables reached the games openSU starts

Found by reading, 2026-12-22, seen by nobody yet.

RecompLauncher and Quiver start a program with `RECOMPLAUNCHER=1` and a `RECOMPLAUNCHER_DATA` folder of
its own. openSU passed its whole environment on (`launch/child_environment.cpp`, and Windows'
`process_launcher_job_object.cpp`), so a port it started would keep its updater off and save in the
folder meant for openSU. Fix: `launch::forOpenSuAlone` names what stays with openSU's process, and both
leave it out. openSU itself is not listed on Quiver (decided 2026-12-22).
