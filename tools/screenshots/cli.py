"""Command line: `uv run --frozen python -m tools.screenshots [--profile demo|real] ...`.

`--profile real` runs Painted Wall --hidden on the player's own home with the network, as their
session has it, and writes the README's WebPs to docs/screenshots/. It refuses while another Painted
Wall runs and puts the player's settings files back afterwards. A second run, in a home of its own
kept in scratch/screenshots/retro/, plays a freely licensed homebrew game on a built-in core with a
shader preset (retro.py): Painted Wall downloads the core and the shader pack into it the first
time, and the game's saves stay there. `--game` and `--console` pick what the first run shows.
`--console-theme THEME` shows another console art theme (iiSU's needs its file placed in Painted
Wall's iiSU themes folder) and writes only Library in it, `library-<theme>`; the default run
(Photos, Painted Wall's default) writes `library-photos` beside the README set.

`--profile demo` (the default) builds the demo library, then runs Painted Wall --hidden offline in a
throwaway home and writes one WebP per demo scene to scratch/screenshots/demo/. With --parity DIR,
writes a raw PNG of every scene to DIR instead, with a fixed system volume, as references for
`tools.screenshots.compare`; the Downloads scenes run again in a home of their own with a stand-in
`legendary`. `--scenes NAME,...` keeps only those scenes of a parity run, and `--interface-theme
ID` runs it in that interface theme (docs/design/interface-themes.md).
"""

import argparse
import shutil
import sys
import time
from collections.abc import Callable
from pathlib import Path

from tools.checkout import REPO
from tools.screenshots import demo, encode, legendary, mixer, offline, real, retro
from tools.screenshots.scenes import (
    DOWNLOAD_SCENES,
    README_SCENES,
    SCENES,
    Picks,
    Scene,
    real_scenes,
    retro_scenes,
    shader_pack,
    theme_scenes,
)
from tools.screenshots.shell import HiddenShell, Home, Profile, RealHome

WORK = REPO / "scratch" / "screenshots"
README_OUTPUT = REPO / "docs" / "screenshots"
DEMO_OUTPUT = WORK / "demo"
# The player's library is loaded once no store is loading and this many seconds pass with no
# new game.
LIBRARY_QUIET_SECONDS = 3.0
LIBRARY_TIMEOUT_SECONDS = 60.0


def _parse(argv: list[str]) -> argparse.Namespace:
    parser = argparse.ArgumentParser(prog="python -m tools.screenshots", description=__doc__)
    parser.add_argument(
        "--paintedwall",
        type=Path,
        default=REPO / "build" / "check" / "cmake" / "src" / "paintedwall",
        help="the Painted Wall executable to capture",
    )
    parser.add_argument(
        "--profile",
        choices=("demo", "real"),
        default="demo",
        help="the throwaway demo home offline, or the player's own home",
    )
    parser.add_argument("--out", type=Path, help="where the WebPs go")
    parser.add_argument(
        "--parity", type=Path, metavar="DIR", help="demo: write every scene as PNG into DIR instead"
    )
    parser.add_argument(
        "--game", default="", help="real: the game id Home focuses and details shows"
    )
    parser.add_argument("--console", default="", help="real: the system whose shelf is shown")
    parser.add_argument(
        "--console-theme",
        default=real.DEFAULT_CONSOLE_THEME,
        help="real: the console art theme the run shows (photos, drawings, iisu or user/<name>); "
        "any but the default writes only Library in it, as library-<theme>",
    )
    parser.add_argument(
        "--interface-theme",
        default="",
        help="demo: the interface theme the run shows (glass, channels or user/<name>)",
    )
    parser.add_argument(
        "--scenes", default="", help="demo --parity: only these scenes, comma-separated"
    )
    args = parser.parse_args(argv)
    if args.out is None:
        args.out = README_OUTPUT if args.profile == "real" else DEMO_OUTPUT
    return args


def _capture_real(args: argparse.Namespace) -> int:
    magick = encode.require_magick()
    if not args.paintedwall.is_file():
        missing = (
            f"no Painted Wall executable at {args.paintedwall}; build it or pass --paintedwall"
        )
        print(missing, file=sys.stderr)
        return 1
    run = WORK / "real"
    frames = run / "frames"
    frames.mkdir(parents=True, exist_ok=True)
    picks = Picks(game=args.game, console=args.console)
    default_theme = args.console_theme == real.DEFAULT_CONSOLE_THEME
    scenes = (
        real_scenes(picks) + theme_scenes(picks, real.DEFAULT_CONSOLE_THEME)
        if default_theme
        else theme_scenes(picks, args.console_theme.replace("/", "-"))
    )
    with real.KeptSettings(run / "settings-backup"):
        real.choose_console_theme(args.console_theme)
        _run(
            args.paintedwall,
            RealHome(),
            run / "paintedwall.log",
            scenes,
            frames,
            magick,
            args.out,
            _library_loaded,
        )
        if default_theme:
            home = retro.profile(WORK / "retro", WORK / "downloads")
            _run(
                args.paintedwall,
                home,
                run / "paintedwall-retro.log",
                retro_scenes(home, run / "composite"),
                frames,
                magick,
                args.out,
                _retro_loaded(home),
            )
    return 0


