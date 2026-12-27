"""check_initializers.py: compare the initializers of global objects in May 2003 (_$E1: .text$yc, called through .CRT$XCU) with the
original's. The map does not list them, so they are not part of the progress. Run it after bootstrap.py and `ninja may03`:

  python tools/check_initializers.py              a line for every object that differs, and the totals
  python tools/check_initializers.py -v NAME      every initializer of the objects whose name contains NAME, original and ours
  python tools/check_initializers.py --names      names the initializers and what they set give away, as lines for symbols.txt

The original's table ___xc_a..___xc_z lists its initializers in the order of the linked objects. The variables they set, and the
constants they read, lie between public symbols of known objects, which tells the possible objects of each one. Eight of them belong to
real_math.h and look the same in every file: next to an object without any, it is not certain which of the two has them."""
import argparse, bisect, collections, heapq, itertools, json, re, struct, sys
from pathlib import Path
sys.path[:0] = [str(Path(__file__).resolve().parents[1]), str(Path(__file__).resolve().parent)]
import capstone
import bootstrap as b
b.select('may03')
from linker_map import LinkerMap
from name_statics import Compiled
from xbe import load as load_executable

X86 = capstone.x86
LIBRARIES = ('executable', 'blamlibXboxCache_Symbols', 'libtiffXboxCache_Symbols')
SECTIONS = ('.text', '.rdata', '.data', '.bss')
cfg = b.load_json(b.CONFIG_DIR / 'config.json')
xbe, linker_map = load_executable(b.executable(cfg)), LinkerMap(b.original(cfg, 'map'))
delta = xbe.pe_base - linker_map.base
units = json.load(open(b.SPLIT_DIR / 'units.json'))
SOURCES = {t: s for l in b.load_json(b.CONFIG_DIR / 'objects.json').values() for s, t in l['objects'].items()}
text = xbe.section('.text')
md = capstone.Cs(capstone.CS_ARCH_X86, capstone.CS_MODE_32)
md.detail = True


def home(s): return (s.library or 'executable') + '/' + s.object


bss = next(c for c in linker_map.contributions if c.name == '.bss')
first = next(s for s in linker_map.symbols if s.segment == bss.segment)
BSS = first.address + delta - first.offset + bss.offset


def section_of(a):
    for z in xbe.sections:
        if z.va <= a < z.va + max(z.vsize, z.raw_size): return '.bss' if z.name == '.data' and a >= BSS else z.name


publics = collections.defaultdict(list)
name_at = collections.defaultdict(set)      # address -> names
for s in linker_map.symbols:
    a = s.address + delta
    if s.object and not s.object.startswith('<') and section_of(a) and not s.static:
        publics[section_of(a)].append((a, home(s), s.name))
        name_at[a].add(s.name)
address_of = {}                             # public name -> address
for k in publics:
    for a, o, n in publics[k]: address_of[n] = a
listed = {a for v in publics.values() for a, _, _ in v}
for k, u in units.items():  # strings, constants and the named static variables tell their object too
    for n, e in u.items():
        a = e['address']
        if not n.startswith(('data_', 'sub_')): name_at[a].add(n)
        if a not in listed and k.split('/')[0] in LIBRARIES and 'section' in e and not n.startswith('_D3D'): publics[section_of(a)].append((a, k, n))
for k in publics: publics[k].sort()
STARTS = {k: [a for a, _, _ in v] for k, v in publics.items()}


def link_order():
    """The objects of our libraries as they were linked: the same order holds in all four sections."""
    ours = lambda o: o.split('/')[0] in LIBRARIES and o.endswith('.obj')
    after, before, nodes, text_rank = collections.defaultdict(set), collections.Counter(), set(), {}
    for k in SECTIONS:
        q = [o for o, _ in itertools.groupby(o for _, o, _ in publics[k] if ours(o))]
        again = [o for o, c in collections.Counter(q).items() if c > 1]
        if again: print(k, 'is not in the order of the objects:', again[:8])
        q = list(dict.fromkeys(q))
        nodes |= set(q)
        if k == '.text': text_rank = {o: i for i, o in enumerate(q)}
        for i, o in enumerate(q):  # objects without functions: as late as possible
            if o not in text_rank: text_rank[o] = min((text_rank[p] for p in q[i + 1:] if p in text_rank), default=1e9) - 0.5
        for p, o in zip(q, q[1:]):
            if o not in after[p]: after[p].add(o); before[o] += 1
    ready, result = [(text_rank[o], o) for o in nodes if not before[o]], []
    heapq.heapify(ready)
    while ready:
        _, o = heapq.heappop(ready); result.append(o)
        for p in after[o]:
            before[p] -= 1
            if not before[p]: heapq.heappush(ready, (text_rank[p], p))
    assert len(result) == len(nodes), 'the sections contradict each other'
    return result


