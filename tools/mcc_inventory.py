#!/usr/bin/env python3
"""Survey original-engine function candidates without modifying the MCC map or progress.

From the repository root, run python tools/mcc_inventory.py [--vista path/to/halo2.exe].
The optional Vista comparison uses assertions, shared literals, RTTI slots and calls.
It produces 32-bit symbol hints only. Verify them before use.

All addresses in TSV files are hexadecimal VAs. Byte counts and other quantities are decimal.
  edges.tsv       caller, instruction, call/jmp/lea, target
  refs.tsv        zero, data slot, ptr, target (PE base relocations)
  leaves.tsv      start, end, direct/aligned, ret/jump, initial counts of call/jmp/lea/ptr references
  original.tsv    start, end, size, boundary evidence, ownership evidence, unit, hint evidence, Vista name
  graph_hints.tsv MCC start, Vista start, evidence, unit, Vista name (empty without --vista)
  units.tsv       unit, assertion groups, inferred ranges, bytes, name hints

Neither leaf structure nor an interval between two assertions is proof of ownership.
The leaf table also contains cleanup thunks, libraries and the Anniversary engine.
"""
import argparse
import bisect
import hashlib
import json
import re
import struct
from collections import Counter, defaultdict
from pathlib import Path

import capstone

import mcc
from pe64_survey import Image, assertions_32, assertions_64, functions_of, short

VISTA = Path("config/halo2_win32_07.08.24.1808_Aug_24_2007_halo")
ORIGINAL = "/prjh2a2/original/source/"
RIP = re.compile(r"\[rip ([+-]) (0x[0-9a-f]+|\d+)\]")


def text_range(image):
    _, rva, virtual, raw, offset = image.section(".text")
    start = image.base + rva
    return start, start + min(virtual, raw), offset - start


class LiteralUsers:
    """Index printable literals in read-only data by their referring functions."""

    def __init__(self, image):
        _, rva, virtual, raw, offset = image.section(".rdata")
        self.values, self.users = {}, defaultdict(set)
        pattern = re.compile(rb"[ -~\t\n\r]{8,500}\x00")
        for match in pattern.finditer(image.data, offset, offset + min(virtual, raw)):
            text = match[0][:-1]
            if text.startswith((b".?A", b"??_", b"c:\\", b"C:\\", b"\\", b"?")) or not re.search(rb"[a-zA-Z]{3}", text):
                continue
            self.values[image.base + rva + match.start() - offset] = text

    def record(self, start, target):
        if target in self.values:
            self.users[self.values[target]].add(start)


def references(image, ranges, literals=None):
    """Yield direct transfers outside the current function, and RIP-relative code pointers."""
    low, high, bias = text_range(image)
    cs = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64 if image.wide else capstone.CS_MODE_32)
    cs.skipdata = True
    for start, stop in ranges.items():
        if start < low or stop > high:
            continue
        for addr, size, op, arg in cs.disasm_lite(image.data[start + bias:stop + bias], start):
            if op in ("call", "jmp") and arg.startswith("0x"):
                target = int(arg, 16)
                if low <= target < high and not start <= target < stop:
                    yield start, addr, op, target
            elif image.wide and op == "lea" and (match := RIP.search(arg)):
                target = addr + size + int(match[2], 0) * (1 if match[1] == "+" else -1)
                if low <= target < high and not start <= target < stop and target % 16 == 0:
                    yield start, addr, op, target
                elif literals is not None:
                    literals.record(start, target)
            elif not image.wide and literals is not None and op in ("push", "mov"):
                value = arg.rsplit(", ", 1)[-1]
                if value.startswith("0x"):
                    literals.record(start, int(value, 16))


