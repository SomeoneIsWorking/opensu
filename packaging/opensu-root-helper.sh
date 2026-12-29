#!/bin/sh
# opensu-root-helper ring-lights RRGGBB | ring-lights rainbow LEVEL |
#     power PROFILE WATTS [MOST] | remote-logins off | remote-logins on |
#     wifi-scans off | wifi-scans on
#
# Installed root-owned as /usr/local/libexec/opensu-root-helper and run by the user through one
# sudoers rule (see install-root-helper.sh). Each command takes only strict arguments and writes
# only its own device's files.
# POSIX sh on purpose: it runs as root on a machine openSU does not control.
#
# ring-lights: the ROG Ally's (and Ally X's) stick rings in one solid colour, or the controller's own
# rainbow at LEVEL (1 to 3), with its own RGB command; 000000 turns them off. The kernel's LED class
# cannot do it: it caps each zone's packed 0xRRGGBB at 255, so only blue gets through.
# The controller's configuration interface is the hidraw node of ASUS's 0b05:1abe or 0b05:1b4c
# whose report descriptor has the vendor page 0xff31 and report 0x5a. Each command is one 64-byte
# report, 0x5a first, zero padded:
#   5a "ASUS Tech.Inc."        start talking to the light controller
#   5a ba c5 c4 LEVEL          the hardware brightness, 0 (off) to 3
#   5a b3 00 00 RR GG BB       every zone, static, this colour
#   5a b3 00 03 00 00 00 eb    every zone, the rainbow at medium speed
#   5a b5, then 5a b4          set, then apply
#
# power: the platform profile (one of platform_profile_choices) and the ASUS armoury power limits:
# the sustained limit (ppt_pl1_spl) WATTS, the slow and fast limits (ppt_pl2_sppt, ppt_pl3_fppt) in
# the firmware defaults' proportion to it and no higher than MOST where that is given, each kept within
# its own minimum and maximum.
# remote-logins: off stops the SSH server, keeps it from starting with the machine, and ends every
# login from elsewhere with all it runs, and all that an account nobody is signed in to at the
# machine runs. on gives back the units off took, named in /var/lib/opensu/remote-logins; a server
# that was off before stays off.
# wifi-scans: off keeps the Wi-Fi in use from looking for other access points, which takes its radio off
# the channel for seconds: NetworkManager has wpa_supplicant do that whenever the signal is weak. The
# connection stays up. on puts back the rules off replaced, kept in /run/opensu-wifi-scans; joining a
# network again brings NetworkManager's rule back too.
# OPENSU_SELECT_ROOT prefixes /sys, /dev, /run, /var/lib and the commands remote-logins and wifi-scans run, but only for a non-root caller (tests): sudo drops it.

set -eu
umask 022
PATH=/usr/sbin:/usr/bin:/sbin:/bin
LC_ALL=C
export PATH LC_ALL

fail() {
    echo "opensu-root-helper: $*" >&2
    exit 1
}

root=
if [ "$(id -u)" -eq 0 ]; then
    :
elif [ -n "${OPENSU_SELECT_ROOT:-}" ]; then
    root=$OPENSU_SELECT_ROOT
else
    fail "must run as root, through sudo"
fi

# report BYTE...: one zero-padded 64-byte report, written whole to the lights' node.
report() {
    bytes=
    count=0
    for byte in "$@"; do
        bytes="$bytes\\0$(printf '%o' "0x$byte")"
        count=$((count + 1))
    done
    while [ "$count" -lt 64 ]; do
        bytes="$bytes\\0"
        count=$((count + 1))
    done
    printf '%b' "$bytes" | dd of="$node" bs=64 count=1 iflag=fullblock oflag=append conv=notrunc \
        status=none
}

