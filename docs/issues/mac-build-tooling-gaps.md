---
id: 128
title: Gaps in building openSU on a Mac
status: wontfix
created: 2026-12-01
updated: 2026-12-10
---

# Gaps in building openSU on a Mac

Reported by the Mac session (2026-12-01, Mac), building 46dbf0a8:

- `tools.check deps` needs Rust for librashader; its refusal names only `dnf` and `rustup`, not
  `brew install rust`.
- `docs/guide/building.md` goes from `deps` to `build`, but `build` refuses a tree that is not
  configured; `configure` is missing from the sequence.

Reported by the Mac session (2026-12-01, Mac), configuring 68b40ef7 in a `build/check` from before
it: configure stopped with "openSU needs libcrypto (OpenSSL 3)". The cache named the new
triplet `arm64-osx-opensu`, but `OPENSSL_CRYPTO_LIBRARY`, `OPENSSL_INCLUDE_DIR` and
`pkgcfg_lib__OPENSSL_crypto` still pointed into `vcpkg_installed/arm64-osx-opensu`, which vcpkg's
install step did not touch. Deleting `build/check` fixed it; a Windows tree from before the rename
would meet the same.

Fixed 2026-12-01: `tools/check/cmake.py` `configure` compares the tree's cached `CMAKE_PREFIX_PATH` and
`VCPKG_TARGET_TRIPLET` with the ones it passes and starts the cache afresh (`--fresh`) when either
moved. Shown on fedora with `build/agent`'s cache pointed at an old `opensu-thirdparty` prefix: the
step printed the move and configured against the current prefix.

## Abandoned

The user, 2026-12-10, on Fedora (relayed by the fedora session): Mac work is abandoned.
Nothing further is done here.
