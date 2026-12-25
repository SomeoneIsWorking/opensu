"""Each kind of request, answered the way a player does, and what the program must be told."""

from collections.abc import Callable
from dataclasses import dataclass
from pathlib import Path

from tools.file_requests.session import Session

Run = Callable[[Session, Path, Path], None]


@dataclass(frozen=True)
class Scenario:
    title: str
    # What the program that asks is started with.
    arguments: list[str]
    run: Run
    # The shell command that is the game; the tool's own program when empty.
    command: str = ""


def expect(holds: bool, what: str) -> None:
    if not holds:
        raise RuntimeError(what)


def _folder(session: Session, home: Path, out: Path) -> None:
    state = session.asked()
    expect(state["folder"] == str(home / "Games/Kart World"), f"starts at the game: {state}")
    expect(state["note"] == "Kart World asks for a folder", f"names the game: {state['note']}")
    session.picture(out / "folder.png")
    # With the pad alone: up to the player's folders, into Ocean Quest, and Use this folder.
    session.shell.press("left")
    state = session.request()
    expect(state["folder"] == str(home / "Games"), f"Left goes up: {state['folder']}")
    # Past Use this folder, Go to and Up one level.
    downs = 3 + state["folders"].index("Ocean Quest")
    session.shell.press(*["down"] * downs, "a", "a")
    answer = session.answers("Kart World")[0]
    expect(answer["paths"] == [str(home / "Games/Ocean Quest")], f"the folder: {answer}")


def _filters(session: Session, home: Path, out: Path) -> None:
    state = session.asked()
    expect(state["files"] == ["beach.png", "Mountain.PNG"], f"only pictures: {state['files']}")
    session.picture(out / "open.png")
    session.step(op="filter", name="All files")
    expect("list.txt" in session.request()["files"], "the other filter lists the rest")
    session.step(op="pick", path=str(home / "Pictures/list.txt"))
    answer = session.answers("Photo Booth")[0]
    expect(answer["paths"] == [f"file://{home}/Pictures/list.txt"], f"the file: {answer}")
    expect(answer["filter"] == "All files", f"the filter it was left on: {answer}")


def _several(session: Session, home: Path, out: Path) -> None:
    session.asked()
    # A on the first file, Down, A on the second, then Start takes both.
    session.shell.press("a", "down", "a")
    session.picture(out / "several.png")
    session.shell.press("start")
    answer = session.answers("Slide Show")[0]
    wanted = [str(home / "Pictures/beach.png"), str(home / "Pictures/list.txt")]
    expect(answer["paths"] == wanted, f"both files: {answer}")


def _save(session: Session, home: Path, out: Path) -> None:
    state = session.asked()
    expect(state["name"] == "letter.txt", f"the proposed name: {state}")
    session.picture(out / "save.png")
    session.shell.press("a")
    session.picture(out / "replace.png")
    expect(session.request()["shown"], "a file that exists is asked about")
    session.shell.press("b")
    session.step(op="name", name="second letter.txt")
    session.shell.press("a")
    answer = session.answers("Writer")[0]
    expect(answer["paths"] == [str(home / "Documents/second letter.txt")], f"named: {answer}")


def _save_files(session: Session, home: Path, _out: Path) -> None:
    session.asked()
    session.step(op="take")
    answer = session.answers("Exporter")[0]
    wanted = [f"file://{home}/Documents/{name}" for name in ("notes%20%282%29.txt", "new.txt")]
    expect(answer["paths"] == wanted, f"a free name for each: {answer}")


def _cancel(session: Session, _home: Path, _out: Path) -> None:
    session.asked()
    session.shell.press("b")
    session.gone()
    answer = session.answers("Quitter")[0]
    expect(answer["response"] == "cancelled", f"told it was cancelled: {answer}")


def _withdraw(session: Session, _home: Path, _out: Path) -> None:
    session.asked()
    session.gone()
    answer = session.answers("Hasty")[0]
    expect(answer["response"] == "withdrawn", f"took it back: {answer}")


def _exit(session: Session, _home: Path, _out: Path) -> None:
    session.asked()
    session.gone()
    session.over()


def _queue(session: Session, home: Path, _out: Path) -> None:
    state = session.wait(lambda now: now["waiting"] == 1, "one request behind the other")
    expect(state["shown"], "the first shows")
    session.step(op="take")
    session.wait(lambda now: now["shown"] and now["waiting"] == 0, "the second")
    session.step(op="cancel")
    answers = session.answers("Twice", 2)
    expect(
        [answer["response"] for answer in answers] == ["chosen", "cancelled"]
        and answers[0]["paths"] == [f"file://{home}/Documents"],
        f"each got its own answer: {answers}",
    )


def scenarios(home: Path) -> list[Scenario]:
    pictures, documents = str(home / "Pictures"), str(home / "Documents")
    portal = ["--through", "portal"]
    return [
        Scenario("Kart World", ["--title", "Where is your game data?", "folder"], _folder),
        Scenario(
            "Photo Booth",
            [*portal, "--title", "Open a picture", "--start", pictures]
            + ["--filter", "Pictures=png;jpg", "--filter", "All files=*", "open"],
            _filters,
        ),
        Scenario("Slide Show", ["--start", pictures, "--multiple", "open"], _several),
        Scenario("Writer", ["--start", documents, "--name", "letter.txt", "save"], _save),
        Scenario(
            "Exporter",
            [*portal, "--start", documents, "--name", "notes.txt", "--name", "new.txt"]
            + ["save-files"],
            _save_files,
        ),
        Scenario("Quitter", ["open"], _cancel),
        Scenario("Hasty", [*portal, "--withdraw-after", "2500", "open"], _withdraw),
        Scenario("Goner", ["--exit-after", "2500", "folder"], _exit),
        Scenario("Twice", [*portal, "--start", documents, "--times", "2", "folder"], _queue),
    ]
