"""The player's own files, read where they are, with everything a run writes kept apart.

A child process gets a mount namespace of its own (no root needed). In it each folder of the home
and each drive under /mnt, /media and /run/media is an overlay: the player's files below, the
run's writes in a folder of the run. What an overlay cannot cover is read-only. The run's folder
goes when the run ends; one whose run was killed goes at the next start.
"""

import ctypes
import fcntl
import os
import shutil
import signal
import sys
import time
from collections.abc import Callable, Iterator
from contextlib import contextmanager
from pathlib import Path
from types import FrameType

PREFIX = "run-"
X_SOCKETS = Path("/tmp/.X11-unix")
DRIVES = ("/mnt/", "/media/", "/run/media/")
# linux/mount.h and linux/prctl.h.
MS_RDONLY, MS_REMOUNT, MS_BIND, MS_REC, MS_PRIVATE = 0x1, 0x20, 0x1000, 0x4000, 0x40000
PR_SET_PDEATHSIG = 1
# A namespace may not drop these from a mount it inherits: nosuid, nodev, noexec, noatime,
# nodiratime and relatime, each statvfs's flag (linux/statfs.h), then mount's.
KEPT_FLAGS = (
    (0x2, 0x2),
    (0x4, 0x4),
    (0x8, 0x8),
    (0x400, 0x400),
    (0x800, 0x800),
    (0x1000, 0x200000),
)
END_SECONDS = 10.0

_libc = ctypes.CDLL(None, use_errno=True)


def run_apart(work: Path, writable: list[Path], act: Callable[[Path], int]) -> int:
    """`act`'s exit status, run where only `work` and `writable` are written for real; `act` is
    told the run's own folder, which goes with it."""
    work.mkdir(parents=True, exist_ok=True)
    for stale in work.glob(f"{PREFIX}*"):
        if _abandoned(stale):
            _remove(stale)
    folder = work / f"{PREFIX}{os.getpid()}"
    folder.mkdir()
    with _held(folder):
        parent = os.getpid()
        child = os.fork()
        if child == 0:
            os._exit(_child(parent, folder, [work, *writable], act))
        try:
            return _wait(child)
        finally:
            _remove(folder)


def _child(parent: int, folder: Path, writable: list[Path], act: Callable[[Path], int]) -> int:
    def stop(_signal: int, _frame: FrameType | None) -> None:
        raise SystemExit(128 + signal.SIGTERM)

    signal.signal(signal.SIGTERM, stop)
    _libc.prctl(PR_SET_PDEATHSIG, signal.SIGTERM)
    try:
        if os.getppid() != parent:
            return 1
        _enter(folder / "layers", Path.home(), writable)
        own_x_sockets(folder / "x11")
        return act(folder)
    except SystemExit as ended:
        if isinstance(ended.code, str):
            print(ended.code, file=sys.stderr)
        return ended.code if isinstance(ended.code, int) else int(ended.code is not None)
    except KeyboardInterrupt:
        return 128 + signal.SIGINT
    except BaseException:
        sys.excepthook(*sys.exc_info())
        return 1
    finally:
        sys.stdout.flush()
        sys.stderr.flush()


def _wait(child: int) -> int:
    """The child's exit status; a stop asked of this process is passed on to it."""
    before = {
        number: signal.signal(number, lambda *_: os.kill(child, signal.SIGTERM))
        for number in (signal.SIGTERM, signal.SIGINT, signal.SIGHUP)
    }
    try:
        return abs(os.waitstatus_to_exitcode(os.waitpid(child, 0)[1]))
    finally:
        for number, handler in before.items():
            signal.signal(number, handler)


def _mount(source: str, target: str, kind: str | None, flags: int, options: str | None) -> None:
    words = [None if word is None else os.fsencode(word) for word in (source, target, kind)]
    if _libc.mount(*words, ctypes.c_ulong(flags), options and os.fsencode(options)) != 0:
        error = ctypes.get_errno()
        raise OSError(error, f"mount {kind or 'bind'}: {os.strerror(error)}", target)


def _enter(layers: Path, home: Path, writable: list[Path]) -> None:
    """Puts this process, and what it starts, into the view."""
    uid, gid = os.getuid(), os.getgid()
    os.unshare(os.CLONE_NEWUSER | os.CLONE_NEWNS)
    Path("/proc/self/setgroups").write_text("deny")
    Path("/proc/self/uid_map").write_text(f"{uid} {uid} 1")
    Path("/proc/self/gid_map").write_text(f"{gid} {gid} 1")
    _mount("none", "/", None, MS_REC | MS_PRIVATE, None)
    home = home.resolve()
    writable = [path.resolve() for path in writable]
    # Reached from before the home is read-only, so a mount of them is not.
    handles = [os.open(path, os.O_PATH) for path in writable]
    mounts = _mounts()
    drives = _drives(mounts)
    folders = sorted(path for path in home.iterdir() if path.is_dir() and not path.is_symlink())
    folders = [path for path in folders if path.stat().st_uid == uid]
    holding = {path for path in drives if any(kept.is_relative_to(path) for kept in writable)}
    for path in (home, *holding):
        _read_only(path)
    for path, handle in zip(writable, handles, strict=True):
        _mount(f"/proc/self/fd/{handle}", str(path), None, MS_BIND, None)
        os.close(handle)
    for path in (*drives, *folders):
        if not any(kept.is_relative_to(path) for kept in writable):
            _keep_apart(path, mounts, layers)
    os.chdir(Path.cwd())


