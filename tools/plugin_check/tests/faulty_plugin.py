"""A plugin with one game and the one fault its argument names. Written without the C++ library."""

import json
import sys
import time

fault = sys.argv[1]
installed = False


def say(number: int, **line: object) -> None:
    print(json.dumps({"id": number, **line}), flush=True)


def game() -> dict:
    shown = installed and fault != "installs-nothing"
    listed = {"id": "a", "title": "A", "installed": shown}
    if fault == "no-title":
        del listed["title"]
    return listed


def install(number: int) -> None:
    global installed
    say(number, question={"kind": "file", "text": "Which file?"})
    json.loads(sys.stdin.readline())
    say(number, progress={"text": "Copying"})
    if not cancelled_once and fault != "ignores-cancel":
        sys.stdin.readline()
        say(number, error={"code": "cancelled", "message": "Cancelled."})
        return
    installed = True
    say(number, result={"game": {**game(), "installed": True}})


cancelled_once = False
if fault == "chatter":
    print("Welcome!", flush=True)
while line := sys.stdin.readline():
    asked = json.loads(line)
    if "request" not in asked:
        continue
    number, request = asked["id"], asked["request"]
    if request == "hello":
        if fault == "silent":
            time.sleep(60)
        contract = 2 if fault == "wrong-contract" else 1
        names = ["library", "install", "launch"]
        say(number, result={"contract": contract, "id": "a", "version": "1", "capabilities": names})
    elif request == "list":
        if fault == "ends":
            sys.exit(0)
        say(number, result={"games": [game()] * (2 if fault == "same-ids" else 1)})
    elif request == "install":
        install(number)
        cancelled_once = True
    elif request == "launch":
        program = "game" if fault == "relative-program" else sys.executable
        say(number, result={"program": program, "args": [], "folder": "/"})
    elif request == "uninstall":
        installed = False
        say(number, result={"game": game()})
    elif fault == "knows-everything":
        say(number, result={})
    else:
        say(number, error={"code": "unknown_request", "message": "Unknown."})
if fault == "lingers":
    time.sleep(60)
