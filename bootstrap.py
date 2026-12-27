#!/usr/bin/env python3
"""Set up the decomp: get the tools, split the original binaries, write build.ninja and objdiff.json.

Every folder in config/ is one version of the game, with a short name in its config.json ("symbols", "profile"). Versions
whose original files are not there are left out.

Run it again after adding a source file or editing anything in config/. A split is only redone when one of its inputs
changed.
"""

import argparse
import contextlib
import functools
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import tempfile
import urllib.request
import zipfile
from pathlib import Path

ROOT = Path(__file__).resolve().parent
DEFAULT = "symbols"
TOOLS_DIR = Path("build/tools")
XDK_DIR = Path("external_libraries/xdk/xbox")
HAVOK_DIR = Path("external_libraries/havok2")
ROCKALL_DIR = Path("external_libraries/rockall")
ATLMFC_DIR = Path("external_libraries/atlmfc")
HAVOK_VERSION = (2, 3, 0)

WINDOWS = os.name == "nt"
GITHUB = "https://github.com"
DELINK = "HaydnTrigg/delink/releases/download/v0.20.0"
OBJDIFF = "encounter/objdiff/releases/download/v3.8.3"
TOOLS = {
    "delink": (f"{GITHUB}/{DELINK}/delink-windows-x86_64.exe",
               "32f0d346b72a2e0ede3a8b1562365c2b4380f6f2993bc072cc4fabec8c16191e") if WINDOWS else
              (f"{GITHUB}/{DELINK}/delink-linux-x86_64",
               "ef0b1f394de236b63dd3ac7cc00daae3366385d50bf3cd19b3b74f32cd94958a"),
    "objdiff-cli": (f"{GITHUB}/{OBJDIFF}/objdiff-cli-windows-x86_64.exe",
                    "dd12dfb5e9e94a7f6c949a37e1815963cf2cffe4c87b4999b7ebc8c15b398a1f") if WINDOWS else
                   (f"{GITHUB}/{OBJDIFF}/objdiff-cli-linux-x86_64",
                    "e823ae932a56c68dcd86b68d12f2268c953e0c027402162c8a6dfa6a00d65008"),
}
if not WINDOWS:
    # Runs cl.exe without Wine.
    TOOLS["wibo"] = (f"{GITHUB}/decompals/wibo/releases/download/1.3.0/wibo-i686",
                     "0c84510f18d3236771d31865900b3cf99911541f1c2cda2895f9be287cabe191")

DEFAULT_COMPILER = "13.10.3077"
COMPILERS = {  # version of cl: its folder in build/compilers, URL, SHA-256. `compiler` in config.json chooses one.
    # Called msvc7.0, but it is Visual C++ .NET 2003, byte for byte the compiler of Xbox SDK 5849.
    "13.10.3077": ("vc71-13.10.3077", f"{GITHUB}/OmniBlade/decomp.me/releases/download/msvcwin9x/msvc7.0.tar.gz",
                   "49eba7f9f72644f6f872a4176baeac544e8b5dfb2be1f47bb4d439b1136ffeac"),
    # Visual C++ .NET 2002. Its c1xx.dll and c2.dll are those of Xbox SDK 4627 and 5344.
    "13.00.9466": ("vc70-13.00.9466", "https://archive.org/download/compiler-microsoft-visual-c-cl-7.0-win32/msvc7.0.tar.gz",
                   "9b995af7ff4b31f7d8cc91194f54e21a0a07ff6be360a94e9aa3686649b3f072"),
    # Visual C++ 2005 with Service Pack 1: the compiler of Halo 2 Vista. At the end of a catch block it stores the state, the one without does not.
    "14.00.50727.762": ("vc80sp1-14.00.50727.762", "https://archive.org/download/compiler-microsoft-visual-c-cl-8.0sp1-win32/"
                        "0d6f444cfc120e4e62a092726844fa310c74b1bc.zip", "216e5de0ef91b32147b4f58652c4f68aa64f47503b8219e3bb8a1bce99837a26"),
    # The same without the service pack: Halo 2 Vista was compiled with these headers, MFC and ATL 8.0 and the Platform SDK.
    "14.00.50727.42": ("vc80-14.00.50727.42", "https://archive.org/download/compiler-microsoft-visual-c-cl-8.0-win32/"
                       "d6c4aa208c8345c78a9f68ba6ef911ee94c6a6e1.zip", "51c33ecf8a340f39b97ee722e35634a064fc72ca7c246d7d5b307e80e1981def"),
}
# The folders of headers in a package that has more than `include`
HEADER_FOLDERS = {"14.00.50727.42": ["include", "atlmfc/include", "platformsdk/include"]}


def load_json(path):
    """JSON with // comments on their own lines."""
    return json.loads(re.sub(r"^\s*//.*$", "", path.read_text(encoding="utf-8"), flags=re.MULTILINE))


def versions():
    """{short name: folder in config/}, the default first."""
    found = {load_json(path)["name"]: path.parent.name for path in sorted((ROOT / "config").glob("*/config.json"))}
    return dict(sorted(found.items(), key=lambda item: item[0] != DEFAULT))


def folder_of(text):
    """`versions/02.09.27.09809/`, the folder of the first source file in a path or a list."""
    m = re.search(r"versions/[^/\"]+/(?=source/)", text)
    return m[0] if m else ""


def unit_name(library, source):
    """The key for a unit's name mappings is independent of the version directory."""
    return f"{library}/{source.split('/source/', 1)[1].rsplit('.', 1)[0]}"


def select(name):
    """Make the paths below those of one version."""
    global VERSION, CONFIG_ID, CONFIG_DIR, ORIG_DIR, BUILD_DIR, SPLIT_DIR, TARGET_DIR, OBJECT_DIR, GENERATED_DIR, SOURCE_DIR
    known = versions()
    if name not in known:
        raise SystemExit(f"no version {name!r}, only {', '.join(known)}")
    VERSION, CONFIG_ID = name, known[name]
    CONFIG_DIR = Path("config") / CONFIG_ID
    ORIG_DIR = Path("orig") / CONFIG_ID
    BUILD_DIR = Path("build") / CONFIG_ID
    SPLIT_DIR = BUILD_DIR / "split"
    TARGET_DIR = BUILD_DIR / "target"
    OBJECT_DIR = BUILD_DIR / "obj"
    GENERATED_DIR = BUILD_DIR / "generated"
    SOURCE_DIR = Path(folder_of((CONFIG_DIR / "objects.json").read_text(encoding="utf-8"))) / "source"


