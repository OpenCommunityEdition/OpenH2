#!/usr/bin/env python3
"""Run GuvenHuso's pinned Step 8 mixer tests and measure four isolated impulses."""

import argparse
import contextlib
import hashlib
import io
import json
import math
import subprocess
import sys
import tempfile
import zipfile
from pathlib import Path

from check_x86 import check_image, compiler


ARCHIVE_SHA256 = "5ded96963b605d0f274beda0bebf34c934b5017c2523e9a943069e9427fb5eb3"
ARCHIVE_BYTES = 11153100
SOURCES = ("src/audio/mixer.cpp", "src/audio/mixer.h", "tests/audio/test_mixer.cpp", "tests/test_port.h")


def measure(exe, direction):
    # A new process resets the mixer, including its one-block lookahead.
    def capture():
        return subprocess.check_output([exe, direction], cwd=exe.parent, text=True, timeout=30)

    data = capture()
    if data != capture():
        raise ValueError(f"{direction} was not repeatable")
    samples = [tuple(map(float, line.split())) for line in data.splitlines()]
    if len(samples) != 4096 or any(len(row) != 2 or not all(map(math.isfinite, row)) for row in samples):
        raise ValueError(f"invalid stereo capture for {direction}")
    return samples


def probe(path):
    # Check the exact bytes we will compile, before opening any archive member.
    with path.open("rb") as stream:
        data = stream.read(ARCHIVE_BYTES + 1)
        if len(data) != ARCHIVE_BYTES or hashlib.sha256(data).hexdigest() != ARCHIVE_SHA256:
            raise ValueError("expected the reviewed Step 8 archive")

    with tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        with zipfile.ZipFile(io.BytesIO(data)) as archive:
            for name in SOURCES:
                target = root / name
                target.parent.mkdir(parents=True, exist_ok=True)
                target.write_bytes(archive.read("OpenH2/port/" + name))

        exe = root / ("probe.exe" if sys.platform == "win32" else "probe")
        subprocess.run([*compiler(), "-std=c++17", "-O2", "-msse2", "-fuse-ld=lld",
                        "-Isrc/audio", "-Itests", Path(__file__).with_name("step8_mixer_probe.cpp").resolve(),
                        "src/audio/mixer.cpp", "tests/audio/test_mixer.cpp", "-o", exe],
                       cwd=root, check=True, timeout=120)
        with contextlib.redirect_stdout(sys.stderr):
            check_image(exe, sys.platform)
        checks = subprocess.check_output([exe], cwd=root, text=True, timeout=30).strip()
        captures = {name: measure(exe, name) for name in ("front", "back", "above", "right")}

    return dict(archive_sha256=ARCHIVE_SHA256, platform=sys.platform, checks=checks, impulses=summarize(captures))


def summarize(captures):
    report = {}
    for name, samples in captures.items():
        active = [i for i, (left, right) in enumerate(samples) if left or right]
        if not active:
            raise ValueError(f"{name} was silent")
        report[name] = dict(first_frame=active[0], nonzero_frames=len(active), first_pair=samples[active[0]],
                            identical_to_front=samples == captures["front"])
    if captures["front"] == captures["right"]:
        raise ValueError("lateral control produced no difference")
    return report


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("archive", type=Path)
    try:
        print(json.dumps(probe(parser.parse_args().archive), indent=2))
    except (OSError, ValueError, subprocess.SubprocessError) as error:
        parser.exit(1, f"Step 8 audio probe failed: {error}\n")
