"""Check game_time and the campaign seed pulse against fixed TU inputs."""

import argparse
import struct
import subprocess
import sys
from pathlib import Path
from typing import NamedTuple

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from compare import compare
from check_tu_checkpoints import check_checkpoints


class Frame(NamedTuple):
    seconds: float
    cinematic: int = 0
    paused: int = 0
    available: int = -1
    match_remote: int = 0
    limit: int = -1
    mode: int = 1
    mask: int = 1
    yaw: int = 1
    pitch: int = 0


# Expected ticks before discard at 30 and 25 Hz, then seed advances per
# completed tick. Slot 15 has neutral angles even when slot 0 is moving.
FRAMES = (
    (Frame(1/60), 0, 0, 4),
    (Frame(1/60), 1, 0, 4),
    (Frame(1/30, pitch=-1), 1, 1, 6),
    (Frame(1/4, paused=1), 0, 0, 4),
    (Frame(1/4, yaw=-1, pitch=1), 2, 2, 9),
    (Frame(1/4, cinematic=1, yaw=0, mask=0x8001), 7, 6, 16),
    (Frame(1/30, available=0, match_remote=1), 0, 0, 4),
    (Frame(1/30, available=2, match_remote=1, mask=0x8000), 1, 2, 8),
    (Frame(1/30, available=10, match_remote=1, mode=2), 10, 10, 0),
    (Frame(1/8, limit=1, mask=0), 2, 2, 0),
    (Frame(1/16, limit=0), 1, 1, 4),
    (Frame(1/4, available=1, mode=2), 1, 1, 0),
    (Frame(1/120), 0, 0, 4),
)
RATES = (60, 50, 0)


def bits(seconds):
    return struct.unpack("<I", struct.pack("<f", seconds))[0]


def single(value):
    return struct.unpack("<f", struct.pack("<f", value))[0]


def native(exe):
    subprocess.run([exe, "frame"], timeout=5, check=True)
    print("Verified TU frame clock, throttle, blank timeout and system time fallback")
    rows = []
    for hz in RATES:
        for index, (frame, *_) in enumerate(FRAMES):
            values = (hz if index == 0 else -1, bits(frame.seconds), *frame[1:])
            rows.append(" ".join(map(str, values)))
    output = subprocess.check_output([exe], input="\n".join(rows) + "\n", text=True, timeout=15)
    for line in output.splitlines():
        yield tuple(map(int, line.split()))


def original():
    from unicorn import x86_const as x86
    from tu_replay import STACK, TUReplay

    tu = TUReplay()
    cpu = tu.cpu
    clock = STACK + 0x5000
    options, seed = clock + 0x100, clock + 0x200
    duration, ticks = clock + 0x300, clock + 0x304
    update = STACK + 0x8000

    def network(out, *_):
        cpu.mem_write(out, bytes([frame.match_remote]))
        return frame.available

    # The local (non-simulation) seed normally uses system time and rand.
    for name in ("system_seconds", "system_milliseconds", "_rand", "game_in_editor",
                 "game_is_playback", "movie_recording"):
        tu.service(name, lambda *_: 0)
    tu.service("game_state_malloc", lambda name, kind, size, *_: {36: clock, 8: seed}[size])
    tu.service("rasterizer_get_vblank_rate", lambda *_: hz)
    tu.service("game_options_get", lambda *_: options)
    tu.service("game_in_progress", lambda *_: 1)
    tu.service("cinematic_in_progress", lambda *_: frame.cinematic)
    tu.service("game_is_networked", lambda *_: frame.available >= 0)
    tu.service("simulation_time_get_maximum_available", network)
    tu.run("real_math_reset_precision")
    tu.run("random_math_initialize")
    tu.run("game_time_initialize")
    for hz in RATES:
        tu.run("main_time_get_native_tick_rate")
        rate = cpu.reg_read(x86.UC_X86_REG_EAX)
        cpu.mem_write(options + 6, struct.pack("<h", rate))
        tu.run("random_seed_allow_use")
        tu.run("set_random_seed", 42)
        tu.run("game_time_initialize_for_new_map")
        if tu.words(clock + 8)[0] or tu.words(clock + 16)[0]:
            raise ValueError("TU retained the previous map clock")
        for frame, *_ in FRAMES:
            tu.write(options, frame.mode)
            cpu.mem_write(update + 4, b"\1")
            tu.write(update + 8, frame.mask)
            cpu.mem_write(update + 16, struct.pack("<ff", frame.yaw, frame.pitch))
            tu.run("game_time_set_paused", frame.paused)
            tu.run("game_time_update", bits(frame.seconds), duration, ticks)
            elapsed, = tu.words(ticks)
            if elapsed > 10:
                raise ValueError(f"unexpected TU tick count {elapsed}")
            actual = min(frame.limit, elapsed) if frame.limit >= 0 else elapsed
            for _ in range(actual):
                tu.run("game_tick_pulse_random_seed_deterministic", update)
                tu.run("game_time_advance")
                yield tu.words(clock + 8)[0], tu.words(seed)[0]
            if actual < elapsed:
                tu.run("game_time_discard", elapsed, actual, duration)
            yield (rate, elapsed, tu.words(duration)[0], tu.words(clock + 16)[0],
                   tu.words(clock + 8)[0], tu.words(seed)[0])
        tu.run("game_time_dispose_from_old_map")
        tu.run("random_seed_disallow_use")
    tu.run("game_time_dispose")
    tu.run("random_math_dispose")