def code_pointers(image):
    """Use DIR64 fixups to find addresses taken in data, including virtual tables."""
    low, high, _ = text_range(image)
    rva, size = struct.unpack_from("<II", image.data, image.directories + 8 * 5)
    at = image.offset(rva)
    if at is None:
        return
    end = at + size
    while at + 8 <= end:
        page, count = struct.unpack_from("<II", image.data, at)
        if count < 8 or at + count > end:
            raise ValueError("Invalid PE relocation block")
        for (entry,) in struct.iter_unpack("<H", image.data[at + 8:at + count]):
            if entry >> 12 != 10:
                continue
            slot = page + (entry & 4095)
            offset = image.offset(slot)
            if offset is not None:
                target, = struct.unpack_from("<Q", image.data, offset)
                if low <= target < high:
                    yield 0, image.base + slot, "ptr", target
        at += count


def aligned(address):
    return (address + 15) & ~15


def leaf_end(decoder, code, start, limit, targets):
    """Accept only complete short bodies with no stack frame, unresolved interior branches or missing padding."""
    if code[:1] in (b"\xcc", b"\0", b"\xcd"):
        return None
    needed, starts = set(), set()
    for addr, size, op, arg in decoder.disasm_lite(code, start):
        if op in ("int3", "int", "ud2", "syscall", "push", "pushfq", "pop", "popfq", "enter", "leave",
                  "call", "retf", "hlt", "lgdt", "in", "out", "cli", "sti"):
            return None
        if arg.split(",", 1)[0] in ("rsp", "esp", "sp") and op not in ("cmp", "test"):
            return None
        starts.add(addr)
        needed.discard(addr)
        end = addr + size
        terminal = None
        if op in ("ret", "repz ret"):
            if arg not in ("", "0"):
                return None
            terminal = "ret"
        elif op.startswith("j"):
            external = True
            if arg.startswith("0x"):
                dest = int(arg, 16)
                if start <= dest < limit and not (dest > start and dest in targets):
                    if dest < addr and dest not in starts:
                        return None
                    if dest > addr:
                        needed.add(dest)
                    external = False
                elif dest % 16 and dest not in targets:
                    return None
            if op == "jmp" and external:
                terminal = "jump"
        if terminal and not needed:
            if aligned(end) > limit or code[end - start:aligned(end) - start] != b"\xcc" * (aligned(end) - end):
                return None
            return end, terminal
        if end >= limit:
            return None
    return None


def leaf_bounds(image, pdata, refs):
    """Start at known references or at aligned ends of complete bodies. Never scan across unwind boundaries."""
    decoder = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_64)
    low, high, bias = text_range(image)
    targets = set(pdata) | refs.keys()
    seeds = sorted(a for a in refs if a % 16 == 0 and a not in pdata)
    found = {}
    starts = sorted(pdata)
    for prev, limit in zip([low, *(pdata[a] for a in starts)], [*starts, high]):
        first = aligned(prev)
        if first >= limit:
            continue
        direct = seeds[bisect.bisect_left(seeds, first):bisect.bisect_left(seeds, limit)]
        for addr in [first, *direct]:
            while addr < limit and addr not in found:
                if addr not in refs:
                    if addr == first and image.data[prev + bias:addr + bias] != b"\xcc" * (addr - prev):
                        break
                    if addr != first and image.data[addr + bias - 1] not in (0xcc, 0xc3):
                        break
                next_index = bisect.bisect_right(direct, addr)
                stop = direct[next_index] if next_index < len(direct) else limit
                code = image.data[addr + bias:min(addr + 4096, stop) + bias]
                result = leaf_end(decoder, code, addr, stop, targets)
                if result is None:
                    break
                end, how = result
                found[addr] = end, ("direct" if addr in refs else "aligned"), how
                addr = aligned(end)
    return found


def assertion_index(rows, vista=False):
    by_file, texts = defaultdict(Counter), defaultdict(set)
    for start, _, path, line, text in rows:
        file = path.replace("\\", "/").lower()
        if file.endswith((".cpp", ".c")):
            by_file[start][file] += 1
            if (vista or ORIGINAL in file) and len(text.strip()) > 1:
                texts[start].add((short(file), line, "".join(text.split())))
    return {a: c.most_common(1)[0][0] for a, c in by_file.items()}, texts


