import struct
import zipfile

import pytest

from tools.package.android import bundle, config, contents


def library(alignment: int) -> bytes:
    header = bytearray(64)
    header[:6] = b"\x7fELF\x02\x01"
    struct.pack_into("<Q", header, 32, 64)
    struct.pack_into("<HH", header, 54, 56, 1)
    segment = bytearray(56)
    struct.pack_into("<I", segment, 0, contents.PT_LOAD)
    struct.pack_into("<Q", segment, 48, alignment)
    return bytes(header + segment)


def written(
    path, *, manifest: str, alignment: int = contents.PAGE, skip: str = "", extra: str = ""
):
    with zipfile.ZipFile(path, "w") as archive:
        for abi in config.ABIS:
            for name in contents.LIBRARIES:
                if name != skip:
                    archive.writestr(f"base/lib/{abi}/{name}", library(alignment))
        for asset in contents.ASSETS:
            archive.writestr(f"base/{asset}", "x")
        archive.writestr(bundle.MANIFEST, manifest)
        if extra:
            archive.writestr(extra, library(alignment))
    return zipfile.ZipFile(path)


GOOD = " ".join(bundle.REQUIRED)


def test_a_whole_bundle_passes(tmp_path):
    with written(tmp_path / "a.aab", manifest=GOOD) as archive:
        contents.require(archive, contents.LIBRARIES, "base/")
        bundle.require_no_runner(archive)
        bundle.require_manifest(archive)


def test_the_symbols_of_its_libraries_pass(tmp_path):
    symbols = f"{bundle.SYMBOLS}arm64-v8a/libmain.so.sym"
    with written(tmp_path / "a.aab", manifest=GOOD, extra=symbols) as archive:
        bundle.require_no_runner(archive)


def test_a_missing_library_is_refused(tmp_path):
    with (
        written(tmp_path / "a.aab", manifest=GOOD, skip="libSDL3.so") as archive,
        pytest.raises(SystemExit, match=r"lacks .*libSDL3\.so"),
    ):
        contents.require(archive, contents.LIBRARIES, "base/")


def test_a_library_for_4k_pages_is_refused(tmp_path):
    with (
        written(tmp_path / "a.aab", manifest=GOOD, alignment=4096) as archive,
        pytest.raises(SystemExit, match="16 KB") as refused,
    ):
        contents.require(archive, contents.LIBRARIES, "base/")
    assert "arm64-v8a" in str(refused.value)
    assert "armeabi-v7a" not in str(refused.value), "a 32-bit Android has no such pages"


@pytest.mark.parametrize(
    "extra",
    [
        "base/lib/arm64-v8a/libopensu-retro.so",
        "base/assets/opensu/cores/mgba_libretro",
        "base/lib/arm64-v8a/libmain.so.sym",
        f"{bundle.SYMBOLS}arm64-v8a/libopensu-retro.so.sym",
    ],
)
def test_a_bundle_that_can_run_a_core_is_refused(tmp_path, extra):
    with (
        written(tmp_path / "a.aab", manifest=GOOD, extra=extra) as archive,
        pytest.raises(SystemExit, match="holds " + extra),
    ):
        bundle.require_no_runner(archive)


@pytest.mark.parametrize("text", bundle.FORBIDDEN)
def test_a_forbidden_manifest_is_refused(tmp_path, text):
    with (
        written(tmp_path / "a.aab", manifest=f"{GOOD} {text}") as archive,
        pytest.raises(SystemExit, match=text),
    ):
        bundle.require_manifest(archive)


def test_a_manifest_no_tv_lists_is_refused(tmp_path):
    with (
        written(tmp_path / "a.aab", manifest="banner") as archive,
        pytest.raises(SystemExit, match="LEANBACK_LAUNCHER"),
    ):
        bundle.require_manifest(archive)


def test_the_signer_is_read_from_keytool():
    pair = ":".join(["AB"] * 32)
    assert bundle.signer_of(f"Certificate fingerprints:\n\t SHA256: {pair}\n") == "AB" * 32
    assert bundle.signer_of("Not a signed jar file") is None