# The tools work on this version. Their option -v changes it.
select(os.environ.get("HALO2_VERSION", DEFAULT))


def original(config, extension):
    """Programs without an original linker map use config/<build>/map.txt.
    TU pins that file too. For original maps, `map` can override the executable's name."""
    if extension == "map" and (config.get("reconstructed_map") or "map" not in config["sha256"]):
        return CONFIG_DIR / "map.txt"
    return ORIG_DIR / f"{config.get(extension, config['executable'])}.{extension}"


def executable(config):
    return original(config, "exe" if "exe" in config["sha256"] else "xbe")


def sha256(path):
    with open(path, "rb") as f:
        return hashlib.file_digest(f, "sha256").hexdigest()


def download(url, dest, expected):
    if dest.exists() and sha256(dest) == expected:
        return
    print(f"Downloading {url}")
    dest.parent.mkdir(parents=True, exist_ok=True)
    partial = dest.with_name(dest.name + ".part")
    with urllib.request.urlopen(url) as response, open(partial, "wb") as f:
        shutil.copyfileobj(response, f)
    if (actual := sha256(partial)) != expected:
        partial.unlink()
        raise SystemExit(f"{url}: SHA-256 is {actual}, expected {expected}")
    partial.replace(dest)


def tool(name):
    return TOOLS_DIR / (name + (".exe" if WINDOWS else ""))


def get_tools():
    for name, (url, digest) in TOOLS.items():
        download(url, tool(name), digest)
        tool(name).chmod(0o755)


def get_compiler(version):
    name, url, digest = COMPILERS[version]
    folder = Path("build/compilers") / name
    if not (folder / "bin/cl.exe").exists():
        archive = Path("build/downloads") / f"{name}{'.zip' if url.endswith('.zip') else '.tar.gz'}"
        download(url, archive, digest)
        folder.mkdir(parents=True, exist_ok=True)
        if archive.suffix == ".zip":
            with zipfile.ZipFile(archive) as files:
                for member in files.infolist():  # everything is in one folder; what links programs is not needed
                    path = member.filename.lower().partition("/")[2]
                    if member.is_dir() or not re.match(r"bin/|include/|atlmfc/(include|src)/|platformsdk/include/", path):
                        continue
                    if ".." in path.split("/"):
                        raise SystemExit(f"{archive}: {member.filename}")
                    (folder / path).parent.mkdir(parents=True, exist_ok=True)
                    (folder / path).write_bytes(files.read(member))
            return
        with tarfile.open(archive) as tar:
            members = tar.getmembers()
            for member in members:
                member.name = member.name.lower()
            tar.extractall(folder, members=members, filter="data")


# What wibo's own DLLs lack for cl.exe: tools/NAME.c and the names it exports
WIBO_DLLS = {
    "ole32": ["CLSIDFromString=_CLSIDFromString@8", "StringFromGUID2=_StringFromGUID2@12"],
    "advapi32": ["CryptAcquireContextA=_CryptAcquireContextA@20", "CryptGenRandom=_CryptGenRandom@12",
                 "CryptReleaseContext=_CryptReleaseContext@8"],
    "rpcrt4": ["UuidCreate=_UuidCreate@4"],
}
EDIT_AND_CONTINUE = "14.00.50727.762"  # the compiler of the files that have /ZI


def make_dlls(version):
    """Give the compiler the functions it needs for the headers of MFC and ATL, for precompiled headers and for /ZI, where wibo runs it."""
    bin_ = ROOT / "build/compilers" / COMPILERS[version][0] / "bin"
    if WINDOWS:
        return
    for name, exports in WIBO_DLLS.items():
        # The linker of 7.1 cannot make the second one under wibo. Only precompiled headers need it.
        # That of 2005 uses more of it than this has, and gets along with wibo's own.
        if (bin_ / f"{name}.dll").exists() or version in (DEFAULT_COMPILER, "14.00.50727.42", "14.00.50727.762") and name == "advapi32" or \
                version != EDIT_AND_CONTINUE and name == "rpcrt4":
            continue
        with tempfile.TemporaryDirectory(dir="build") as temp:
            shutil.copyfile(f"tools/{name}.c", Path(temp) / f"{name}.c")
            for command in (["cl.exe", "/nologo", "/O1", "/c", f"{name}.c"],
                            ["link.exe", "/NOLOGO", "/DLL", "/NOENTRY", "/NODEFAULTLIB", *(f"/EXPORT:{e}" for e in exports),
                             f"/OUT:{name}.dll", f"{name}.obj"]):
                subprocess.run([ROOT / tool("wibo"), bin_ / command[0], *command[1:]], cwd=temp, check=True, stdout=subprocess.DEVNULL)
            (Path(temp) / f"{name}.dll").replace(bin_ / f"{name}.dll")
    if version == EDIT_AND_CONTINUE:
        # The library that writes the files of /ZI asks another program to do it, mspdbsrv.exe. The package has the one which does it itself,
        # with the same functions.
        core = (bin_ / "mspdbcore.dll").read_bytes()
        if (bin_ / "mspdb80.dll").read_bytes() != core:
            (bin_ / "mspdb80.dll").write_bytes(core)


PRECOMPILED_DIR = Path("build/precompiled")


