"""Find original-engine functions called by matched MCC code and named in the Vista source map."""

from collections import defaultdict
from pathlib import Path

from mcc_inventory import references, vista_symbols
from mcc_vtables import method_bounds
from pe64_survey import functions_of

VISTA_SOURCE = Path("versions/07.08.24.1808/source")


def game_names(symbols, source):
    """Keep ordinary free functions and methods whose qualified name has one Vista source unit."""
    owners = defaultdict(set)
    for unit, name in symbols:
        if not name.startswith("?") or name.startswith("??") or "@@" not in name:
            continue
        owners[name.split("@@", 1)[0]].add(unit)
    result = set()
    available = {}
    for name, units in owners.items():
        if len(units) != 1:
            continue
        unit = next(iter(units))
        if not unit or not unit.endswith(".cpp"):
            continue
        if unit not in available:
            available[unit] = (source / unit).is_file()
        if available[unit]:
            result.add(name)
    return result


def call_sizes(image, lines, ranges, known):
    """Count only bounded, unambiguous external code targets. Never infer the rest of an interval."""
    labels = defaultdict(set)
    for line in lines:
        if not line or line.startswith("#"):
            continue
        address, size, kind, symbol = line.split()
        if size == "-" and kind == "f":
            labels[int(address, 16)].add(symbol.split("@@", 1)[0])
    eligible = {a for a, names in labels.items() if len(names) == 1 and a not in known and a not in ranges}
    if not eligible:
        return {}
    wanted = {name for a in eligible for name in labels[a]}
    symbols = ((u, n) for u, n in vista_symbols().values() if n.split("@@", 1)[0] in wanted)
    original = game_names(symbols, VISTA_SOURCE)
    eligible = {a for a in eligible if labels[a] <= original}
    targets = {a for _, _, op, a in references(image, ranges) if op in ("call", "jmp") and a in eligible}
    if not targets:
        return {}
    groups = functions_of(image)
    pdata = {a: parts[-1][1] for a, parts in groups.items()}
    sizes = {}
    for a, (end, _) in method_bounds(image, pdata, targets):
        sizes[a] = sum(hi - lo for lo, hi in groups[a]) if a in groups else end - a
    return sizes
