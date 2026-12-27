#!/usr/bin/env python3
"""Stage the HostX86/TargetX64 MSVC 14.16.27049 or 27051 compiler for wibo 1.3.0.

Run python tools/mcc_wibo/setup.py [27049|27051] from the repository root.
Needs i686-w64-mingw32-gcc, i686-w64-mingw32-g++ and Boost headers
(including boost/uuid/detail/md5.hpp under /usr/include). Use a dedicated
directory under ignored build/. Do not distribute the output.

The resulting compiler supports the default C++ /c /O2 path, without a PDB
or precompiled headers. Give every invocation a fresh TMPDIR, TMP and TEMP,
and set WIBO_PATH to the absolute path of the output directory.
"""

import argparse
import hashlib
import shutil
import struct
import subprocess
from pathlib import Path

HERE = Path(__file__).resolve().parent
# The import layout is specific to these HostX86 tools. Check the files we adapt as a set.
INPUTS = ("cl.exe", "c1xx.dll", "c2.dll", "vcruntime140.dll", "1033/clui.dll")
DIGESTS = {
    "27049": "b3c75f7d1fb9dcb6e8aaf3a0af7100fc75dd3644a82d05ae7b618650c58b6bc0",
    "27051": "0c7cbd56b192ab6d2204f5684b59df9c530aa1f901d18874da5dba05daa2f475",
}


def stage(source, out, name, symbols):
    """Keep all original IAT slots. Split the import list at each shimmed function."""
    d = bytearray((source / name).read_bytes())
    pe, = struct.unpack_from("<I", d, 60)
    count, = struct.unpack_from("<H", d, pe + 6)
    sec = pe + 24 + 224 + 40 * 2
    vsz, va, raw, off = struct.unpack_from("<4I", d, sec + 8)
    if d[sec:sec + 6] != b".idata" or vsz > raw:
        raise ValueError(f"Unexpected {name} import section")

    def pos(a):
        return a - va + off

    desc, size = struct.unpack_from("<II", d, pe + 24 + 104)
    table = bytearray()
    aux = bytearray(b"ntdir.dll\0\0\0")
    shim = va + raw
    found = set()
    for i in range(pos(desc), pos(desc) + size - 20, 20):
        it, _, _, lib, iat = struct.unpack_from("<5I", d, i)
        dll = d[pos(lib):d.index(0, pos(lib))].lower()
        if dll == b"ntdll.dll":
            lib = shim
        if dll == b"kernel32.dll" or dll.startswith(b"api-ms-win-crt-runtime"):
            j = 0
            while True:
                ref, = struct.unpack_from("<I", d, pos(it) + j * 4)
                if not ref:
                    break
                fn = d[pos(ref) + 2:d.index(0, pos(ref) + 2)].decode()
                if fn in symbols:
                    found.add(fn)
                    if j:
                        table += struct.pack("<5I", it, 0, 0, lib, iat)
                    struct.pack_into("<I", d, pos(it) + 4 * j, 0)
                    table += struct.pack("<5I", shim + len(aux), 0, 0, shim, iat + 4 * j)
                    aux += struct.pack("<2I", ref, 0)
                    it += 4 * (j + 1)
                    iat += 4 * (j + 1)
                    j = 0
                else:
                    j += 1
        table += struct.pack("<5I", it, 0, 0, lib, iat)
    if symbols != found:
        raise ValueError(f"Unexpected imports in {name}: missing {symbols - found}")

    if symbols:
        table += bytes(20)
        struct.pack_into("<II", d, pe + 24 + 104, shim + len(aux), len(table))
        blob = aux + table
        blob += bytes(-len(blob) % 512)
        struct.pack_into("<I", d, sec + 8, raw + len(blob))
        struct.pack_into("<I", d, sec + 16, raw + len(blob))
        for index in range(3, count):
            at = sec + 40 * (index - 2)
            rva, = struct.unpack_from("<I", d, at + 12)
            if va + raw + len(blob) > rva:
                raise ValueError(f"Insufficient import space in {name}")
            old, = struct.unpack_from("<I", d, at + 20)
            struct.pack_into("<I", d, at + 20, old + len(blob))
        d[off + raw:off + raw] = blob

    # wibo exits on the C++ exception triggered by the missing VCTIP telemetry pipe.
    for build in (27049, 27051):
        pipe = rf"\\.\pipe\VCTIP_14.16.{build}.0_PIPE".encode("utf-16le")
        d = d.replace(pipe, r"Z:\dev\null".encode("utf-16le").ljust(len(pipe), b"\0"))
    (out / name).write_bytes(d)


def setup(source, out):
    if source.resolve() == out.resolve():
        raise ValueError("Use a separate staging directory")
    (out / "1033").mkdir(parents=True, exist_ok=True)
    for name in ("msvcp140.dll", "mspdb140.dll", "mspdbcore.dll", "mspdbst.dll"):
        shutil.copyfile(source / name, out / name)

    # clui is resource-only and has no relocations. wibo's runtime occupies its preferred base.
    ui = bytearray((source / "1033/clui.dll").read_bytes())
    pe, = struct.unpack_from("<I", ui, 60)
    if struct.unpack_from("<I", ui, pe + 24 + 16)[0]:
        raise ValueError("Expected resource-only clui.dll")
    struct.pack_into("<I", ui, pe + 24 + 28, 0x42000000)
    (out / "1033/clui.dll").write_bytes(ui)

    stage(source, out, "cl.exe", set())
    stage(source, out, "c1xx.dll", {"GetFileInformationByHandleEx"})
    stage(source, out, "c2.dll", {"QueryDepthSList", "_beginthreadex", "_endthreadex"})
    stage(source, out, "vcruntime140.dll", {"InterlockedFlushSList"})

    cc, cxx = "i686-w64-mingw32-gcc", "i686-w64-mingw32-g++"
    dll = ["-nostdlib", "-shared", "-Os", "-Wl,--kill-at,--entry,0,--export-all-symbols"]

    def run(*args):
        subprocess.run(args, check=True, cwd=out)

    run(cc, *dll, "-o", "ntdir.dll", HERE / "nt.c", HERE / "nt.def", "-lkernel32")
    run(cc, "-nostdlib", "-shared", "-Os", "-Wl,--kill-at,--entry,0", "-o", "oleaut32.dll",
        HERE / "ole.c", HERE / "ole.def")
    run(cc, "-Os", "-c", HERE / "etw.c", "-o", "etw.o")
    run(cxx, "-std=c++17", "-fno-exceptions", "-fno-rtti", "-idirafter", "/usr/include", *dll,
        "-o", "advapi32.dll", "etw.o", HERE / "hash.cpp", HERE / "hash.def", "-lkernel32", "-lmsvcrt")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("build", choices=DIGESTS, nargs="?", default="27051")
    version = parser.parse_args().build
    source = Path(f"build/compilers/vc141-14.16.{version}/bin")
    output = Path(f"build/mcc_release/wibo-{version}")
    if not all((source / name).is_file() for name in INPUTS):
        parser.error(f"Missing compiler files under {source}. See docs/mcc_2023.md")
    if hashlib.sha256(b"".join((source / name).read_bytes() for name in INPUTS)).hexdigest() != DIGESTS[version]:
        parser.error(f"Unexpected HostX86 compiler files in {source}")
    setup(source, output)
    print(f"Prepared {output}/cl.exe for wibo")
