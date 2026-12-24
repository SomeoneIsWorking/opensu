"""A pinned source's entry in the shared store is whole or not there, however its fetch was
stopped, and components that share a commit each get the submodules they name."""

import os
import shutil
import signal
import subprocess
from pathlib import Path

import pytest

from tools.checkout import REPO

GIT = shutil.which("git") or "git"
# Local repositories stand in for the forks.
FROM_FILES = {
    "GIT_CONFIG_COUNT": "2",
    "GIT_CONFIG_KEY_0": "protocol.file.allow",
    "GIT_CONFIG_VALUE_0": "always",
    "GIT_CONFIG_KEY_1": "uploadpack.allowAnySHA1InWant",
    "GIT_CONFIG_VALUE_1": "true",
}


def _git(repo: Path, *args: str) -> str:
    who = ("-c", "user.name=test", "-c", "user.email=test@example.invalid")
    result = subprocess.run(
        [GIT, "-C", str(repo), *who, *args],
        env={**os.environ, **FROM_FILES},
        capture_output=True,
        text=True,
        check=True,
    )
    return result.stdout.strip()


def _repository(path: Path) -> Path:
    path.mkdir()
    _git(path, "init", "--quiet")
    (path / "file.txt").write_text(path.name)
    _git(path, "add", ".")
    _git(path, "commit", "--quiet", "-m", "first")
    return path


class Fork:
    """A repository with two submodules, and a store its pinned commit is fetched into."""

    def __init__(self, root: Path) -> None:
        self._root = root
        self.repository = _repository(root / "fork")
        for name in ("one", "two"):
            library = _repository(root / name)
            _git(self.repository, "submodule", "--quiet", "add", library.as_uri(), f"lib/{name}")
        _git(self.repository, "commit", "--quiet", "-m", "submodules")
        self.commit = _git(self.repository, "rev-parse", "HEAD")
        self.entry = root / "store" / f"fork-{self.commit}"

    def fetch(self, dest: str, parts: str, git: str = GIT) -> subprocess.CompletedProcess[bytes]:
        """`opensu_pinned_source` into `dest` with `parts` of its arguments."""
        script = self._root / "fetch.cmake"
        module = REPO / "cmake" / "thirdparty" / "PinnedSource.cmake"
        script.write_text(
            f'set(GIT_EXECUTABLE "{git}")\n'
            f'include("{module}")\n'
            f'opensu_pinned_source("{self._root / dest}" REPOSITORY "{self.repository.as_uri()}"\n'
            f"    COMMIT {self.commit} {parts})\n"
        )
        return subprocess.run(
            ["cmake", f"-DOPENSU_SOURCE_CACHE={self._root / 'store'}", "-P", str(script)],
            env={**os.environ, **FROM_FILES},
            check=False,
        )

    def held(self, dest: str) -> list[str]:
        """The submodules whose files are in `dest`."""
        found = self._root.joinpath(dest, "lib").glob("*/file.txt")
        return sorted(path.parent.name for path in found)


@pytest.fixture
def fork(tmp_path: Path) -> Fork:
    return Fork(tmp_path)


def test_a_fetch_killed_among_its_submodules_leaves_no_entry(fork: Fork, tmp_path: Path) -> None:
    # Fetches the first submodule, then the build that asked for all of them is killed.
    killing = tmp_path / "git"
    killing.write_text(
        "#!/bin/sh\n"
        f'case "$*" in *submodule*) "{GIT}" "$@" -- lib/one; kill -KILL $PPID; exit 1;; esac\n'
        f'exec "{GIT}" "$@"\n'
    )
    killing.chmod(0o755)

    stopped = fork.fetch("stopped", "RECURSE", str(killing))

    assert stopped.returncode == -signal.SIGKILL
    assert fork.entry.with_name(f"{fork.entry.name}.partial").is_dir()
    assert not fork.entry.exists()

    assert fork.fetch("source", "RECURSE").returncode == 0
    assert fork.held("source") == ["one", "two"]
    assert _git(tmp_path / "source", "submodule", "status", "--recursive").count("\n") == 1
    assert _git(tmp_path / "source", "status", "--porcelain") == ""
    assert sorted(path.name for path in fork.entry.parent.iterdir()) == [
        fork.entry.name,
        f"{fork.entry.name}.lock",
    ]


def test_components_sharing_a_commit_get_the_submodules_they_name(fork: Fork) -> None:
    assert fork.fetch("none", "").returncode == 0
    assert fork.held("none") == []
    assert fork.fetch("some", "SUBMODULES lib/one").returncode == 0
    assert fork.held("some") == ["one"]
    assert fork.fetch("all", "RECURSE").returncode == 0
    assert fork.held("all") == ["one", "two"]

    whole = fork.entry.stat().st_ino
    assert fork.fetch("again", "SUBMODULES lib/one NESTED lib/two").returncode == 0
    assert fork.held("again") == ["one", "two"]
    assert fork.entry.stat().st_ino == whole


def test_an_entry_of_unknown_contents_is_fetched_again(fork: Fork) -> None:
    assert fork.fetch("first", "RECURSE").returncode == 0
    (fork.entry / ".git" / "opensu-fetched").unlink()
    (fork.entry / "lib" / "two" / "file.txt").unlink()

    assert fork.fetch("second", "RECURSE").returncode == 0

    assert fork.held("second") == ["one", "two"]