def own_x_sockets(own: Path) -> None:
    """An X server refuses a socket folder that is neither root's nor its user's, and root's looks
    like nobody's in here."""
    if X_SOCKETS.is_dir():
        own.mkdir()
        own.chmod(0o1777)
        _mount(str(own), str(X_SOCKETS), None, MS_BIND, None)


def _mounts() -> list[Path]:
    lines = Path("/proc/self/mountinfo").read_text().splitlines()
    targets = {line.split()[4].encode().decode("unicode_escape") for line in lines}
    return [Path(target) for target in sorted(targets)]


def _drives(mounts: list[Path]) -> list[Path]:
    """The mounted drives games may lie on, without those mounted inside another."""
    found: list[Path] = []
    for path in mounts:
        inside = any(path.is_relative_to(drive) for drive in found)
        if str(path).startswith(DRIVES) and os.access(path, os.R_OK | os.X_OK) and not inside:
            found.append(path)
    return found


def _keep_apart(folder: Path, mounts: list[Path], layers: Path) -> None:
    """Overlays `folder`. One with a mount inside takes no overlay: it is read-only, and the
    folders in it are kept apart one by one."""
    if not any(path != folder and path.is_relative_to(folder) for path in mounts):
        _overlay(folder, layers)
        return
    _read_only(folder)
    for path in sorted(folder.iterdir()):
        if path.is_symlink() or not path.is_dir():
            continue
        if path in mounts or path.stat().st_uid == os.getuid():
            _keep_apart(path, mounts, layers)


def _read_only(folder: Path) -> None:
    _mount(str(folder), str(folder), None, MS_BIND | MS_REC, None)
    has = os.statvfs(folder).f_flag
    kept = sum(flag for stat, flag in KEPT_FLAGS if has & stat)
    _mount("none", str(folder), None, MS_REMOUNT | MS_BIND | MS_RDONLY | kept, None)


def _overlay(folder: Path, layers: Path) -> None:
    layer = layers / str(len(list(layers.iterdir())) if layers.is_dir() else 0)
    upper, scratch = layer / "upper", layer / "work"
    upper.mkdir(parents=True)
    scratch.mkdir()
    parts = {"lowerdir": folder, "upperdir": upper, "workdir": scratch}
    options = ",".join(f"{name}={_escaped(path)}" for name, path in parts.items())
    _mount("overlay", str(folder), "overlay", 0, f"{options},userxattr")


def _escaped(path: Path) -> str:
    return "".join(f"\\{letter}" if letter in "\\:," else letter for letter in str(path))


@contextmanager
def _held(folder: Path) -> Iterator[None]:
    """Marks the run's folder as in use while this process lives."""
    with (folder / "lock").open("w") as lock:
        fcntl.flock(lock, fcntl.LOCK_EX)
        yield


def _abandoned(folder: Path) -> bool:
    try:
        with (folder / "lock").open() as lock:
            fcntl.flock(lock, fcntl.LOCK_EX | fcntl.LOCK_NB)
    except FileNotFoundError:
        return True
    except BlockingIOError:
        return False
    return True


def _inside(folder: Path) -> list[int]:
    """The processes whose view keeps its writes in `folder`."""
    found = []
    mark = f"upperdir={_escaped(folder)}/"
    for process in Path("/proc").glob("[0-9]*"):
        try:
            if mark in (process / "mountinfo").read_text():
                found.append(int(process.name))
        except OSError:
            continue
    return found


def _remove(folder: Path) -> None:
    """Ends what the run left running, then removes its folder."""
    for number in (signal.SIGTERM, signal.SIGKILL):
        until = time.monotonic() + END_SECONDS
        for pid in _inside(folder):
            try:
                os.kill(pid, number)
            except ProcessLookupError:
                continue
        while _inside(folder) and time.monotonic() < until:
            time.sleep(0.1)

    def opened(function: Callable[[str], object], path: str, _error: BaseException) -> None:
        # An overlay's own work folder has no permissions at all.
        Path(path).chmod(0o700)
        if function in (os.open, os.scandir):
            shutil.rmtree(path)
        else:
            function(path)

    shutil.rmtree(folder, onexc=opened)
