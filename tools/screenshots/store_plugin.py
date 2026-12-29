"""A stand-in for the Epic plugin, owning two titles: one whose install gets to 42% and then waits
until openSU stops it, and one installed, a build behind what the store offers, whose uninstall
waits the same way, so the Downloads page shows a download and an uninstall in progress, and the
installed game an update, on every machine."""

import json
import sys
from pathlib import Path

from tools.screenshots.locations import config_dir, data_dir
from tools.screenshots.shell import INTEGRATIONS

APP_NAME = "Demo"
INSTALLED_APP_NAME = "DemoInstalled"
INSTALLED_COUNT = 1
PERCENT = 42

ID = "epic"
CAPABILITIES = ["library", "install", "launch"]
GAMES = [
    {"id": APP_NAME, "title": "Demo Epic Game", "installed": False},
    {
        "id": INSTALLED_APP_NAME,
        "title": "Demo Installed Game",
        "installed": True,
        "version": "1.0",
        "update": "1.1",
        "folder": "/nonexistent/Demo",
    },
]
MANIFEST = {
    "id": ID,
    "name": "Epic Games",
    "version": "1.0",
    "contract": 1,
    "program": {"linux": ["plugin"], "macos": ["plugin"]},
    "store": ID,
    "capabilities": CAPABILITIES,
}
RESULTS = {
    "hello": {"contract": 1, "id": ID, "version": "1.0", "capabilities": CAPABILITIES},
    "list": {"games": GAMES},
}

# openSU ends a plugin that says nothing for a minute.
PROGRAM = f"""#!{sys.executable} -I
import json, select, sys

def say(line):
    print(json.dumps(line), flush=True)

results = json.loads({json.dumps(RESULTS)!r})
while line := sys.stdin.readline():
    asked = json.loads(line)
    if "request" not in asked:
        continue
    if asked["request"] in results:
        say({{"id": asked["id"], "result": results[asked["request"]]}})
        continue
    progress = {{"text": "Working", "done": {PERCENT}, "total": 100}}
    say({{"id": asked["id"], "progress": progress}})
    while not select.select([sys.stdin], [], [], 10)[0]:
        say({{"id": asked["id"], "progress": progress}})
    say({{"id": asked["id"], "error": {{"code": "cancelled", "message": "Stopped"}}}})
"""


def install(home: Path) -> None:
    """Puts the stand-in into the throwaway `home`, turned on and accepted."""
    folder = data_dir(home) / "plugins" / ID
    folder.mkdir(parents=True, exist_ok=True)
    (folder / "plugin.json").write_text(json.dumps(MANIFEST))
    program = folder / "plugin"
    program.write_text(PROGRAM)
    program.chmod(0o755)
    settings = config_dir(home) / "settings.json"
    settings.parent.mkdir(parents=True, exist_ok=True)
    on = {"integrations": INTEGRATIONS["integrations"] | {"epic": True}}
    accepted = {"plugins": {ID: {"enabled": True, "granted": ["program"]}}}
    settings.write_text(json.dumps(on | accepted))
