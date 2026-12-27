"""Generate small independent reference and changed traces for the five M0 comparisons."""

import argparse
import json
from pathlib import Path


# SHA-256 of the selected sep27 configuration and seven hoppers, in probe order.
MATCHMAKING_VERSIONS = (
    "3ab3babfa14d534489c2792cc005229b23c03bac40b1898ed268ae662731f63e",
    "f89e2ae24b771e2061d10cd0a2141f19b392b5eedc4a9672859fab7400c30013",
)


def trace(tool, records, **settings):
    return dict(schema=1, tool=tool, source_revision="d605e4a", configuration="synthetic",
                seed=42, settings=settings, records=records)


def quad(offset):
    pixels = bytearray(6 * 4 * 4)
    for y in range(1, 3):
        for x in range(3):
            i = 4 * (6 * y + x + offset)
            pixels[i:i + 4] = bytes((80 * x, 100 * y, 255, 255))
    return dict(width=6, height=4, rgba=pixels.hex())


def rendering(changed):
    frames = []
    for tick in (30, 31):
        image = quad(2 if changed and tick == 31 else 1)
        frames.append(dict(tick=tick, camera="player_0", inputs=dict(view=0),
                           draw_state=[dict(blend=False)], targets={"color": image}, presented=image))
    return trace("rendering", frames)


def audio(changed):
    samples = [[0, 0], [8000, -4000], [4000, -2000], [2000, -1000], [0, 0], [0, 0]]
    if changed:
        samples = [row[::-1] for row in samples]
    event = dict(tick=14, inputs=dict(event="impulse"), event_sample=1, samples=[[0, 0]] + samples)
    return trace("audio", [event], channels=["left", "right"], sample_rate=48000, frames=len(samples))


def physics(changed):
    steps = []
    for tick in (8, 9, 10):
        body = dict(transform=[1, 0, 0, 0, 1, 0, 0, 0, 1, 0, tick, 0],
                    linear_velocity=[0, 1, 0], angular_velocity=[0, 0, 0], active=True)
        contacts = [{"a": "box", "b": "floor"}] if tick == (10 if changed else 9) else []
        steps.append(dict(tick=tick, inputs=dict(impulse=[0, 0, 0]), bodies={"box": body},
                          contacts=contacts, ray_casts=[dict(hit="box")], callbacks=["activate", "step"]))
    return trace("physics", steps, step_seconds=1 / 30)


def matchmaking(changed):
    cases = []
    for tick, xp in enumerate((7749, 7750, 7751)):
        inputs = dict(candidates=[11, 7], party=[1, 2], time_msec=100 * tick,
                      random_inputs=[42], current_skill_level=20, experience=xp)
        rank = 20 if xp > 7750 or (changed and xp == 7750) else 19
        cases.append(dict(tick=tick, inputs=inputs, admission=[True, False], search_bounds=[16, 24],
                          teams=[[1, 2], [3, 4]], game=dict(session=11, variant=2),
                          experience=xp, skill_level=rank))
    network, hoppers = MATCHMAKING_VERSIONS
    return trace("matchmaking", cases, network_configuration=network, hopper_configuration=hoppers)


def simulation(changed):
    seeds = [1083814273, 378494188, 2479403867, 955863294]
    ticks = []
    for tick in range(3):
        index = tick + int(changed and tick >= 1)
        ticks.append(dict(tick=tick, inputs=dict(actions=[0]), random_seed=seeds[index],
                          events=["input", "update"], players={"0": {"health": 1}},
                          objects={"5": {"active": True}}, ai={"2": {"target": 5}},
                          scripts={"timer": tick}, checkpoint=dict(restored=False)))
    return trace("simulation", ticks)


CASES = {fn.__name__: fn for fn in (rendering, audio, physics, matchmaking, simulation)}


def write_cases(directory):
    directory.mkdir(parents=True, exist_ok=False)
    for tool, build in CASES.items():
        for name in ("reference", "same", "changed"):
            path = directory / f"{tool}-{name}.json"
            path.write_text(json.dumps(build(name == "changed"), indent=2) + "\n", encoding="utf-8")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("directory", type=Path)
    write_cases(parser.parse_args().directory)