LINK = link_order()
RANK = {o: i for i, o in enumerate(LINK)}


def interval(a):
    """First and last object that the thing at this address can belong to."""
    k = section_of(a)
    if k not in SECTIONS: return 0, len(LINK) - 1
    v = publics[k]; i = bisect.bisect_right(STARTS[k], a) - 1; j = i
    while j >= 0 and v[j][1] not in RANK: j -= 1
    lo = RANK[v[j][1]] if j >= 0 else 0
    if i >= 0 and v[i][0] == a and v[i][1] in RANK: return lo, lo
    j = i + 1
    while j < len(v) and v[j][1] not in RANK: j += 1
    return lo, RANK[v[j][1]] if j < len(v) else len(LINK) - 1


def foreign_data(a):
    """Whether this is a variable of a library, such as Havok, which are linked after ours."""
    k = section_of(a)
    if k not in SECTIONS[1:]: return False
    v = publics[k]; i = bisect.bisect_left(STARTS[k], a)
    return i < len(v) and v[i][0] == a and v[i][1] not in RANK and k != '.rdata'


def shape(i, refs):
    """The instruction with @ for the references in it: {'imm': ..., 'disp': ...}."""
    if i.mnemonic == 'call' or i.mnemonic[0] == 'j': return i.mnemonic
    p = []
    for o in i.operands:
        if o.type == X86.X86_OP_REG: p.append(i.reg_name(o.reg))
        elif o.type == X86.X86_OP_IMM: p.append('@' if 'imm' in refs else f'{o.imm & 0xFFFFFFFF:x}')
        else: p.append(f'{o.size}[{i.reg_name(o.mem.base) or ""}+{i.reg_name(o.mem.index) or ""}*{o.mem.scale}+{"@" if "disp" in refs else o.mem.disp}]')
    return i.mnemonic + ' ' + ','.join(p)


def disassemble(code, at, references):
    out, limit = [], 0
    for i in md.disasm(code, at):
        refs = references(i)
        branch = i.mnemonic[0] == 'j' and i.operands[0].type == X86.X86_OP_IMM
        if refs:
            out.append((shape(i, refs), refs.get('disp', refs.get('imm'))))
            if len(refs) == 2: out.append(('  @', refs['imm']))
        else: out.append((f'{i.mnemonic} +{i.operands[0].imm - at:x}' if branch else f'{i.mnemonic} {i.op_str}', None))
        if branch and not refs: limit = max(limit, i.operands[0].imm)
        if (i.mnemonic in ('ret', 'int3') or i.mnemonic == 'jmp' and refs) and i.address >= limit: break
    return out


def original(at):
    def references(i):
        found = {}
        for o in i.operands:
            k, v = ('imm', o.imm) if o.type == X86.X86_OP_IMM else ('disp', o.mem.disp) if o.type == X86.X86_OP_MEM else ('', 0)
            v &= 0xFFFFFFFF
            if v >= 0x12000 and section_of(v) and not (i.mnemonic[0] == 'j' and at <= v < at + 0x2000): found[k] = v
        return found
    return disassemble(xbe.read(at, min(0x4000, text.end - at)), at, references)


