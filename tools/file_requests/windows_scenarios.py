"""Each way a Windows game asks, answered on openSU's chooser the way a player does, and what the
game must be told; and the times Wine's own dialog is what must show."""

import socket
import time
from collections.abc import Callable
from pathlib import Path
from typing import Any

from tools.file_requests.scenarios import Scenario, expect
from tools.file_requests.session import Session
from tools.file_requests.windows_program import ARCHITECTURES, WindowsProgram, windows_path

FNERR_BUFFERTOOSMALL = 0x3003
CANCELLED = 0x800704C7
# Milliseconds: how long Wine waits for a word that the player is asked, and what is no wait.
SILENCE = 3000
AT_ONCE = 1000
# When a program that gets Wine's own dialog, which no pad answers, quits by itself.
QUITS_AFTER = "9000"

Answer = dict[str, Any]


def _told(session: Session, title: str) -> Answer:
    """What the game was told, which must have run on meanwhile and is to be played again."""
    answer = session.answers(title)[0]
    expect(answer["ticks"] > 0 and answer["answered"] > 0, f"its windows live on: {answer}")
    expect(answer["unanswered"] == 0, f"no message waits: {answer}")
    expect(answer["disabledMeanwhile"] == 1, f"its window takes no input meanwhile: {answer}")
    expect(
        answer["enabledAfter"] == 1 and answer["focusedAfter"] == 1, f"and has it back: {answer}"
    )
    return answer


def _chosen(answer: Answer, *paths: Path) -> None:
    wanted = [windows_path(path) for path in paths]
    expect(answer["response"] == "chosen" and answer["parts"] == wanted, f"{wanted}: {answer}")
    expect(answer["dialogAfter"] == -1, f"no dialog of Wine's: {answer}")


class _Asks:
    """The steps for one title."""

    def __init__(self, title: str, bits: str) -> None:
        self._title = title
        self._bits = bits

    def _picture(self, session: Session, out: Path, name: str) -> None:
        session.picture(out / f"windows-{name}-{self._bits}.png")

    def open(self, session: Session, home: Path, out: Path) -> None:
        state = session.asked()
        expect(state["title"] == "Load a picture", f"the game's title: {state}")
        expect(state["folder"] == str(home / "Pictures"), f"starts where it says: {state}")
        expect(state["files"] == ["beach.png", "Mountain.PNG"], f"only pictures: {state['files']}")
        self._picture(session, out, "open")
        session.step(op="filter", name="All files")
        session.step(op="pick", path=str(home / "Pictures/list.txt"))
        answer = _told(session, self._title)
        _chosen(answer, home / "Pictures/list.txt")
        expect(answer["filter"] == 2 and answer["fileTitle"] == "list.txt", f"the rest: {answer}")
        path = answer["parts"][0]
        offsets = (path.rindex("\\") + 1, path.rindex(".") + 1)
        expect((answer["nameOffset"], answer["extensionOffset"]) == offsets, f"offsets: {answer}")
        expect(answer["directory"] == windows_path(home / "Pictures"), f"is there now: {answer}")

    def several(self, session: Session, home: Path, out: Path) -> None:
        session.asked()
        for name in ("beach.png", "list.txt"):
            session.step(op="tick", path=str(home / "Pictures" / name))
        self._picture(session, out, "several")
        session.step(op="take")
        answer = _told(session, self._title)
        wanted = [windows_path(home / "Pictures"), "beach.png", "list.txt"]
        expect(answer["parts"] == wanted, f"the folder and both names: {answer}")

    def several_old(self, session: Session, home: Path, _out: Path) -> None:
        session.asked()
        for name in ("beach.png", "list.txt"):
            session.step(op="tick", path=str(home / "Pictures" / name))
        session.step(op="take")
        answer = _told(session, self._title)
        wanted = windows_path(home / "Pictures") + " beach.png list.txt"
        expect(answer["parts"] == [wanted], f"with spaces between: {answer}")

    def save(self, session: Session, home: Path, out: Path) -> None:
        state = session.asked()
        expect(state["name"] == "slot", f"the proposed name: {state}")
        self._picture(session, out, "save")
        session.step(op="take")
        answer = _told(session, self._title)
        _chosen(answer, home / "Documents/slot.sav")
        expect(answer["directory"] != windows_path(home / "Documents"), f"stays: {answer}")

    def replace(self, session: Session, home: Path, _out: Path) -> None:
        session.asked()
        session.step(op="take")
        expect(session.request()["shown"], "a file that exists is asked about")
        session.shell.post("/screen/pick", "dialog/1")
        _chosen(_told(session, self._title), home / "Documents/letter.txt")

    def items(self, session: Session, home: Path, out: Path) -> None:
        state = session.asked()
        expect(state["files"] == ["beach.png", "Mountain.PNG"], f"only pictures: {state['files']}")
        self._picture(session, out, "items")
        for name in ("beach.png", "Mountain.PNG"):
            session.step(op="tick", path=str(home / "Pictures" / name))
        session.step(op="take")
        answer = _told(session, self._title)
        _chosen(answer, home / "Pictures/beach.png", home / "Pictures/Mountain.PNG")

    def item_save(self, session: Session, home: Path, _out: Path) -> None:
        session.asked()
        session.step(op="name", name="second")
        session.step(op="take")
        _chosen(_told(session, self._title), home / "Documents/second.sav")

    def folder(self, session: Session, home: Path, out: Path) -> None:
        state = session.asked()
        expect(state["folder"] == str(home / "Pictures"), f"starts where it says: {state}")
        titles = ("Choose a folder", "Where are the pictures of your holidays?")
        expect(state["title"] in titles, f"the game's title or openSU's own words: {state}")
        self._picture(session, out, self._title.rsplit(" ", 1)[0].lower().replace(" ", "-"))
        session.step(op="enter", path=str(home / "Pictures/old"))
        session.step(op="take")
        _chosen(_told(session, self._title), home / "Pictures/old")

    def cancel(self, session: Session, _home: Path, _out: Path) -> None:
        session.asked()
        session.step(op="cancel")
        answer = _told(session, self._title)
        expect(answer["response"] == "cancelled" and answer["parts"] == [], f"a cancel: {answer}")
        expect(answer.get("error", 0) in (0, CANCELLED), f"and no error: {answer}")

    def too_small(self, session: Session, home: Path, _out: Path) -> None:
        session.asked()
        file = home / "Documents/letter.txt"
        session.step(op="pick", path=str(file))
        answer = _told(session, self._title)
        expect(answer["error"] == FNERR_BUFFERTOOSMALL and answer["overrun"] == 0, f"{answer}")
        expect(answer["needed"] == len(windows_path(file)) + 1, f"says how much: {answer}")

    def quits(self, session: Session, _home: Path, _out: Path) -> None:
        session.asked()
        session.gone()
        answer = session.answers(self._title)[0]
        expect(answer["response"] == "cancelled" and answer["quit"] == 1, f"it quits: {answer}")

    def own_dialog(self, session: Session, _home: Path, out: Path) -> None:
        session.shell.wait_for("inGame", True)
        # Nothing says when the stage has drawn the dialog; the program quits after it.
        time.sleep(7.0)
        expect(not session.request()["shown"], f"nothing on openSU's side: {session.request()}")
        self._picture(session, out, self._title.rsplit(" ", 1)[0].lower().replace(" ", "-"))
        answer = session.answers(self._title)[0]
        expect(0 <= answer["dialogAfter"] < AT_ONCE, f"Wine's dialog shows: {answer}")

    def silent(self, session: Session, home: Path, _out: Path) -> None:
        path = home / "run/silent"
        path.unlink(missing_ok=True)
        with socket.socket(socket.AF_UNIX) as listener:
            listener.bind(str(path))
            listener.listen()
            answer = session.answers(self._title)[0]
        waited = answer["dialogAfter"] - SILENCE
        expect(0 <= waited < AT_ONCE, f"Wine's dialog shows after the wait: {answer}")


