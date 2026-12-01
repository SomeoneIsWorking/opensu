# Gaps in building Painted Wall on a Mac

Status: open.

Reported by the Mac session (2026-12-01, Mac), building 46dbf0a8:

- `tools.check deps` needs Rust for librashader; its refusal names only `dnf` and `rustup`, not
  `brew install rust`.
- `docs/guide/building.md` goes from `deps` to `build`, but `build` refuses a tree that is not
  configured; `configure` is missing from the sequence.
