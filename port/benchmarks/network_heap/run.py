#!/usr/bin/env python3
"""Build both fixed network heaps in isolation, then alternate seeded x86 runs."""

import argparse
import hashlib
import platform
import re
import statistics
import subprocess
import sys
import tempfile
from pathlib import Path

HERE = Path(__file__).resolve().parent
sys.path.insert(0, str(HERE.parents[1] / "tools"))
from check_x86 import check_image, compiler
from runner_space import check_runner_space, runner_case

SOURCE = HERE.parents[2] / "versions/02.09.27.09809/source"
KIRK = "75c48a9959e816cf8410e22a317778d2ecd3c321"
FILES = {
    "library/pages.c": "b7d9fdbbc3193f77dd5bb2852161d6070fb20229d2438da5a474d5d398068851",
    "compat/symbol_names.h": "06b54ead4cdba1843ebef325624ffa241c45089d07203e7b1b35f5671c65e363",
    "step8/rockall_heap.cpp": "88ce9494b7e9927564e425f016a12ccd64cf88982b1e1208b04eeaa77ded416e",
}


def prepare(repo, root):
    for name, digest in FILES.items():
        if name.startswith("step8/"):
            data = (HERE / name).read_bytes()
        else:
            data = subprocess.check_output(["git", "-C", repo, "show", f"{KIRK}:port/{name}"])
        if hashlib.sha256(data).hexdigest() != digest:
            raise ValueError(f"unexpected source for {name}")
        path = root / name
        path.parent.mkdir(exist_ok=True)
        path.write_bytes(data)

    # Only the game-owned four-word rows are needed. Keep the terminators and duplicate rows.
    source = (SOURCE / "memory/rockall_heap.cpp").read_text(encoding="utf-8")
    tables = []
    for name in ("g_rockall_small_caches", "g_rockall_large_caches"):
        start = source.index(name + "[]")
        rows = source[source.index("{", start):source.index("};", start) + 2]
        if not re.fullmatch(r"[\d\s{},]+;", rows) or not rows.endswith("{ 0, 0, 0, 0 }\n};"):
            raise ValueError(f"review sep27 {name}")
        tables.append(f"static unsigned long {name}[][4] = {rows}")
    (root / "tables.h").write_text("\n".join(tables), encoding="ascii")

    # Supply only the dependencies used by the isolated allocator files.
    (root / "cseries").mkdir()
    (root / "cseries/cseries.h").write_text(
        "#include <stddef.h>\n#include <assert.h>\n#define match_assert(f,l,x) assert(x)\n"
        "#define MAX(a,b) ((a) > (b) ? (a) : (b))\n", encoding="ascii")
    (root / "xtl.h").write_text('#include "locks.h"\n', encoding="ascii")
    (root / "library/pthread.h").write_text('#include "locks.h"\n', encoding="ascii")


def run(repo):
    with runner_case(256), tempfile.TemporaryDirectory() as directory:
        root = Path(directory)
        prepare(repo, root)
        flags = [*compiler(), "-O2", "-msse2", "-fms-extensions", "-I", root, "-I", HERE, "-I", SOURCE]
        print(platform.platform(), platform.processor(), flush=True)
        subprocess.run([*compiler(), "--version"], check=True)
        page_object = root / "pages.o"
        subprocess.run([*flags, "-x", "c", "-std=c11", "-I", root / "library", "-c", HERE / "pages.c",
                        "-o", page_object], cwd=root, check=True)
        programs = []
        for name in ("kirk", "step8"):
            exe = root / ("benchmark_" + name + (".exe" if sys.platform == "win32" else ""))
            objects = [page_object] if name == "kirk" else []
            subprocess.run([*flags, "-std=c++17", "-fuse-ld=lld", HERE / "benchmark.cpp",
                            HERE / (name + ".cpp"), *objects, "-o", exe], cwd=root, check=True)
            check_image(exe, sys.platform)
            programs.append(exe)
        results = {}
        for trial in range(6):
            for exe in programs:
                check_runner_space(8, root)
                output = subprocess.check_output([exe, str(trial)], cwd=root, text=True, timeout=90)
                print(output, end="", flush=True)
                for line in output.splitlines():
                    if line.startswith("heap,"):
                        _, name, _, size, work, *values = line.split(",")
                        results.setdefault((name, size, work), []).append(list(map(int, values)))
            programs.reverse()
        print("median,candidate,bytes,case,success,failed,live_peak,total_peak,largest,ops_s,"
              "alloc_p50_ns,alloc_p99_ns,free_p50_ns,free_p99_ns")
        if len(results) != 16:
            raise ValueError("incomplete benchmark")
        for key, trials in results.items():
            if len(trials) != 6 or any(row[:5] != trials[0][:5] for row in trials):
                raise ValueError(f"inconsistent allocation results for {key}")
            medians = [statistics.median(column) for column in zip(*trials)]
            print("median", *key, *medians, sep=",")


if __name__ == "__main__":
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("repository", type=Path, help="local halo2-decompiled Git repository containing the pin")
    run(parser.parse_args().repository.resolve())
