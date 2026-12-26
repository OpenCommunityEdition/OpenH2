#!/usr/bin/env python3
"""Compare two OpenH2 captures and write report.json in a new directory."""

import argparse
import hashlib
import json
import math
import sys
from pathlib import Path

from compare_media import aligned_pcm, measure, pcm_difference, pixel_difference, surface


FIELDS = {
    "rendering": dict(camera=str, targets=dict, presented=dict),
    "audio": dict(event_sample=int, samples=list),
    "physics": dict(bodies=dict, contacts=list, ray_casts=list, callbacks=list),
    "matchmaking": dict(admission=list, search_bounds=list, teams=list, game=dict, experience=int, skill_level=int),
    "simulation": dict(random_seed=int, events=list, players=dict, objects=dict, ai=dict, scripts=dict, checkpoint=dict),
}
EXIT = {"pass": 0, "different": 1, "blocked": 2}


def unique_fields(pairs):
    result = {}
    for name, value in pairs:
        if name in result:
            raise ValueError(f"duplicate field {name}")
        result[name] = value
    return result


def read_trace(path):
    with path.open("rb") as stream:
        data = stream.read(64 * 1024 * 1024 + 1)
    if len(data) > 64 * 1024 * 1024:
        raise ValueError("trace exceeds 64 MiB")
    trace = json.loads(data, object_pairs_hook=unique_fields)
    validate_numbers(trace)
    if type(trace["schema"]) is not int or trace["schema"] != 1 or trace["tool"] not in FIELDS:
        raise ValueError("unsupported trace schema or tool")
    for name in ("source_revision", "configuration"):
        if not isinstance(trace[name], str) or not trace[name].strip():
            raise ValueError(f"missing {name}")
    if (type(trace["seed"]) is not int or not 0 <= trace["seed"] <= 0xffffffff or
            not isinstance(trace["settings"], dict)):
        raise ValueError("invalid seed or settings")
    if not isinstance(trace["records"], list) or not trace["records"]:
        raise ValueError("no records")
    return trace, hashlib.sha256(data).hexdigest()


def validate_numbers(value):
    if isinstance(value, float) and not math.isfinite(value):
        raise ValueError("non-finite measurement")
    if isinstance(value, dict):
        for item in value.values():
            validate_numbers(item)
    if isinstance(value, list):
        for item in value:
            validate_numbers(item)


def first_difference(left, right, field):
    """Walk named data in a fixed order. Lists preserve event and callback order."""
    if type(left) is type(right):
        if isinstance(left, dict):
            for key in sorted(left.keys() | right.keys()):
                name = f"{field}.{key}" if field else key
                if key not in left or key not in right:
                    return dict(field=name, missing="reference" if key not in left else "candidate")
                diff = first_difference(left[key], right[key], name)
                if diff:
                    return diff
            return None
        if isinstance(left, list):
            for i, (a, b) in enumerate(zip(left, right)):
                diff = first_difference(a, b, f"{field}[{i}]")
                if diff:
                    return diff
            return first_difference(len(left), len(right), field + ".count")
        if left == right:
            return None
    return dict(field=field, expected=left, actual=right)


def simulation_fields(value):
    if isinstance(value, dict):
        return {k: simulation_fields(v) for k, v in value.items() if k not in ("host_address", "padding")}
    if isinstance(value, list):
        return [simulation_fields(v) for v in value]
    return value


def require(record, **types):
    for field, kind in types.items():
        if type(record[field]) is not kind:
            raise ValueError(f"invalid {field}")


def validate_record(tool, record, settings):
    require(record, tick=int, inputs=dict, **FIELDS[tool])
    if record["tick"] < 0 or not record["inputs"]:
        raise ValueError("invalid tick or empty replay input")
    if tool == "rendering":
        if not record["camera"]:
            raise ValueError("missing camera")
        if "draw_state" in record:
            require(record, draw_state=list)
        return dict(draw_state=record.get("draw_state"), presented=surface(record["presented"]),
                    targets={name: surface(image) for name, image in record["targets"].items()})
    elif tool == "audio":
        require(record["inputs"], event=str)
        if not record["inputs"]["event"]:
            raise ValueError("missing audio event")
        return aligned_pcm(record, settings)
    elif tool == "physics":
        if type(settings["step_seconds"]) not in (int, float) or settings["step_seconds"] <= 0:
            raise ValueError("invalid physics step")
        for identity, body in record["bodies"].items():
            require(body, transform=list, linear_velocity=list, angular_velocity=list, active=bool)
            for name, size in (("transform", 12), ("linear_velocity", 3), ("angular_velocity", 3)):
                if not identity or len(body[name]) != size or any(type(v) not in (int, float) for v in body[name]):
                    raise ValueError(f"invalid body {identity} {name}")
    elif tool == "matchmaking":
        require(settings, network_configuration=str, hopper_configuration=str)
        require(record["inputs"], candidates=list, party=list, time_msec=int, random_inputs=list)
        if (len(record["admission"]) != len(record["inputs"]["candidates"]) or
                any(type(v) is not bool for v in record["admission"])):
            raise ValueError("expected one admission decision per candidate")
        if len(record["search_bounds"]) != 2 or any(type(n) is not int for n in record["search_bounds"]):
            raise ValueError("expected two search bounds")
    else:
        if not 0 <= record["random_seed"] <= 0xffffffff:
            raise ValueError("invalid random_seed")
        return simulation_fields(record)
    return record


