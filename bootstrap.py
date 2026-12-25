#!/usr/bin/env python3
"""Set up the decomp: get the tools, split the original binaries, write build.ninja and objdiff.json.

Every folder in config/ is one version of the game, with a short name in its config.json ("symbols", "profile"). Versions
whose original files are not there are left out.

Run it again after adding a source file or editing anything in config/. A split is only redone when one of its inputs
changed.
"""

import argparse
import hashlib
import json
import os
import re
import shlex
import shutil
import subprocess
import sys
import tarfile
import urllib.request
from pathlib import Path

ROOT = Path(__file__).resolve().parent
DEFAULT = "symbols"
TOOLS_DIR = Path("build/tools")
COMPILER_DIR = Path("build/compilers/vc71-13.10.3077")
XDK_DIR = Path("external_libraries/xdk/xbox")
HAVOK_DIR = Path("external_libraries/havok2")
ROCKALL_DIR = Path("external_libraries/rockall")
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

# Called msvc7.0, but it is Visual C++ .NET 2003: cl 13.10.3077, byte for byte the compiler of Xbox SDK 5849.
COMPILER = (f"{GITHUB}/OmniBlade/decomp.me/releases/download/msvcwin9x/msvc7.0.tar.gz",
            "49eba7f9f72644f6f872a4176baeac544e8b5dfb2be1f47bb4d439b1136ffeac")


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
    return ORIG_DIR / f"{config['executable']}.{extension}"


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
    if not (COMPILER_DIR / "bin/cl.exe").exists():
        archive = Path("build/downloads") / COMPILER[0].rsplit("/", 1)[1]
        download(*COMPILER[:1], archive, COMPILER[1])
        COMPILER_DIR.mkdir(parents=True, exist_ok=True)
        with tarfile.open(archive) as tar:
            members = tar.getmembers()
            for member in members:
                member.name = member.name.lower()
            tar.extractall(COMPILER_DIR, members=members, filter="data")


def get_originals(config, source):
    """Whether the original files of this version are there. `source` is a folder to copy them from."""
    names = {original(config, extension): digest for extension, digest in config["sha256"].items()}
    for path, digest in names.items():
        if source and not (path.exists() and sha256(path) == digest) and (source / path.name).exists():
            if sha256(source / path.name) == digest:
                path.parent.mkdir(parents=True, exist_ok=True)
                shutil.copyfile(source / path.name, path)
        if path.exists() and sha256(path) != digest:
            raise SystemExit(f"{path} is not the file of {config['title']} (SHA-256 mismatch)")
    missing = [path for path in names if not path.exists()]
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
    version = tuple(int(re.search(rf"HAVOK_SDK_VERSION_{part}\s+(\w+)", text)[1], 0)
                    for part in ("MAJOR", "MINOR", "POINT"))
    if version != HAVOK_VERSION:
        raise SystemExit(f"{HAVOK_DIR.as_posix()} is Havok {'.'.join(map(str, version))}, but Halo 2 uses 2.3.0")


def check_rockall():
    """The heap library is only needed by memory/rockall_heap.cpp."""
    header = ROCKALL_DIR / "interface/rockallbackend.hpp"
    if not header.exists():
        print(f"NOTE: no Rockall library. memory/rockall_heap.cpp needs it in {ROCKALL_DIR.as_posix()}, so that\n"
              f"      {header.as_posix()} exists. See external_libraries/README.md.")


def check_xdk():
    """The Xbox SDK is optional, but the files that include Xbox headers do not compile without it."""
    header = find_file(XDK_DIR / "include", "xtl.h")
    if header is None:
        print(f"NOTE: no Xbox SDK. Files that include Xbox headers need version 5849 in\n"
              f"      {XDK_DIR.as_posix()}, so that {XDK_DIR.as_posix()}/include/xtl.h exists. See docs/setup.md.")
    elif not re.search(r"#define\s+_XTL_VER\s+5849\b", header.read_text(encoding="latin1")):
        raise SystemExit(f"{XDK_DIR.as_posix()} is not Xbox SDK 5849, the version Halo 2 uses")


