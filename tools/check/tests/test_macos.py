"""The vcpkg ports a macOS build overrides."""

from pathlib import Path

from tools.check import macos, thirdparty


def test_the_sdl_port_builds_the_pinned_fork(tmp_path: Path) -> None:
    port = macos.write_ports(tmp_path) / "sdl3"
    pin = (port / "pin.cmake").read_text().splitlines()
    assert pin == thirdparty.pin_lines(["SDL"])
    assert {path.name for path in port.iterdir()} == {"pin.cmake", "portfile.cmake", "vcpkg.json"}
