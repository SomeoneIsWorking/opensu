"""Copies of folders that share their blocks with the original where the disk can."""

import subprocess
from pathlib import Path


def copy_tree(source: Path, target: Path) -> None:
    """Copies `source`, if there is one."""
    if source.exists():
        target.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["cp", "-a", "--reflink=auto", str(source), str(target)], check=True)