class Ours:
    def __init__(self, unit):
        self.unit, self.source, self.inits = unit, SOURCES.get(unit), []
        self.math = self.used = None
        path = b.OBJECT_DIR / (self.source.rsplit('.', 1)[0] + '.obj') if self.source else None
        self.exists = bool(path and path.exists() and Path(self.source).exists())
        if not self.exists: return
        self.compiled = Compiled(path); self.coff = self.compiled.coff
        for z in self.coff.sections:
            if z.name == '.CRT$XCU':
                for o, i, _ in sorted(z.relocations):
                    s = self.coff.symbols[i]
                    self.inits.append(self.code(s, s.value + int.from_bytes(z.data[o:o + 4], 'little')))

    def needs_math(self):
        """Whether it has code of real_math.h, and so its constants."""
        if self.math is None:
            self.math = any(s and s.type == 0x20 and s.section > 0 and s.name[:1] == '?' and s.name[1:].split('@')[0] in REAL_MATH for s in self.coff.symbols)
        return self.math

    def code_only(self, n):
        """Whether only code uses this string or constant. Those come after the constants of real_math.h in the object, and the
        linker keeps that order; strings in the values of variables can be on both sides."""
        if self.used is None:
            self.used = {}
            for z in self.coff.sections if self.exists else ():
                code = z.name.startswith('.text')
                for _, i, _ in z.relocations:
                    q = self.coff.symbols[i].name
                    self.used[q] = self.used.get(q, True) and code
        return n.startswith(('??_C@', '__real@')) and self.used.get(n, False)

    def code(self, symbol, at):
        z = self.coff.sections[symbol.section - 1]
        relocations = {o: (self.coff.symbols[i], int.from_bytes(z.data[o:o + 4], 'little', signed=True)) for o, i, _ in z.relocations}
        def references(i):
            found = {}
            for o in range(i.address, i.address + i.size):
                if o in relocations: found['disp' if i.disp_offset and o == i.address + i.disp_offset else 'imm'] = self.compiled.owner(*relocations[o])
            return found
        return [('_$E', symbol.name)] + disassemble(bytes(z.data[at:]), at, references)

    def value(self, symbol, addend, size=None):
        if symbol.section <= 0: return None
        z = self.coff.sections[symbol.section - 1]
        if not z.data: return None
        end = self.compiled.end(symbol) if size is None else symbol.value + addend + size
        masked = {o + k for o, _, _ in z.relocations for k in range(4)}
        return [None if p in masked else z.data[p] for p in range(symbol.value + addend, min(end, len(z.data)))]


REAL_MATH = set(re.findall(r'^(?:__force)?inline [^(\n]*?(\w+)\(', (b.SOURCE_DIR / 'math/real_math.h').read_text(encoding='latin1'), re.M))


def width(op): return int(op.split('[')[0].split()[-1].split(',')[-1]) if '[' in op and op.split('[')[0].split()[-1].split(',')[-1].isdigit() else None


destructors = []                            # (address, object, our name, equal)


def compare(o, unit, ours, names):
    """Differences of two initializers. `names` collects (address, our name) of things the original has no name for."""
    ours = ours[1:]; out = []
    if [x[0] for x in o] != [x[0] for x in ours]:
        for p, q in zip(o, ours):
            if p[0] != q[0]: out.append(f'{say(p)}  /  {say(q)}'); break
        else: out.append(f'{len(o)} / {len(ours)} instructions')
        return out, True
    known = units.get(unit.unit, {})
    for (op, r), (_, q) in zip(o, ours):
        if r is None: continue
        if not isinstance(q, tuple): out.append(f'{op}: {name(r)} / {q}'); continue
        s, add = q
        if s.name.startswith('_$E') and s.section > 0 and section_of(r) == '.text':  # what it gives to atexit
            below, _ = compare(original(r), unit, unit.code(s, s.value + add), names)
            out += [f'destructor {r:x} {s.name}: {x}' for x in below]
            destructors.append((r, unit.unit, s.name, not below))
            continue
        want = known[s.name]['address'] if s.name in known else address_of.get(s.name) if s.storage == 2 else None
        if want is not None:
            if want + add != r: out.append(f'{name(r)} / {s.name}+{add}')
            continue
        if section_of(r) == '.rdata':
            v = unit.value(s, add, width(op)) if width(op) else unit.value(s, add)
            if v is not None:
                if any(c is not None and c != e for c, e in zip(v, xbe.read(r, len(v)))):
                    out.append(f'constant {name(r)} {xbe.read(r, min(8, len(v))).hex()} / {s.name} {bytes(c or 0 for c in v[:8]).hex()}')
                continue
        if r in name_at and not add and s.storage == 2: out.append(f'{name(r)} / {s.name}'); continue
        names.append((r - add, s))
    return out, False


