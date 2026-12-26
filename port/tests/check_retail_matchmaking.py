#!/usr/bin/env python3
"""Compare isolated sep27 matchmaking defaults with the audited retail disc locally."""

import argparse
import struct
from pathlib import Path

from sep27_matchmaking import CANDIDATES, check_order, defaults
from check_sep27_replay import check_scoring
from check_retail_build import retail_cpu


def scoring(cpu, run, leaderboard):
    """Feed Shipping results to the same independent oracle as the Profile replay."""
    from unicorn import x86_const as x86

    def level(current, experience):
        cpu.reg_write(x86.UC_X86_REG_EDI, current)
        cpu.reg_write(x86.UC_X86_REG_ESI, experience)
        run(0x74970)
        return cpu.reg_read(x86.UC_X86_REG_EAX)

    thresholds = struct.unpack_from("<50i", leaderboard, 0x400)
    for skill, threshold in enumerate(thresholds):
        yield threshold
        yield level(0, threshold)
        if skill:
            midpoint = (threshold + thresholds[skill - 1]) // 2
            for offset in (-1, 0, 1):
                yield level(skill, midpoint + offset)
        for opponent in range(50):
            for standing in range(3):
                cpu.reg_write(x86.UC_X86_REG_ESI, skill)
                cpu.reg_write(x86.UC_X86_REG_EBX, opponent)
                cpu.reg_write(x86.UC_X86_REG_EDX, standing)
                cpu.reg_write(x86.UC_X86_REG_EAX, 1)
                run(0x746B0)
                value = cpu.reg_read(x86.UC_X86_REG_EAX)
                yield value if value < 2**31 else value - 2**32


def shipping(path):
    cpu = retail_cpu(path)
    import unicorn as uc
    from unicorn import x86_const as x86

    scratch, stack, stop = 0x1000000, 0x1003000, 0x1004000
    cpu.mem_map(scratch, 0x5000)

    def run(address):
        cpu.mem_write(stack, struct.pack("<I", stop))
        cpu.reg_write(x86.UC_X86_REG_ESP, stack)
        cpu.emu_start(address, stop, count=200000)
        if cpu.reg_read(x86.UC_X86_REG_EIP) != stop:
            raise ValueError(f"initializer at {address:#x} did not return")

    run(0x66330)
    blocks = {
        "bandwidth": cpu.mem_read(0x4CE118, 8),
        "matchmaking": cpu.mem_read(0x4CE1D0, 36),
        "seeker": cpu.mem_read(0x4CE1F8, 424),
        "leaderboard": cpu.mem_read(0x4CE3B4, 2316),
    }
    check_scoring(scoring(cpu, run, blocks["leaderboard"]))

    # compare_available_matchmaking_sessions(a, b, context)
    addresses = []
    for i, (score, completed, ping, gap, spaces) in enumerate(CANDIDATES):
        address = scratch + 0x204 * i
        addresses.append(address)
        for offset, value in ((0x74, completed), (0x90, ping), (0x10C, spaces), (0x1F8, score), (0x1FC, gap)):
            cpu.mem_write(address + offset, struct.pack("<i", value))

    def comparisons():
        for a in addresses:
            for b in addresses:
                cpu.mem_write(stack + 4, struct.pack("<III", a, b, 0))
                run(0x90F10)
                yield cpu.reg_read(x86.UC_X86_REG_AL)

    check_order(comparisons())
    print(f"Verified {len(addresses)**2} client session comparisons")

    # No tag globals are loaded. Return null from the UI lookup in build_universal.
    def no_ui(machine, address, size, _):
        machine.reg_write(x86.UC_X86_REG_EAX, 0)
        machine.reg_write(x86.UC_X86_REG_EIP, address + size)

    cpu.hook_add(uc.UC_HOOK_CODE, no_ui, begin=0x193708, end=0x193708)
    for index in range(7):
        cpu.reg_write(x86.UC_X86_REG_EAX, index)
        cpu.reg_write(x86.UC_X86_REG_EDX, scratch)
        run(0x193C70)
        blocks[f"hopper {index}"] = cpu.mem_read(scratch, 0x614)
    return blocks


def verify(profile, retail):
    if profile.keys() != retail.keys():
        raise ValueError("different sets of rules")
    for name, expected in retail.items():
        observed = profile[name]
        if len(observed) != len(expected):
            raise ValueError(f"{name} size differs")
        for offset, (a, b) in enumerate(zip(observed, expected)):
            if a != b:
                raise ValueError(f"{name} +{offset:#x} Profile {a:#x}, Shipping {b:#x}")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("--image", type=Path, required=True)
    args = parser.parse_args()
    verify(defaults()[0], shipping(args.image))
    print("Matched bandwidth, matchmaking, seeker, leaderboard and seven hopper records")
