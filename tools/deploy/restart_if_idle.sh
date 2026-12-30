#!/usr/bin/env bash
# Restarts this machine's openSU (its app-opensu@ user unit, or its login session) only when nobody is using it: no game
# running or launching and no remote play session. A restart closes the game openSU runs, so
# while one runs this leaves it alone and says so; restart later.
# Run it on the machine itself, or over ssh: ssh <host> 'bash -s' < tools/deploy/restart_if_idle.sh
set -euo pipefail

# 403: the player's "Agent access" switch is off.
if [[ "$(curl -s -o /dev/null -w '%{http_code}' --max-time 3 http://127.0.0.1:7311/state || true)" == 403 ]]; then
    echo "not restarting openSU on $(hostname): the player does not allow agents there now" >&2
    exit 3
fi
state=$(curl -sf --max-time 3 http://127.0.0.1:7311/state || true)
if [[ -z "$state" ]]; then
    echo "openSU's control channel did not answer: not restarting, since it cannot be seen idle" >&2
    exit 1
fi
busy=$(python3 -c '
import json, sys
s = json.loads(sys.argv[1])
why = []
if s.get("inGame"): why.append("a game is running (" + str(s.get("gameId", "")) + ")")
if s.get("suspended"): why.append("a game is suspended (" + str(s["suspended"]) + ")")
if s.get("launching"): why.append("a game is launching")
if s.get("remotePlay"): why.append("remote play is on with " + str(s.get("remotePeer", "")))
if s.get("remoteGuests", 0): why.append(str(s["remoteGuests"]) + " remote guest(s) playing here")
print("; ".join(why))
' "$state")
if [[ -n "$busy" ]]; then
    echo "not restarting openSU on $(hostname): $busy" >&2
    exit 2
fi
unit=$(systemctl --user list-units --no-legend --plain --state=active 'app-opensu@*' | awk '{print $1}' | head -1)
if [[ -z "$unit" ]]; then
    # openSU as the login session (opensu-os): quitting ends the session, and the display
    # manager's autologin relogin starts it again with the installed build.
    if pgrep -u "$(id -u)" -f 'bin/opensu --session' >/dev/null; then
        curl -sf --max-time 3 -X POST \
            -H "X-OpenSU-Token: $(cat "${XDG_RUNTIME_DIR:-/run/user/$(id -u)}/opensu/control-7311.token" 2>/dev/null)" \
            http://127.0.0.1:7311/quit >/dev/null
        echo "quit openSU's session on $(hostname); its relogin starts it again"
        exit 0
    fi
    echo "no app-opensu@ unit or openSU session runs on $(hostname)" >&2
    exit 1
fi
systemctl --user daemon-reload
systemctl --user restart "$unit"
echo "restarted $unit on $(hostname)"
