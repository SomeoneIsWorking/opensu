---
id: 279
title: Minimise openSU
status: done
created: 2026-12-10
---

# Minimise openSU

Asked 2026-12-10 (Fedora): an option to minimise openSU.

## Scope

A row in the guide's Power page, beside Quit, that minimises openSU's window to the desktop without
closing it or a running game. Not offered where there is no desktop to go to (openSU as the login
session).

## As built (2026-12-10)

Power › Minimise openSU (`power.minimise`, icon `assets/icons/menu/minimise.svg`) closes the menu
and minimises the window (`ShellWindow::lower`) without asking. It is above Quit and absent as the
login session. A hidden run's Power page shows it.
