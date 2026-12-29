"""A plugin with one game and one fault: faulty_plugin.py FAULT FOLDER.

FOLDER keeps what is installed.
Written without the C++ library.
"""

import fcntl
import json
import sys
import time
from pathlib import Path

# The SHA-256 of "the right one", which "known-file" asks for.
KNOWN = "c9529bcf55cc3216d070f9f79bf161b78128d3336dd215e7c7a3129917e6390a"

fault = sys.argv[1]
folder = Path(sys.argv[2])
mark = folder / "installed"
installed = fault != "forgets" and mark.exists()


def keep(now: bool) -> None:
    global installed
    installed = now
    if now and fault != "forgets":
        mark.touch()
    else:
        mark.unlink(missing_ok=True)


def say(number: int, **line: object) -> None:
    print(json.dumps({"id": number, **line}), flush=True)


def game() -> dict:
    shown = installed and fault != "installs-nothing"
    listed = {"id": "../a" if fault == "path-id" else "a", "title": "A", "installed": shown}
    if fault == "no-title":
        del listed["title"]
    return listed


def picky(number: int) -> None:
    """Turns down two files, telling FOLDER/answer what it was given."""
    wanted = {"extensions": ["chd"], "game": {"title": "A", "system": "psx"}}
    with (folder / "answer").open("w") as answers:
        for _ in range(3):
            say(number, question={"kind": "file", "text": "Which file?", **wanted})
            answers.write(json.loads(sys.stdin.readline())["answer"] + "\n")
    keep(True)
    say(number, result={"game": {**game(), "installed": True}})


def install(number: int) -> None:
    if fault == "picky":
        picky(number)
        return
    known = {"extensions": ["gba"], "sha256": [KNOWN]} if fault == "known-file" else {}
    say(number, question={"kind": "file", "text": "Which file?", **known})
    answer = json.loads(sys.stdin.readline())["answer"]
    if fault == "known-file":
        (folder / "answer").write_text(answer)
    if fault == "dies-installing":
        sys.exit(1)
    say(number, progress={"text": "Copying"})
    if not cancelled_once and fault not in ("ignores-cancel", "known-file"):
        sys.stdin.readline()
        say(number, error={"code": "cancelled", "message": "Cancelled."})
        return
    keep(True)
    say(number, result={"game": {**game(), "installed": True}})


cancelled_once = False
lock = (folder / "lock").open("w")
if fault == "one-at-a-time":
    fcntl.flock(lock, fcntl.LOCK_EX)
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
        if fault == "signed-out":
            names.append("account")
        say(number, result={"contract": contract, "id": "a", "version": "1", "capabilities": names})
    elif request == "list":
        if fault == "ends":
            sys.exit(0)
        if fault in ("signed-out", "signed-out-of-nothing"):
            say(number, error={"code": "signed_out", "message": "Sign in."})
            continue
        again = {"again_after": "soon"} if fault == "again-in-words" else {}
        say(number, result={"games": [game()] * (2 if fault == "same-ids" else 1), **again})
    elif request == "install":
        install(number)
        cancelled_once = True
    elif request == "launch":
        program = "game" if fault == "relative-program" else sys.executable
        say(number, result={"program": program, "args": [], "folder": "/"})
    elif request == "uninstall":
        keep(False)
        say(number, result={"game": game()})
    elif fault == "knows-everything":
        say(number, result={})
    else:
        say(number, error={"code": "unknown_request", "message": "Unknown."})
if fault == "lingers":
    time.sleep(60)
