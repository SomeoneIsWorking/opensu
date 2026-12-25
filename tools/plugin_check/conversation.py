"""One run of a plugin: requests to it and its lines back, each checked against the contract."""

import json
import queue
import subprocess
import threading
import time
from collections.abc import Callable
from dataclasses import dataclass, field

from tools.plugin_check.contract import Contract


class BrokenPlugin(Exception):
    """The plugin did something the contract does not allow."""


@dataclass
class Answer:
    result: dict | None = None
    error: dict | None = None
    progress: list[dict] = field(default_factory=list)
    questions: list[dict] = field(default_factory=list)


class Conversation:
    def __init__(self, command: list[str], contract: Contract, timeout: float) -> None:
        self._contract = contract
        self._timeout = timeout
        self._last_id = 0
        self._lines: queue.Queue[str | None] = queue.Queue()
        try:
            self._process = subprocess.Popen(
                command, stdin=subprocess.PIPE, stdout=subprocess.PIPE, text=True, encoding="utf-8"
            )
        except OSError as error:
            raise BrokenPlugin(f"{command[0]} does not start: {error.strerror}") from error
        self._reader = threading.Thread(target=self._read, daemon=True)
        self._reader.start()

    def _read(self) -> None:
        for line in self._process.stdout:
            self._lines.put(line)
        self._lines.put(None)

    def _say(self, line: dict) -> None:
        try:
            self._process.stdin.write(json.dumps(line) + "\n")
            self._process.stdin.flush()
        except BrokenPipeError as error:
            raise BrokenPlugin("it ended while openSU was talking to it") from error

    def ask(
        self,
        request: str,
        params: dict | None = None,
        reply: Callable[[dict], str | None] = lambda question: None,
        cancel_on_progress: bool = False,
        at_first_progress: Callable[[], None] = lambda: None,
    ) -> Answer:
        self._last_id += 1
        number = self._last_id
        self._say({"id": number, "request": request, "params": params or {}})
        answer = Answer()
        until = time.monotonic() + self._timeout
        while True:
            line = self._next(until, request)
            if line["id"] != number:
                raise BrokenPlugin(f"it answered request {line['id']} while {number} was open")
            if "progress" in line:
                answer.progress.append(line["progress"])
                if len(answer.progress) == 1:
                    at_first_progress()
                    if cancel_on_progress:
                        self._say({"cancel": number})
            elif "question" in line:
                answer.questions.append(line["question"])
                self._say({"id": number, "answer": reply(line["question"])})
            elif "error" in line:
                answer.error = line["error"]
                return answer
            else:
                answer.result = line["result"]
                faults = self._contract.result_faults(request, answer.result)
                if faults:
                    raise BrokenPlugin(f"its {request} result: {'; '.join(faults)}")
                return answer

    def _next(self, until: float, request: str) -> dict:
        try:
            text = self._lines.get(timeout=max(0.0, until - time.monotonic()))
        except queue.Empty:
            raise BrokenPlugin(f"{request} was not answered in {self._timeout:g} s") from None
        if text is None:
            raise BrokenPlugin(f"it ended while {request} was open")
        try:
            line = json.loads(text)
        except ValueError:
            raise BrokenPlugin(f"a line of its stdout is not JSON: {text[:200]!r}") from None
        faults = self._contract.line_faults(line)
        if faults:
            raise BrokenPlugin(f"{text.strip()[:200]}: {'; '.join(faults)}")
        return line

    def leave(self) -> None:
        """Closes its stdin, after which it has to end by itself with status 0."""
        self._process.stdin.close()
        try:
            status = self._process.wait(self._timeout)
        except subprocess.TimeoutExpired:
            raise BrokenPlugin("it did not end when its stdin closed") from None
        if status != 0:
            raise BrokenPlugin(f"it ended with status {status}")

    def close(self) -> None:
        if self._process.poll() is None:
            self._process.kill()
            self._process.wait()