def check(results):
    for hz in RATES:
        rate = 25 if hz == 50 else 30
        settings = {"vblank": hz, "tick_rate": rate}
        reference, observed = [], []
        tick, seed, fraction = 0, 42, 0.0
        for index, (frame, at30, at25, draws) in enumerate(FRAMES):
            elapsed = at25 if rate == 25 else at30
            actual = min(elapsed, frame.limit) if frame.limit >= 0 else elapsed
            for _ in range(actual):
                tick += 1
                for _ in range(draws):
                    seed = (1664525 * seed + 1013904223) & 0xFFFFFFFF
                current, value = next(results)
                record = dict(tick=tick, inputs=dict(frame=index, **frame._asdict()), events=[],
                              players={}, objects={}, ai={}, scripts={}, checkpoint={})
                reference.append(dict(record, game_time=tick, random_seed=seed))
                observed.append(dict(record, game_time=current, random_seed=value))

            # A tick limit clears the fraction. A later discard changes
            # the elapsed game time without touching that saved fraction.
            world_dt = single(frame.seconds)
            desired = single(single(world_dt * rate) + fraction)
            tick_length = single(1 / rate)
            if frame.paused or elapsed != int(desired):
                fraction = 0.0
                dt = single(tick_length * elapsed)
            else:
                fraction = desired - elapsed
                dt = world_dt
            if actual < elapsed:
                lost = single(tick_length * (elapsed - actual))
                dt = max(dt - lost, 0.0) if actual else 0.0
            expected = rate, elapsed, bits(dt), bits(fraction)
            *timing, current, value = next(results)
            if tuple(timing) != expected:
                raise ValueError(f"{hz} Hz frame {index} expected {expected}, observed {timing}")
            previous = observed[-1] if observed else dict(game_time=0, random_seed=42)
            if (current, value) != (previous["game_time"], previous["random_seed"]):
                raise ValueError(f"{hz} Hz frame {index} advanced outside a completed tick")
        report = {}
        trace = dict(tool="simulation", settings=settings, seed=42)
        compare(dict(trace, records=reference), dict(trace, records=observed), None, report)
        if report["status"] != "pass":
            raise ValueError(report)
        print(f"TU vblank {hz} verified {tick} ticks at {rate} Hz")
    if next(results, None) is not None:
        raise ValueError("unexpected clock output")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("exe", nargs="?", type=Path)
    args = parser.parse_args()
    check(native(args.exe) if args.exe else original())
    check_checkpoints(args.exe)
