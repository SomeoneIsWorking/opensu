#!/usr/bin/env bash
# Restarts this machine's openSU (its app-opensu@ user unit) only when nobody is using it: no game
# running or launching and no remote play session. A restart closes the game openSU runs, so
# while one runs this leaves it alone and says so; restart later.
# Run it on the machine itself, or over ssh: ssh <host> 'bash -s' < tools/deploy/restart_if_idle.sh
set -euo pipefail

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
if s.get("launching"): why.append("a game is launching")
if s.get("remotePlay"): why.append("remote play is on with " + str(s.get("remotePeer", "")))
if s.get("remoteGuests", 0): why.append(str(s["remoteGuests"]) + " remote guest(s) playing here")
print("; ".join(why))
' "$state")
if [[ -n "$busy" ]]; then
    echo "not restarting openSU on $(hostname): $busy" >&2
    exit 2
fi
unit=$(systemctl --user list-units --no-legend 'app-opensu@*' | awk '{print $1}' | head -1)
if [[ -z "$unit" ]]; then
    echo "no app-opensu@ unit runs on $(hostname)" >&2
    exit 1
fi
systemctl --user daemon-reload
systemctl --user restart "$unit"
echo "restarted $unit on $(hostname)"
