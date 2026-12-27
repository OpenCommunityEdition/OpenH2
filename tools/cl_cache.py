"""Reuse objects when nothing that matters to them changed.

A change to a header makes ninja compile every file that includes it, for each version. Often the object cannot
change: the edit was in a comment, or in the part of an `#ifdef DEBUG` that this version leaves out. So an object
is kept under a hash of its command and of all files it was made from, without those parts. Versions with the same
flags share it, such as the Windows programs of May 2003: it is kept as it was before tools/folded.py.

The objects are in build/cache, which can be deleted at any time. HALO2_CACHE=0 turns this off.
"""

import hashlib
import os
import re
import shutil
from pathlib import Path

FOLDER = Path("build/cache")
MESSAGE = "> "
TOKEN = re.compile(r'"(?:\\.|[^"\\\n])*"|\'(?:\\.|[^\'\\\n])*\'|/\*.*?\*/|//[^\n]*', re.S)
DIRECTIVE = re.compile(r"\s*#\s*(ifdef|ifndef|if|elif|else|endif)\b\s*(\w*)")
# Macros with __LINE__ make the code depend on where a line is.
LINES_MATTER = re.compile(r"\brandom|__LINE__")


def relevant(text, debug, keep_lines):
    """The text without comments and without what `#ifdef DEBUG` leaves out."""
    text = TOKEN.sub(lambda m: m[0] if m[0][0] in "\"'" else " " + "\n" * m[0].count("\n"), text.replace("\r", ""))
    result, stack = [], []  # stack: None for other conditions, else whether this branch of DEBUG counts
    for line in text.split("\n"):
        m = DIRECTIVE.match(line)
        if m:
            kind = m[1]
            if kind in ("ifdef", "ifndef", "if"):
                stack.append((kind == "ifdef") == debug if m[2] == "DEBUG" and kind != "if" else None)
            elif kind == "endif" and stack:
                stack.pop()
            elif stack and stack[-1] is not None:
                stack[-1] = not stack[-1]
        elif False in stack:
            line = ""
        line = line.rstrip()
        if line or keep_lines:
            result.append(line)
    return "\n".join(result)


def store(path, write):
    """Write a file so that others never see half of it."""
    path.parent.mkdir(parents=True, exist_ok=True)
    temporary = path.with_name(f"{path.name}.{os.getpid()}")
    write(temporary)
    os.replace(temporary, path)


class Cache:
    def __init__(self, source, command):
        self.enabled = os.environ.get("HALO2_CACHE") != "0"
        self.source = source
        self.debug = "/DDEBUG" in command
        tools = [Path(__file__).with_name(n).read_bytes() for n in ("cl.py", "undecorated.py")]
        # Several worktrees can share a cache: links in them lead to the same compiler.
        command = [os.path.realpath(c) if os.path.isabs(c) and os.path.exists(c) else c for c in command]
        self.command = hashlib.md5("\0".join([source, *command]).encode() + b"".join(tools)).hexdigest()
        self.list = FOLDER / self.command[:2] / f"{self.command}.txt"  # what it includes, as of the last time

    def key(self, files):
        h = hashlib.md5(self.command.encode())
        for path in files:
            h.update(f"{path}\0{self.digest(path)}\0".encode())
        digest = h.hexdigest()
        return FOLDER / digest[:2] / digest

    def digest(self, path):
        """The hash of what matters in a file. Kept too, because every object includes a hundred files."""
        status = os.stat(path)
        name = hashlib.md5(f"{path}\0{status.st_mtime_ns}\0{status.st_size}\0{self.debug}".encode()).hexdigest()
        kept = FOLDER / "files" / name
        try:
            return kept.read_text()
        except OSError:
            pass
        text = Path(path).read_bytes().decode("latin1")
        source = path == self.source
        if source or path.startswith("versions/"):
            text = relevant(text, self.debug, source or LINES_MATTER.search(text))
        digest = hashlib.md5(text.encode("latin1")).hexdigest()
        store(kept, lambda p: p.write_text(digest))
        return digest

    def load(self, obj):
        """Copy a kept object to its place and return the headers it includes and the compiler's messages, or None."""
        if not self.enabled:
            return None
        try:
            lines = self.list.read_text(encoding="utf-8").splitlines()
            headers = [line for line in lines if not line.startswith(MESSAGE)]
            kept = self.key([self.source, *headers])
            shutil.copyfile(kept, obj)
            os.utime(kept)
            return headers, [line[len(MESSAGE):] for line in lines if line.startswith(MESSAGE)]
        except OSError:
            return None

    def save(self, obj, headers, messages):
        if not self.enabled:
            return
        kept = self.key([self.source, *headers])
        for path, write in ((kept, lambda p: shutil.copyfile(obj, p)),
                            (self.list, lambda p: p.write_text("\n".join(headers + [MESSAGE + m for m in messages]), encoding="utf-8"))):
            store(path, write)
