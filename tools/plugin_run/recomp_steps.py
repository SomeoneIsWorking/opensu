"""A recomp through its whole life in openSU, with the recomps plugin's stand-in."""

import shutil
import time
from pathlib import Path

from tools.plugin_run.steps import Player, ask_uninstall, start_and_close, turn_on
from tools.screenshots.shell import HiddenShell

PLUGIN = "recomps"
RECOMP = "harbour"


def _install(player: Player) -> None:
    # The page is that of the game, whose disc plays now; the recomp is one of its versions.
    player.do("/details/open", player.id(RECOMP))
    player.picture("game")
    player.do("/details/row", f"{player.id(RECOMP)} > details.more")
    player.picture("versions")
    player.do("/details/row", f"{player.id(RECOMP)} > details.launch")
    player.wait_screen("dialog")
    player.picture("who-made-it")
    player.do("/screen/pick", "dialog/0")
    player.wait_download(RECOMP, "downloading")
    time.sleep(1.5)
    player.picture("installing")
    player.wait_download(RECOMP, "finished")
    player.picture("installed")


def _update(player: Player) -> None:
    player.do("/details/open", player.id(RECOMP))
    player.picture("update-offered")
    player.do("/details/row", f"{player.id(RECOMP)} > details.update")
    player.wait_download(RECOMP, "downloading")
    player.wait_download(RECOMP, "finished")
    player.picture("updated")


def _uninstall(player: Player) -> None:
    ask_uninstall(player, RECOMP)
    time.sleep(1)
    player.wait_screen("dialog")
    player.picture("saves")
    player.do("/screen/pick", "dialog/0")
    player.wait_download(RECOMP, "uninstalled")
    player.picture("uninstalled")


def play(shell: HiddenShell, home: Path, out: Path, web: Path) -> None:
    """`web` is what the stand-in serves; its next release comes out after the first start."""
    out.mkdir(parents=True, exist_ok=True)
    player = Player(shell, home / "run", out, PLUGIN)
    turn_on(player, PLUGIN, "Recomps")
    shell.wait_until(lambda state: state["games"] >= 2, "the recomp in the library")
    player.do("/tab", "library")
    player.picture("library")
    _install(player)
    start_and_close(shell, player, RECOMP)
    shutil.copy(web / "next", web / "latest")
    player.do("/tab", "library")
    player.do("/menu/pick", "Recomps > Refresh library")
    time.sleep(2)
    shell.wait_until(lambda state: not state["libraryLoading"], "the library read again")
    _update(player)
    start_and_close(shell, player, RECOMP)
    _uninstall(player)
