#!/usr/bin/env python3
"""Build and run the asset-free x86 probe with the native port toolchain."""

import contextlib
import os
import shutil
import struct
import subprocess
import sys
import tempfile
from pathlib import Path


def check_runner_space(growth_mib, directory=None):
    """Check the isolated GitHub runner before a replay or allocator trial."""
    if os.environ.get("GITHUB_ACTIONS") != "true":
        return
    # Each job gets a fresh host. The replay and benchmark run sequentially.
    growth = growth_mib << 20
    used = 0 if directory is None else sum(p.stat().st_size for p in directory.rglob("*") if p.is_file())
    if used + growth >= (5 << 30):
        raise SystemExit("Benchmark output would reach 5 GiB")
    volumes = {Path.home(), Path.cwd(), Path(tempfile.gettempdir())}
    if sys.platform == "win32":
        volumes.add(Path(os.environ["SystemRoot"]).anchor)
    for path in volumes:
        free = shutil.disk_usage(path).free
        if free - growth < (50 << 30):
            raise SystemExit(f"Need 50 GiB free after {growth_mib} MiB of temporary files, "
                             f"found {free / 2**30:.2f} GiB at {path}")


def check_image(path, platform):
    # A four-byte pointer alone cannot distinguish x86 from other 32-bit targets.
    image = path.read_bytes()
    if platform == "win32":
        if image[:2] != b"MZ" or len(image) < 64:
            raise SystemExit("Missing DOS header")
        pe = struct.unpack_from("<I", image, 0x3C)[0]
        if pe + 26 > len(image):
            raise SystemExit("Missing PE header")
        signature, machine, magic = struct.unpack_from("<4sH18xH", image, pe)
        if signature != b"PE\0\0" or machine != 0x014C or magic != 0x010B:
            raise SystemExit("Expected PE32 for IMAGE_FILE_MACHINE_I386")
        print("Verified PE32 (i386)", flush=True)
    else:
        if len(image) < 20:
            raise SystemExit("Missing ELF header")
        signature, elf_class, encoding, machine = struct.unpack_from("<4sBB12xH", image)
        if signature != b"\x7fELF" or elf_class != 1 or encoding != 1 or machine != 3:
            raise SystemExit("Expected little-endian ELF32 for EM_386")
        print("Verified ELF32 (i386)", flush=True)


def _section(revision, path, start, end):
    source = Path(__file__).resolve().parents[2] / "versions" / revision / "source"
    text = (source / path).read_text(encoding="utf-8")
    first = text.index(start)
    return text[first:text.index(end, first) + len(end)]


def tu_section(path, start, end="\n}"):
    """Isolate an original TU definition for an asset-free x86 probe."""
    return _section("02.09.27.09809_TU1.5", path, start, end)


def sep27_section(path, start, end):
    """Isolate a September definition for code verification only."""
    return _section("02.09.27.09809", path, start, end)


def xbox_cpp_flags():
    """Allow Xbox enum declarations and dependent base lookup on Linux."""
    flags = ["-fno-operator-names", "-fdelayed-template-parsing"]
    if sys.platform == "linux":
        # Retain Clang's GNU version macros for Linux system headers.
        flags += ["-fms-compatibility", "-fms-compatibility-version=19.30", "-fgnuc-version=4.2.1"]
    return flags


def compiler():
    if sys.platform == "win32":
        return ["clang++", "--target=i686-pc-windows-msvc"]
    if sys.platform == "linux":
        return ["clang++", "-m32"]
    raise SystemExit("Run on Windows or Linux")


def sanitizer_flags():
    # Keep the probe's own assertions active, including its calls into TU.
    flags = ["-O2", "-fno-omit-frame-pointer"]
    if sys.platform == "win32":
        # The Windows LLVM archive has no i686 sanitizer runtime.
        return [*flags, "-fsanitize=undefined", "-fsanitize-trap=undefined"]
    return [*flags, "-fsanitize=address,undefined", "-fno-sanitize-recover=all"]


def run_probe(code, *args, sources=(), includes=(), ms_extensions=False):
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory) / "probe.cpp"
        source.write_text(code, encoding="utf-8")
        exe = source.with_suffix(".exe" if sys.platform == "win32" else "")
        flags = [f"-I{path}" for path in includes]
        flags.extend(["-iquote", Path(__file__).resolve().parents[1] / "tests"])
        if os.environ.get("OPENH2_TEST_SANITIZERS") == "1":
            flags.extend(sanitizer_flags())
            flags.append("-DOPENH2_TEST_NO_ASSERTS")
        if ms_extensions:
            flags.append("-fms-extensions")
        subprocess.run([*compiler(), "-std=c++17", "-fuse-ld=lld", *flags, source, *sources, "-o", exe],
                       check=True)
        with contextlib.redirect_stdout(sys.stderr):
            check_image(exe, sys.platform)
        return subprocess.check_output([exe, *args], text=True)


def main():
    source = Path(__file__).resolve().with_suffix(".cpp")
    with tempfile.TemporaryDirectory() as directory:
        obj = Path(directory) / "probe.o"
        exe = Path(directory) / ("probe.exe" if sys.platform == "win32" else "probe")
        command = compiler()
        subprocess.run([*command, "--version"], check=True)
        subprocess.run([*command, "-std=c++17", "-c", source, "-o", obj], check=True)
        subprocess.run([*command, "-fuse-ld=lld", obj, "-o", exe], check=True)
        check_image(exe, sys.platform)
        subprocess.run([exe], check=True)


if __name__ == "__main__":
    main()
