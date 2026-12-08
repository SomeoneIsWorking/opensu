---
id: 132
title: Add › Steam › fumarole asks to sign in when fumarole is signed in
status: resolved
created: 2026-12-01
updated: 2026-12-01
---

# Add › Steam › fumarole asks to sign in when fumarole is signed in

Found 2026-12-01 on the Mac by mac-rc: the wizard always goes to the sign-in step after picking
fumarole (`integration_wizard.cpp`: `kindFumaroleId` → `show(Step::Login)`), even when
`fumarole` already holds an account. It should skip the step then.

Fixed 2026-12-01: picking fumarole asks `fumarole auth --status` (`Installs::account`) and adds Steam at once when it names an account.
