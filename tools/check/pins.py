"""Third-party sources Painted Wall builds against, pinned by commit."""

from dataclasses import dataclass


@dataclass(frozen=True)
class GitPin:
    name: str
    url: str
    commit: str


LUCENT = GitPin(
    "lucent",
    "https://github.com/SomeoneIsWorking/lucent.git",
    "41b8bc9feb8a05b8689b0253c89b5c52fe4f768f",
)
GPU2D = GitPin(
    "gpu2d",
    "https://github.com/SomeoneIsWorking/gpu2d.git",
    "542be196035384c72d1c0ec0532642382753d153",
)
ANDROID_PORT = GitPin(
    "android-port",
    "https://github.com/SomeoneIsWorking/android-port.git",
    "8dbec3ea2c54d944b718108a701e8f25460f13ec",
)