def name(r): return '|'.join(sorted(name_at[r])[:2]) if r in name_at else f'{r:x}'


def say(x):
    op, r = x
    return op + ('' if r is None else f' <{name(r) if isinstance(r, int) else r if isinstance(r, str) else r[0].name + (f"+{r[1]}" if r[1] else "")}>')


MATH = [0, 0, 8, 4, -16, -12, -8, -4]  # offsets of the constants of real_math.h that its eight initializers copy


def is_math(group):
    if len(group) < 8: return False
    refs = [[r for _, r in o if r is not None] for _, o in group]
    if any(len(r) != 2 or len(o) != 6 or section_of(r[0]) != '.rdata' for r, (_, o) in zip(refs, group)): return False
    return [r[0] - refs[0][0] for r in refs] == MATH and [r[1] - refs[0][1] for r in refs] == list(range(0, 32, 4))


OUR_MATH = ['_k_cosine45', '_k_sine45', '_k_cosine60', '_k_sine60', '_k_full_circle', '_k_half_circle', '_k_quarter_circle', '_k_eighth_circle']


def our_math(group):
    return len(group) == 8 and all(len(o) == 7 and isinstance(o[4][1], tuple) and o[4][1][0].name == n for o, n in zip(group, OUR_MATH))


def score(p, q, objects):
    (kind, lo, hi, group), (rank, okind, ogroup) = p, q
    if not lo <= rank <= hi or kind != okind: return None
    if kind == 'math': return 15 if objects[rank].needs_math() else 10
    diff, differs = compare(group[0][1], objects[rank], ogroup[0], [])
    if not diff: return 12
    o, u = group[0][1], ogroup[0][1:]
    names = lambda L, f: {f(r) for _, r in L if r is not None}
    a = names(o, name); c = {r[0].name for _, r in u if isinstance(r, tuple)}
    same = sum(bool(set(n.split('|')) & c) for n in a if not n[0].isdigit())
    equal = sum(x[0] == y[0] for x, y in zip(o, u)) / max(len(o), len(u))
    return 1 + 3 * min(same, 2) + 2 * equal if same or equal > 0.5 else None


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument('--blocks', action='store_true', help='which objects have the constants of real_math.h')
    parser.add_argument('-v', '--verbose'); parser.add_argument('--names', action='store_true')
    args = parser.parse_args()
    begin, end = (next(s.address + delta for s in linker_map.symbols if s.name == n) for n in ('___xc_a', '___xc_z'))
    table = [a for a in struct.unpack(f'<{(end - begin) // 4}I', xbe.read(begin, end - begin)) if a]
    inits = [(a, original(a)) for a in table]
    # The runtime's and the libraries' own do not touch our objects.
    rows, first_foreign, objects = [], None, [Ours(o) for o in LINK]
    for a, o in inits:
        lo, hi = 0, len(LINK) - 1
        for _, r in o:
            if r is not None and section_of(r) in ('.rdata', '.data', '.bss') and r not in name_at:
                l, h = interval(r); lo, hi = max(lo, l), min(hi, h)
        rows.append((a, o, lo, hi))
        if first_foreign is None and any(r is not None and foreign_data(r) for _, r in o): first_foreign = len(rows) - 1
    foreign = {i for i, (a, o, lo, hi) in enumerate(rows) if i >= (first_foreign or len(rows)) or not text.va <= a < text.end}
    tokens, i = [], 0
    while i < len(rows):
        if i in foreign: i += 1; continue
        group = [(a, o) for a, o, _, _ in rows[i:i + 8]]
        n = 8 if is_math(group) else 1
        part = rows[i:i + n]
        if n == 8:
            at = min(r for _, o in group for _, r in o if r is not None and section_of(r) == '.rdata')
            v = publics['.rdata']; k = bisect.bisect_right(STARTS['.rdata'], at) - 1
            lo, hi = max(r[2] for r in part), min(r[3] for r in part)
            for a, o, name in v[max(k - 40, 0):k + 1]:
                if o in RANK and objects[RANK[o]].code_only(name): lo = max(lo, RANK[o] + 1)
            part = [(0, 0, lo, hi)]
        tokens.append(['math' if n == 8 else 'one', max(r[2] for r in part), min(r[3] for r in part), group[:n]]); i += n
    low = 0
    for t in tokens: low = t[1] = max(low, t[1])
    high = len(LINK) - 1
    for t in reversed(tokens): high = t[2] = min(high, t[2])
    bad = [t for t in tokens if t[1] > t[2]]
    if bad: print(len(bad), 'initializers whose references contradict each other, first at', hex(bad[0][3][0][0]))

    mine = []
    for rank, o in enumerate(objects):
        L, i = o.inits, 0
        while i < len(L):
            n = 8 if our_math(L[i:i + 8]) else 1
            mine.append((rank, 'math' if n == 8 else 'one', L[i:i + n])); i += n
    # Best alignment of both lists.
    n, k = len(tokens), len(mine)
    best = [[0.0] * (k + 1) for _ in range(n + 1)]; step = [[0] * (k + 1) for _ in range(n + 1)]
    for i in range(1, n + 1):
        t, row, up = tokens[i - 1], best[i], best[i - 1]
        for j in range(1, k + 1):
            v, w = (up[j], 1) if up[j] >= row[j - 1] else (row[j - 1], 2)
            if t[1] <= mine[j - 1][0] <= t[2]:
                s = score(t, mine[j - 1], objects)
                if s is not None and up[j - 1] + s > v: v, w = up[j - 1] + s, 3
            row[j] = v; step[i][j] = w
    # What every best alignment has in common is certain; blocks of real_math.h look alike and can move to a neighbour.
    back = [[0.0] * (k + 1) for _ in range(n + 1)]; can, cannot = collections.defaultdict(set), set()
    scores = {}
    for i in range(n - 1, -1, -1):
        t = tokens[i]
        for j in range(k - 1, -1, -1):
            v = max(back[i + 1][j], back[i][j + 1])
            if t[1] <= mine[j][0] <= t[2]:
                s = score(t, mine[j], objects)
                if s is not None: scores[i, j] = s; v = max(v, back[i + 1][j + 1] + s)
            back[i][j] = v
    top = best[n][k] - 1e-6
    for (i, j), s in scores.items():
        if best[i][j] + s + back[i + 1][j + 1] >= top: can[j].add(i)
    for j in range(k):
        if any(best[i][j] + back[i][j + 1] >= top for i in range(n + 1)): cannot.add(j)
    if args.blocks:
        sure = {}
        for j in range(k):
            if mine[j][1] == 'math': sure[mine[j][0]] = 'yes' if j not in cannot else 'maybe' if can[j] else 'no'
        spare = [t for i, t in enumerate(tokens) if t[0] == 'math' and best[n][k] - 1e-6 <= max(best[i][j] + back[i + 1][j] for j in range(k + 1))]
        for r, o in enumerate(objects):
            print(o.unit, sure.get(r, 'none' if o.exists else 'unwritten'), 'needs' if o.exists and o.needs_math() else '-', sum(t[1] <= r <= t[2] for t in spare))
        for t in spare: print('#', hex(t[3][0][0]), LINK[t[1]:t[2] + 1])
        return
    pairs, i, j = [], n, k
    while i or j:
        w = step[i][j] if i and j else 1 if i else 2
        if w == 3: i -= 1; j -= 1; pairs.append((i, j))
        elif w == 1: i -= 1; pairs.append((i, None))
        else: j -= 1; pairs.append((None, j))
    pairs.reverse()

    unsure = collections.Counter(); result, stray, names = collections.defaultdict(lambda: collections.defaultdict(list)), [], collections.defaultdict(list)
    destructors.clear()
    for i, j in pairs:
        size = len(tokens[i][3] if i is not None else mine[j][2])
        if j is None: stray.append(i); continue
        rank = mine[j][0]; o = objects[rank]
        if i is None: result[rank]['too many'].append((size, None, mine[j], '' if not can[j] else ' or one of its neighbours')); continue
        differences = []
        for (a, code), ours in zip(tokens[i][3], mine[j][2]):
            differences += compare(code, o, ours, names[rank])[0]
            names[rank].append((a, ours[0][1]))
        maybe = j in cannot
        if maybe: unsure[LINK[rank]] += size
        result[rank]['different' if differences else 'equal'].append((size, tokens[i], mine[j], differences))
    total = collections.Counter()
    for i in stray:
        kind, lo, hi, group = tokens[i]
        without = [r for r in range(lo, hi + 1) if not objects[r].exists]
        lo_rank = lo
        result[lo if lo == hi else ('?', lo, hi)]['missing'].append((len(group), tokens[i], None))
    for rank in sorted(result, key=lambda r: (r, r, 0) if isinstance(r, int) else (r[1], r[2], 1)):
        r = result[rank]
        title = LINK[rank] if isinstance(rank, int) else f'{LINK[rank[1]]} .. {LINK[rank[2]]}'
        count = {w: sum(x[0] for x in r[w]) for w in ('equal', 'different', 'missing', 'too many')}
        total.update(count)
        verbose = args.verbose and args.verbose in title
        # The names of one variable have to agree within an object.
        if isinstance(rank, int):
            by_name = collections.defaultdict(set)
            for a, s in names[rank]:
                if not isinstance(s, str): by_name[s.name].add(a)
            clash = {q: v for q, v in by_name.items() if len(v) > 1 and not q.startswith(('$', '??_C@', '__real'))}
            if clash: print(f'{title}: one name of ours, several addresses:', {q: [hex(a) for a in v] for q, v in list(clash.items())[:3]}); total['objects with a clash'] += 1
        if args.names or not verbose and not any(count[w] for w in ('different', 'missing', 'too many')): continue
        print(f'{title}: ' + ', '.join(f'{c} {w}' for w, c in count.items() if c))
        for size, t, u, diff in r['different']: print(f'    different {t[3][0][0]:x} {u[2][0][0][1]}: ' + '; '.join(diff[:4]))
        for size, t, _ in r['missing']: print(f'    missing {t[3][0][0]:x} ' + ('real_math.h' if t[0] == 'math' else ' | '.join(say(q) for q in t[3][0][1])[:300]))
        for size, _, u, note in r['too many']: print(f'    too many {u[2][0][0][1]}{note} ' + ('real_math.h' if u[1] == 'math' else ' | '.join(say(q) for q in u[2][0][1:])[:300]))
        if verbose:
            for w in ('equal', 'different'):
                for size, t, u, diff in r[w]:
                    for (a, code), ours in zip(t[3], u[2]):
                        print(f'  {w} {a:x} {ours[0][1]}'); [print(f'      {say(p):90} {say(q)}') for p, q in zip(code, ours[1:])]
    if args.names:
        lines = {}
        for rank in sorted(names):
            for a, q in names[rank]:
                n = q if isinstance(q, str) else q.name
                size = '' if isinstance(q, str) else f' size:0x{objects[rank].compiled.end(q) - q.value:X}'
                if a not in name_at and not n.startswith(('$', '.')): lines[f'{n} = 0x{a:08X} {LINK[rank].split("/")[1]}{size}'] = 1
        for a, o, n, same in destructors: lines[f'{n} = 0x{a:08X} {o.split("/")[1]}'] = 1
        print('\n'.join(lines))
        return
    print(f'{len(table)} initializers in the original, {len(foreign)} of them of libraries; ours {sum(len(o.inits) for o in objects)}')
    print(dict(total))
    done = {(a, o, n): same for a, o, n, same in destructors}
    yd = next(c for c in linker_map.contributions if c.name == '.text$yd')
    code = xbe.read(text.va + yd.offset, yd.size)
    there = {text.va + yd.offset + i for i in range(0, yd.size, 16) if code[i:i + 3] == b'\x55\x8B\xEC'}
    print(f'{len(there)} destructors for atexit in the original, {len({a for (a, _, _), same in done.items() if same} & there)} equal, '
          f'{sum(not same for same in done.values())} different')
    if unsure: print('equal, but can also belong to a neighbour that has too many:', ', '.join(o.split('/')[1] for o in unsure))


main()