def bounded_owners(bounds, homes, max_functions=24, max_bytes=8192):
    """Interpolate between consecutive original assertions in the same file. Non-original paths break the run."""
    order, anchors = sorted(bounds), sorted(homes)
    indices = {a: i for i, a in enumerate(order)}
    identified = {a: short(file) for a, file in homes.items() if ORIGINAL in file}
    guesses, holdout = {}, Counter()

    def usable(left, right):
        return (left in identified and homes[left] == homes[right]
                and indices[right] - indices[left] - 1 <= max_functions and right - bounds[left] <= max_bytes)

    for left, right in zip(anchors, anchors[1:]):
        if usable(left, right):
            for addr in order[indices[left] + 1:indices[right]]:
                guesses[addr] = identified[left]
    # Leave one known owner out at a time. The middle assertion never participates in the prediction.
    for left, actual, right in zip(anchors, anchors[1:], anchors[2:]):
        if usable(left, right):
            holdout[homes[actual] == homes[left]] += 1
    return identified, guesses, holdout


def vista_symbols():
    units = {}
    for name, library in json.loads((VISTA / "objects.json").read_text(encoding="utf-8")).items():
        if name.startswith("zlib"):
            continue
        for path, obj in library["objects"].items():
            units[obj.replace("/", ":")] = path.split("source/")[-1]
    symbols = {}
    for line in (VISTA / "map.txt").read_text(encoding="utf-8").splitlines():
        parts = line.split("#", 1)[0].split()
        if len(parts) == 5 and parts[1].startswith("f") and re.fullmatch("[a-f0-9]{8}", parts[0]):
            va, _, _, obj, name = parts
            symbols.setdefault(int(va, 16), (units.get(obj), name))
    return symbols


def call_graph(edges, bounds):
    callees, callers = defaultdict(set), defaultdict(set)
    for start, _, kind, target in edges:
        if kind in ("call", "jmp") and start in bounds and target in bounds and start != target:
            callees[start].add(target)
            callers[target].add(start)
    return callees, callers


def mutual_best(weights, threshold, ratio):
    """Discard ties and weak alternatives in both directions."""
    forward, reverse = defaultdict(list), defaultdict(list)
    for (a, b), weight in weights.items():
        forward[a].append((weight, b))
        reverse[b].append((weight, a))

    def best(table):
        result = {}
        for a, scores in table.items():
            scores.sort(reverse=True)
            if scores[0][0] >= threshold and (len(scores) == 1 or scores[1][0] < scores[0][0] * ratio):
                result[a] = scores[0][1]
        return result

    left, right = best(forward), best(reverse)
    return {a: b for a, b in left.items() if right.get(b) == a}


def assertion_hints(identified, current, symbols, vista):
    """Match assertion texts, compensating for systematic line changes within a translation unit."""
    index = defaultdict(set)
    for b, items in vista.items():
        for file, line, text in items:
            if file == symbols[b][0]:
                index[file, text].add((b, line))
    # Unique literals vote on the typical source-line shift. Ignore sparse or contradictory estimates.
    offsets = defaultdict(set)
    for a, unit in identified.items():
        for file, line, text in current.get(a, ()):
            options = index.get((file, text), ())
            if unit == file and len(options) == 1:
                _, old = next(iter(options))
                offsets[file].add((line, line - old))

    def mode(values):
        if not values:
            return None
        delta, count = Counter(values).most_common(1)[0]
        if count >= 3 and 2 * count > len(values):
            return delta
        return None

    # Edits frequently affect just one region of a large file. Prefer a local consensus.
    shifts = {f: mode([d for _, d in points]) or 0 for f, points in offsets.items()}
    locations = {f: sorted(points) for f, points in offsets.items()}

    def shift(file, line):
        points = locations.get(file, ())
        at = bisect.bisect_left(points, (line,))
        local = [d for n, d in points[max(0, at - 4):at + 4] if abs(n - line) <= 200]
        value = mode(local)
        return shifts.get(file, 0) if value is None else value

    weights, evidence = Counter(), defaultdict(set)
    for a, unit in identified.items():
        for file, line, text in sorted(current.get(a, ())):
            options = index.get((file, text), ())
            if unit != file or len(options) > 100:
                continue
            delta = shift(file, line)
            for b, old in sorted(options):
                diff = abs(line - old - delta)
                weights[a, b] += 1 / len(options) + (2 if not diff else 0.35 if diff <= 2 else 0)
                if not diff:
                    evidence[a, b].add("line")
                if len(options) == 1:
                    evidence[a, b].add("unique")
    names = mutual_best(weights, 0.35, 0.67)
    labels = {a: "+".join(sorted(evidence[a, b])) or "text" for a, b in names.items()}
    return names, labels


