# Add › Steam › fumarole asks to sign in when fumarole is signed in

Status: fixed.

Found 2026-12-01 on the Mac by mac-rc: the wizard always goes to the sign-in step after picking
fumarole (`integration_wizard.cpp`: `kindFumaroleId` → `show(Step::Login)`), even when
`fumarole` already holds an account. It should skip the step then.

Fixed 2026-12-01: picking fumarole asks `fumarole auth --status` (`Installs::account`) and adds Steam at once when it names an account.
