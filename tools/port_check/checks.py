"""What a port with the SDK has to get right."""

import os
from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from tools.port_check.started_port import BrokenPort, StartedPort

Report = Callable[[str], None]
Start = Callable[[list[dict]], StartedPort]
NO_SUCH_OPTION = "no-such-option"
NO_SUCH_CODE = "no-such-code"
NO_SUCH_MOD = "no-such-mod"


@dataclass(frozen=True)
class Trying:
    """What of the port may be changed."""

    options: bool = False
    saves: bool = False
    online: bool = False
    mods: bool = False
    suspend: bool = False


def _need(holds: bool, fault: str) -> None:
    if not holds:
        raise BrokenPort(fault)


def _refused(line: dict, code: str, what: str) -> None:
    _need("error" in line and line["error"]["code"] == code, f"{what} is not answered with {code}")


def _rows(result: dict) -> dict[str, dict]:
    options = result["options"]
    rows = {option["id"]: option for option in options}
    _need(len(rows) == len(options), "two of its options have the same id")
    sections = [option["section"] for option in options]
    kept = [
        section for at, section in enumerate(sections) if at == 0 or sections[at - 1] != section
    ]
    _need(len(kept) == len(set(kept)), "the rows of a section do not follow each other")
    for option in options:
        value = option["value"]
        if option["kind"] == "choice":
            ids = [choice["id"] for choice in option["choices"]]
            _need(value in ids, f"{option['id']} is {value!r}, which is none of its choices")
            _need(len(ids) == len(set(ids)), f"two choices of {option['id']} have the same id")
        elif option["kind"] == "number":
            _need(
                option["minimum"] <= value <= option["maximum"],
                f"{option['id']} is {value}, outside its range",
            )
    return rows


def _wrong(option: dict) -> object:
    """A value the row does not allow."""
    return option["maximum"] + option["step"] if option["kind"] == "number" else {}


def _other(option: dict) -> object:
    """Another value the row allows; the same one when it has no other."""
    value = option["value"]
    if option["kind"] == "switch":
        return not value
    if option["kind"] == "choice":
        return next((item["id"] for item in option["choices"] if item["id"] != value), value)
    up = value + option["step"]
    return up if up <= option["maximum"] else max(option["minimum"], value - option["step"])


def _check_set(port: StartedPort, rows: dict[str, dict]) -> int:
    """How many were set to another value and back."""
    count = 0
    for name, option in rows.items():
        other = _other(option)
        if other == option["value"]:
            continue
        for value in (other, option["value"]):
            now = _rows(port.result("set", {"id": name, "value": value}))
            _need(name in now, f"{name} is gone after it was set")
            _need(now[name]["value"] == value, f"{name} was set and shows another value")
        count += 1
    return count


def _check_kept(start: Start, rows: dict[str, dict]) -> None:
    """A change sent with hello holds, and is still there at the next start."""
    option = next((row for row in rows.values() if _other(row) != row["value"]), None)
    if option is None:
        return
    name, other = option["id"], _other(option)
    changed = start([{"id": name, "value": other}])
    _need(
        _rows(changed.result("options"))[name]["value"] == other,
        f"{name} was changed with hello and shows another value",
    )
    changed.close()
    again = start([])
    _need(
        _rows(again.result("options"))[name]["value"] == other,
        f"{name} was set and is not kept for the next start",
    )
    again.result("set", {"id": name, "value": option["value"]})
    again.close()


def _check_saves(port: StartedPort, report: Report) -> None:
    before = port.result("saves")
    _need(before["save"], f"it cannot save now: {before.get('reason', 'no reason given')}")
    saved = port.result("save")
    _need("saved" in saved, "after a quick save it does not say when it was made")
    _need(saved["load"], "it cannot load the quick save it just made")
    loaded = port.result("load")
    report("a quick save is made and loaded")
    if loaded["undo_load"]:
        port.result("undo_load")
        report("the load is undone")


def _await_suspendable(port: StartedPort) -> None:
    """Until it can suspend itself, which a game that still starts tells with `changed: saves`."""
    reason = ""

    def can(saves: dict) -> bool:
        nonlocal reason
        reason = saves.get("reason", "no reason")
        return bool(saves.get("suspend"))

    try:
        port.until("saves", port.result("saves"), can)
    except BrokenPort as error:
        if not reason:
            raise
        raise BrokenPort(f"it cannot suspend itself: {reason} ({error})") from error


def _check_suspend(start: Start, report: Report) -> None:
    port = start([])
    _await_suspendable(port)
    port.result("suspend")
    refused = port.told("suspend")
    _need(not refused, f"it does not suspend itself: {refused}")
    port.ends()
    resumed = start([], True)
    refused = resumed.hello.get("refused") or resumed.told("resume")
    _need(not refused, f"it does not go on: {refused}")
    resumed.close()
    report("it suspends itself, closes and goes on at its next start")


def _online(port: StartedPort) -> dict | None:
    """Where its online game stands; nothing for a port without one."""
    line = port.ask("online")
    if "error" in line:
        _refused(line, "unknown_request", "online, which it does not have,")
        return None
    return line["result"]


