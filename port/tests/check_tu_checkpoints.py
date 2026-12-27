"""Compare TU checkpoint selection with the isolated x86 clock test."""

import struct
import subprocess


def cases(rate):
    # tick, header fill (zero requests a revert), current slot, fallback, short reverts
    yield 100, 1, 1, 0, 0
    yield 101, 0, 1, 0, 0
    yield 200, 2, 0, 1, 0
    for delta in range(1, 5):
        yield 200 + delta, 0, 0, 1, delta
    # On the fifth short revert the stored tick length puts 200 ticks just below eight seconds.
    if rate == 25:
        yield 400, 0, 1, 0, 5
        yield 401, 0, 1, 0, 0
    else:
        yield 440, 0, 0, 1, 0
        yield 441, 0, 0, 1, 0
    slot = 0 if rate == 25 else 1
    yield 500, 3, slot, 1, 0
    yield 500 + rate * 8 - 1, 0, slot, 1, 1
    yield 500 + rate * 8 + 1, 0, slot, 1, 0
    yield 800, 4, 1 - slot, 1, 0
    for delta in range(1, 5):
        yield 800 + delta, 0, 1 - slot, 1, delta
    yield 805, 0, slot, 0, 5
    yield 806, 0, slot, 0, 0


def original(rate, steps):
    from tu_replay import STACK, TUReplay

    tu = TUReplay()
    clock, header = STACK + 0x5000, STACK + 0x8000
    # TU game_time_globals and game_state_globals from the pinned image.
    state = 0xD6A2C0
    tu.write(0x107DA5C, clock)
    tu.write(state + 0x2534, header)
    events = []
    tu.service("game_state_call_before_save_procs", lambda flags, *_: events.append(("before", flags)))
    tu.service("game_state_write_to_file", lambda index, *_: events.append(("write", index)))
    tu.service("game_state_call_after_save_procs", lambda flags, *_: events.append(("after", flags)))
    tu.service("main_time_reset", lambda *_: events.append(("reset",)))
    tu.run("real_math_reset_precision")
    for tick, fill, *_ in steps:
        events.clear()
        tu.cpu.mem_write(clock, struct.pack("<BxhfI", 1, rate, 1 / rate, tick))
        if fill:
            tu.cpu.mem_write(header, bytes([fill]) * 0x1288)
            tu.run("game_state_save")
        else:
            tu.run("game_state_prepare_for_revert")
        valid, fallback, slot = struct.unpack("<BBh", tu.cpu.mem_read(state + 2, 4))
        saved, count = struct.unpack("<Ih", tu.cpu.mem_read(state + 0x2518, 6))
        expected = [("before", 0), ("write", slot), ("after", 0), ("reset",)] if fill else []
        if events != expected:
            raise ValueError(f"TU checkpoint at {rate} Hz tick {tick} called {events}")
        markers = []
        for i in range(2):
            data = tu.cpu.mem_read(state + 8 + i * 0x1288, 0x1288)
            if data != data[:1] * len(data):
                raise ValueError(f"TU partial header in slot {i}")
            markers.append(data[0])
        yield valid, slot, fallback, count, saved, *markers


def check_checkpoints(exe):
    for rate in (25, 30):
        steps = list(cases(rate))
        if exe:
            rows = "".join(f"{tick} {fill}\n" for tick, fill, *_ in steps)
            output = subprocess.check_output([exe, str(rate)], input=rows, text=True, timeout=15)
            results = (tuple(map(int, line.split())) for line in output.splitlines())
        else:
            results = original(rate, steps)
        saved = 0
        markers = [0, 0]
        for tick, fill, slot, fallback, count in steps:
            if fill:
                saved = tick
                markers[slot] = fill
            expected = (1, slot, fallback, count, saved, *markers)
            actual = next(results, None)
            if actual != expected:
                raise ValueError(f"{rate} Hz checkpoint at {tick}: got {actual}, expected {expected}")
        if next(results, None) is not None:
            raise ValueError("unexpected checkpoint output")
        print(f"TU verified {len(steps)} checkpoint decisions at {rate} Hz")


if __name__ == "__main__":
    check_checkpoints(None)
