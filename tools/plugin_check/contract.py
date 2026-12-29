"""A contract of JSON lines, as its schema in sdk/ states it."""

import json
from pathlib import Path

from jsonschema import Draft202012Validator

SDK = Path(__file__).resolve().parents[2] / "sdk"


class Contract:
    def __init__(self, sdk: str = "plugin", lines: str = "fromPlugin") -> None:
        schema = SDK / sdk / "contract.schema.json"
        self._schema = json.loads(schema.read_text(encoding="utf-8"))
        self._line = self._validator(f"#/$defs/{lines}")
        self._results = {
            name: self._validator(f"#/$defs/results/{name}")
            for name in self._schema["$defs"]["results"]
        }

    def _validator(self, ref: str) -> Draft202012Validator:
        return Draft202012Validator({"$defs": self._schema["$defs"], "$ref": ref})

    def line_faults(self, line: object) -> list[str]:
        return [self._told(fault) for fault in self._line.iter_errors(line)]

    def result_faults(self, request: str, result: object) -> list[str]:
        """Nothing for a request the contract does not have."""
        validator = self._results.get(request)
        return [self._told(fault) for fault in validator.iter_errors(result)] if validator else []

    @staticmethod
    def _told(fault) -> str:
        where = "/".join(str(part) for part in fault.absolute_path) or "the line"
        return f"{where}: {fault.message[:300]}"
