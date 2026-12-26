"""Exercise native startup with synthetic DVDs only. Run after building the host."""

import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from test_retail_inventory import InventoryTests, SECTOR, fixture


def check(exe, path, expected, *options, video="dummy"):
    result = subprocess.run([exe, *options, path], cwd=path.parent, timeout=20,
                            env=dict(os.environ, SDL_VIDEO_DRIVER=video, SDL_AUDIO_DRIVER="dummy"),
                            capture_output=True, text=True, errors="replace")
    if result.returncode != expected:
        raise RuntimeError((options, expected, result.returncode, result.stdout, result.stderr))
    if video != "dummy":
        if "Desktop host failed: " not in result.stderr or "Read-only DVD" not in result.stdout:
            raise RuntimeError((result.stdout, result.stderr))
    elif expected:
        if "Desktop host failed: " not in result.stderr or "Read-only DVD" in result.stdout:
            raise RuntimeError((result.stdout, result.stderr))
    else:
        for message in ("Read-only DVD: 5 files, 4 caches, 2 shared references",
                        "Verified offline profiles, guests, sign-out and service loss"):
            if result.stdout.count(message) != 2:
                raise RuntimeError(result.stdout)


def run(exe, directory):
    path = directory / "disc 読取.iso"
    check(exe, path, 1, "--devices", "--image")
    check(exe, directory, 1, "--check-disc")
    image = fixture()
    path.write_bytes(image)
    path.chmod(0o444)
    try:
        check(exe, path, 0, "--check-disc")
        check(exe, path, 1, "--devices", "--image", video="openh2_missing_driver")
        check(exe, path, 0, "--devices", "--image")
    finally:
        path.chmod(0o600)
    if path.read_bytes() != image:
        raise RuntimeError("Host changed the image")

    for invalid, reason in InventoryTests.invalid_images():
        path.write_bytes(invalid)
        try:
            check(exe, path, 1, "--check-disc")
        except RuntimeError as exc:
            raise RuntimeError(reason) from exc

    for sector, offset, value in (
        (32, SECTOR - 1, b"!"), (33, 4, b"\x20"), (33, 4, b"\x22"),
        (33, 13, b"\x02.."), (34, 14, b":"), (34, 14, b"\0"),
        (34, 64 + 13, b"\x0cMAINMENU.MAP"), (34, 0, b"\xff\xff"),
        (35, 0x118, b"\xff\xff\x00\x00"), (42, 20, b"\xff\xff\xff\x7f"),
    ):
        invalid = image.copy()
        start = sector * SECTOR + offset
        invalid[start:start + len(value)] = value
        path.write_bytes(invalid)
        check(exe, path, 1, "--check-disc")
    for length in (0, 32 * SECTOR + 20, len(image) - 1):
        path.write_bytes(image[:length])
        check(exe, path, 1, "--check-disc")

    if sys.platform == "linux":
        # A sparse full DVD tests 64-bit seeks on the 32-bit Linux runner.
        base = 0x18300000
        sector = 0x200001
        struct.pack_into("<I", image, 34 * SECTOR + 4, sector)
        with path.open("wb") as stream:
            stream.seek(base)
            stream.write(image)
            stream.seek(base + sector * SECTOR)
            stream.write(image[36 * SECTOR:38 * SECTOR])
        check(exe, path, 0, "--check-disc")
        print("Verified DVD reads above 4 GiB")


if __name__ == "__main__":
    with tempfile.TemporaryDirectory() as root:
        run(Path(sys.argv[1]).resolve(), Path(root).resolve())
    print("Verified offline DVD startup, rejection, read-only access and restart")