@functools.lru_cache(maxsize=None)
def precompiled_headers(bin_):
    """Whether the compiler in this folder can write a precompiled header. wibo lacks a function for that: compile tools/advapi32.c. The DLL
    gets a folder of its own, which tools/cl_precompiled.py names to wibo."""
    if WINDOWS or (ROOT / PRECOMPILED_DIR / "advapi32.dll").exists():
        return True
    try:
        (ROOT / PRECOMPILED_DIR).mkdir(parents=True, exist_ok=True)
        with tempfile.TemporaryDirectory(dir=ROOT / PRECOMPILED_DIR) as temp:
            shutil.copyfile(ROOT / "tools/advapi32.c", Path(temp) / "advapi32.c")
            # The linker of 7.1 starts a second program, which would load the unfinished DLL if it were beside it.
            (Path(temp) / "dll").mkdir()
            for command in (["cl.exe", "/nologo", "/O1", "/c", "advapi32.c"],
                            ["link.exe", "/NOLOGO", "/DLL", "/NOENTRY", "/NODEFAULTLIB", *(f"/EXPORT:{e}" for e in WIBO_DLLS["advapi32"]),
                             "/OUT:dll\\advapi32.dll", "advapi32.obj"]):
                subprocess.run([ROOT / tool("wibo"), ROOT / bin_ / command[0], *command[1:]], cwd=temp, check=True, stdout=subprocess.DEVNULL)
            (Path(temp) / "dll/advapi32.dll").replace(ROOT / PRECOMPILED_DIR / "advapi32.dll")
        return True
    except (OSError, subprocess.CalledProcessError) as error:
        print(f"Warning: {PRECOMPILED_DIR}/advapi32.dll cannot be made ({error}). Files with a precompiled header are compiled without it: they "
              "build, but some functions do not match.")
        return False


def copy_original(source, path, digest):
    """Create a missing original exclusively. Remove only our own incomplete copy on failure."""
    for directory in (path.parent.parent, path.parent):  # orig/ and orig/<build>/
        if directory.is_symlink() or directory.is_junction():
            raise SystemExit(f"{directory}: cannot import originals through a directory link. "
                             "Use a separate directory for each build.")
    path.parent.mkdir(parents=True, exist_ok=True)
    with source.open("rb") as src:
        dst = path.open("xb")
        created = os.fstat(dst.fileno())
        try:
            with dst:
                shutil.copyfileobj(src, dst)
            if sha256(path) != digest:
                raise SystemExit(f"{source}: SHA-256 changed during import. Check the source and retry.")
        except BaseException:
            if path.exists() and os.path.samestat(created, path.lstat()):
                path.unlink()
            raise


def get_originals(config, source):
    """Check the installed and supplied files before importing any part of this build."""
    copies = {}
    bundled = {}
    missing = []
    for extension, digest in config["sha256"].items():
        path = original(config, extension)
        if path.parent == CONFIG_DIR:
            bundled[path] = digest
        elif path.is_file():
            if sha256(path) != digest:
                raise SystemExit(f"{path}: SHA-256 mismatch for {config['title']}. "
                                 "Move the existing file aside before importing another copy.")
        elif path.exists() or path.is_symlink():
            raise SystemExit(f"{path}: expected a file. Check the existing path before importing originals.")
        elif source and (source / path.name).is_file():
            copies[path] = source / path.name, digest
        else:
            missing.append(path)

    for candidate, digest in copies.values():
        if sha256(candidate) != digest:
            # The two Profile builds have the same file names. Keep checking the other versions.
            print(f"{VERSION}: left out, because {candidate} has a SHA-256 mismatch for {config['title']}")
            return False
    if not missing:
        for path, digest in bundled.items():
            if not path.is_file() or sha256(path) != digest:
                raise SystemExit(f"{path}: missing or SHA-256 mismatch for {config['title']}. Restore this file from Git.")
    for path, (candidate, digest) in copies.items():
        copy_original(candidate, path, digest)
    if missing:
        print(f"{VERSION}: left out, because {missing[0]} is missing. Copy it there, or pass --orig with the folder\n"
              f"  of the build: {config['title']}")
    return not missing


def check_havok():
    """Havok is optional, but the files that use it do not compile without it."""
    header = HAVOK_DIR / "sdk/include/hkbase/config/hkConfigVersion.h"
    if not header.exists():
        print(f"NOTE: no Havok SDK. Files that use Havok need version 2.3.0 in {HAVOK_DIR.as_posix()}, so that\n"
              f"      {header.as_posix()} exists. See docs/setup.md.")
        return
    text = header.read_text(encoding="latin1")
    version = []
    for part in ("MAJOR", "MINOR", "POINT"):
        macro = f"HAVOK_SDK_VERSION_{part}"
        match = re.search(rf"^\s*#\s*define\s+{macro}\s+(0[xX][\da-fA-F]+|\d+)\b", text, re.MULTILINE)
        if not match:
            raise SystemExit(f"{header}: cannot read {macro}; expected the Havok 2.3.0 Xbox SDK")
        version.append(int(match[1], 16 if match[1].lower().startswith("0x") else 10))
    if tuple(version) != HAVOK_VERSION:
        raise SystemExit(f"{HAVOK_DIR.as_posix()} is Havok {'.'.join(map(str, version))}, but Halo 2 uses 2.3.0")


def check_rockall():
    """The heap library is only needed by memory/rockall_heap.cpp."""
    headers = ROCKALL_DIR / "interface"
    missing = [name for name in ("rockallbackend.hpp", "rockallfrontend.hpp") if not find_file(headers, name)]
    if missing:
        print(f"NOTE: memory/rockall_heap.cpp needs {', '.join(missing)} in {headers.as_posix()}.\n"
              "      See external_libraries/README.md.")


def check_atlmfc():
    """MFC 7.0 and ATL 7.0 are only needed by the Windows programs' own objects."""
    header = ATLMFC_DIR / "include/afxver_.h"
    if not header.exists():
        print(f"NOTE: no MFC and ATL. guerilla's own files need version 7.0 in {ATLMFC_DIR.as_posix()}, so that\n"
              f"      {header.as_posix()} exists. See docs/setup.md.")
    elif not re.search(r"#define\s+_MFC_VER\s+0x0700\b", header.read_text(encoding="latin1")):
        raise SystemExit(f"{ATLMFC_DIR.as_posix()} is not MFC 7.0, the version of Visual Studio .NET 2002")


def check_xdk():
    """The Xbox SDK is optional, but the files that include Xbox headers do not compile without it."""
    header = find_file(XDK_DIR / "include", "xtl.h")
    if header is None:
        print(f"NOTE: no Xbox SDK. Files that include Xbox headers need version 5849 in\n"
              f"      {XDK_DIR.as_posix()}, so that {XDK_DIR.as_posix()}/include/xtl.h exists. See docs/setup.md.")
    elif not re.search(r"#define\s+_XTL_VER\s+5849\b", header.read_text(encoding="latin1")):
        raise SystemExit(f"{XDK_DIR.as_posix()} is not Xbox SDK 5849, the version Halo 2 uses")


