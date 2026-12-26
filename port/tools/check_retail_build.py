#!/usr/bin/env python3
"""Check sep27 build identifiers and the corresponding retail x86 decisions."""

import argparse
import contextlib
import json
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from check_x86 import check_image
from retail_inventory import ROOT, disc_files, executable_info, read_executable


STRINGS = ("02.09.27.09809", "02.09.15.09656", "02.09.27.09808", "02.09.27.09809a")
# Remote executable type, version and oldest compatible version.
CASES = [(kind, version, minimum) for kind in (3, 4) for version, minimum in
         ((9809, 9809), (9808, 9808), (9810, 9809), (9810, 9810))]


def profile_source():
    """Compile only the named sep27 definitions, without pulling in SDK headers."""
    source = ROOT / "versions/02.09.27.09809/source"

    def section(path, start, end):
        text = (source / path).read_text(encoding="utf-8")
        first = text.index(start)
        return text[first:text.index(end, first) + len(end)]

    network = "networking/network_utilities.cpp"
    return "\n".join([
        """
#include <cassert>
#include <cstdio>
#include <cstring>
#include <iostream>
#define match_assert(file, line, condition) assert(condition)
#define NUMBEROF(a) (sizeof(a) / sizeof(*(a)))
#define NONE (-1)
static_assert(sizeof(long) == 4 && sizeof(void *) == 4);
static struct { bool ignore_version_checking; } network_globals = {};
""",
        section("shell/shell.h", "#define BUILD_NUMBER", "\n"),
        section("shell/shell.h", "#define BUILD_STRING", "\n"),
        section("shell/shell.cpp", "struct s_compatible_build\n", "BUILD_STRING }\n};"),
        section("shell/shell.cpp", "bool shell_build_string_is_compatible(", "\n}"),
        section("networking/network_utilities.h", "enum e_network_executable_type", "\n};"),
        section("networking/messages/network_messages.h", "enum\n{\n\tk_network_protocol_version", "\n};"),
        section(network, "enum\n{\n\tk_bandwidth_profiler_period_msec", "\n};"),
        section(network, "void network_get_build_identifiers(", "\n}"),
        section(network, "bool network_build_is_compatible(", "\n}"),
        """
int main(int argc, char **argv)
{
	long executable_type;
	long executable_version;
	long compatible_version;

	network_get_build_identifiers(&executable_type, &executable_version, &compatible_version);
	printf("%d %ld %ld %ld\\n", k_network_protocol_version, executable_type, executable_version, compatible_version);
	for (int i = 1; i < argc; ++i)
		printf("%d\\n", shell_build_string_is_compatible(argv[i]));
	while (std::cin >> executable_type >> executable_version >> compatible_version)
		printf("%d\\n", network_build_is_compatible(executable_type, executable_version, compatible_version));
	return 0;
}
"""])


def profile_results():
    with tempfile.TemporaryDirectory() as directory:
        source = Path(directory) / "profile.cpp"
        source.write_text(profile_source(), encoding="utf-8")
        windows = sys.platform == "win32"
        exe = source.with_suffix(".exe" if windows else "")
        target = "--target=i686-pc-windows-msvc" if windows else "-m32"
        subprocess.run(["clang++", target, "-std=c++17", "-fuse-ld=lld", source, "-o", exe], check=True)
        with contextlib.redirect_stdout(sys.stderr):
            check_image(exe, sys.platform)
        inputs = "".join(f"{kind} {version} {minimum}\n" for kind, version, minimum in CASES)
        output = subprocess.check_output([exe, *STRINGS], text=True, input=inputs)
        return list(map(int, output.split()))


def shipping_results(path):
    with path.open("rb") as stream:
        _, files = disc_files(stream, stream.seek(0, os.SEEK_END))
        data = read_executable(stream, files)
    if not executable_info(data)["matches_reference"]:
        raise ValueError("default.xbe differs from the audited revision, addresses unverified")

    import unicorn as uc
    from unicorn import x86_const as x86

    cpu = uc.Uc(uc.UC_ARCH_X86, uc.UC_MODE_32)
    base, _, size = struct.unpack_from("<III", data, 0x104)
    count, table = struct.unpack_from("<II", data, 0x11C)
    cpu.mem_map(base, (size + 4095) & ~4095)
    for index in range(count):
        address, _, raw, length = struct.unpack_from("<4I", data, table - base + 56 * index + 4)
        if length:
            cpu.mem_write(address, data[raw:raw + length])
    scratch, stack = 0x1000000, 0x1001000
    cpu.mem_map(scratch, 0x2000)

    def run(start, stop, alternate=None):
        cpu.reg_write(x86.UC_X86_REG_ESP, stack)
        cpu.emu_start(start, stop, count=256)
        address = cpu.reg_read(x86.UC_X86_REG_EIP)
        if address not in (stop, alternate):
            raise ValueError(f"unexpected stop at {address:#x}")
        return address == stop

    # Read the fields written by the session browser before it accesses other state.
    cpu.reg_write(x86.UC_X86_REG_EBP, scratch)
    run(0x64E38, 0x64E56)
    result = list(struct.unpack("<H2xiii", cpu.mem_read(scratch, 16)))
    for value in STRINGS:
        cpu.mem_write(scratch, value.encode("ascii") + b"\0")
        cpu.mem_write(stack, struct.pack("<II", stack, scratch))
        run(0x12130, stack)
        result.append(cpu.reg_read(x86.UC_X86_REG_AL))

    # Stop at either branch of the version check, before any session operations.
    reject = 0x6F350
    cpu.hook_add(uc.UC_HOOK_CODE, lambda machine, *_: machine.emu_stop(), begin=reject, end=reject)
    for case in CASES:
        cpu.reg_write(x86.UC_X86_REG_ESI, scratch)
        cpu.mem_write(scratch, struct.pack("<H2xiii", 2, *case))
        result.append(int(run(0x6F2B0, 0x6F2D8, reject)))
    return result


def verify(label, values, kind):
    expected = [2, kind, 9809, 9809, 1, 0, 0, 0]
    accepted = {(kind, 9809, 9809), (kind, 9810, 9809)}
    expected.extend(int(case in accepted) for case in CASES)
    fields = ["protocol", "type", "version", "minimum", *STRINGS, *map(str, CASES)]
    if len(values) != len(fields):
        raise ValueError(f"{label} returned an incomplete observation")
    for field, actual, wanted in zip(fields, values, expected):
        if actual != wanted:
            raise ValueError(f"{label} {field} expected {wanted}, observed {actual}")
    return dict(zip(fields, values))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    mode = parser.add_mutually_exclusive_group(required=True)
    mode.add_argument("--profile-only", action="store_true", help="asset-free CI check")
    mode.add_argument("--image", type=Path, help="also check the pinned retail default.xbe")
    args = parser.parse_args()
    try:
        profile = profile_results()
        report = {"Profile": verify("Profile", profile, 3)}
        if args.image:
            shipping = shipping_results(args.image)
            report["Shipping"] = verify("Shipping", shipping, 4)
        print(json.dumps(report, indent=2))
    except (OSError, ImportError, ValueError, subprocess.CalledProcessError) as exc:
        parser.exit(1, f"Build check failed: {exc}\n")


if __name__ == "__main__":
    main()
