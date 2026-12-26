#!/usr/bin/env python3
"""Build and run the asset-free x86 probe with the native port toolchain."""

import struct
import subprocess
import sys
import tempfile
from pathlib import Path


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


def main():
    if sys.platform == "win32":
        target = "--target=i686-pc-windows-msvc"
    elif sys.platform == "linux":
        target = "-m32"
    else:
        raise SystemExit("Run on Windows or Linux")

    source = Path(__file__).resolve().with_suffix(".cpp")
    with tempfile.TemporaryDirectory() as directory:
        obj = Path(directory) / "probe.o"
        exe = Path(directory) / ("probe.exe" if sys.platform == "win32" else "probe")
        compiler = ["clang++", target]
        subprocess.run([*compiler, "--version"], check=True)
        subprocess.run([*compiler, "-std=c++17", "-c", source, "-o", obj], check=True)
        subprocess.run([*compiler, "-fuse-ld=lld", obj, "-o", exe], check=True)
        check_image(exe, sys.platform)
        subprocess.run([exe], check=True)


if __name__ == "__main__":
    main()