def records(trace):
    tool = trace["tool"]
    result = {}
    for record in trace["records"]:
        value = validate_record(tool, record, trace["settings"])
        key = record["tick"], record["camera"] if tool == "rendering" else ""
        if key in result:
            raise ValueError(f"duplicate observation {key}")
        result[key] = (record["inputs"], value)
    return result


def compare_frame(a, b, out):
    draw = first_difference(a["draw_state"], b["draw_state"], "draw_state")
    for target in [*sorted(a["targets"]), None]:
        name = f"targets.{target}" if target is not None else "presented"
        left, right = (r["targets"][target] if target is not None else r["presented"] for r in (a, b))
        pixels = pixel_difference(left, right, out / "difference.png")
        if pixels:
            return {**(draw or {"field": name}), "surface": name, **pixels}
    return draw


def compare(reference, candidate, out, report):
    for field in ("tool", "settings", "seed"):
        if first_difference(reference[field], candidate[field], field):
            raise ValueError(f"incompatible {field}")
    tool, settings = reference["tool"], reference["settings"]
    left, right = records(reference), records(candidate)
    keys = sorted(left.keys() | right.keys())
    for key in keys:
        if key not in left or key not in right:
            raise ValueError(f"missing tick or camera {key}")
        mismatch = first_difference(left[key][0], right[key][0], "inputs")
        if mismatch:
            raise ValueError(f"incompatible {mismatch['field']} at {key}")
        if tool == "rendering":
            a, b = left[key][1], right[key][1]
            if ((a["draw_state"] is None) != (b["draw_state"] is None) or
                    a["targets"].keys() != b["targets"].keys() or a["presented"][:2] != b["presented"][:2] or
                    any(image[:2] != b["targets"][name][:2] for name, image in a["targets"].items())):
                raise ValueError(f"incompatible draw state or surfaces at {key}")

    report.update(tool=tool, settings=settings, seed=reference["seed"], records=len(left))
    for index, key in enumerate(keys):
        tick, camera = key
        a, b = left[key][1], right[key][1]
        location = dict(index=index, tick=tick)
        if tool == "rendering":
            location["camera"] = camera
            diff = compare_frame(a, b, out)
        elif tool == "audio":
            location["event"] = left[key][0]["event"]
            diff = pcm_difference(a, b, settings)
            metrics = {}
            for side, samples in (("reference", a), ("candidate", b)):
                metrics[side] = {name: measure([row[i] for row in samples], settings["sample_rate"])
                                 for i, name in enumerate(settings["channels"])}
            report.setdefault("measurements", []).append({**location, **metrics})
        else:
            diff = first_difference(a, b, "")
        if diff:
            report.update(status="different", difference={**location, **diff})
            return
    report["status"] = "pass"


def run(reference, candidate, out):
    out.mkdir(parents=True, exist_ok=False)
    report = {"status": "blocked"}
    traces = []
    try:
        for side, path in (("reference", reference), ("candidate", candidate)):
            trace, digest = read_trace(path)
            report[side] = dict(source_revision=trace["source_revision"],
                                configuration=trace["configuration"], sha256=digest)
            traces.append(trace)
        compare(*traces, out, report)
    except KeyError as error:
        report["reason"] = f"missing field {error}"
    except (OSError, TypeError, ValueError, RecursionError, OverflowError) as error:
        report["reason"] = str(error)
    (out / "report.json").write_text(json.dumps(report, indent=2, sort_keys=True, allow_nan=False) + "\n",
                                    encoding="utf-8")
    return report


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("reference", type=Path)
    parser.add_argument("candidate", type=Path)
    parser.add_argument("--out", required=True, type=Path)
    args = parser.parse_args()
    try:
        result = run(args.reference, args.candidate, args.out)
    except OSError as error:
        parser.exit(2, f"Blocked writing results to {args.out} ({error})\n")
    message = [result["status"].upper(), result.get("tool", ""), result.get("reason", "")]
    if "difference" in result:
        diff = result["difference"]
        message.append(f"tick {diff['tick']} {diff['field']}")
        for key in ("camera", "bounds", "channel", "sample_range", "expected", "actual"):
            if key in diff:
                message.append(f"{key}={diff[key]}")
    print(" ".join(filter(None, message)), f"({args.out / 'report.json'})")
    return EXIT[result["status"]]


if __name__ == "__main__":
    sys.exit(main())
