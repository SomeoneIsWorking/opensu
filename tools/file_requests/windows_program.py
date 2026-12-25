"""The Windows program that asks for files (tests/file_requests/windows), built 32 and 64 bit, and
the Wine that runs it in a prefix of the run's own."""

import shlex
import subprocess
from dataclasses import dataclass
from pathlib import Path, PureWindowsPath

from tools.screenshots.shell import Profile

SOURCE = Path("tests") / "file_requests" / "windows" / "windows_request_program.cpp"
LIBRARIES = ("ole32", "comdlg32", "shell32", "uuid", "gdi32")
ARCHITECTURES = {"64": "x86_64", "32": "i686"}


def windows_path(path: Path) -> str:
    """`path` as Wine shows it to a program, on the drive of the whole file system."""
    return str(PureWindowsPath("Z:" + str(path)))


@dataclass(frozen=True)
class WindowsProgram:
    wine: Path
    # The folder of the program of each architecture.
    folder: Path

    @staticmethod
    def build(repo: Path, mingw: Path, wine: Path, folder: Path) -> "WindowsProgram":
        """Compiles the program with the llvm-mingw at `mingw`."""
        folder.mkdir(parents=True, exist_ok=True)
        made = WindowsProgram(wine, folder)
        for bits, architecture in ARCHITECTURES.items():
            compiler = mingw / "bin" / f"{architecture}-w64-mingw32-clang++"
            if not compiler.is_file():
                raise SystemExit(
                    f"no {compiler}: unpack a release of https://github.com/mstorsjo/llvm-mingw"
                    " and name its folder with --mingw"
                )
            subprocess.run(
                [str(compiler), "-std=c++20", "-O1", "-Wall", "-Wextra", "-Werror", "-static"]
                + ["-o", str(made.executable(bits)), str(repo / SOURCE)]
                + [f"-l{library}" for library in LIBRARIES],
                check=True,
            )
        return made

    def executable(self, bits: str) -> Path:
        return self.folder / f"windows_request_program_{bits}.exe"

    def command(self, bits: str, arguments: list[str], environment: list[str]) -> str:
        """The shell command that runs it; `environment` is what `env` takes before a program."""
        words = ["env", *environment, "WINEDEBUG=-all", str(self.wine)]
        return shlex.join([*words, str(self.executable(bits)), *arguments])

    def prepare(self, home: Profile) -> None:
        """Makes the home's Wine prefix, which takes longer than a game may to come up."""
        self._run(home, str(self.wine), "wineboot", "--init")
        self._run(home, str(self._server()), "--wait")

    def end(self, home: Profile) -> None:
        """Ends what is left of Wine in the home's prefix."""
        self._run(home, str(self._server()), "--kill", check=False)

    def _server(self) -> Path:
        """Beside an installed Wine, or in its build tree."""
        beside = self.wine.parent / "wineserver"
        return beside if beside.is_file() else self.wine.parent / "server" / "wineserver"

    @staticmethod
    def _run(home: Profile, *command: str, check: bool = True) -> None:
        environment = home.environment() | {"WINEDEBUG": "-all"}
        # Nothing of Wine's own setup shows on a screen.
        environment.pop("DISPLAY", None)
        environment["WINEDLLOVERRIDES"] = "mscoree,mshtml="
        subprocess.run(command, env=environment, check=check, stdout=subprocess.DEVNULL)
