#!/bin/sh
# install-session.sh — the one root step that makes Painted Wall a login session you can switch to.
# Painted Wall builds this script in, puts it with root-install.sh and the two files it installs in a
# directory of its own (<runtime dir>/session-install) and runs it there through polkit:
#
#   pkexec /bin/sh <runtime dir>/session-install/install-session.sh
#
# From that directory it installs
#   paintedwall.desktop          to /usr/local/share/wayland-sessions/paintedwall.desktop, the entry SDDM lists
#   paintedwall-session-select   to /usr/local/libexec/paintedwall-session-select, the root-owned selector
# and writes /etc/sudoers.d/zz-paintedwall-session-select, which lets the user pkexec ran it for run the
# selector. The rule names the selector with each of its two fixed arguments and nothing else, so
# it grants "start Painted Wall / go back" and no other root command.

here=$(cd "$(dirname "$0")" && pwd)
. "$here/root-install.sh"

selector=/usr/local/libexec/paintedwall-session-select
entry=/usr/local/share/wayland-sessions/paintedwall.desktop
rule=/etc/sudoers.d/zz-paintedwall-session-select

place 0755 "$here/paintedwall-session-select" "$selector"
place 0644 "$here/paintedwall.desktop" "$entry"
sudoers_rule "$rule" "$user may switch the login session between Painted Wall and the desktop." \
    "$user ALL=(root) NOPASSWD: $selector paintedwall, $selector restore"
relabel "$selector" "$entry" "$rule"
# What the installer placed while the project was named openSU.
rm -f "$root/usr/local/libexec/opensu-session-select" "$root/usr/local/share/wayland-sessions/opensu.desktop" \
    "$root/etc/sudoers.d/zz-opensu-session-select"

echo "paintedwall-install: done"