def homes_of(config):
    """(map, symbols.txt) of a version whose map knows the objects of folded functions."""
    if "homes" not in config:
        return None, None
    source = config["homes"]
    other = load_json(CONFIG_DIR.parent / source / "config.json")
    path = ORIG_DIR.parent / source / (other.get("map", other["executable"]) + ".map")
    if not path.is_file():
        print(f"WARNING: {VERSION}: missing {path}. Folded function assignments can differ from the published comparison.")
        return None, None
    if sha256(path) != other["sha256"]["map"]:
        raise SystemExit(f"Wrong map for folded function assignments: {path}")
    return path, CONFIG_DIR.parent / source / "symbols.txt"


def split_options(config):
    return [option for key, option in (("folded", "--folded"), ("reconstructed_map", "--reconstructed-map"))
            if config.get(key)]


def split_state(config, homes, home_symbols):
    """What a split depends on."""
    xbe, linker_map, symbols = executable(config), original(config, "map"), CONFIG_DIR / "symbols.txt"
    inputs = [xbe, linker_map, symbols, tool("delink"), *([homes, home_symbols] if homes else [])] + \
             [Path("tools") / n for n in ("split.py", "verify_split.py", "xbe.py", "linker_map.py", "statics.py", "coff.py", "folded.py")]
    return "\n".join([sha256(p) for p in inputs] + config["libraries"] + split_options(config))


def string_table(xbe, data):
    """Read an array of pointers to NUL-terminated ASCII strings in the original image."""
    section = xbe.section(".rdata")
    if len(data) % 4:
        raise ValueError("incomplete string pointer")
    lines = []
    for offset in range(0, len(data), 4):
        address = int.from_bytes(data[offset:offset + 4], "little")
        if not section.va <= address < section.raw_end:
            raise ValueError(f"string pointer {address:#x} lies outside .rdata")
        raw, end, _ = xbe.read(address, min(4096, section.raw_end - address)).partition(b"\0")
        if not end or not raw.isascii() or not raw.decode("ascii").isprintable():
            raise ValueError(f"expected a terminated ASCII string at {address:#x}")
        lines.append("\t" + json.dumps(raw.decode("ascii")) + ",\n")
    return "".join(lines)


def install_split(work, target):
    """Withdraw the stamp until the includes and project are ready. Roll it back on installation errors."""
    paths = [(target, TARGET_DIR)]
    for name in ("image.exe", "units.json", "delink.json", "folded.json"):
        current = SPLIT_DIR / name
        # Every compile uses the folding table. A split-only edit should not force a full rebuild.
        if name == "folded.json" and current.is_file() and current.read_bytes() == (work / name).read_bytes():
            continue
        paths.append((work / name, current))
    stamp = SPLIT_DIR / "stamp"
    pending = SPLIT_DIR / "pending"
    for path in [work / "stamp", *(source for source, _ in paths)]:
        if not path.exists():
            raise FileNotFoundError(path)
    SPLIT_DIR.mkdir(parents=True, exist_ok=True)
    old = Path(tempfile.mkdtemp(dir=BUILD_DIR, prefix="previous-split-"))
    try:
        if stamp.exists():
            stamp.rename(old / "stamp")
        for source, current in paths:
            if current.exists():
                current.rename(old / current.name)
            source.rename(current)
        (work / "stamp").replace(pending)
    except BaseException:
        # Leave the backup in place if the filesystem prevents rollback.
        if not (work / "stamp").exists():
            pending.rename(work / "stamp")
        for source, current in reversed(paths):
            if not source.exists():
                current.rename(source)
            if (old / current.name).exists():
                (old / current.name).rename(current)
        if (old / "stamp").exists():
            (old / "stamp").rename(stamp)
        shutil.rmtree(old)
        raise
    shutil.rmtree(old)


def split_generation():
    """Readers can check that a concurrent bootstrap did not replace the split under them."""
    try:
        stamp = (SPLIT_DIR / "stamp").stat()
    except FileNotFoundError:
        raise SystemExit(f"{VERSION}: no complete split. Finish bootstrap.py before comparing objects.")
    return stamp.st_ino, stamp.st_mtime_ns, stamp.st_ctime_ns


def split(config, force):
    xbe, linker_map, symbols = executable(config), original(config, "map"), CONFIG_DIR / "symbols.txt"
    homes, home_symbols = homes_of(config)
    stamp, state = SPLIT_DIR / "stamp", split_state(config, homes, home_symbols)
    if not force and stamp.exists() and stamp.read_text() == state:
        print(f"{VERSION}: the split is up to date")
        return
    BUILD_DIR.mkdir(parents=True, exist_ok=True)
    with tempfile.TemporaryDirectory(dir=BUILD_DIR, prefix="split-") as stage:
        work, target = Path(stage) / "split", Path(stage) / "target"
        command = [sys.executable, "tools/split.py", "--xbe", xbe, "--map", linker_map, "--symbols", symbols,
                   "--delink", tool("delink"), "--work", work, "--out", target, *split_options(config)]
        for library in config["libraries"]:
            command += ["--library", library]
        if homes:
            command += ["--homes", homes, "--home-symbols", home_symbols]
        subprocess.run(command, check=True, env={**os.environ, "RUST_LOG": "warn"})
        verify = [sys.executable, "tools/verify_split.py", "--xbe", xbe, "--work", work, "--out", target]
        if config.get("reconstructed_map"):
            verify.append("--strict")
        subprocess.run(verify, check=True)
        (work / "stamp").write_text(state)
        install_split(work, target)