def _retro_loaded(home: Profile) -> Callable[[HiddenShell], None]:
    """Waits for the homebrew game, then has Painted Wall fetch the shader pack if it has none."""

    def wait(shell: HiddenShell) -> None:
        shell.wait_for("installed", 1)
        if not retro.shader_pack_installed(home):
            shader_pack(shell)

    return wait


def _library_loaded(shell: HiddenShell) -> None:
    """Waits until no store badge is starting (a store's tile reads Loading until then) and the
    game counts have held still for a while."""
    deadline = time.monotonic() + LIBRARY_TIMEOUT_SECONDS
    seen: tuple[object, object] = (-1, -1)
    still_since = time.monotonic()
    while time.monotonic() < deadline:
        state = shell.state()
        counts = (state.get("installed"), state.get("games"))
        loading = "=starting" in str(state.get("launchers", ""))
        if counts != seen or loading:
            seen = counts
            still_since = time.monotonic()
        elif counts[0] and time.monotonic() - still_since >= LIBRARY_QUIET_SECONDS:
            return
        time.sleep(0.2)
    raise RuntimeError(f"the library never settled: {shell.state()}")


def _demo_loaded(store_installed: int) -> Callable[[HiddenShell], None]:
    """Waits for the demo library, and `store_installed` stand-in store games beside it."""

    def wait(shell: HiddenShell) -> None:
        installed = len(demo.STEAM_GAMES) + len(demo.ROM_GAMES) + store_installed
        shell.wait_for("installed", installed)

    return wait


def _capture(args: argparse.Namespace) -> int:
    parity: Path | None = args.parity
    magick = None if parity else encode.require_magick()
    if not args.paintedwall.is_file():
        missing = (
            f"no Painted Wall executable at {args.paintedwall}; build it or pass --paintedwall"
        )
        print(missing, file=sys.stderr)
        return 1
    run = WORK / "run"
    if run.exists():
        shutil.rmtree(run)
    steam, roms = demo.build(run / "library", WORK / "downloads")
    frames = parity if parity else run / "frames"
    frames.mkdir(parents=True, exist_ok=True)
    if not parity:
        profile = Profile(home=run / "home", steam_root=steam, rom_root=roms)
        _run(
            args.paintedwall,
            profile,
            run / "paintedwall.log",
            README_SCENES,
            frames,
            magick,
            args.out,
            _demo_loaded(0),
        )
        return 0
    tools = mixer.install(run / "tools")
    profile = Profile(
        home=run / "home",
        steam_root=steam,
        rom_root=roms,
        tools=tools,
        interface_theme=args.interface_theme,
    )
    wanted = set(filter(None, args.scenes.split(",")))
    scenes = tuple(scene for scene in SCENES if not wanted or scene.name in wanted)
    stores = tuple(scene for scene in DOWNLOAD_SCENES if not wanted or scene.name in wanted)
    if scenes:
        _run(
            args.paintedwall, profile, run / "paintedwall.log", scenes, frames, None, args.out,
            _demo_loaded(0),
        )  # fmt: skip
    if not stores:
        return 0
    store_tools = legendary.install(mixer.install(run / "store-tools"))
    store = Profile(home=run / "store-home", steam_root=steam, rom_root=roms, tools=store_tools)
    _run(
        args.paintedwall,
        store,
        run / "paintedwall-store.log",
        stores,
        frames,
        None,
        args.out,
        _demo_loaded(legendary.INSTALLED_COUNT),
    )
    return 0


def _run(
    paintedwall: Path,
    profile: Home,
    log: Path,
    scenes: tuple[Scene, ...],
    frames: Path,
    magick: str | None,
    out: Path,
    loaded: Callable[[HiddenShell], None],
) -> None:
    """One hidden Painted Wall in `profile`, capturing each of `scenes` into `frames` once `loaded`
    has waited for its library."""
    with HiddenShell(paintedwall, profile, log) as shell:
        loaded(shell)
        for scene in scenes:
            scene.reach(shell)
            time.sleep(scene.settle)
            shell.wait_for("artworkPending", 0)
            shell.wait_for("imagesPending", 0)
            png = frames / f"{scene.name}.png"
            png.write_bytes(scene.frame(shell))
            if magick is None:
                print(f"{scene.name}: {png}")
            else:
                webp = out / f"{scene.name}.webp"
                encode.to_webp(magick, png, webp)
                print(f"{scene.name}: {webp}")
            scene.leave(shell)


def _absolute(args: argparse.Namespace) -> list[str]:
    """The arguments again with every path absolute, as the offline run starts in the repo."""
    argv = ["--paintedwall", str(args.paintedwall.resolve()), "--out", str(args.out.resolve())]
    argv += ["--profile", args.profile]
    if args.parity:
        argv += ["--parity", str(args.parity.resolve())]
    if args.interface_theme:
        argv += ["--interface-theme", args.interface_theme]
    if args.scenes:
        argv += ["--scenes", args.scenes]
    return argv


def main(argv: list[str] | None = None) -> int:
    args = _parse(sys.argv[1:] if argv is None else argv)
    if args.profile == "real":
        return _capture_real(args)
    if not offline.is_offline():
        # Art is fetched first, while the network is still there.
        demo.fetch_all(WORK / "downloads")
        return offline.reexec_offline(_absolute(args))
    return _capture(args)