def split(config, force):
    xbe, linker_map, symbols = original(config, "xbe"), original(config, "map"), CONFIG_DIR / "symbols.txt"
    homes = None
    if "homes" in config:  # a version whose map knows the objects of folded functions
        homes = next((ORIG_DIR.parent / config["homes"]).glob("*.map"), None)
    inputs = [xbe, linker_map, symbols, tool("delink"), *([homes] if homes else [])] + \
             [Path("tools") / n for n in ("split.py", "xbe.py", "linker_map.py", "coff.py", "folded.py")]
    stamp = SPLIT_DIR / "stamp"
    state = "\n".join([sha256(p) for p in inputs] + config["libraries"])
    if not force and stamp.exists() and stamp.read_text() == state:
        print(f"{VERSION}: the split is up to date")
        return
    stamp.unlink(missing_ok=True)
    new = TARGET_DIR.with_name("target.new")  # the old objects stay usable until the new ones are checked
    shutil.rmtree(new, ignore_errors=True)
    command = [sys.executable, "tools/split.py", "--xbe", xbe, "--map", linker_map, "--symbols", symbols,
               "--delink", tool("delink"), "--work", SPLIT_DIR, "--out", new]
    for library in config["libraries"]:
        command += ["--library", library]
    if config.get("folded"):
        command.append("--folded")
    if homes:
        command += ["--homes", homes]
    subprocess.run(command, check=True, env={**os.environ, "RUST_LOG": "warn"})
    subprocess.run([sys.executable, "tools/verify_split.py", "--xbe", xbe, "--work", SPLIT_DIR,
                    "--out", new], check=True)
    old = TARGET_DIR.with_name("target.old")
    shutil.rmtree(old, ignore_errors=True)
    if TARGET_DIR.exists():
        TARGET_DIR.rename(old)
    new.rename(TARGET_DIR)
    shutil.rmtree(old, ignore_errors=True)
    stamp.write_text(state)


def extract(config):
    """Game data that is part of the code, such as a font, is not in the repository: take it from the executable."""
    units = load_json(SPLIT_DIR / "units.json")
    addresses = {name: entry["address"] for symbols in units.values() for name, entry in symbols.items()}
    sys.path.insert(0, str(ROOT / "tools"))
    from xbe import Xbe
    xbe = Xbe(original(config, "xbe"))
    GENERATED_DIR.mkdir(parents=True, exist_ok=True)
    for name, entry in config["extracted_data"].items():
        data = xbe.read(addresses[entry["symbol"]], int(entry["size"], 0))
        width = {"byte": 1, "word": 2, "long": 4}[entry.get("type", "byte")]
        values = [int.from_bytes(data[i:i + width], "little") for i in range(0, len(data), width)]
        text = "".join("\t" + " ".join(f"0x{v:0{width * 2}X}," for v in values[i:i + 16]) + "\n" for i in range(0, len(values), 16))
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
    return short if (ROOT / short).exists() else path


def include(path, folder=""):
    """An include flag as seen from build/cl in the folder of a version, where tools/cl.py runs the compiler."""
    return "/I" + "..\\" * (2 + folder.count("/")) + path.as_posix().replace("/", "\\")


def includes_for(folder=""):
    paths = [HAVOK_DIR / "sdk/include", ROCKALL_DIR, BUILD_DIR, compiler()[1]]
    return [include(p, "" if p.parts[0] == "external_libraries" else folder) for p in paths]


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


def find_file(directory, name):
    """A file whatever the case of its name, which varies between copies of the SDK."""
    if directory.is_dir():
        return next((p for p in directory.iterdir() if p.name.lower() == name), None)
    return None


def compiler():
    """The Xbox SDK's compiler and headers when they are there, else the public Visual C++ 7.1.

    Both have the same cl.exe, c1.dll, c1xx.dll and c2.dll, but only the SDK brings the msvcr71.dll that
    cl.exe needs on Windows."""
    cl = find_file(XDK_DIR / "bin/vc71", "cl.exe")
    if cl and (XDK_DIR / "include").is_dir():
        return cl, XDK_DIR / "include"
    return COMPILER_DIR / "bin/cl.exe", COMPILER_DIR / "include"


def escape(path):
    return str(path).replace("$", "$$").replace(" ", "$ ").replace(":", "$:")


def quote(words):
    """A command line for ninja, which runs it through sh, or directly on Windows."""
    words = [str(w) for w in words]
    return (subprocess.list2cmdline(words) if WINDOWS else shlex.join(words)).replace("$", "$$")