def extract(config):
    """Game data that is part of the code, such as a font, is not in the repository: take it from the executable."""
    sys.path.insert(0, str(ROOT / "tools"))
    from xbe import load as load_executable
    xbe = load_executable(executable(config))
    strict = config.get("reconstructed_map", False)
    wanted = {entry["symbol"] for entry in config["extracted_data"].values()}
    dialogs = config.get("dialog_text")
    if dialogs:
        wanted.add(dialogs["setter"])
        wanted.update(dialogs.get("tables", {}).values())
        wanted.update(entry["symbol"] for entry in dialogs["callbacks"])
    symbols = {}
    for unit in load_json(SPLIT_DIR / "units.json").values():
        for name in wanted & unit.keys():
            entry = unit[name]
            if strict and name in symbols and symbols[name] != entry:
                raise SystemExit(f"{VERSION}: ambiguous extraction symbol {name}")
            symbols[name] = entry
            if strict:
                section = xbe.section_at(entry["address"])
                if not section or entry["address"] + entry["size"] > section.raw_end:
                    raise SystemExit(f"{VERSION}: {name} extends beyond the original file data")
    if missing := wanted - symbols.keys():
        raise SystemExit(f"{VERSION}: missing extraction symbols: {', '.join(sorted(missing))}")

    generated = {}
    for name, entry in config["extracted_data"].items():
        symbol = symbols[entry["symbol"]]
        size = int(entry["size"], 0)
        if strict and not 0 < size <= symbol["size"]:
            raise SystemExit(f"{VERSION}: {name} exceeds {entry['symbol']}")
        data = xbe.read(symbol["address"], size)
        if entry.get("type") == "strings":
            generated[name] = string_table(xbe, data)
            continue
        width = {"byte": 1, "word": 2, "long": 4}[entry.get("type", "byte")]
        if size % width:
            raise SystemExit(f"{VERSION}: {name} ends with an incomplete {entry['type']}")
        values = [int.from_bytes(data[i:i + width], "little") for i in range(0, len(data), width)]
        generated[name] = "".join("\t" + " ".join(f"0x{v:0{width * 2}X}," for v in values[i:i + 16]) + "\n"
                                  for i in range(0, len(values), 16))
    if dialogs:
        import dialog_text
        generated["matchmaking_dialog_text.inl"] = dialog_text.extract(xbe, symbols, dialogs)
    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    for name, text in generated.items():
        path = GENERATED_DIR / name
        if not path.exists() or path.read_text() != text:
            path.write_text(text, newline="\n")


def flags_for(config, name):
    entry = config["cflags"][name]
    flags = (flags_for(config, entry["base"]) if "base" in entry else []) + entry["flags"]
    return flags


def cflags_of(config, library, source):
    """The name of the flags a source file is built with."""
    paths = [p for p in config["source_cflags"] if source.startswith(p)]
    return config["source_cflags"][max(paths, key=len)] if paths else library["cflags"]


def version_of(source):
    """The version a source file belongs to. Several can share a folder: then the selected one, if it is among them."""
    folder = folder_of(Path(os.path.relpath(source, ROOT)).as_posix()) if source else ""
    if folder and folder != folder_of(SOURCE_DIR.as_posix() + "/"):
        for version, config_id in versions().items():
            if f'"{folder}source/' in (ROOT / "config" / config_id / "objects.json").read_text(encoding="utf-8"):
                return version
    return VERSION


def source_path(name):
    """The path of a source file from the root of the repository. It can be given without the folder of the version, as in
    math/real_math.cpp: that is the file of the selected version."""
    path = Path(os.path.relpath(name, ROOT)).as_posix()
    if (ROOT / path).exists():
        return path
    short = (SOURCE_DIR / name.replace("\\", "/").removeprefix("source/")).as_posix()
    known = f'"{short}"' in (ROOT / CONFIG_DIR / "objects.json").read_text(encoding="utf-8")  # also without a source file yet
    return short if known or (ROOT / short).exists() else path


def include(path, folder=""):
    """An include flag as seen from build/cl in the folder of a version, where tools/cl.py runs the compiler."""
    return "/I" + "..\\" * (2 + folder.count("/")) + path.as_posix().replace("/", "\\")


def includes_for(folder=""):
    generated = [BUILD_DIR] if load_json(CONFIG_DIR / "config.json")["extracted_data"] else []
    headers = compiler()[1]
    paths = [HAVOK_DIR / "sdk/include", ROCKALL_DIR, *generated, *headers]
    if compiler_version() in HAVOK_CHANGES:
        paths.insert(0, Path("build/generated") / f"havok_{COMPILERS[compiler_version()][0]}")
    if headers != [XDK_DIR / "include"]:
        paths.append(XDK_DIR.parent / "include")  # the SDK's headers for Windows programs that talk to an Xbox, such as xboxdbg.h
    return [include(p, "" if p.parts[0] == "external_libraries" else folder) for p in paths]


# Where Havok's headers do not compile with a newer compiler: (header, text, text instead). The changed copies go to build/generated.
HAVOK_CHANGES = {"14.00.50727.762": [("hkbase/memory/hkMemory.h", "char* HK_ALIGNED_VARIABLE(m_current, 16);", "HK_ALIGNED_VARIABLE(char* m_current, 16);")]}


def change_havok(version):
    for header, old, new in HAVOK_CHANGES.get(version, ()):
        source = HAVOK_DIR / "sdk/include" / header
        if source.exists():
            text = source.read_text(encoding="latin1")
            if old not in text:
                raise SystemExit(f"{source}: this is not the expected version of Havok")
            path = Path("build/generated") / f"havok_{COMPILERS[version][0]}" / header
            path.parent.mkdir(parents=True, exist_ok=True)
            if not path.exists() or path.read_text(encoding="latin1") != text.replace(old, new):
                path.write_text(text.replace(old, new), encoding="latin1")


def correct_mfc():
    """MFC of Service Pack 1 has one more check in CMap::operator[], and the programs hold the line numbers of the assertions
    behind it. Our headers are those without the service pack: they are right everywhere else."""
    path = ROOT / "build/compilers" / COMPILERS["14.00.50727.42"][0] / "atlmfc/include/afxtempl.h"
    if not path.exists():
        return
    text = path.read_bytes()
    newline = b"\r\n" if b"\r\n" in text else b"\n"
    check = b"\tASSERT_VALID(this);"
    more = newline * 2 + b"\tASSERT(m_nHashTableSize > 0);"
    at = text.index(check, text.index(b"CMap<KEY, ARG_KEY, VALUE, ARG_VALUE>::operator[](ARG_KEY key)")) + len(check)
    if not text.startswith(more, at):
        path.write_bytes(text[:at] + more + text[at:])


def link_libraries(folder):
    """Make external_libraries visible in the folder of a version. Havok's assertions contain __FILE__, which was
    ..\\..\\external_libraries\\havok2\\... in the original, as seen from build\\cl."""
    link = ROOT / folder / "external_libraries"
    if link.exists():
        return
    if WINDOWS:
        import _winapi
        _winapi.CreateJunction(str(ROOT / "external_libraries"), str(link))  # needs no administrator, unlike a symbolic link
    else:
        link.symlink_to("../../external_libraries", target_is_directory=True)


