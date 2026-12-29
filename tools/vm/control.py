"""openSU's loopback control channel, reached from inside the guest (no host port forward)."""

from pathlib import Path

from tools.vm.guest import Guest

CONTROL_URL = "http://127.0.0.1:7311"


def state(guest: Guest) -> str:
    return guest.run(f"curl -sf {CONTROL_URL}/state").out


def frame(guest: Guest, local: Path) -> Path:
    """The shell's drawn frame as PNG, whatever the display shows."""
    guest.run(f"curl -sf -o /tmp/opensu-frame.png {CONTROL_URL}/frame.png")
    local.parent.mkdir(parents=True, exist_ok=True)
    guest.get("/tmp/opensu-frame.png", local)
    return local
