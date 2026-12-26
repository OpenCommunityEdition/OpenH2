"""Build the shared SDL3 library and select Vulkan headers for the x86 host."""

import os
import subprocess
import sys
from pathlib import Path


BUILD = Path(__file__).resolve().parents[2] / "build/port"


def source(name, repository, tag, revision):
    directory = BUILD / "source" / name
    if not directory.exists():
        directory.parent.mkdir(parents=True, exist_ok=True)
        subprocess.run(["git", "clone", "--depth", "1", "--branch", tag,
                        f"https://github.com/{repository}.git", directory], check=True)
    git = ["git", "-C", directory]
    head = subprocess.check_output([*git, "rev-parse", "HEAD"], text=True).strip()
    if head != revision or subprocess.check_output([*git, "status", "--porcelain"]):
        raise SystemExit(f"Expected a clean {name} checkout at {revision} in {directory}")
    return directory


def make(output):
    sdl = source("SDL", "libsdl-org/SDL", "release-3.4.22", "4efb4a0d95e8187a77f2574d197e6843e483c5bf")
    vulkan = source("Vulkan-Headers", "KhronosGroup/Vulkan-Headers", "v1.4.370",
                    "ca4ece43971296ea761ab4d80425b2bdc142db71")
    build = output / "sdl"
    options = ["-DSDL_SHARED=ON", "-DSDL_STATIC=OFF", "-DSDL_TEST_LIBRARY=OFF",
               "-DSDL_TESTS=OFF", "-DSDL_EXAMPLES=OFF", "-DSDL_INSTALL=OFF"]
    env = os.environ.copy()
    if sys.platform == "win32":
        options += ["-A", "Win32"]
        library = build / "Release/SDL3.lib"
        runtime = build / "Release/SDL3.dll"
    else:
        env["PKG_CONFIG_LIBDIR"] = "/usr/lib/i386-linux-gnu/pkgconfig:/usr/share/pkgconfig"
        options += ["-DCMAKE_BUILD_TYPE=Release", "-DCMAKE_C_COMPILER=clang", "-DCMAKE_C_FLAGS=-m32",
                    "-DCMAKE_CXX_COMPILER=clang++", "-DCMAKE_CXX_FLAGS=-m32", "-DCMAKE_SHARED_LINKER_FLAGS=-fuse-ld=lld"]
        library = runtime = build / "libSDL3.so.0"
    subprocess.run(["cmake", "-S", sdl, "-B", build, *options], env=env, check=True)
    subprocess.run(["cmake", "--build", build, "--config", "Release", "--target", "SDL3-shared",
                    "--parallel", "6"], env=env, check=True)
    return sdl, vulkan, library, runtime