def original_folders(config, folder, flags):
    """The /I flags with the folders of the original: __FILE__ in a header has the path under which the compiler found it, which was
    e:\\h2v\\main\\external_libraries\\vs2005\\crt\\inc\\vector. `folders` in config.json has such paths for some of ours. wibo takes e:\\ for a
    folder named `e:` where the compiler runs, so make links there. On Windows that needs a real drive: there the paths stay ours."""
    folders = config.get("folders")
    if not folders or WINDOWS:
        return flags
    place = ROOT / folder / "build/cl"
    for ours, original in folders.items():
        link = place / original
        target = os.path.relpath(ROOT / (folder if ours == "source" else "") / ours, link.parent)
        if not link.is_symlink() or os.readlink(link) != target:
            link.parent.mkdir(parents=True, exist_ok=True)
            link.unlink(missing_ok=True)
            with contextlib.suppress(FileExistsError):  # from another process at the same time
                link.symlink_to(target, target_is_directory=True)

    def original(flag):
        path = os.path.normpath(os.path.join(folder, "build/cl", flag[2:].replace("\\", "/"))) if flag.startswith("/I") else ""
        path = path.removeprefix(folder)
        ours = next((f for f in folders if path == f or path.startswith(f + "/")), None)
        return "/I" + (folders[ours] + path[len(ours):]).replace("/", "\\") if ours else flag

    return [original(flag) for flag in flags]


def find_file(directory, name):
    """A file whatever the case of its name, which varies between copies of the SDK."""
    if directory.is_dir():
        return next((p for p in directory.iterdir() if p.name.lower() == name), None)
    return None


def compiler():
    """The compiler and the folders of the system headers of the selected version. `headers` in config.json is "compiler" for those
    of its compiler, or a list of compilers and "xdk": the package of 7.1 has no Windows and DirectX headers, that of 7.0 does.

    The headers are those of the Xbox SDK when it is there. So is Visual C++ 7.1: the public one has the same cl.exe,
    c1.dll, c1xx.dll and c2.dll, but only the SDK brings the msvcr71.dll that cl.exe needs on Windows."""
    version = compiler_version()
    folder = Path("build/compilers") / COMPILERS[version][0]
    headers = [XDK_DIR / "include"]
    wanted = load_json(CONFIG_DIR / "config.json").get("headers")
    if isinstance(wanted, list):
        headers = [XDK_DIR / "include" if v == "xdk" else Path("build/compilers") / COMPILERS[v][0] / part
                   for v in wanted for part in (HEADER_FOLDERS.get(v, ["include"]) if v != "xdk" else [""])]
    elif wanted == "compiler" or find_file(headers[0], "xtl.h") is None:
        headers = [folder / "include"]
    # All targets of one compiler version share a Ninja rule, even with different header sets.
    cl = find_file(XDK_DIR / "bin/vc71", "cl.exe") if version == DEFAULT_COMPILER else None
    return cl or folder / "bin/cl.exe", headers


def compiler_version():
    return load_json(CONFIG_DIR / "config.json").get("compiler", DEFAULT_COMPILER)


def escape(path):
    return str(path).replace("$", "$$").replace(" ", "$ ").replace(":", "$:")


def quote(words):
    """A command line for ninja, which runs it through sh, or directly on Windows."""
    words = [str(w) for w in words]
    return (subprocess.list2cmdline(words) if WINDOWS else shlex.join(words)).replace("$", "$$")


def header_of(flags):
    """The precompiled header that flags name: (/Yc or /Yu, header), or None."""
    return next(((f[:3], f[3:]) for f in flags if f.startswith(("/Yu", "/Yc"))), None)


def precompiled_path(source, flags):
    """The .pch that a file makes (/Yc) or reads (/Yu): one for all files with the same header and flags."""
    header = header_of(flags)[1]
    path = source.split("/source/")[0] + "/source/" + header if "/" in header else f"{os.path.dirname(source)}/{header}"
    key = hashlib.md5("\0".join([path, *(f for f in flags if not f.startswith("/Y"))]).encode()).hexdigest()[:8]
    return (BUILD_DIR / "pch" / f"{Path(header).stem}_{key}.pch").as_posix()


def precompiled(source, obj, flags, version, cl, makers, users, ninja):
    """Lines of build.ninja for a file with a precompiled header. The file that has /Yc writes it, as stdafx.cpp does in Visual Studio."""
    pch = precompiled_path(source, flags)
    tools = f"tools/cl_precompiled.py tools/cl.py tools/folded.py {escape(cl.as_posix())}"
    end, lines = [f"  version = {version}", ""], []
    if "rule cl_precompiled" not in ninja:
        run = [str(ROOT / cl)] if WINDOWS else [str(ROOT / tool("wibo")), str(ROOT / cl)]
        rule = [f"  command = {quote([sys.executable, 'tools/cl_precompiled.py'])} $object.d $object $in {quote(run)} $flags",
                "  description = CL $version $in", "  depfile = $object.d"]
        # A file that makes a header has two outputs, which `deps` does not allow in older versions of ninja.
        lines += ["rule cl_precompiled", *rule, "  deps = gcc", "", "rule cl_makes_header", *rule, ""]
    named = flags + ["/Fp" + os.path.relpath(pch, f"{folder_of(source)}build/cl").replace("/", "\\")]
    if header_of(flags)[0] == "/Yc":
        used = pch in users
        out = f"{escape(obj)} | {escape(pch)} {escape(pch + '.txt')}" if used else escape(obj)
        return lines + [f"build {out}: {'cl_makes_header' if used else 'cl_precompiled'} {escape(source)} | {tools}", f"  object = {escape(obj)}",
                        f"  flags = {quote(named if used else flags)}", *end]
    if pch not in makers:
        raise SystemExit(f"{CONFIG_DIR}/config.json: {source} reads a precompiled header that no file makes: one with /Yc{header_of(flags)[1]} and "
                         "otherwise the same flags is missing")
    return lines + [f"build {escape(obj)}: cl_precompiled {escape(source)} | {tools} {escape(pch)}", f"  object = {escape(obj)}",
                    f"  flags = {quote(named)}", *end]


