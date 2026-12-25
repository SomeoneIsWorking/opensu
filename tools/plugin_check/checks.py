"""What every plugin has to get right, by the capabilities it names."""

from collections.abc import Callable
from pathlib import Path

from tools.plugin_check.conversation import Answer, BrokenPlugin, Conversation

Report = Callable[[str], None]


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


def check(plugin: Conversation, install: str | None, file: Path | None, report: Report) -> None:
    """Raises BrokenPlugin at the first fault. Only `install` names a game that is changed."""
    hello = _result(plugin.ask("hello", {"contracts": [1]}), "hello")
    capabilities = hello["capabilities"]
    report(f"hello: {hello['id']} {hello['version']}, {', '.join(capabilities)}")

    error = plugin.ask("no-such-request").error
    _need(
        error is not None and error["code"] == "unknown_request",
        "a request it cannot know is not answered with unknown_request",
    )
    report("an unknown request is refused")

    if "library" in capabilities:
        games = _games(plugin)
        _need(list(games) == list(_games(plugin)), "its list changed between two readings")
        report(f"list: {len(games)} games")
    if install is not None:
        _need({"library", "install"} <= set(capabilities), "it does not install games")
        _check_install(plugin, install, file, "launch" in capabilities, report)


def _check_install(
    plugin: Conversation, game: str, file: Path | None, launches: bool, report: Report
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

    done = plugin.ask("install", params, reply)
    _need(_result(done, "install")["game"]["installed"], "install says it is not installed")
    _need(_games(plugin)[game]["installed"], "its list does not show the installed game")
    report(f"install: {len(done.progress)} progress lines, {len(done.questions)} questions")

    if launches:
        start = _result(plugin.ask("launch", params), "launch")
        _need(Path(start["program"]).is_absolute(), "launch names a program without its full path")
        _need(
            Path(start["program"]).is_file(), f"launch names {start['program']}, which is no file"
        )
        _need(Path(start["folder"]).is_dir(), f"launch names {start['folder']}, which is no folder")
        report(f"launch: {start['program']}")

    gone = _result(plugin.ask("uninstall", params), "uninstall")
    _need(not gone["game"]["installed"], "uninstall says the game is still installed")
    _need(not _games(plugin)[game]["installed"], "its list still shows the uninstalled game")
    report("uninstall")