def generate(chosen):
    """build.ninja, objdiff.json and compile_commands.json for these versions."""
    cl, _ = compiler()
    run = [str(ROOT / cl)]
    if not WINDOWS:
        run.insert(0, str(ROOT / tool("wibo")))

    ninja = ["# Generated by bootstrap.py", "ninja_required_version = 1.7", "builddir = build", "",
             "rule cl", f"  command = {quote([sys.executable, 'tools/cl.py'])} $out.d $out $in {quote(run)} $flags",
             "  description = CL $version $in", "  depfile = $out.d", "  deps = gcc", "",
             "rule report", f"  command = {quote([tool('objdiff-cli')])} report generate -p $project -o $out",
             "  description = REPORT $version", "",
             "rule progress", f"  command = {quote([sys.executable, 'tools/progress.py'])} $in $args",
             "  description = PROGRESS", "  pool = console", ""]
    all_units, commands, reports, categories, known = [], [], [], {}, set()
    for version, config in chosen.items():
        select(version)
        link_libraries(SOURCE_DIR.parent)
        objects = load_json(CONFIG_DIR / "objects.json")
        mappings = load_json(CONFIG_DIR / "symbol_mappings.json")
        units, built = [], []
        for library, entry in objects.items():
            for source, target in entry["objects"].items():
                folder, new = folder_of(source), source not in known
                known.add(source)
                flags = flags_for(config, cflags_of(config, entry, source)) + includes_for(folder)
                name = source.rsplit(".", 1)[0]
                unit = {"name": f"{library}/{name[len(folder):].split('/', 1)[1]}",
                        "target_path": f"target/{target}",
                        "metadata": {"source_path": source, "progress_categories": [entry["progress_category"]]}}
                if not (TARGET_DIR / target).exists():
                    raise SystemExit(f"{CONFIG_DIR}/objects.json: the split has no {target}")
                if Path(source).exists():
                    obj = (OBJECT_DIR / f"{name}.obj").as_posix()
                    (ROOT / obj).parent.mkdir(parents=True, exist_ok=True)
                    unit["base_path"] = f"obj/{name}.obj"
                    built.append(obj)
                    ninja += [f"build {escape(obj)}: cl {escape(source)} | tools/cl.py tools/folded.py {escape(cl.as_posix())}",
                              f"  flags = {quote(flags)}", f"  version = {version}", ""]
                    if new:  # for the first of the versions that share a file
                        commands.append({"directory": str(ROOT / folder / "build/cl"), "file": str(ROOT / source),
                                         "arguments": ["cl.exe", "/c", *flags, str(ROOT / source)]})
                if mappings.get(unit["name"]):
                    unit["symbol_mappings"] = mappings[unit["name"]]
                units.append(unit)
        report = (BUILD_DIR / "report.json").as_posix()
        reports.append(report)
        ninja += [f"build {version}: phony {' '.join(map(escape, built))}", "",
                  f"build {report}: report | {version} {(BUILD_DIR / 'objdiff.json').as_posix()}",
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
    for path in sorted(p.as_posix() for ext in ("*.c", "*.cpp") for p in Path("versions").glob(f"*/source/**/{ext}")):
        if path not in known:
            print(f"WARNING: {path} is in no objects.json, so it is not built")
    write_objdiff(Path("."), all_units, categories)
    Path("build.ninja").write_text("\n".join(ninja), encoding="utf-8")
    Path("compile_commands.json").write_text(json.dumps(commands, indent=2) + "\n", encoding="utf-8")
    print(f"Compiler: {cl.as_posix()}")


def write_objdiff(folder, units, categories):
    objdiff = {"$schema": "https://raw.githubusercontent.com/encounter/objdiff/main/config.schema.json",
               "min_version": "3.0.0", "custom_make": "ninja", "build_target": False, "build_base": True,
               "watch_patterns": ["*.c", "*.cpp", "*.h", "*.inl"], "units": units,
               "progress_categories": [{"id": k, "name": v} for k, v in categories.items()]}
    text = json.dumps(objdiff, indent=2) + "\n"
    path = folder / "objdiff.json"
    if not path.exists() or path.read_text(encoding="utf-8") != text:
        path.write_text(text, encoding="utf-8")


def main():
    parser = argparse.ArgumentParser(description=__doc__, formatter_class=argparse.RawDescriptionHelpFormatter)
    parser.add_argument("--orig", type=Path, help="folder of an original build, to copy the .xbe and .map files from")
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
    chosen = {}
    for version in versions():
        select(version)
        config = load_json(CONFIG_DIR / "config.json")
        if get_originals(config, source):
            chosen[version] = config
    if not chosen:
        raise SystemExit("No original files: see README.md, Getting started")
    get_tools()
    check_xdk()
    check_havok()
    check_rockall()
    for version, config in chosen.items():
        select(version)
        split(config, args.force_split)
        extract(config)
    generate(chosen)


if __name__ == "__main__":
    main()
