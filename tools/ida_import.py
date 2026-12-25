"""Name an IDA database of halo2symbols.xbe from its linker map and config/*/symbols.txt.

Open orig/<config>/halo2symbols.xbe in IDA 9 (it has an XBE loader), then File > Script file... and pick
this. Or without the window:

    idat -A -S"tools/ida_import.py" orig/<config>/halo2symbols.xbe

Names stay mangled; IDA demangles them and takes argument types from them. Function comments give the
object each function came from. Running it again is safe.
"""

import sys
from pathlib import Path

import ida_auto
import ida_bytes
import ida_funcs
import ida_kernwin
import ida_name
import ida_pro
import ida_segment
import idc

TOOLS = Path(__file__).resolve().parent
ROOT = TOOLS.parent
CONFIG_ID = "halo2_xbox_02.09.15.09656_Sep_15_2004_symbols"
sys.path.insert(0, str(TOOLS))

from linker_map import LinkerMap  # noqa: E402
from split import load_extra_symbols  # noqa: E402
from xbe import Xbe  # noqa: E402


def main():
    xbe = Xbe(ROOT / "orig" / CONFIG_ID / "halo2symbols.xbe")
    linker_map = LinkerMap(ROOT / "orig" / CONFIG_ID / "halo2symbols.map")
    delta = xbe.pe_base - linker_map.base
    text = ida_segment.get_segm_by_name(".text")
    if text is None or text.start_ea != xbe.section(".text").va:
        raise RuntimeError("This database is not of halo2symbols.xbe")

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
    extra = load_extra_symbols(ROOT / "config" / CONFIG_ID / "symbols.txt")
    for address, (name, _, _) in extra.items():
        named += bool(ida_name.set_name(address, name, flags))
    print(f"ida_import: {named} names, {functions} functions")
    return named


if __name__ == "__main__":
    main()
    if ida_kernwin.cvar.batch:
        ida_auto.auto_wait()
        ida_pro.qexit(0)