ring_lights() {
    colour=
    level=03
    if [ "$#" -eq 2 ] && [ "$1" = rainbow ]; then
        case $2 in
        [1-3]) level=0$2 ;;
        *) fail "the rainbow's level must be 1, 2 or 3" ;;
        esac
    elif [ "$#" -eq 1 ]; then
        case $1 in
        [0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f][0-9a-f]) colour=$1 ;;
        *) fail "the colour must be six lower-case hex digits" ;;
        esac
        [ "$colour" != 000000 ] || level=00
    else
        fail "$usage"
    fi
    node=
    for dir in "$root"/sys/class/hidraw/hidraw*; do
        [ -f "$dir/device/uevent" ] || continue
        case $(grep '^HID_ID=' "$dir/device/uevent") in
        HID_ID=0003:00000B05:00001ABE | HID_ID=0003:00000B05:00001B4C) ;;
        *) continue ;;
        esac
        descriptor=" $(od -An -tx1 -v "$dir/device/report_descriptor" | tr -s ' \n' '  ') "
        case $descriptor in
        *" 06 31 ff "*" 85 5a "*) node=$root/dev/${dir##*/} && break ;;
        esac
    done
    [ -n "$node" ] || fail "no ROG Ally controller is here"

    report 5a 41 53 55 53 20 54 65 63 68 2e 49 6e 63 2e
    report 5a ba c5 c4 "$level"
    if [ -n "$colour" ]; then
        red=${colour%????}
        green=${colour#??}
        green=${green%??}
        blue=${colour#????}
        report 5a b3 00 00 "$red" "$green" "$blue"
    else
        report 5a b3 00 03 00 00 00 eb
    fi
    report 5a b5
    report 5a b4
}

# attribute NAME FIELD: one of an armoury attribute's numbers.
attribute() {
    value=$(cat "$armoury/$1/$2" 2>/dev/null) || value=
    case $value in
    '' | *[!0-9]*) fail "$1 has no $2" ;;
    esac
    echo "$value"
}

# within NAME WATTS: WATTS kept within NAME's minimum and maximum.
within() {
    low=$(attribute "$1" min_value)
    high=$(attribute "$1" max_value)
    [ "$2" -ge "$low" ] || { echo "$low"; return; }
    [ "$2" -le "$high" ] || { echo "$high"; return; }
    echo "$2"
}

# scaled NAME WATTS MOST: WATTS in the proportion NAME's default bears to the sustained limit's, no
# more than MOST.
scaled() {
    share=$(((2 * $2 * $(attribute "$1" default_value) + base) / (2 * base)))
    [ "$share" -le "$3" ] || share=$3
    within "$1" "$share"
}

# watts NUMBER: refuses all but a whole number from 1 to 999.
watts() {
    case $1 in
    [1-9] | [1-9][0-9] | [1-9][0-9][0-9]) ;;
    *) fail "the watts must be a whole number from 1 to 999" ;;
    esac
}

power() {
    [ "$#" -eq 2 ] || [ "$#" -eq 3 ] || fail "$usage"
    case $1 in
    quiet | balanced | performance) ;;
    *) fail "the profile must be quiet, balanced or performance" ;;
    esac
    most=${3:-999}
    watts "$2"
    watts "$most"
    armoury=$root/sys/class/firmware-attributes/asus-armoury/attributes
    profiles=$root/sys/firmware/acpi
    [ -d "$armoury/ppt_pl1_spl" ] || fail "no ASUS armoury power limits are here"
    case " $(cat "$profiles/platform_profile_choices") " in
    *" $1 "*) ;;
    *) fail "the platform has no $1 profile" ;;
    esac
    base=$(attribute ppt_pl1_spl default_value)
    [ "$base" -gt 0 ] || fail "ppt_pl1_spl's default is 0"
    spl=$(within ppt_pl1_spl "$2")
    sppt=$(scaled ppt_pl2_sppt "$spl" "$most")
    fppt=$(scaled ppt_pl3_fppt "$spl" "$most")
    [ "$sppt" -ge "$spl" ] || sppt=$spl
    [ "$fppt" -ge "$sppt" ] || fppt=$sppt
    # The profile first: the firmware may reset the limits when it changes.
    printf '%s\n' "$1" >"$profiles/platform_profile"
    # Lower limits from the sustained one up, raised ones from the fast one down, so each write keeps
    # sustained <= slow <= fast.
    if [ "$spl" -le "$(attribute ppt_pl1_spl current_value)" ]; then
        order="ppt_pl1_spl:$spl ppt_pl2_sppt:$sppt ppt_pl3_fppt:$fppt"
    else
        order="ppt_pl3_fppt:$fppt ppt_pl2_sppt:$sppt ppt_pl1_spl:$spl"
    fi
    for limit in $order; do
        printf '%s\n' "${limit#*:}" >"$armoury/${limit%%:*}/current_value"
    done
}

ssh_units="sshd.service sshd.socket ssh.service ssh.socket"