def alphabetic_ranges(owners, matched, symbols):
    """The linker sorted many, but not all, decorated names within each unit."""
    anchors = defaultdict(list)
    for a, b in sorted(matched.items()):
        if a in owners and symbols[b][0] == owners[a] and symbols[b][1].startswith("?"):
            anchors[owners[a]].append(a)
    ranges = {}
    for a, file in owners.items():
        if a in matched:
            continue
        addresses = anchors[file]
        i = bisect.bisect(addresses, a)
        if 0 < i < len(addresses):
            low, high = addresses[i - 1:i + 1]
            lower, upper = symbols[matched[low]][1], symbols[matched[high]][1]
            if lower < upper and high - low < 32000:
                ranges[a] = lower, upper
    return ranges


def propagate(owners, symbols, seeds, current_graph, vista_graph):
    """Vote on the callers and callees of paired functions. A name remains a hint even after several votes."""
    matched, labels = dict(seeds), {}
    for _ in range(5):
        used = set(matched.values())
        votes, weights = Counter(), Counter()
        for mx, vx, limit in zip(current_graph, vista_graph, (60, 40)):
            for a, b in sorted(matched.items()):
                mn, vn = mx.get(a), vx.get(b)
                if not mn or not vn or max(len(mn), len(vn)) > limit:
                    continue
                weight = (len(mn) * len(vn)) ** -0.35
                for x in mn:
                    if x in matched:
                        continue
                    for y in vn:
                        unit = symbols[y][0]
                        if y in used or not unit or (x in owners and unit != owners[x]):
                            continue
                        votes[x, y] += 1
                        weights[x, y] += weight
        ranges = alphabetic_ranges(owners, matched, symbols)
        in_order = set()
        for x, y in weights:
            if x in owners:
                weights[x, y] *= 1.5
            if x in ranges:
                lower, upper = ranges[x]
                if lower < symbols[y][1] < upper:
                    weights[x, y] *= 1.5
                    in_order.add((x, y))
                else:
                    weights[x, y] *= 0.4
        new = mutual_best(weights, 0.26, 0.72)
        count = len(matched)
        for x, y in new.items():
            if votes[x, y] >= (2 if x in owners else 3) or ((x, y) in in_order and weights[x, y] >= 0.7):
                matched[x] = y
                labels[x] = f"graph{votes[x, y]}"
        if len(matched) == count:
            break
    return matched, labels


def write_edges(out, edges):
    for start, address, kind, target in edges:
        out.write(f"{start:x}\t{address:x}\t{kind}\t{target:x}\n")
        yield start, address, kind, target


def literal_hints(current, vista, symbols):
    """Keep literals used in just one function on each side, ignoring repeats within a function."""
    votes = Counter()
    for text in sorted(current.keys() & vista.keys()):
        if len(current[text]) == len(vista[text]) == 1:
            a, b = next(iter(current[text])), next(iter(vista[text]))
            if b in symbols and symbols[b][0]:
                votes[a, b] += 1
    return {(a, b): f"string{count}" for (a, b), count in votes.items()}