def precompiled_2005(source, obj, flags, version, cl, makers, ninja):
    """The same for Visual C++ 2005, except that a header is precompiled on its own when no file does it."""
    pch, (kind, header), rule = precompiled_path(source, flags), header_of(flags), f"cl_precompiled_{compiler_version()}"
    tools = f"tools/cl_precompiled.py tools/cl.py tools/folded.py {escape(cl.as_posix())}"
    lines = []
    if f"rule {rule}" not in ninja:
        run = [str(ROOT / cl)] if WINDOWS else [str(ROOT / tool("wibo")), str(ROOT / cl)]
        # deps: the headers that ninja reads out of the depfile
        lines += [f"rule {rule}", f"  command = {quote([sys.executable, 'tools/cl_precompiled.py'])} $out.d $out $in {quote(run)} $flags",
                  "  description = CL $version $in", "  depfile = $out.d", "  deps = gcc", ""]
        lines += [line.replace(f"rule {rule}", f"rule {rule}_makes").replace("$out", "$object") for line in lines if "deps" not in line]
    end = [f"  version = {version}", ""]
    if kind == "/Yu" and pch not in makers and not any(line.startswith(f"build {escape(pch)}:") for line in ninja):
        path = f"{folder_of(source)}source/{header}" if "/" in header else f"{os.path.dirname(source)}/{header}"
        lines += [f"build {escape(pch)}: {rule} {escape(path)} | {tools}", f"  flags = {quote(flags)}", *end]
    named = flags + ["/Fp" + os.path.relpath(pch, f"{folder_of(source)}build/cl").replace("/", "\\")]
    if kind == "/Yc":
        return lines + [f"build {escape(obj)} | {escape(pch)} {escape(pch + '.txt')}: {rule}_makes {escape(source)} | {tools}",
                        f"  object = {escape(obj)}", f"  flags = {quote(named)}", *end]
    return lines + [f"build {escape(obj)}: {rule} {escape(source)} | {tools} {escape(pch)}", f"  flags = {quote(named)}", *end]


def check_inventory(targets, split, path):
    """Each recovered object must enter the comparison once, even if its source is still missing."""
    seen = set()
    for target in targets:
        if target in seen:
            raise SystemExit(f"{path}: duplicate target {target}")
        if target not in split:
            raise SystemExit(f"{path}: the split has no {target}")
        seen.add(target)
    if missing := split.keys() - seen:
        raise SystemExit(f"{path}: missing split objects: {', '.join(sorted(missing))}")


def comparison_project(split=None):
    """An older project can omit a newly recovered object even if all listed objects exist."""
    path = BUILD_DIR / "objdiff.json"
    project = load_json(path)
    if load_json(CONFIG_DIR / "config.json").get("reconstructed_map"):
        if split is None:
            split = load_json(SPLIT_DIR / "units.json")
        check_inventory((u["target_path"].removeprefix("target/") for u in project["units"]), split, path)
    return project


def generate(chosen):
    """build.ninja, objdiff.json and compile_commands.json for these versions."""
    ninja = ["# Generated by bootstrap.py", "ninja_required_version = 1.7", "builddir = build", "",
             "rule report", f"  command = {quote([tool('objdiff-cli')])} report generate -p $project -o $out",
             "  description = REPORT $version", "",
             "rule progress", f"  command = {quote([sys.executable, 'tools/progress.py'])} $in $args",
             "  description = PROGRESS", "  pool = console", ""]
    all_units, commands, reports, categories, known = [], [], [], {}, set()
    pending = []
    for version, config in chosen.items():
        select(version)
        link_libraries(SOURCE_DIR.parent)
        cl, _ = compiler()
        rule = "cl" if compiler_version() == DEFAULT_COMPILER else f"cl_{compiler_version()}"
        if f"rule {rule}" not in ninja:
            run = [str(ROOT / cl)] if WINDOWS else [str(ROOT / tool("wibo")), str(ROOT / cl)]
            ninja += [f"rule {rule}",
                      f"  command = {quote([sys.executable, 'tools/cl.py'])} $out.d $out $in {quote(run)} $flags",
                      "  description = CL $version $in", "  depfile = $out.d", "  deps = gcc", ""]
            print(f"Compiler: {cl.as_posix()}")
        objects = load_json(CONFIG_DIR / "objects.json")
        if config.get("reconstructed_map"):
            targets = (obj for lib in objects.values() for obj in lib["objects"].values())
            check_inventory(targets, load_json(SPLIT_DIR / "units.json"), CONFIG_DIR / "objects.json")
        if (SPLIT_DIR / "pending").exists():
            pending.append(SPLIT_DIR / "pending")
        mappings = load_json(CONFIG_DIR / "symbol_mappings.json")
        dependencies = [Path("tools/cl.py"), Path("tools/folded.py"), cl]
        if config.get("reconstructed_map"):
            dependencies.append(SPLIT_DIR / "folded.json")
        inputs = " ".join(escape(p.as_posix()) for p in dependencies)
        units, built = [], []
        # the precompiled headers that a file of this version makes, and those that one reads
        makers, users = set(), set()
        for source, name in ((s, cflags_of(config, e, s)) for e in objects.values() for s in e["objects"] if Path(s).exists()):
            kind = header_of(flags_for(config, name))
            if kind:
                flags = original_folders(config, folder_of(source), flags_for(config, name) + includes_for(folder_of(source)))
                (makers if kind[0] == "/Yc" else users).add(precompiled_path(source, flags))
        for library, entry in objects.items():
            for source, target in entry["objects"].items():
                folder, new = folder_of(source), source not in known
                known.add(source)
                flags = original_folders(config, folder, flags_for(config, cflags_of(config, entry, source)) + includes_for(folder))
                header = rule == "cl" and header_of(flags)
                if header and not precompiled_headers(cl.parent):
                    flags, header = [f for f in flags if not f.startswith(("/Yu", "/Yc", "/Fp"))], None
                name = source.rsplit(".", 1)[0]
                unit = {"name": unit_name(library, source),
                        "target_path": f"target/{target}",
                        "metadata": {"source_path": source, "progress_categories": [entry["progress_category"]]}}
                if not (TARGET_DIR / target).exists():
                    raise SystemExit(f"{CONFIG_DIR}/objects.json: the split has no {target}")
                if Path(source).exists() and source.split("/source/")[1] not in config.get("unported", ()):
                    obj = (OBJECT_DIR / f"{name}.obj").as_posix()
                    (ROOT / obj).parent.mkdir(parents=True, exist_ok=True)
                    unit["base_path"] = f"obj/{name}.obj"
                    built.append(obj)
                    if header:
                        ninja += precompiled(source, obj, flags, version, cl, makers, users, ninja)
                    elif rule == f"cl_{EDIT_AND_CONTINUE}" and header_of(flags):
                        ninja += precompiled_2005(source, obj, flags, version, cl, makers, ninja)
                    else:
                        ninja += [f"build {escape(obj)}: {rule} {escape(source)} | {inputs}",
                                  f"  flags = {quote(flags)}", f"  version = {version}", ""]
                    if new:  # for the first of the versions that share a file
                        commands.append({"directory": str(ROOT / folder / "build/cl"), "file": str(ROOT / source),
                                         "arguments": ["cl.exe", "/c", *flags, str(ROOT / source)]})
                if mappings.get(unit["name"]):
                    unit["symbol_mappings"] = mappings[unit["name"]]
                units.append(unit)
        report = (BUILD_DIR / "report.json").as_posix()
        reports.append(report)
        # A corrected boundary changes the target objects without changing the list of source files.
        inputs = [version, (BUILD_DIR / "objdiff.json").as_posix(), (SPLIT_DIR / "stamp").as_posix()]
        ninja += [f"build {version}: phony {' '.join(map(escape, built))}", "",
                  f"build {report}: report | {' '.join(map(escape, inputs))}",
                  f"  project = {BUILD_DIR.as_posix()}", f"  version = {version}", ""]
        write_objdiff(BUILD_DIR, units, config["progress_categories"])
        for unit in units:
            paths = {key: f"{BUILD_DIR.as_posix()}/{unit[key]}" for key in ("target_path", "base_path") if key in unit}
            all_units.append({**unit, **paths, "name": f"{version}/{unit['name']}"})
        categories.update(config["progress_categories"])
        print(f"{version}: {len(units)} units, {len(built)} with source")
    ninja += [f"build all: phony {' '.join(chosen)}", "",
              f"build progress: progress {' '.join(reports)} | tools/progress.py", "",
              f"build readme: progress {' '.join(reports)} | tools/progress.py", "  args = --readme README.md", "",
              "default all", ""]
    listed = "".join((Path("config") / folder / "objects.json").read_text(encoding="utf-8") for folder in versions().values())
    for path in sorted(p.as_posix() for ext in ("*.c", "*.cpp") for p in Path("versions").glob(f"*/source/**/{ext}")):
        if f'"{path}"' not in listed:  # also not of a version whose original files are missing here
            print(f"WARNING: {path} is in no objects.json, so it is not built")
    write_objdiff(Path("."), all_units, categories)
    Path("build.ninja").write_text("\n".join(ninja), encoding="utf-8")
    Path("compile_commands.json").write_text(json.dumps(commands, indent=2) + "\n", encoding="utf-8")
    for path in pending:
        path.replace(path.with_name("stamp"))