# session ID PROPERTY: one property of a login session.
session() {
    "$loginctl" show-session "$1" --property="$2" --value 2>/dev/null || true
}

remote_logins() {
    [ "$#" -eq 1 ] || fail "$usage"
    systemctl=${root:+$root/bin/}systemctl
    loginctl=${root:+$root/bin/}loginctl
    taken=$root/var/lib/opensu/remote-logins
    case $1 in
    off)
        mkdir -p "${taken%/*}"
        for unit in $ssh_units; do
            "$systemctl" is-enabled --quiet "$unit" 2>/dev/null ||
                "$systemctl" is-active --quiet "$unit" 2>/dev/null || continue
            grep -qx "$unit" "$taken" 2>/dev/null || echo "$unit" >>"$taken"
            "$systemctl" disable --quiet --now "$unit"
        done
        # Nobody openSU itself runs for, nor anyone signed in at the machine.
        here=" ${SUDO_UID:-none} "
        for id in $("$loginctl" list-sessions --no-legend | awk '{print $1}'); do
            if [ "$(session "$id" Remote)" = yes ]; then
                # It may have ended by itself meanwhile.
                "$loginctl" terminate-session "$id" || :
            elif [ -n "$(session "$id" Seat)" ]; then
                here="$here$(session "$id" User) "
            fi
        done
        for id in $("$loginctl" list-users --no-legend | awk '$1 >= 1000 && $1 < 60000 {print $1}'); do
            case $here in
            *" $id "*) ;;
            *) "$loginctl" terminate-user "$id" || : ;;
            esac
        done
        ;;
    on)
        [ -f "$taken" ] || return 0
        while read -r unit; do
            case " $ssh_units " in
            *" $unit "*) "$systemctl" enable --quiet --now "$unit" ;;
            esac
        done <"$taken"
        rm -f "$taken"
        ;;
    *) fail "$usage" ;;
    esac
}

supplicant=fi.w1.wpa_supplicant1
supplicant_path=/fi/w1/wpa_supplicant1
# A threshold no signal is under, and a day between looks.
still_rule=simple:86400:-120:86400

# scan_rule NETWORK RULE: gives a network of wpa_supplicant's the rule it looks for others by.
scan_rule() {
    "$busctl" --system set-property "$supplicant" "$1" "$supplicant.Network" Properties \
        'a{sv}' 1 bgscan s "$2"
}

wifi_scans() {
    [ "$#" -eq 1 ] || fail "$usage"
    busctl=${root:+$root/bin/}busctl
    systemctl=${root:+$root/bin/}systemctl
    kept=$root/run/opensu-wifi-scans
    case $1 in
    off)
        # Asked for on the bus it would be started.
        "$systemctl" is-active --quiet wpa_supplicant.service || return 0
        for interface in $("$busctl" --system get-property "$supplicant" "$supplicant_path" \
            "$supplicant" Interfaces | grep -o "$supplicant_path/Interfaces/[0-9]*"); do
            network=$("$busctl" --system get-property "$supplicant" "$interface" \
                "$supplicant.Interface" CurrentNetwork |
                sed -n "s|^o \"\($interface/Networks/[0-9]*\)\"\$|\1|p")
            [ -n "$network" ] || continue
            rule=$("$busctl" --system get-property "$supplicant" "$network" \
                "$supplicant.Network" Properties |
                sed -n 's/.* "bgscan" s "\\"\([a-z0-9:-]*\)\\"".*/\1/p')
            case $rule in
            '' | "$still_rule") continue ;;
            esac
            echo "$network $rule" >>"$kept"
            scan_rule "$network" "$still_rule"
        done
        ;;
    on)
        [ -f "$kept" ] || return 0
        while read -r network rule; do
            # A network left meanwhile is gone.
            scan_rule "$network" "$rule" 2>/dev/null || :
        done <"$kept"
        rm -f "$kept"
        ;;
    *) fail "$usage" ;;
    esac
}

usage="usage: opensu-root-helper ring-lights RRGGBB | ring-lights rainbow LEVEL | power PROFILE WATTS [MOST] | remote-logins on|off | wifi-scans on|off"
[ "$#" -ge 1 ] || fail "$usage"
command=$1
shift
case $command in
ring-lights) ring_lights "$@" ;;
power) power "$@" ;;
remote-logins) remote_logins "$@" ;;
wifi-scans) wifi_scans "$@" ;;
*) fail "$usage" ;;
esac
