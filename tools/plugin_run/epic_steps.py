"""Signing in to the Epic plugin in openSU, its games, and signing out, with a made-up Epic."""

import json
import time
from pathlib import Path

from tools.plugin_run.steps import Player, uninstall
from tools.screenshots.shell import HiddenShell

PLUGIN = "epic"
ACCOUNT = f"plugins.{PLUGIN}.account"
GAME = "Lantern"
OFFER = "The Long Moor"
# The made-up page signs in by itself after four seconds.
PAGE_LOADS = 2.5


def _add(player: Player) -> None:
    """openSU had Epic of its own before: it offers the plugin at its start, gets it and asks
    whether to turn it on."""
    player.wait_screen("dialog")
    player.picture("plugin-offered")
    player.do("/screen/pick", "dialog/0")
    player.do_once("dialog/1", "consent", within=20)


def _sign_in(shell: HiddenShell, player: Player) -> None:
    # The page opens by itself once the plugin says that nobody is signed in.
    shell.wait_until(lambda state: state["webBrowser"], "the sign-in page", timeout=40)
    time.sleep(PAGE_LOADS)
    player.stage_picture("sign-in-page")
    shell.wait_until(lambda state: state["games"] == 2, "the account's games", timeout=40)
    player.picture("signed-in")


def _look(player: Player) -> None:
    player.do("/tab", "library")
    player.picture("library")
    player.do("/details/open", player.id(GAME))
    player.picture("game")
    player.do("/screen/pick", "details.launch")
    player.wait_download(GAME, "finished")
    player.picture("installed")


def _sign_out(shell: HiddenShell, player: Player) -> None:
    player.do("/settings/open", "Plugins")
    player.do("/screen/pick", ACCOUNT)
    player.wait_screen("dialog")
    player.picture("sign-out")
    player.do("/screen/pick", "dialog/1")
    shell.wait_for("games", 0)
    player.picture("signed-out")


def prepare_offer(home: Path) -> None:
    """An offer the made-up Epic takes an order for, as if just read from the stores."""
    cache = home / ".cache/opensu/giveaways/offers.json"
    cache.parent.mkdir(parents=True)
    now = int(time.time())
    offer = {"store": "epic", "id": "moor-offer", "space": "giveaway", "title": OFFER, "starts": 0}
    cache.write_text(json.dumps({"fetched": now, "offers": [offer | {"ends": now + 90_000}]}))


def _claim(shell: HiddenShell, player: Player, ordered: Path) -> None:
    player.do("/giveaways/open", "")
    player.wait_screen("giveaways")
    player.picture("giveaways")
    player.do("/screen/pick", "offer/epic:moor-offer")
    player.wait_screen("giveaway")
    player.picture("offer")
    player.do("/screen/pick", "claim")
    # The browser signs in with the code, and the made-up store places the order by itself.
    shell.wait_until(lambda _: ordered.is_file(), "the order placed", timeout=40)
    player.stage_picture("claim-ordered")
    player.do("/browser/close", "")
    shell.wait_until(lambda state: state["games"] == 3, "the claimed game", timeout=30)
    player.picture("claimed")


def play(shell: HiddenShell, home: Path, out: Path) -> None:
    out.mkdir(parents=True, exist_ok=True)
    player = Player(shell, home / "run", out, PLUGIN, source=PLUGIN)
    _add(player)
    _sign_in(shell, player)
    _claim(shell, player, home / ".local/share/opensu/plugin-data" / PLUGIN / "ordered")
    _look(player)
    uninstall(player, GAME)
    _sign_out(shell, player)
