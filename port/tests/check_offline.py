"""Exercise offline startup after building the host. Retail replay is local and optional."""

import argparse
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from test_retail_inventory import InventoryTests, SECTOR, fixture
from check_retail_build import retail_cpu
from check_x86 import run_probe, sep27_section as section
from compare import compare


def check_shipping_identifiers(image, cases):
    """Run the pinned retail player_identifier_build_fake with synthetic transport bytes."""
    cpu = retail_cpu(image)
    from unicorn import x86_const as x86

    output, stack = 0x1000800, 0x1001000
    cpu.mem_map(0x1000000, 0x2000)
    for case in cases:
        seed, controller, slot, userid, flags = map(int, case.split())
        cpu.mem_write(0x4CF7CC, bytes((seed + i * 19) & 255 for i in range(6)))
        cpu.mem_write(output, b"\xCC" * 12)
        cpu.mem_write(stack, struct.pack("<II", stack, controller))
        cpu.reg_write(x86.UC_X86_REG_ESP, stack)
        cpu.reg_write(x86.UC_X86_REG_ECX, output)
        cpu.emu_start(0x14B410, stack, count=96)
        if cpu.reg_read(x86.UC_X86_REG_EIP) != stack or cpu.reg_read(x86.UC_X86_REG_ESP) != stack + 8:
            raise ValueError("Unexpected return from the retail identifier routine")
        if cpu.mem_read(output, 12) != struct.pack("<QI", userid, flags):
            raise ValueError(f"Shipping XUID mismatch for seed {seed}, controller {controller}, slot {slot}")
    print("Verified 4,096 offline identifiers against Shipping")


def check_identifiers(image):
    """Compare the host implementation with sep27's controller-based fake XUID."""
    online = "networking/online/online.h"
    root = Path(__file__).resolve().parents[2]
    source = root / "port/src"
    code = "\n".join([
        """
#include "online/local_users.h"
#include <stdio.h>
#include <string.h>
#include <assert.h>
#ifndef _MSC_VER
#define __int64 long long
#endif
#define csmemset memset
#define match_assert(file, line, condition) assert(condition)
namespace sep27
{
typedef unsigned char byte;
""",
        section(online, "enum\n{\n\tk_online_xuid_guest_mask", "\n};"),
        section(online, "#pragma pack(push, 4)\nstruct s_xuid", "#pragma pack(pop)"),
        section("networking/transport/transport_security.h", "struct s_transport_unique_identifier\n", "\n};"),
        "static s_transport_unique_identifier id;",
        "static auto transport_unique_identifier_get() { return &id; }",
        section(online, "inline void online_xuid_build_fake", "\n}"),
        r"""
}
int main()
{
	static_assert(sizeof(sep27::s_xuid) == sizeof(s_xuid));
	for (long seed = 0; seed < 256; seed++)
	{
		for (long i = 0; i < 6; i++)
			sep27::id.data[i] = Uint8(seed + i * 19);
		for (long first = 0; first < 4; first++)
		{
			c_local_users users(sep27::id.data);
			for (long slot = 0; slot < 4; slot++)
			{
				long controller = (first + slot) % 4;
				sep27::s_xuid expected;
				sep27::online_xuid_build_fake(&expected, controller);
				if (users.set_player_profile(controller, 40 + slot) != slot || !users.get(slot) ||
					memcmp(&expected, &users.get(slot)->user_identifier, sizeof(expected)))
				{
					fprintf(stderr, "XUID mismatch for seed %ld, controller %ld, slot %ld\n", seed, controller, slot);
					return 1;
				}
				s_xuid const &id = users.get(slot)->user_identifier;
				printf("%ld %ld %ld %llu %u\n", seed, controller, slot, (unsigned long long)id.userid, id.user_flags);
			}
		}
	}
	return 0;
}
"""])
    cases = run_probe(code, sources=[source / "online/local_users.cpp"],
                      includes=[source, root / "build/port/source/SDL/include"]).splitlines()
    if len(cases) != 4096:
        raise ValueError("Incomplete local identifier replay")
    print("Verified 4,096 offline identifiers against sep27")
    if image:
        check_shipping_identifiers(image, cases)


def check_postmix(output, directory):
    # Two starts with a capture on each side of playback device replacement.
    windows = [list(map(int, line.split()[2:])) for line in output.splitlines() if line.startswith("Postmix PCM ")]
    if len(windows) != 4 or any(len(window) != 128 for window in windows):
        raise RuntimeError("Expected four 64-frame stereo captures")
    reference = [[655, -328]] * 60 + [[0, 0]] * 4

    def trace(blocks):
        records = [dict(tick=i, inputs=dict(event="stereo marker"), event_sample=0, samples=block)
                   for i, block in enumerate(blocks)]
        return dict(tool="audio", settings=dict(sample_rate=48000, channels=["left", "right"], frames=64),
                    seed=0, records=records)

    actual = [[window[i:i + 2] for i in range(0, 128, 2)] for window in windows]
    report = {}
    compare(trace([reference] * 4), trace(actual), directory, report)
    if report["status"] != "pass":
        raise RuntimeError(report["difference"])
    print("Verified four stereo PCM windows across playback replacement and restart")


def check(exe, path, expected, *options, video="dummy"):
    result = subprocess.run([exe, *options, path], cwd=path.parent, timeout=20,
                            env=dict(os.environ, SDL_VIDEO_DRIVER=video, SDL_AUDIO_DRIVER="dummy",
                                     OPENH2_TEST_POSTMIX="1"),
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
        if "--devices" in options:
            check_postmix(result.stdout, path.parent)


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
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("host", type=Path)
    parser.add_argument("--image", type=Path, help="compare identifiers against the audited retail executable")
    args = parser.parse_args()
    check_identifiers(args.image)
    with tempfile.TemporaryDirectory() as root:
        run(args.host.resolve(), Path(root).resolve())
    print("Verified offline DVD startup, rejection, read-only access and restart")
