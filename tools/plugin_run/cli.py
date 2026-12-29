"""Runs the SDK's example plugin in a hidden, silent openSU as a player would.

openSU gets a throwaway home with the plugin added to it and its games on a stage of its own. The
plugin is turned on in Settings after its question, its Lantern and Ferry are installed (Ferry asks
for a file and a language), started, closed and uninstalled, each through openSU's own screens.
Pictures of each step and openSU's log go to OUT. Prints a line for each step; exits 1 at the first
that does not come out as it should.

With --recomps, the recomps plugin goes through it instead, with the made-up recomp and disc that
its repository makes (build/agent/stand-in): the disc comes from the ROM folder, and the recomp is
updated between two starts.

With --epic, the Epic plugin does, with a made-up Epic: a player who had Epic on before is offered
the plugin at the start, gets it from a made-up plugins' repository, signs in on its page in openSU's
browser, claims a giveaway, sees their games and signs out.
"""

import argparse
import json
import shutil
from contextlib import nullcontext
from dataclasses import dataclass, replace
from pathlib import Path

from tools.file_requests.private_bus import PrivateBus
from tools.file_requests.session import NOTHING_ON, PrivateHome, private_home
from tools.plugin_run import epic_steps, recomp_steps, steps
from tools.plugin_run.repository import PluginRepository
from tools.screenshots.shell import HiddenShell

REPO = Path(__file__).resolve().parents[2]
BUILD = REPO / "build" / "check" / "cmake"
PLUGINS_ON = {"integrations": NOTHING_ON["integrations"] | {"plugins": True}}
EPIC_ON = {"integrations": PLUGINS_ON["integrations"] | {"epic": True}}
ROMS_ON = {"integrations": PLUGINS_ON["integrations"] | {"emulators": True}}


def _with_settings(home: PrivateHome, settings: dict) -> None:
    home.prepare()
    config = home.home / ".config" / "opensu"
    (config / "settings.json").write_text(json.dumps(settings))


def _add_plugin(home: PrivateHome, plugin: Path, settings: dict) -> None:
    _with_settings(home, settings)
    shutil.copytree(plugin, home.home / ".local/share/opensu/plugins" / plugin.name)


def _prepare(home: PrivateHome, plugin: Path) -> None:
    _add_plugin(home, plugin, PLUGINS_ON)
    game = home.home / "Games" / "Ferry (Europe).gba"
    game.parent.mkdir(parents=True)
    game.write_text("not a real game")


def _prepare_recomps(home: PrivateHome, stand_in: Path) -> Path:
    """The home with the stand-in's plugin and disc; what its web serves, which is changed."""
    _add_plugin(home, stand_in / "recomps", ROMS_ON)
    shutil.copytree(stand_in / "roms", home.rom_root)
    served = home.home / "stand-in"
    shutil.copytree(stand_in, served, ignore=shutil.ignore_patterns("roms", "recomps"))
    manifest = home.home / ".local/share/opensu/plugins/recomps/plugin.json"
    manifest.write_text(manifest.read_text().replace(str(stand_in), str(served)))
    return served / "web"


@dataclass(frozen=True)
class PluginHome(PrivateHome):
    """The throwaway home, whose settings `_prepare` wrote."""

    repository: PluginRepository | None = None

    def environment(self) -> dict[str, str]:
        if self.repository is None:
            return super().environment()
        return super().environment() | {
            "OPENSU_PLUGINS": self.repository.address,
            "OPENSU_PLUGINS_KEY": self.repository.key,
        }

    def prepare(self) -> None:
        self.runtime().mkdir(parents=True, exist_ok=True, mode=0o700)


def main(argv: list[str] | None = None) -> int:
    parser = argparse.ArgumentParser(prog="python -m tools.plugin_run", description=__doc__)
    parser.add_argument("--opensu", type=Path, default=BUILD / "src" / "opensu")
    parser.add_argument(
        "--plugin",
        type=Path,
        default=BUILD / "sdk" / "plugin" / "example",
        help="the example plugin's folder (default: the build tree's)",
    )
    parser.add_argument("--out", type=Path, default=REPO / "scratch" / "plugins" / "run")
    parser.add_argument(
        "--recomps", type=Path, help="the recomps repository's stand-in folder, run instead"
    )
    parser.add_argument(
        "--epic",
        type=Path,
        nargs="?",
        const=BUILD / "tests" / "plugins" / "epic" / "epic",
        help="the Epic plugin's stand-in folder, run instead (default: the build tree's)",
    )
    options = parser.parse_args(argv)
    out = options.out.resolve()
    root = out / "home"
    shutil.rmtree(out, ignore_errors=True)
    with PrivateBus(root / "run" / "bus") as bus:
        made = private_home(root, bus.address)
        repository = None
        if options.recomps is not None:
            web = _prepare_recomps(made, options.recomps.resolve())
        elif options.epic is not None:
            _with_settings(made, EPIC_ON)
            epic_steps.prepare_offer(made.home)
            repository = PluginRepository(root / "plugins", options.epic.resolve())
        else:
            _prepare(made, options.plugin.resolve())
        home = replace(
            PluginHome(home=made.home, steam_root=made.steam_root, rom_root=made.rom_root),
            bus=bus.address,
            repository=repository,
        )
        arguments = ("--hidden", "--stage")
        with (
            repository or nullcontext(),
            HiddenShell(options.opensu, home, out / "opensu.log", arguments=arguments) as shell,
        ):
            try:
                if options.recomps is not None:
                    recomp_steps.play(shell, root, out, web)
                elif options.epic is not None:
                    epic_steps.play(shell, root, out)
                else:
                    steps.play(shell, root, out)
            except RuntimeError as wrong:
                print(f"FAILED: {wrong}", flush=True)
                (out / "failed.png").write_bytes(shell.frame())
                return 1
    shutil.rmtree(root)
    return 0
