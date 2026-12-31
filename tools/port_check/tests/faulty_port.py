"""A port with one fault, named by its first argument; its options are kept in the second, a file.

It speaks the lines itself, as a port in another language than C++ would.
"""

import json
import os
import socket
import sys
import time
from pathlib import Path


def rows(fault: str, now: dict) -> list[dict]:
    number = {"kind": "number", "minimum": 0, "maximum": 9, "step": 1}
    listed = [
        {"id": "speed", "section": "Game", "name": "Speed", "value": now["speed"], **number},
        {
            "id": "music",
            "section": "Sound",
            "name": "Music",
            "kind": "switch",
            "value": now["music"],
        },
    ]
    if fault == "same-ids":
        listed[1]["id"] = "speed"
    if fault == "out-of-range":
        listed[0]["value"] = 10
    if fault == "split-section":
        listed.append({**listed[0], "id": "lives"})
    if fault == "no-name":
        del listed[0]["name"]
    return listed


def answer(fault: str, kept: Path, asked: dict) -> dict:
    request, params = asked["request"], asked.get("params", {})
    now = json.loads(kept.read_text()) if kept.exists() else {"speed": 5, "music": True}
    changes = params.get("options", []) if request == "hello" else []
    changes += [params] if request == "set" else []
    for change in changes:
        name, value = change["id"], change["value"]
        fits = isinstance(value, bool) if name == "music" else value in range(10)
        if name not in now or not (fits or fault == "takes-anything"):
            return {"error": {"code": "bad_params", "message": "No."}}
        if fault != "sets-nothing":
            now[name] = value
        if fault != "forgets" or request == "set":
            kept.write_text(json.dumps(now))
    if request == "hello":
        contract = 2 if fault == "wrong-contract" else 1
        hello = {"contract": contract, "name": "Faulty", "version": "1"}
        if fault == "starts-over" and "start" in params:
            hello["refused"] = "Nothing is suspended."
        return {"result": hello}
    if request in ("options", "set"):
        return {"result": {"options": rows(fault, now)}}
    if request in ("saves", "save", "load", "undo_load", "suspend"):
        saves = {"save": True, "load": fault != "cannot-load", "undo_load": True, "saved": 1}
        return {"result": {**saves, "suspend": True}}
    if request in ("online", "host", "leave"):
        hosting = request == "host" or (request == "leave" and fault == "never-leaves")
        state = {"state": "waiting", "code": "CODE"} if hosting else {"state": "idle"}
        if fault == "no-code":
            state = {"state": "ended", "failure": "The network is down."}
        return {"result": state}
    if request == "share":
        name = "gone.json" if fault == "shares-nothing" else kept.name
        name = f"../{kept.parent.name}/{kept.name}" if fault == "shares-outside" else name
        folder = kept.parent / "sub" if fault == "shares-outside" else kept.parent
        return {"result": {"content": {"folder": str(folder), "files": [name]}}}
    if request == "join":
        ended = {"state": "ended", "failure": "No such game."}
        return {"result": {"state": "ended"} if fault == "no-reason" else ended}
    if fault == "knows-everything":
        return {"result": {}}
    return {"error": {"code": "unknown_request", "message": "No."}}


def main() -> None:
    fault, kept = sys.argv[1], Path(sys.argv[2])
    if fault == "ends":
        sys.exit(3)
    line = socket.socket(socket.AF_UNIX, socket.SOCK_STREAM)
    starting = fault in ("still-starting", "never-ready")
    if fault != "stays-away":
        line.connect(os.environ["OPENSU_PORT_SOCKET"])
        for text in line.makefile("r", encoding="utf-8"):
            asked = json.loads(text)
            if fault == "chatter":
                line.sendall(b"hello there\n")
            if fault == "silent" and asked["request"] == "options":
                continue
            line.sendall(b'{"changed": "saves"}\n')
            said = {"id": asked["id"], **answer(fault, kept, asked)}
            early = starting and asked["request"] == "saves"
            if early:
                said["result"] |= {"suspend": False, "reason": "The game is still starting."}
            line.sendall(json.dumps(said).encode() + b"\n")
            if early and fault == "still-starting":
                starting = False
                line.sendall(b'{"changed": "saves"}\n')
            if "start" in asked.get("params", {}) and fault != "never-tells":
                line.sendall(b'{"changed": "resume"}\n')
            if asked["request"] == "suspend":
                refused = b', "refused": "The disk is full."' if fault == "disk-full" else b""
                line.sendall(b'{"changed": "suspend"' + refused + b"}\n")
                if fault != "stays-open":
                    return
    if fault != "leaves":
        time.sleep(30)


if __name__ == "__main__":
    main()
