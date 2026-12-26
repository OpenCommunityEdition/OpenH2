#!/usr/bin/env python3
"""Build only the standalone OpenH2 desktop host for the current x86 platform."""

import argparse
import json
import shutil
import subprocess
import sys
from pathlib import Path

from tools.check_x86 import check_image, compiler
from tools.libraries import BUILD, make


PORT = Path(__file__).resolve().parent


def build():
    flags = [*compiler(), "-std=c++17", "-O2", "-msse2", "-Wall", "-Wextra", "-Werror", "-fuse-ld=lld"]
    windows = sys.platform == "win32"
    output = BUILD / ("windows" if windows else "linux")
    sdl, vulkan, library, runtime = make(output)
    check_image(runtime, sys.platform)
    flags.append("-Wl,/subsystem:console" if windows else "-Wl,-rpath,$ORIGIN")
    files = json.loads((PORT / "port.json").read_text(encoding="utf-8"))["host"]
    exe = output / ("desktop_host.exe" if windows else "desktop_host")
    subprocess.run([*flags, "-I", sdl / "include", "-I", vulkan / "include", "-I", "src",
                    *files, "tests/desktop_host.cpp", "tests/offline.cpp", library, "-o", exe], cwd=PORT, check=True)
    check_image(exe, sys.platform)
    shutil.copyfile(runtime, output / runtime.name)
    shutil.copyfile(sdl / "LICENSE.txt", output / "SDL3-LICENSE.txt")
    shutil.copytree(vulkan / "LICENSES", output / "Vulkan-Headers-LICENSES", dirs_exist_ok=True)
    print(exe)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("target", choices=["host"])
    parser.parse_args()
    build()
