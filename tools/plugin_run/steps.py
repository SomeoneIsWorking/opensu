"""The steps of the run, each through openSU's own screens."""

import json
import os
import subprocess
import time
import urllib.error
import urllib.request
from pathlib import Path

from tools.screenshots.shell import HiddenShell

EXAMPLE = "example"


class Player:
    """What a player does on the screens, by name, with a picture of each step."""

    def __init__(
        self, shell: HiddenShell, runtime: Path, out: Path, plugin: str, source: str = ""
    ) -> None:
        """`source` is what the plugin's games go by where openSU knows their store itself."""
        self._shell = shell
        self._source = source or f"plugin-{plugin}"
        self._runtime = runtime
        self._out = out
        self._pictures = 0

    def id(self, game: str) -> str:
        """The library's id of the plugin's `game`."""
        return f"{self._source}:{game}"

    def do(self, probe: str, what: str) -> dict:
        request = urllib.request.Request(self._shell.url + probe, data=what.encode())
        try:
            with urllib.request.urlopen(request, timeout=30) as answer:
                text = answer.read()
        except urllib.error.HTTPError as refused:
            raise RuntimeError(f"{probe} {what}: {refused.read().decode()}") from refused
        try:
            return json.loads(text)
        except ValueError:
            return {}

    def do_once(self, widget: str, name: str, within: float) -> None:
        """Presses a widget of the screen once it is there; the picture is of just before."""
        deadline = time.monotonic() + within
        while True:
            before = self._shell.frame()
            try:
                self.do("/screen/pick", widget)
                self._keep(name, before)
                return
            except RuntimeError:
                if time.monotonic() > deadline:
                    raise
            time.sleep(1)

    def picture(self, name: str, settle: float = 0.8) -> None:
        """The screen once its entrance is over."""
        time.sleep(settle)
        self._keep(name, self._shell.frame())

    def _keep(self, name: str, frame: bytes) -> None:
        self._pictures += 1
        (self._out / f"{self._pictures:02}-{name}.png").write_bytes(frame)
        print(name, flush=True)

    def stage_picture(self, name: str) -> None:
        """What the run's own Gamescope shows, the game and all."""
        self._pictures += 1
        path = self._out / f"{self._pictures:02}-{name}.png"
        socket = next(self._runtime.glob("gamescope-*[0-9]"))
        environment = os.environ | {
            "XDG_RUNTIME_DIR": str(self._runtime),
            "GAMESCOPE_WAYLAND_DISPLAY": socket.name,
        }
        subprocess.run(
            ["gamescopectl", "screenshot", str(path)],
            env=environment,
            check=True,
            stdout=subprocess.DEVNULL,
        )
        deadline = time.monotonic() + 20
        while not path.is_file() or path.read_bytes()[-8:-4] != b"IEND":
            if time.monotonic() > deadline:
                raise RuntimeError(f"Gamescope wrote no picture of {name}")
            time.sleep(0.2)
        print(name, flush=True)

    def wait_download(self, game: str, wanted: str) -> None:
        """Until the Downloads page has `game` in the state `wanted`."""
        self._shell.wait_until(
            lambda state: any(
                line["key"] == self.id(game) and line["state"] == wanted
                for line in state["downloads"]
            ),
            f"{game} {wanted}",
        )

    def wait_screen(self, name: str) -> None:
        self._shell.wait_for("screen", name)


def turn_on(player: Player, plugin: str, name: str) -> None:
    player.do("/settings/open", "Plugins")
    player.picture("settings-off")
    player.do("/settings/open", f"Plugins/{name}")
    player.do("/screen/pick", f"plugins.{plugin}")
    player.wait_screen("dialog")
    player.picture("consent")
    player.do("/screen/pick", "dialog/1")


def _show_library(shell: HiddenShell, player: Player) -> None:
    shell.wait_for("games", 2)
    player.picture("settings-on")
    player.do("/tab", "library")
    player.picture("library")
    player.do("/menu/pick", "Example games > Open")
    player.picture("tile")


def _install_lantern(player: Player) -> None:
    player.do("/details/open", player.id("lantern"))
    player.picture("lantern")
    player.do("/screen/pick", "details.launch")
    player.wait_download("lantern", "downloading")
    player.picture("lantern-installing")
    player.wait_download("lantern", "finished")
    player.picture("lantern-installed")


def _install_ferry(player: Player) -> None:
    player.do("/details/open", player.id("ferry"))
    player.do("/screen/pick", "details.launch")
    player.wait_screen("folders")
    player.picture("ferry-file")
    player.do("/screen/pick", "folders/dir/Games")
    player.picture("ferry-file-games")
    player.do("/screen/pick", "folders/file/Ferry (Europe).gba")
    player.wait_screen("dialog")
    player.picture("ferry-language")
    player.do("/screen/pick", "dialog/1")
    player.wait_download("ferry", "downloading")
    player.do("/guide/pick", "Downloads")
    player.picture("downloads")
    player.wait_download("ferry", "finished")
    player.picture("downloads-finished")


def start_and_close(shell: HiddenShell, player: Player, game: str) -> None:
    whole = player.id(game)
    player.do("/details/row", f"{whole} > details.launch")
    shell.wait_for("gameId", whole)
    time.sleep(3)
    player.stage_picture(f"{game}-running")
    player.do("/game/close", whole)
    shell.wait_for("gameIds", "")
    player.picture(f"{game}-closed")


def ask_uninstall(player: Player, game: str) -> None:
    player.do("/details/row", f"{player.id(game)} > details.more")
    player.picture(f"{game}-more")
    player.do("/details/row", f"{player.id(game)} > details.uninstall")
    player.wait_screen("dialog")
    player.picture(f"{game}-uninstall")
    player.do("/screen/pick", "dialog/1")


def uninstall(player: Player, game: str) -> None:
    ask_uninstall(player, game)
    player.wait_download(game, "uninstalled")
    player.picture(f"{game}-uninstalled")


def play(shell: HiddenShell, home: Path, out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    player = Player(shell, home / "run", out, EXAMPLE)
    turn_on(player, EXAMPLE, "Example games")
    _show_library(shell, player)
    _install_lantern(player)
    _install_ferry(player)
    for game in ("lantern", "ferry"):
        start_and_close(shell, player, game)
    for game in ("lantern", "ferry"):
        uninstall(player, game)
