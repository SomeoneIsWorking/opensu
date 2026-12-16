#!/bin/sh
# install-session.sh — the one root step that makes openSU a login session you can switch to.
# openSU builds this script in, puts it with root-install.sh and the two files it installs in a
# directory of its own (<runtime dir>/session-install) and runs it there through polkit:
#
#   pkexec /bin/sh <runtime dir>/session-install/install-session.sh
#
# From that directory it installs
#   opensu.desktop          to /usr/local/share/wayland-sessions/opensu.desktop, the entry SDDM lists
#   opensu-session-select   to /usr/local/libexec/opensu-session-select, the root-owned selector
#   opensu-switch-to-session.desktop   to /usr/local/share/applications, the desktop's way back
# and writes /etc/sudoers.d/zz-opensu-session-select, which lets the user pkexec ran it for run the
# selector. The rule names the selector with each of its two fixed arguments and nothing else, so
# it grants "start openSU / go back" and no other root command.

here=$(cd "$(dirname "$0")" && pwd)
. "$here/root-install.sh"

selector=/usr/local/libexec/opensu-session-select
entry=/usr/local/share/wayland-sessions/opensu.desktop
switch=/usr/local/share/applications/opensu-switch-to-session.desktop
rule=/etc/sudoers.d/zz-opensu-session-select

place 0755 "$here/opensu-session-select" "$selector"
place 0644 "$here/opensu.desktop" "$entry"
place 0644 "$here/opensu-switch-to-session.desktop" "$switch"
sudoers_rule "$rule" "$user may switch the login session between openSU and the desktop." \
    "$user ALL=(root) NOPASSWD: $selector opensu, $selector restore"
# plasmalogin reads only the drop-ins there when it starts, so the selector's is there from now on,
# empty until a switch fills it.
dropin=/etc/plasmalogin.conf.d/zz-opensu-session.conf
case $(readlink "$root/etc/systemd/system/display-manager.service" 2>/dev/null) in
*/plasmalogin.service)
    if [ ! -f "$root$dropin" ]; then
        mkdir -p "$root/etc/plasmalogin.conf.d"
        printf '%s\n' '# Written by opensu-session-select; "opensu" fills it.' >"$root$dropin"
        chmod 0644 "$root$dropin"
    fi
    ;;
esac
relabel "$selector" "$entry" "$switch" "$rule"
# What the installer placed while the project was named Painted Wall.
rm -f "$root/usr/local/libexec/paintedwall-session-select" \
    "$root/usr/local/share/wayland-sessions/paintedwall.desktop" \
    "$root/etc/sudoers.d/zz-paintedwall-session-select"

echo "opensu-install: done"