def _check_share(port: StartedPort) -> str:
    """The files it gives a friend are there."""
    line = port.ask("share")
    if "error" in line:
        _refused(line, "unknown_request", "share, which it does not have,")
        return "it has none"
    shared = line["result"]
    for part in shared.values():
        folder = Path(part["folder"]).resolve()
        for name in part["files"]:
            file = (folder / name).resolve()
            _need(file.is_relative_to(folder), f"it shares {name}, which is outside its folder")
            _need(file.is_file(), f"it shares {name}, which is no file")
    if port_itself := shared.get("port"):
        program = port_itself["program"]
        _need(program in port_itself["files"], f"its program {program} is not among its files")
        _need(os.access(Path(port_itself["folder"]) / program, os.X_OK), f"{program} does not run")
    told = [f"{len(part['files'])} files of its {what}" for what, part in shared.items()]
    return ", ".join(told) or "nothing now"


def _check_online(port: StartedPort, report: Report) -> None:
    """Hosts until there is a code to give, leaves, and gives a code that is none."""
    now = port.result("host")
    now = port.until("online", now, lambda state: "code" in state or state["state"] == "ended")
    _need("code" in now, f"it hosts and has no code: {now.get('failure', 'no reason given')}")
    _need(now["state"] == "waiting", f"it has a code for a friend and is {now['state']}")
    report("it hosts and gives a code")
    report(f"share: {_check_share(port)}")
    left = port.result("leave")
    _need(left["state"] in ("idle", "ended"), f"it was left and is {left['state']}")
    _need("code" not in left, "it was left and still gives a code")
    report("it leaves")
    line = port.ask("join", {"code": NO_SUCH_CODE})
    if "result" in line:
        ended = port.until("online", line["result"], lambda state: state["state"] == "ended")
        _need("failure" in ended, "a code that is none ends the game without a reason")
    report("a code that is none is refused")


def _mods(port: StartedPort) -> list[dict] | None:
    """Its mods in their order; nothing for a port that does not tell of them."""
    line = port.ask("mods")
    if "error" in line:
        _refused(line, "unknown_request", "mods, which it does not tell of,")
        return None
    mods = line["result"]["mods"]
    ids = [mod["id"] for mod in mods]
    _need(len(ids) == len(set(ids)), "two of its mods have the same id")
    return mods


def _check_mods(port: StartedPort, report: Report) -> None:
    """Turns the first mod over and back, and asks for one that is not there."""
    before = _mods(port)
    _need(before is not None, "it does not tell of its mods")
    port.result("set_mods", {"on": {NO_SUCH_MOD: True}})
    _need(_mods(port) == before, "a mod it does not have changes its mods")
    if not before:
        report("mods: none there to turn off and on")
        return
    name, on = before[0]["id"], before[0]["on"]
    for value in (not on, on):
        port.result("set_mods", {"on": {name: value}})
        now = {mod["id"]: mod["on"] for mod in _mods(port) or []}
        _need(now.get(name) == value, f"the mod {name} was turned and shows another state")
    report(f"mods: {name} is turned over and back")


def check(start: Start, trying: Trying, report: Report) -> None:
    """Raises BrokenPort at the first fault; changes nothing but what `trying` names."""
    port = start([])
    report(f"hello: {port.hello['name']} {port.hello['version']}")
    _refused(port.ask("no-such-request"), "unknown_request", "a request it cannot know")
    rows = _rows(port.result("options"))
    report(f"options: {len(rows)}")
    unknown = {"id": NO_SUCH_OPTION, "value": True}
    _refused(port.ask("set", unknown), "bad_params", "an option it does not have")
    if rows:
        option = next((row for row in rows.values() if row["kind"] == "number"), None)
        option = option or next(iter(rows.values()))
        wrong = {"id": option["id"], "value": _wrong(option)}
        _refused(port.ask("set", wrong), "bad_params", f"a value {option['id']} does not allow")
        report("an unknown option and a wrong value are refused")
    saves = port.result("saves")
    able = [name for name in ("save", "load", "undo_load", "suspend") if saves.get(name)]
    report(f"saves: {', '.join(able) or saves.get('reason', 'nothing now, without a reason')}")
    online = _online(port)
    report(f"online: {online['state'] if online else 'it has none'}")
    mods = _mods(port)
    told = "it does not tell of them" if mods is None else len(mods)
    report(f"mods it sees: {told}")
    if trying.mods:
        _check_mods(port, report)
    if trying.options:
        report(f"set and back: {_check_set(port, rows)}")
    if trying.saves:
        _check_saves(port, report)
    if trying.online:
        _need(online is not None, "it has no online play to try")
        _check_online(port, report)
    port.leave()
    port.close()
    report("goes on when openSU closes the socket")
    if trying.suspend:
        _check_suspend(start, report)
    if trying.options:
        _check_kept(start, rows)
        report("a change made while it was closed holds, and is kept")