def windows_scenarios(home: Path, program: WindowsProgram) -> list[Scenario]:
    pictures = ["--start", windows_path(home / "Pictures")]
    documents = ["--start", windows_path(home / "Documents")]
    filters = ["--filter", "Pictures=*.png;*.jpg", "--filter", "All files=*.*"]
    saves = ["--filter", "Saves=*.sav", "--extension", "sav"]
    quits = ["--quit-after", QUITS_AFTER]
    unasked = ["-u", "WINE_FILE_REQUESTS"]
    nobody = [f"WINE_FILE_REQUESTS={home}/run/nobody"]
    silent = [f"WINE_FILE_REQUESTS={home}/run/silent"]
    out = []
    for bits in ARCHITECTURES:

        def add(
            name: str,
            steps: Callable[[_Asks], Callable[[Session, Path, Path], None]],
            arguments: list[str],
            environment: list[str] | None = None,
            bits: str = bits,
        ) -> None:
            title = f"{name} {bits}"
            out.append(
                Scenario(
                    title,
                    arguments,
                    steps(_Asks(title, bits)),
                    program.command(bits, arguments, environment or []),
                )
            )

        title = ["--title", "Load a picture"]
        add("Open", lambda ask: ask.open, [*title, *pictures, *filters, "--must-exist", "open-w"])
        add("Several", lambda ask: ask.several, [*pictures, "--several", "--explorer", "open-a"])
        add("Several old", lambda ask: ask.several_old, [*pictures, "--several", "open-a"])
        add(
            "Save",
            lambda ask: ask.save,
            [*documents, "--name", "slot", *saves, "--ask-replace", "--keep-directory", "save-w"],
        )
        add(
            "Replace",
            lambda ask: ask.replace,
            [*documents, "--name", "letter.txt", "--ask-replace", "save-a"],
        )
        add("Hook", lambda ask: ask.cancel, ["--hook", "--explorer", "open-w"])
        add("Items", lambda ask: ask.items, [*pictures, *filters, "--several", "item-open"])
        add("Item save", lambda ask: ask.item_save, [*documents, *saves, "item-save"])
        add("Item folder", lambda ask: ask.folder, [*pictures, "item-folder"])
        browse = [*pictures, "--title", "Where are the pictures of your holidays?"]
        add("Browse", lambda ask: ask.folder, [*browse, "browse-w"])
        add("Browse A", lambda ask: ask.folder, [*browse, "browse-a"])
        add("Cancel item", lambda ask: ask.cancel, ["item-open"])
        add("Cancel browse", lambda ask: ask.cancel, ["browse-w"])
        add("Too small", lambda ask: ask.too_small, [*documents, "--buffer", "10", "open-w"])
        add("Quits", lambda ask: ask.quits, ["--quit-after", "2500", "open-w"])
        add(
            "Own controls",
            lambda ask: ask.own_dialog,
            [*quits, "--explorer", "--template", "open-w"],
        )
        add("Without", lambda ask: ask.own_dialog, [*quits, *pictures, "open-w"], unasked)
        add("Without item", lambda ask: ask.own_dialog, [*quits, "item-open"], unasked)
        add("Without browse", lambda ask: ask.own_dialog, [*quits, "browse-w"], unasked)
        add("Nobody", lambda ask: ask.own_dialog, [*quits, "open-w"], nobody)
        add("Silent", lambda ask: ask.silent, [*quits, "open-w"], silent)
    return out
