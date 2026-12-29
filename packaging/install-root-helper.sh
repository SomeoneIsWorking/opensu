#!/bin/sh
# install-root-helper.sh — the one root step that lets openSU do what needs root on a handheld:
# the stick lights' colour where the kernel cannot set it, the power profile and limits, stopping
# remote logins while agents are not allowed, and Wi-Fi that stays on its channel during remote play. openSU builds this script in, puts it with
# root-install.sh and the helper in a directory of its own (<runtime dir>/root-helper-install) and
# runs it there through polkit:
#
#   pkexec /bin/sh <runtime dir>/root-helper-install/install-root-helper.sh
#
# It installs opensu-root-helper to /usr/local/libexec/opensu-root-helper, root-owned, and
# writes /etc/sudoers.d/zz-opensu-root-helper, which lets the user pkexec ran it for run that
# helper and nothing else. The helper takes only strict arguments.

here=$(cd "$(dirname "$0")" && pwd)
. "$here/root-install.sh"

helper=/usr/local/libexec/opensu-root-helper
rule=/etc/sudoers.d/zz-opensu-root-helper

place 0755 "$here/opensu-root-helper" "$helper"
sudoers_rule "$rule" "$user may set the stick lights and the power limits, stop remote logins, and hold Wi-Fi scans." \
    "$user ALL=(root) NOPASSWD: $helper"
relabel "$helper" "$rule"
# The lights' own helper this one replaces, and what was placed while the project was named Painted
# Wall.
rm -f "$root/usr/local/libexec/opensu-ring-lights" "$root/etc/sudoers.d/zz-opensu-ring-lights" \
    "$root/usr/local/libexec/paintedwall-root-helper" "$root/etc/sudoers.d/zz-paintedwall-root-helper" \
    "$root/usr/local/libexec/paintedwall-ring-lights" "$root/etc/sudoers.d/zz-paintedwall-ring-lights"

echo "opensu-install: done"
