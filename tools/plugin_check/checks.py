"""What every plugin has to get right, by the capabilities it names."""

from collections.abc import Callable
from pathlib import Path

from tools.plugin_check.conversation import Answer, BrokenPlugin, Conversation

Report = Callable[[str], None]
Start = Callable[[], Conversation]


def _need(holds: bool, fault: str) -> None:
    if not holds:
        raise BrokenPlugin(fault)


def _result(answer: Answer, request: str) -> dict:
    _need(answer.error is None, f"{request} failed: {(answer.error or {}).get('message')}")
    return answer.result


def _games(plugin: Conversation) -> dict[str, dict]:
    games = _result(plugin.ask("list"), "list")["games"]
    by_id = {game["id"]: game for game in games}
    _need(len(by_id) == len(games), "two games of its list have the same id")
    return by_id


def _waits_for_sign_in(plugin: Conversation, capabilities: list[str]) -> bool:
    """Whether it says that its games need a sign-in, which only a plugin with accounts may."""
    error = plugin.ask("list").error
    codes = ("signed_out", "not_signed_in")
    return error is not None and error["code"] in codes and "account" in capabilities


def _hello(plugin: Conversation) -> dict:
    return _result(plugin.ask("hello", {"contracts": [1]}), "hello")


def _anew(start: Start) -> dict[str, dict]:
    """Its games as a run of its own tells them."""
    plugin = start()
    _hello(plugin)
    games = _games(plugin)
    plugin.leave()
    return games


def check(start: Start, install: str | None, file: Path | None, report: Report) -> None:
    """Raises BrokenPlugin at the first fault. Only `install` names a game that is changed."""
    plugin = start()
    hello = _hello(plugin)
    capabilities = hello["capabilities"]
    report(f"hello: {hello['id']} {hello['version']}, {', '.join(capabilities)}")

    error = plugin.ask("no-such-request").error
    _need(
        error is not None and error["code"] == "unknown_request",
        "a request it cannot know is not answered with unknown_request",
    )
    report("an unknown request is refused")

    if "library" in capabilities and _waits_for_sign_in(plugin, capabilities):
        report("list: nobody is signed in")
    elif "library" in capabilities:
        games = _games(plugin)
        _need(list(games) == list(_games(plugin)), "its list changed between two readings")
        report(f"list: {len(games)} games")
    if install is not None:
        _need({"library", "install"} <= set(capabilities), "it does not install games")
        _check_install(plugin, start, install, file, "launch" in capabilities, report)
    plugin.leave()


def _check_install(
    plugin: Conversation,
    start: Start,
    game: str,
    file: Path | None,
    launches: bool,
    report: Report,
) -> None:
    before = _games(plugin)
    _need(game in before, f"{game} is not in its list")
    _need(not before[game]["installed"], f"{game} is installed already; uninstall it first")

    def reply(question: dict) -> str | None:
        if question["kind"] == "file":
            return str(file) if file else None
        return question["choices"][0]["id"]

    params = {"game": game}
    cancelled = plugin.ask("install", params, reply, cancel_on_progress=True)
    _need(bool(cancelled.progress), "install showed no progress")
    _need(
        cancelled.error is not None and cancelled.error["code"] == "cancelled",
        "a cancelled install is not answered with cancelled",
    )
    _need(not _games(plugin)[game]["installed"], "a cancelled install left the game installed")
    report("a cancelled install leaves nothing installed")

    def ask_beside() -> None:
        try:
            _anew(start)
        except BrokenPlugin as fault:
            raise BrokenPlugin(f"a second run of it beside an install: {fault}") from None

    done = plugin.ask("install", params, reply, at_first_progress=ask_beside)
    _need(_result(done, "install")["game"]["installed"], "install says it is not installed")
    _need(_games(plugin)[game]["installed"], "its list does not show the installed game")
    _need(_anew(start)[game]["installed"], "a new run of it does not show the installed game")
    report("a second run of it answers beside an install")
    report(f"install: {len(done.progress)} progress lines, {len(done.questions)} questions")

    if launches:
        launch = _result(plugin.ask("launch", params), "launch")
        program, folder = Path(launch["program"]), Path(launch["folder"])
        _need(program.is_absolute(), "launch names a program without its full path")
        _need(program.is_file(), f"launch names {program}, which is no file")
        _need(folder.is_dir(), f"launch names {folder}, which is no folder")
        report(f"launch: {program}")

    gone = _result(plugin.ask("uninstall", params), "uninstall")
    _need(not gone["game"]["installed"], "uninstall says the game is still installed")
    _need(not _games(plugin)[game]["installed"], "its list still shows the uninstalled game")
    report("uninstall")
