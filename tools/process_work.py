"""Count other processes' user-space instructions retired, one second at a time, as run-end lines.

Opens one Linux perf counter (instructions, user space only) on every thread of each process whose
command line matches a pattern, threads that start later included at the next second, and writes
`[perf] <label>: p50 … p99 … max … insn/second, total … insn` per label, the form perf_compare.py
reads. Standard library only, so it runs where the project's environment is not installed (the
second machine's system Python): `python3 -I tools/process_work.py …`. Needs the processes' owner
and kernel.perf_event_paranoid at 2 or below.
"""

import argparse
import ctypes
import os
import re
import struct
import sys
import time
from pathlib import Path

PERF_EVENT_OPEN = {"x86_64": 298, "aarch64": 241}
PERF_TYPE_HARDWARE = 0
PERF_COUNT_HW_INSTRUCTIONS = 1
# disabled 0, exclude_kernel bit 5, exclude_hv bit 6
EXCLUDE_KERNEL_AND_HV = (1 << 5) | (1 << 6)
ATTR_SIZE = 64
PERF_FLAG_FD_CLOEXEC = 8


def open_counter(libc: ctypes.CDLL, number: int, tid: int) -> int:
    attr = struct.pack(
        "IIQQQQQ",
        PERF_TYPE_HARDWARE,
        ATTR_SIZE,
        PERF_COUNT_HW_INSTRUCTIONS,
        0,
        0,
        0,
        EXCLUDE_KERNEL_AND_HV,
    ).ljust(ATTR_SIZE, b"\0")
    buffer = ctypes.create_string_buffer(attr, ATTR_SIZE)
    fd = libc.syscall(number, buffer, tid, -1, -1, PERF_FLAG_FD_CLOEXEC)
    if fd < 0:
        raise OSError(ctypes.get_errno(), f"perf_event_open on thread {tid}")
    return fd


def command_line(pid: int) -> str:
    try:
        raw = Path(f"/proc/{pid}/cmdline").read_bytes()
        return raw.replace(b"\0", b" ").decode(errors="replace")
    except OSError:
        return ""


def matching(patterns: list[tuple[str, re.Pattern[str]]]) -> dict[int, str]:
    """pid -> the first label whose pattern its command line matches."""
    found: dict[int, str] = {}
    for entry in Path("/proc").iterdir():
        if not entry.name.isdigit() or int(entry.name) == os.getpid():
            continue
        line = command_line(int(entry.name))
        for label, pattern in patterns:
            if line and pattern.search(line):
                found[int(entry.name)] = label
                break
    return found


def threads(pid: int) -> list[int]:
    try:
        return [int(task.name) for task in Path(f"/proc/{pid}/task").iterdir()]
    except OSError:
        return []


def percentile(values: list[int], fraction: float) -> int:
    ordered = sorted(values)
    return ordered[min(len(ordered) - 1, int(fraction * len(ordered)))] if ordered else 0


def main() -> int:
    parser = argparse.ArgumentParser(description=__doc__.split("\n\n")[0])
    parser.add_argument(
        "--process",
        action="append",
        required=True,
        metavar="LABEL=REGEX",
        help="a label and a regular expression its processes' command lines match; repeatable, "
        "the first match wins",
    )
    parser.add_argument("--seconds", type=int, default=30, help="how long to count (default 30)")
    parser.add_argument("--name", default="process work", help="the run-end header's name")
    args = parser.parse_args()
    patterns = []
    for spec in args.process:
        label, _, expression = spec.partition("=")
        if not expression:
            parser.error(f"--process {spec}: LABEL=REGEX")
        patterns.append((label, re.compile(expression)))
    number = PERF_EVENT_OPEN.get(os.uname().machine)
    if number is None:
        print(f"no perf_event_open number for {os.uname().machine}", file=sys.stderr)
        return 2
    libc = ctypes.CDLL(None, use_errno=True)
    counters: dict[int, tuple[str, int]] = {}  # tid -> (label, fd)
    seen: dict[str, set[int]] = {label: set() for label, _ in patterns}
    last: dict[int, int] = {}
    per_second: dict[str, list[int]] = {label: [] for label, _ in patterns}
    for second in range(args.seconds + 1):
        for pid, label in matching(patterns).items():
            seen[label].add(pid)
            for tid in threads(pid):
                if tid not in counters:
                    try:
                        counters[tid] = (label, open_counter(libc, number, tid))
                    except OSError as error:
                        print(f"skipping thread {tid} of {label}: {error}", file=sys.stderr)
        sums = {label: 0 for label, _ in patterns}
        for tid, (label, fd) in list(counters.items()):
            try:
                value = struct.unpack("Q", os.read(fd, 8))[0]
            except OSError:
                os.close(fd)
                del counters[tid]
                continue
            if tid in last and second > 0:
                sums[label] += value - last[tid]
            last[tid] = value
        if second > 0:
            for label, total in sums.items():
                per_second[label].append(total)
        if second < args.seconds:
            time.sleep(1)
    for label, pids in seen.items():
        print(f"{label}: processes {' '.join(map(str, sorted(pids))) or 'none'}")
    print(f"[perf] {args.name} run-end: {args.seconds} seconds, user instructions retired")
    for label, values in per_second.items():
        print(
            f"[perf] {label}: p50 {percentile(values, 0.5)} p99 {percentile(values, 0.99)} "
            f"max {max(values, default=0)} insn/second, total {sum(values)} insn"
        )
    return 0


if __name__ == "__main__":
    sys.exit(main())
