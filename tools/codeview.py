"""Sizes of data declarations in VC7.1 /Z7 objects.

See LLVM's CodeView Symbol Records, CodeView Type Records and TypeIndex.h.
COFF records the start of a variable. Using the next symbol as its end can
include alignment bytes, particularly for the last short or bool in a section.
"""

import struct

SECREL = 0x000B
DEBUG_S_SYMBOLS = 0xF1
S_OBJNAME, S_COMPILE2 = 0x1101, 0x1116
S_LDATA32, S_GDATA32 = 0x110C, 0x110D
LF_MODIFIER, LF_POINTER = 0x1001, 0x1002
LF_ARRAY, LF_CLASS, LF_STRUCTURE, LF_UNION, LF_ENUM = 0x1503, 0x1504, 0x1505, 0x1506, 0x1507
LF_USHORT, LF_ULONG = 0x8002, 0x8004
CV_SIGNATURE_C13 = b"\x04\0\0\0"


def type_size(index, records):
    """Return None for unknown types, forward declarations and pointer-to-member encodings."""
    while index >= 0x1000:
        if index - 0x1000 >= len(records):
            raise ValueError(f"Invalid CodeView type index {index:#x}")
        kind, data = records[index - 0x1000]
        if kind in (LF_MODIFIER, LF_ENUM):
            underlying, = struct.unpack_from("<I", data, 4 if kind == LF_ENUM else 0)
            if underlying >= index:
                raise ValueError(f"Invalid CodeView base type {underlying:#x} at {index:#x}")
            index = underlying
            continue
        if kind == LF_POINTER:
            attributes, = struct.unpack_from("<I", data, 4)
            return 4 if attributes & 0xFF in (0x0A, 0x2A) else None  # near32 pointer or reference
        if kind not in (LF_ARRAY, LF_CLASS, LF_STRUCTURE, LF_UNION):
            return None
        offset = 8 if kind in (LF_ARRAY, LF_UNION) else 16
        size, = struct.unpack_from("<H", data, offset)
        if size in (LF_USHORT, LF_ULONG):
            size, = struct.unpack_from("<H" if size == LF_USHORT else "<I", data, offset + 2)
        elif size >= 0x8000:
            return None
        return size or None
    if index >> 8 == 4:  # near32 pointer to a primitive
        return 4
    if index in (0x10, 0x20, 0x30, 0x68, 0x69, 0x70):
        return 1
    if index in (0x11, 0x21, 0x31, 0x71, 0x72, 0x73):
        return 2
    if index in (0x12, 0x22, 0x32, 0x40, 0x74, 0x75):
        return 4
    if index in (0x13, 0x23, 0x33, 0x41, 0x76, 0x77):
        return 8
    return None


def _uses_vc71_symbol_layout(data):
    """Recognize the object and compiler records at the start of VC7.1 .debug$S."""
    if len(data) < 16:
        return False
    kind, size = struct.unpack_from("<II", data, 4)
    end = 12 + size if size else len(data)
    if kind != DEBUG_S_SYMBOLS or not 16 <= end <= len(data):
        return False
    length, tag = struct.unpack_from("<HH", data, 12)
    compiler = 14 + length
    if tag != S_OBJNAME or length < 7 or compiler + 22 > end:
        return False
    length, tag = struct.unpack_from("<HH", data, compiler)
    return (tag == S_COMPILE2 and length >= 20 and compiler + 2 + length <= end
            and struct.unpack_from("<3H", data, compiler + 16) == (13, 10, 3077))


def _data_record_types(data, vc71):
    """Yield the SECREL field offset and type index of framed data records."""
    subsection = 4
    while subsection < len(data):
        if subsection + 8 > len(data):
            raise ValueError(f"Truncated CodeView subsection header at {subsection:#x}")
        kind, size = struct.unpack_from("<II", data, subsection)
        start = subsection + 8
        end = start + size
        if end > len(data):
            raise ValueError(f"Invalid CodeView subsection length at {subsection:#x}")
        # A flagged (DEBUG_S_IGNORE) symbols subsection does not describe data.
        if kind == DEBUG_S_SYMBOLS:
            # VC7.1 leaves the length of its terminal symbols subsection at zero.
            if vc71 and not size:
                end = len(data)
            record = start
            while record < end:
                if record + 4 > end:
                    raise ValueError(f"Truncated CodeView symbol record at {record:#x}")
                length, tag = struct.unpack_from("<HH", data, record)
                next_record = record + 2 + length
                if length < 2 or next_record > end:
                    raise ValueError(f"Invalid CodeView symbol record length at {record:#x}")
                if tag in (S_LDATA32, S_GDATA32):
                    if length < 13:
                        raise ValueError(f"Invalid CodeView data record at {record:#x}")
                    index, = struct.unpack_from("<I", data, record + 4)
                    yield record + 8, index
                record = next_record
        subsection = (end + 3) & ~3


def data_sizes(coff):
    """Map a COFF definition to its declared size through the debug record's address relocation."""
    stream = next((s.data for s in coff.sections if s.name == ".debug$T"), b"")
    if not stream.startswith(CV_SIGNATURE_C13):
        return {}
    records = []
    start = 4
    while start < len(stream):
        length, kind = struct.unpack_from("<HH", stream, start)
        end = start + 2 + length
        if length < 2 or end > len(stream):
            raise ValueError(f"Invalid CodeView type length at {start:#x}")
        records.append((kind, stream[start + 4:end]))
        start = end

    sizes = {}
    definitions = None
    sections = [s for s in coff.sections if s.name == ".debug$S" and s.data.startswith(CV_SIGNATURE_C13)]
    vc71 = bool(sections and _uses_vc71_symbol_layout(sections[0].data))
    for section in sections:
        if not section.relocations:
            continue
        types = dict(_data_record_types(section.data, vc71))
        for offset, target, kind in section.relocations:
            if kind != SECREL or offset not in types:
                continue
            if not 0 <= target < len(coff.symbols) or not (symbol := coff.symbols[target]):
                raise ValueError(f"Invalid CodeView symbol index {target} at {offset:#x}")
            if symbol.section <= 0:
                continue
            # SECREL can name the section or another definition plus a displacement.
            addend, = struct.unpack_from("<i", section.data, offset)
            if addend or symbol.name.startswith("."):
                if definitions is None:
                    definitions = {}
                    for s in coff.symbols:
                        if s and s.section > 0 and s.storage in (2, 3) and s.type != 0x20 and not s.name.startswith("."):
                            key = s.section, s.value
                            definitions[key] = s if key not in definitions else None
                symbol = definitions.get((symbol.section, symbol.value + addend))
                if not symbol:
                    continue
            if symbol.storage in (2, 3) and symbol.type != 0x20 and (size := type_size(types[offset], records)):
                if sizes.setdefault(symbol, size) != size:
                    raise ValueError(f"Conflicting sizes for {symbol.name}")
    return sizes