def combine_hints(*sources):
    """Any conflicting pairing excludes both its addresses from initial propagation."""
    forward, reverse, evidence = defaultdict(set), defaultdict(set), defaultdict(set)
    for pairs in sources:
        for (a, b), label in pairs.items():
            forward[a].add(b)
            reverse[b].add(a)
            evidence[a, b].add(label)
    seeds, labels = {}, {}
    for (a, b), reasons in sorted(evidence.items()):
        if len(forward[a]) == len(reverse[b]) == 1:
            seeds[a] = b
            labels[a] = "+".join(sorted(reasons))
    return seeds, labels


def vista_hints(path, identified, owners, texts, graph, validate, current, literals):
    from mcc_vtables import survey

    image = Image(path)
    if image.wide:
        raise ValueError("Expected a 32-bit Vista executable")
    low, high, _ = text_range(image)
    symbols = {a: val for a, val in vista_symbols().items() if low <= a < high}
    starts = sorted(symbols)
    ranges = dict(zip(starts, starts[1:] + [high]))
    if not symbols:
        raise ValueError("No Vista symbols within .text")
    _, vista = assertion_index(assertions_32(image, starts), vista=True)
    old_literals = LiteralUsers(image)
    vista_graph = call_graph(references(image, ranges, old_literals), ranges)
    assertions, reasons = assertion_hints(identified, texts, symbols, vista)
    _, _, slots, _ = survey(current, image)
    seeds, labels = combine_hints(
        {(a, b): reasons[a] for a, b in assertions.items()},
        literal_hints(literals.users, old_literals.users, symbols),
        {(a, b): "slot" for a, b in slots.items() if b in symbols},
    )
    matches, added = propagate(owners, symbols, seeds, graph, vista_graph)
    print(f"Vista suggests {len(seeds)} seed pairs and {len(added)} call graph pairs.")
    if validate:
        check = sorted(a for a in labels if "line" in labels[a])[::5]
        sample = dict(seeds)
        for a in check:
            del sample[a]
        predictions, _ = propagate(owners, symbols, sample, graph, vista_graph)
        counts = Counter(seeds[a] == predictions[a] for a in check if a in predictions)
        print(f"Graph agreed with {counts[True]}/{sum(counts.values())} predictions "
              f"for {len(check)} held-out assertion pairs.")
    labels.update(added)
    return {a: (b, labels[a], *symbols[b]) for a, b in matches.items()}


def check_map(bounds, owners, hints):
    addresses, units = mcc.read_map(mcc.VERSION / "map.txt")
    size_check, unit_check, name_check = Counter(), Counter(), Counter()
    for unit, functions in units.items():
        for name, size in functions.items():
            a = addresses[name]
            good = bounds.get(a) == a + size
            size_check[good] += 1
            if not good:
                print(f"{a:x} boundary disagreement for {name}")
            if a in owners:
                unit_check[owners[a] == unit] += 1
                if owners[a] != unit:
                    print(f"{a:x} predicted {owners[a]}, map has {unit}")
            if a in hints:
                predicted = hints[a][-1]
                # A 32-bit C symbol usually has a leading underscore absent from AMD64.
                same = name == predicted or "_" + name == predicted
                if name.startswith("?"):
                    same = name.split("@", 1)[0] == predicted.split("@", 1)[0]
                name_check[same] += 1
                if not same:
                    print(f"{a:x} suggested {predicted}, map has {name}")
    for label, count in (("bounds", size_check), ("unit", unit_check), ("name stem", name_check)):
        print(f"Map agreement for {label}: {count[True]}/{sum(count.values())}.")