def write_objdiff(folder, units, categories):
    objdiff = {"$schema": "https://raw.githubusercontent.com/encounter/objdiff/main/config.schema.json",
               "min_version": "3.0.0", "custom_make": "ninja", "build_target": False, "build_base": True,
               "watch_patterns": ["*.c", "*.cpp", "*.h", "*.inl"], "units": units,
               "progress_categories": [{"id": k, "name": v} for k, v in categories.items()]}
    text = json.dumps(objdiff, indent=2) + "\n"
    path = folder / "objdiff.json"
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


@contextlib.contextmanager
def bootstrap_lock():
    """Only one bootstrap can install splits and publish the shared build files at a time."""
    path = Path("build/bootstrap.lock")
    path.parent.mkdir(exist_ok=True)
    with path.open("a+b") as file:
        try:
            if os.name == "nt":
                import msvcrt
                file.seek(0)
                msvcrt.locking(file.fileno(), msvcrt.LK_NBLCK, 1)
            else:
                import fcntl
                fcntl.flock(file, fcntl.LOCK_EX | fcntl.LOCK_NB)
        except OSError as error:
            raise SystemExit(f"Cannot lock {path}. Finish any other bootstrap first: {error}")
        yield  # Closing the file releases the lock, including on interruption.


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--orig", type=Path, help="folder containing the .xbe or .exe and, if required, its original .map")
    parser.add_argument("--force-split", action="store_true", help="split again even if nothing changed")
    args = parser.parse_args()
    if sys.version_info < (3, 12):
        raise SystemExit("Python 3.12 or later is needed")
    try:
        import capstone  # noqa: F401
    except ImportError:
        raise SystemExit("capstone is missing: python -m pip install -r requirements.txt")
    source = args.orig.resolve() if args.orig else None
    os.chdir(ROOT)
    with bootstrap_lock():
        configure(source, args.force_split)


def configure(source, force_split):
    chosen = {}
    for version in versions():
        select(version)
        config = load_json(CONFIG_DIR / "config.json")
        if get_originals(config, source):
            chosen[version] = config
    if not chosen:
        raise SystemExit("No original files: see README.md, Getting started")
    get_tools()
    used = {config.get("compiler", DEFAULT_COMPILER) for config in chosen.values()}
    for config in chosen.values():
        used.update(v for v in config.get("headers", ()) if v in COMPILERS)  # nothing in "compiler"
    # The wibo DLLs support MFC/ATL, precompiled headers and /ZI in the Windows programs.
    # An Xbox-only comparison needs cl.exe but does not run the Windows linker.
    windows = any("exe" in config["sha256"] for config in chosen.values())
    for version in sorted(used):
        get_compiler(version)
        if windows:
            make_dlls(version)
        change_havok(version)
    if windows:
        check_atlmfc()
    if "14.00.50727.762" in used:
        correct_mfc()
    check_xdk()
    check_havok()
    check_rockall()
    for version, config in chosen.items():
        select(version)
        split(config, force_split)
        extract(config)
    generate(chosen)


if __name__ == "__main__":
    main()
