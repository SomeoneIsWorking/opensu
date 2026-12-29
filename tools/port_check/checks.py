"""What a port with the SDK has to get right."""

from collections.abc import Callable

from tools.port_check.started_port import BrokenPort, StartedPort

Report = Callable[[str], None]
Start = Callable[[list[dict]], StartedPort]
NO_SUCH_OPTION = "no-such-option"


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


def check(start: Start, setting: bool, saving: bool, report: Report) -> None:
    """Raises BrokenPort at the first fault; changes nothing without `setting` and `saving`."""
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
    able = [name for name in ("save", "load", "undo_load") if saves[name]]
    report(f"saves: {', '.join(able) or saves.get('reason', 'nothing now, without a reason')}")
    if setting:
        report(f"set and back: {_check_set(port, rows)}")
    if saving:
        _check_saves(port, report)
    port.leave()
    port.close()
    report("goes on when openSU closes the socket")
    if setting:
        _check_kept(start, rows)
        report("a change made while it was closed holds, and is kept")