def report(out, bounds, leaves, refs, identified, owners, hints):
    with (out / "leaves.tsv").open("w", encoding="utf-8") as f:
        for a, (end, method, terminal) in sorted(leaves.items()):
            counts = [refs.get(a, {}).get(k, 0) for k in ("call", "jmp", "lea", "ptr")]
            print(f"{a:x}", f"{end:x}", method, terminal, *counts, sep="\t", file=f)
    with (out / "graph_hints.tsv").open("w", encoding="utf-8") as f:
        for a, (b, evidence, unit, name) in sorted(hints.items()):
            print(f"{a:x}", f"{b:x}", evidence, unit, name, sep="\t", file=f)
    units = defaultdict(Counter)
    with (out / "original.tsv").open("w", encoding="utf-8") as f:
        for a, unit in sorted(owners.items()):
            size = bounds[a] - a
            kind = "assert" if a in identified else "between"
            method = "-".join(leaves[a][1:]) if a in leaves else "pdata"
            _, evidence, _, name = hints.get(a, (None, "-", None, "-"))
            print(f"{a:x}", f"{bounds[a]:x}", size, method, kind, unit, evidence, name, sep="\t", file=f)
            units[unit][kind] += 1
            units[unit]["bytes"] += size
            units[unit]["names"] += int(a in hints)
    with (out / "units.tsv").open("w", encoding="utf-8") as f:
        for unit, counts in sorted(units.items()):
            print(unit, counts["assert"], counts["between"], counts["bytes"], counts["names"], sep="\t", file=f)
    print(f"{len(identified)} original assertion groups and {len(owners) - len(identified)} inferred ranges "
          f"in {len(units)} units. Candidate bytes including inferences: {sum(c['bytes'] for c in units.values())}.")
    print("These estimates do not affect matching progress.")


def run(out, vista=None, validate=False):
    image = Image(mcc.DLL)
    if hashlib.sha256(image.data).hexdigest() != mcc.DIGEST:
        raise ValueError(f"Unexpected SHA-256 for {mcc.DLL}")
    out.mkdir(parents=True, exist_ok=True)
    functions = functions_of(image)
    pdata = {a: parts[-1][1] for a, parts in functions.items()}
    if any(a != parts[0][0] or any(x[1] != y[0] for x, y in zip(parts, parts[1:]))
           for a, parts in functions.items()):
        raise ValueError("Non-contiguous unwind pieces")
    literals = LiteralUsers(image) if vista else None
    refs = defaultdict(Counter)
    with (out / "refs.tsv").open("w", encoding="utf-8") as f:
        for _, _, kind, target in write_edges(f, code_pointers(image)):
            refs[target][kind] += 1
    with (out / "edges.tsv").open("w", encoding="utf-8") as f:
        edges = list(write_edges(f, references(image, pdata, literals)))
        for _, _, kind, target in edges:
            refs[target][kind] += 1
        leaves = leaf_bounds(image, pdata, refs)
        leaf_ranges = {a: val[0] for a, val in leaves.items()}
        edges.extend(write_edges(f, references(image, leaf_ranges, literals)))
    print(f"{len(pdata)} unwind groups, {len(leaves)} probable leaves across all engines and libraries.", flush=True)
    bounds = {**pdata, **leaf_ranges}
    homes, texts = assertion_index(assertions_64(image, functions))
    identified, guesses, holdout = bounded_owners(bounds, homes)
    owners = {**identified, **guesses}
    if validate:
        print(f"Interpolated {holdout[True]}/{sum(holdout.values())} held-out file owners correctly.")
    hints = {}
    if vista:
        hints = vista_hints(vista, identified, owners, texts, call_graph(edges, bounds), validate, image, literals)
    report(out, bounds, leaves, refs, identified, owners, hints)
    if validate:
        check_map(bounds, owners, hints)


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--out", type=Path, default=mcc.BUILD / "inventory")
    parser.add_argument("--vista", type=Path, help="optional 32-bit executable for name hints")
    parser.add_argument("--validate", action="store_true", help="audit against held-out evidence and the local map")
    options = parser.parse_args()
    run(options.out, options.vista, options.validate)
