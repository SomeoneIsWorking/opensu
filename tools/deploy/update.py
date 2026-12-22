"""Brings this machine's installed openSU to `origin/main`: moves the checkout there, builds and
installs it, and restarts openSU when nobody is using it.

The machine's own build options are in ~/.config/opensu-build.toml, every key optional:
`build_dir` (the build tree, from the checkout), `options` (more arguments for `tools.check
install`) and `through` (the command the build runs through, such as a build queue's or a
container's).
"""

import argparse
import subprocess
import tomllib
from collections.abc import Sequence
from dataclasses import dataclass
from pathlib import Path

from tools.checkout import REPO, require_own_environment

MACHINE_FILE = Path.home() / ".config" / "opensu-build.toml"
RESTART = REPO / "tools" / "deploy" / "restart_if_idle.sh"
# restart_if_idle.sh's answers when it leaves openSU as it is: no openSU answered, or one in use.
LEFT_ALONE = (1, 2)


@dataclass(frozen=True)
class Machine:
    """How this machine builds."""

    build_dir: str = "build/player"
    options: tuple[str, ...] = ()
    through: tuple[str, ...] = ()


def read_machine(path: Path) -> Machine:
    """The machine file's options, the defaults without one; an unknown key or a value of the
    wrong kind is refused."""
    if not path.is_file():
        return Machine()
    values = tomllib.loads(path.read_text(encoding="utf-8"))
    if unknown := sorted(set(values) - {"build_dir", "options", "through"}):
        raise SystemExit(f"{path}: unknown {', '.join(unknown)}")
    build_dir = values.get("build_dir", Machine.build_dir)
    if not isinstance(build_dir, str):
        raise SystemExit(f"{path}: build_dir is not a string")
    lists = {}
    for key in ("options", "through"):
        words = values.get(key, [])
        if not isinstance(words, list) or not all(isinstance(word, str) for word in words):
            raise SystemExit(f"{path}: {key} is not a list of strings")
        lists[key] = tuple(words)
    return Machine(build_dir, **lists)


def install_command(machine: Machine) -> list[str]:
    """The install as its own process: moving the checkout may have changed the tools and their
    environment."""
    return [
        *machine.through, "uv", "run", "--directory", str(REPO), "--frozen", "python", "-m",
        "tools.check", "install", "--build-dir", str(REPO / machine.build_dir), *machine.options,
    ]  # fmt: skip


def git(repo: Path, *words: str) -> str:
    done = subprocess.run(
        ["git", "-C", str(repo), *words], check=True, stdout=subprocess.PIPE, text=True
    )
    return done.stdout.strip()


def move_to_main(repo: Path) -> str:
    """`repo` at `origin/main`, on its branch or detached as it was; returns the commit. Refuses a
    checkout with uncommitted changes, and git a branch that has left main."""
    if changed := git(repo, "status", "--porcelain", "--untracked-files=no"):
        raise SystemExit(f"{repo} has uncommitted changes:\n{changed}")
    git(repo, "fetch", "--quiet", "origin", "main")
    if git(repo, "branch", "--show-current"):
        git(repo, "merge", "--quiet", "--ff-only", "FETCH_HEAD")
    else:
        git(repo, "checkout", "--quiet", "--detach", "FETCH_HEAD")
    return git(repo, "rev-parse", "--short", "HEAD")


def main(argv: Sequence[str] | None = None) -> int:
    parser = argparse.ArgumentParser(
        prog="tools.deploy.update",
        description=__doc__,
        formatter_class=argparse.RawDescriptionHelpFormatter,
    )
    parser.add_argument(
        "--no-restart", action="store_true", help="leave the running openSU to its next start"
    )
    args = parser.parse_args(argv)
    require_own_environment()
    machine = read_machine(MACHINE_FILE)
    print(f"== {REPO} at {move_to_main(REPO)}", flush=True)
    subprocess.run(install_command(machine), check=True)
    if args.no_restart:
        return 0
    code = subprocess.run(["bash", str(RESTART)], check=False).returncode
    if code in LEFT_ALONE:
        print("the installed build takes effect at openSU's next start", flush=True)
        return 0
    return code


if __name__ == "__main__":
    raise SystemExit(main())
