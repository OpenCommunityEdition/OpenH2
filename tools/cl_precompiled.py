#!/usr/bin/env python3
"""tools/cl.py for files that make or read a precompiled header (/Yc or /Yu in their flags in config.json).

usage: cl_precompiled.py DEPFILE OBJECT SOURCE COMMAND...
       cl_precompiled.py DEPFILE NAME.pch HEADER COMMAND...

/Fp names the .pch that an object with /Yu reads and one with /Yc writes, with a list of its headers beside it (.pch.txt). Without /Fp the
object makes its own and deletes it again. The second form makes the .pch of a header, for the files of Visual C++ 2005.

The compiler takes the inline functions of a header that is read with /Yu where they are first needed, not in front of the file's own,
and inlines more of them. So this changes the code.
"""

import hashlib
import os
import re
import sys
from pathlib import Path

import cl
import folded
from cl_cache import Cache


def run(command, source, output, folder, making, seed_pdb=None, save_pdb=None):
    """cl.run, with what wibo needs to write a precompiled header."""
    env = dict(os.environ)
    if making and os.name != "nt" and not cl.service_pack(command):
        # wibo lacks a function of advapi32.dll that writing a precompiled header needs: bootstrap.py puts one here. Visual C++ 2005 gets
        # along with wibo's own.
        dll = str(Path(__file__).absolute().parents[1] / "build/precompiled")
        env["WIBO_PATH"] = os.pathsep.join(filter(None, [dll, env.get("WIBO_PATH")]))
    return cl.run(command, source, output, folder, env, seed_pdb=seed_pdb, save_pdb=save_pdb)


def make(command, header, place, pch, folder):
    """Write the precompiled header. `place` is the folder where a header without a path is found. Returns the exit code and its headers."""
    stub, obj = f"{pch}.cpp", f"{pch}.obj"
    Path(stub).write_text(f'#include "{header}"\n')
    inside = lambda path: os.path.relpath(path, folder).replace("/", "\\")
    flags = [c for c in command if not c.startswith(("/Yu", "/Fp"))]
    code, headers, _ = run(flags + [f"/I{inside(place)}", f"/Yc{header}", f"/Fp{inside(pch)}"], stub, obj, folder, True, save_pdb=pch)
    for path in (stub, obj):
        Path(path).unlink(missing_ok=True)
    if code:
        print(f"{pch}: the precompiled header cannot be written (code {code})")
        Path(pch).unlink(missing_ok=True)
    return code, headers


def main():
    depfile, output, source, *command = sys.argv[1:]
    own = re.match(r"versions/[^/]+/(?=source/)", source)
    folder = os.path.join(os.environ.get("HALO2_FOLDER", own[0] if own else ""), "build", "cl")
    os.makedirs(folder, exist_ok=True)
    os.makedirs(os.path.dirname(output) or ".", exist_ok=True)
    header = next((c[3:] for c in command if c.startswith("/Yu")), None)
    if output.endswith(".pch"):
        code, headers = make(command, header, source[:-len(header) - 1], output, folder)
        if not code:
            Path(f"{output}.txt").write_text("\n".join(headers), encoding="utf-8")
            cl.write_depfile(depfile, output, source, headers)
        return code
    given = next((c[3:] for c in command if c.startswith("/Fp")), None)
    path = given and os.path.normpath(os.path.join(folder, given.replace("\\", "/")))
    command = [c for c in command if not c.startswith("/Fp")]
    # The kept object belongs to this script, too, and to the headers in the precompiled one, not to where that is.
    cache = Cache(source, command + [hashlib.md5(Path(__file__).read_bytes()).hexdigest()])
    kept = None if given and not header else cache.load(output)  # a file that writes the .pch has to run
    if kept:
        headers, messages = kept
        for message in messages:
            print(message)
    else:
        pch, inner = f"{output}.pch", []
        if given and header:
            inner = Path(f"{path}.txt").read_text(encoding="utf-8").splitlines()
        elif header:
            code, inner = make(command, header, os.path.dirname(source), pch, folder)
            if code:
                return code
        if given and not header:
            os.makedirs(os.path.dirname(path), exist_ok=True)
        used = given or os.path.relpath(pch, folder).replace("/", "\\")
        seed_pdb = path if (given and header and "/ZI" in command) else (pch if (header and "/ZI" in command) else None)
        save_pdb = path if (given and not header and "/ZI" in command) else None
        code, headers, messages = run(command + [f"/Fp{used}"], source, output, folder, not header, seed_pdb=seed_pdb, save_pdb=save_pdb)
        for temp in (pch, f"{pch}.pdb", f"{pch}.idb"):
            Path(temp).unlink(missing_ok=True)
        if code:
            return code
        headers += [h for h in inner if h not in headers]
        if given and not header:
            # What the header includes comes before the file's own headers; one too many in the list does no harm.
            Path(f"{path}.txt").write_text("\n".join(headers), encoding="utf-8")
        cl.finish(output, command)
        cache.save(output, headers, messages)
    folded.rewrite(output, folded.load(cl.folded_names(output)))
    cl.write_depfile(depfile, output, source, headers)
    return 0


if __name__ == "__main__":
    sys.exit(main())
