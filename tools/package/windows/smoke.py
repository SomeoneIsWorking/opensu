"""The installer run as a player runs it, silently and per user, into a scratch folder, and the
installed Painted Wall drawing one frame with its user data in scratch folders too."""

import shutil
import subprocess
from collections.abc import Mapping
from pathlib import Path

from tools.check import process
from tools.package import frame
from tools.package.windows import config


def run(layout: config.Layout, installer: Path, env: Mapping[str, str]) -> Path:
    if layout.smoke.exists():
        shutil.rmtree(layout.smoke)
    app = layout.smoke / "app"
    appdata = layout.smoke / "appdata"
    local = layout.smoke / "localappdata"
    for folder in (appdata, local):
        folder.mkdir(parents=True)
    process.run(
        [installer, "/VERYSILENT", "/SUPPRESSMSGBOXES", "/NORESTART", "/CURRENTUSER",
         f"/DIR={app}", f"/LOG={layout.smoke / 'install.log'}"],
        env,
    )  # fmt: skip
    paintedwall = app / "bin" / "paintedwall.exe"
    if not paintedwall.is_file():
        raise RuntimeError(f"the installer put no {paintedwall}")
    user = {**env, "APPDATA": str(appdata), "LOCALAPPDATA": str(local)}
    usage = subprocess.run([paintedwall, "--help"], env=user, capture_output=True, text=True,
                           check=False, timeout=60)  # fmt: skip
    if "paintedwall" not in (usage.stdout + usage.stderr):
        raise RuntimeError(
            f"`paintedwall.exe --help` printed no usage:\n{usage.stdout}{usage.stderr}"
        )
    rendered = layout.smoke / "frame.png"
    # A GUI program only writes its log to handles it is given.
    drawn = subprocess.run([paintedwall, "--render", rendered], env=user, capture_output=True,
                           text=True, check=False, timeout=300)  # fmt: skip
    (layout.smoke / "render.log").write_text(drawn.stdout + drawn.stderr)
    if drawn.returncode != 0:
        output = drawn.stdout + drawn.stderr
        raise RuntimeError(f"`paintedwall.exe --render` exited {drawn.returncode}:\n{output}")
    frame.check(rendered)
    return rendered
