"""A controller of the run's own: an Xbox 360 pad through uinput that every openSU leaves alone."""

import fcntl
import os
import struct
import time
from types import TracebackType

# openSU never reads or grabs a device with this phys (`EvdevDevice::leftAlonePhys`).
LEFT_ALONE_PHYS = b"opensu/left-alone/game-run\0"
NAME = b"Microsoft X-Box 360 pad"
BUS_USB, MICROSOFT, XBOX_360, VERSION = 0x03, 0x045E, 0x028E, 0x0110
EV_SYN, EV_KEY, EV_ABS = 0, 1, 3
BUTTONS = {
    "a": 0x130,
    "b": 0x131,
    "x": 0x133,
    "y": 0x134,
    "lb": 0x136,
    "rb": 0x137,
    "back": 0x13A,
    "start": 0x13B,
    "guide": 0x13C,
    "ls": 0x13D,
    "rs": 0x13E,
}
STICK, TRIGGER, HAT = (-32768, 32767), (0, 255), (-1, 1)
AXES = {0: STICK, 1: STICK, 3: STICK, 4: STICK, 2: TRIGGER, 5: TRIGGER, 16: HAT, 17: HAT}
# A direction moves the left stick and the d-pad, as games differ in which one they follow.
DIRECTIONS = {"left": (0, -1), "right": (0, 1), "up": (1, -1), "down": (1, 1)}
UI_DEV_CREATE, UI_DEV_DESTROY = 0x5501, 0x5502
UI_SET_EVBIT, UI_SET_KEYBIT, UI_SET_ABSBIT = 0x40045564, 0x40045565, 0x40045567
UI_SET_PHYS = 0x4008556C
# struct uinput_user_dev: name, id, ff_effects_max, then absmax, absmin, absfuzz, absflat.
USER_DEVICE = struct.Struct("80s4HI64i64i64i64i")
EVENT = struct.Struct("llHHi")

CONTROLS = (*BUTTONS, *DIRECTIONS)


class TestPad:
    def __enter__(self) -> "TestPad":
        self._fd = os.open("/dev/uinput", os.O_WRONLY | os.O_NONBLOCK)
        for kind in (EV_KEY, EV_ABS):
            fcntl.ioctl(self._fd, UI_SET_EVBIT, kind)
        for code in BUTTONS.values():
            fcntl.ioctl(self._fd, UI_SET_KEYBIT, code)
        lowest, highest = [0] * 64, [0] * 64
        for code, (low, high) in AXES.items():
            fcntl.ioctl(self._fd, UI_SET_ABSBIT, code)
            lowest[code], highest[code] = low, high
        fcntl.ioctl(self._fd, UI_SET_PHYS, LEFT_ALONE_PHYS)
        flat = [0] * 128
        identity = (BUS_USB, MICROSOFT, XBOX_360, VERSION, 0)
        os.write(self._fd, USER_DEVICE.pack(NAME, *identity, *highest, *lowest, *flat))
        fcntl.ioctl(self._fd, UI_DEV_CREATE)
        return self

    def __exit__(
        self,
        kind: type[BaseException] | None,
        error: BaseException | None,
        trace: TracebackType | None,
    ) -> None:
        fcntl.ioctl(self._fd, UI_DEV_DESTROY)
        os.close(self._fd)

    def _send(self, *events: tuple[int, int, int]) -> None:
        for kind, code, value in (*events, (EV_SYN, 0, 0)):
            os.write(self._fd, EVENT.pack(0, 0, kind, code, value))

    def _hold(self, control: str, held: bool) -> None:
        if control in BUTTONS:
            self._send((EV_KEY, BUTTONS[control], int(held)))
            return
        axis, way = DIRECTIONS[control]
        self._send((EV_ABS, axis, way * STICK[1] * held), (EV_ABS, 16 + axis, way * held))

    def press(self, control: str) -> None:
        """Presses `control` for the seconds after its colon (`a:1.5`), or taps it."""
        name, _, held = control.partition(":")
        self._hold(name, held=True)
        time.sleep(float(held or 0.1))
        self._hold(name, held=False)
