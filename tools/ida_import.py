"""Name an IDA database of an original executable from its linker map and config/*/symbols.txt.

Open the executable in orig/<config>, such as halo2symbols.xbe or guerilla.exe, in IDA 9 (it has an XBE loader), then
File > Script file... and pick this. Or without the window:

    idat -A -S"tools/ida_import.py" orig/<config>/halo2symbols.xbe

Names stay mangled; IDA demangles them and takes argument types from them. Function comments give the
object each function came from. Running it again is safe.
"""

import os
import sys
from pathlib import Path

import ida_auto
import ida_bytes
import ida_funcs
import ida_kernwin
import ida_nalt
import ida_name
import ida_pro
import ida_segment
import idc

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
sys.path[:0] = [str(TOOLS), str(ROOT)]
os.chdir(ROOT)  # bootstrap.py works from there

import bootstrap  # noqa: E402
from linker_map import LinkerMap  # noqa: E402
from split import apply_symbol_corrections, load_extra_symbols  # noqa: E402
from xbe import load  # noqa: E402


def version():
    """(folder in config/, its settings) of the executable in this database, by its hash."""
    digest = ida_nalt.retrieve_input_file_sha256().hex()
    for folder in bootstrap.versions().values():
        config = bootstrap.load_json(ROOT / "config" / folder / "config.json")
        if digest in config["sha256"].values():
            return folder, config
    raise RuntimeError("This database is not of an executable in config/")


def main():
    folder, config = version()
    bootstrap.select(config["name"])
    image, path = ROOT / bootstrap.executable(config), ROOT / bootstrap.original(config, "map")
    symbols_path = ROOT / "config" / folder / "symbols.txt"
    if config.get("reconstructed_map"):
        for kind, original in (("xbe", image), ("map", path)):
            if bootstrap.sha256(original) != config["sha256"][kind]:
                raise RuntimeError(f"Unexpected input for {config['name']}: {original}")
    xbe = load(image)
    linker_map = LinkerMap(path)
    if config.get("reconstructed_map"):
        apply_symbol_corrections(symbols_path, xbe, linker_map, config["libraries"])
    extra = load_extra_symbols(symbols_path)
    delta = xbe.pe_base - linker_map.base
    text = ida_segment.get_segm_by_name(".text")
    if text is None or text.start_ea != xbe.section(".text").va:
        raise RuntimeError("The database does not have the addresses of the executable")

    symbols = [s for s in linker_map.symbols if s.segment and not s.label]
    # The first name set at an address stays: prefer public and out-of-line over folded copies.
    symbols.sort(key=lambda s: (s.static, s.inline))
    done = set()
    functions = named = 0
    flags = ida_name.SN_NOCHECK | ida_name.SN_NOWARN | ida_name.SN_FORCE
    for s in symbols:
        address = s.address + delta
        if address in done or not ida_bytes.is_loaded(address) and not ida_segment.getseg(address):
            continue
        done.add(address)
        if s.function:
            function = ida_funcs.get_func(address)
            if function is not None and function.start_ea != address:
                ida_funcs.set_func_end(function.start_ea, address)
                function = None
            if function is None:
                ida_bytes.del_items(address, ida_bytes.DELIT_SIMPLE, 1)
                ida_funcs.add_func(address)
            functions += ida_funcs.get_func(address) is not None
            if s.object:
                idc.set_func_cmt(address, f"{s.library}:{s.object}", 0)
        named += bool(ida_name.set_name(address, s.name, flags))
    for address, (name, _, _) in extra.items():
        named += bool(ida_name.set_name(address, name, flags))
    print(f"ida_import: {named} names, {functions} functions")
    return named


if __name__ == "__main__":
    main()
    if ida_kernwin.cvar.batch:
        ida_auto.auto_wait()
        ida_pro.qexit(0)
