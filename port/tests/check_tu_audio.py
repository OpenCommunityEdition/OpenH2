"""Compare TU Doppler decisions and replay device setup locally."""

import argparse
import math
import struct
import subprocess
from pathlib import Path


# Relative x and y, world source velocity, local listener speed and a
# quarter turn. Positive projected listener speed approaches the source.
CASES = (
    (1, 0, 0, 0, 0, 0),
    (1, 0, -10, 0, 0, 0),
    (1, 0, 10, 0, 0, 0),
    (1, 0, 0, 10, 0, 0),
    (1, 0, 0, 0, 10, 0),
    (1, 0, 0, 0, -10, 0),
    (1, 0, 0, 0, 10, 1),
    (0, 1, 0, 0, 10, 1),
    (3, -4, 6, -8, 5, 1),
    (1, 0, 10, 0, 10, 0),
    (1, 0, -200, 0, 0, 0),
    (1, 0, 1000, 0, 0, 0),
    (0, 0, 4, 0, 0, 0),
)


def expected_cents(x, y, vx, vy, speed, rotated):
    distance = math.hypot(x, y)
    if not distance:
        return 0.0
    listener = speed * (y if rotated else x) / distance
    source = (x * vx + y * vy) / distance
    sound = 340 / 3.048
    ratio = (sound + listener) / max(sound + source, 0.001)
    return 1200 * math.log2(min(4, max(0.125, ratio)))


def check_doppler(results):
    for case, observed in zip(CASES, results, strict=True):
        expected = expected_cents(*case)
        if not math.isclose(observed, expected, rel_tol=0, abs_tol=0.001):
            raise ValueError(f"Doppler {case}: expected {expected} cents, got {observed}")
    print(f"TU Doppler verified {len(CASES)} pitch shifts")


def native(exe):
    rows = [" ".join(map(str, case)) for case in CASES]
    output = subprocess.check_output([exe], input="\n".join(rows) + "\n", text=True, timeout=15)
    return map(float, output.splitlines())


def original():
    from tu_replay import STACK, TUReplay, x86

    tu = TUReplay()
    cpu = tu.cpu
    listener, source = STACK + 0x5000, STACK + 0x6000
    tu.service("listener_get_internal", lambda *_: listener)
    context = cpu.context_save()
    for x, y, vx, vy, speed, r in CASES:
        cpu.context_restore(context)
        # Matrix with unit scale and origin zero, then listener velocity.
        cpu.mem_write(listener + 8, struct.pack("<16f", 1, 1-r, r, 0, -r, 1-r, 0, 0, 0, 1,
                                               0, 0, 0, speed, 0, 0))
        cpu.mem_write(source, struct.pack("<3fI3f", x, y, 0, 0, vx, vy, 0))
        tu.run("calculate_doppler_shift_cents", 0, source)
        # TU returns the pitch in x87 ST(0). Restore the stack for each call.
        top = (cpu.reg_read(x86.UC_X86_REG_FPSW) >> 11) & 7
        mantissa, exponent = cpu.reg_read(x86.UC_X86_REG_FP0 + top)
        sign = -1 if exponent & 0x8000 else 1
        yield math.ldexp(sign * mantissa, (exponent & 0x7FFF) - 16383 - 63)


def check_device():
    from tu_replay import STACK, TUReplay, require

    tu = TUReplay()
    state, device, preferences = STACK + 0x5000, STACK + 0x9000, STACK + 0xA000
    tu.service("runtime_state_malloc", lambda name, kind, size, *_: {0x2AD8: state}[size])
    for name in ("debug_begin_tracking_nonheap_allocation", "debug_end_tracking_nonheap_allocation",
                 "system_debug_memory_internal"):
        tu.service(name, lambda *_: None)

    # Follow platform_sound_initialize up to the effects image. Stop there
    # with an effects failure and record the original disposal request.
    distance, = struct.unpack("<I", struct.pack("<f", 3.048))
    setup = [
        ("_DirectSoundCreate@12", 0, state + 0x2AB0, 0),
        ("_IDirectSound_GetCaps@8", device, state + 0x2AA0),
        ("_IDirectSound_SetDistanceFactor@12", device, distance, 0),
        ("_IDirectSound_SetRolloffFactor@12", device, 0, 0),
        ("_IDirectSound_GetSpeakerConfig@8", device),
    ]
    headroom = [("_IDirectSound_SetMixBinHeadroom@12", device, i, 0) for i in range(32)]
    effects = [
        ("_IDirectSound_SetDopplerFactor@12", device, 0, 1),
        ("_DirectSoundUseLightHRTF4Channel@0",),
        ("platform_sound_xbox_initialize_effects", device),
    ]
    error = ("dsound_error_internal", 0x80004005)
    dispose = ("platform_sound_dispose",)

    def service(name, *arguments):
        def record(*args):
            calls.append((name, *args[:len(arguments)]))
            if name == failure:
                return error[1]
            if name == "_DirectSoundCreate@12":
                tu.write(args[1], device)
            if name == "_IDirectSound_GetSpeakerConfig@8":
                tu.write(args[1], speakers)
            return 0
        tu.service(name, record)

    for call in [*setup, headroom[0], *effects, error, dispose]:
        service(*call)
    for speakers, supermix in ((0, 0), (2, 0), (0x10002, 1), (0x10000, 0)):
        failure = None
        calls = []
        require(not tu.run("platform_sound_initialize", preferences), "TU accepted failed effects")
        require(calls == setup + headroom + effects + [dispose], f"speaker {speakers:#x}: {calls}")
        require(tu.cpu.mem_read(state + 1, 1)[0] == supermix, f"supermix for {speakers:#x}")
    for index, (failure, *_) in enumerate(setup):
        calls = []
        require(not tu.run("platform_sound_initialize", preferences), f"TU accepted failed {failure}")
        require(calls == setup[:index+1] + [error, dispose], f"failure at {failure}: {calls}")
    print("TU verified four speaker modes through effects failure and five earlier device failures")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", nargs="?", type=Path)
    args = parser.parse_args()
    if not args.exe:
        check_device()
    check_doppler(native(args.exe) if args.exe else original())
