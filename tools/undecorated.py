"""The strings of __FUNCTION__ and __FUNCTIONW__ as Microsoft's compiler writes them.

cl.exe takes these texts from __unDNameEx of msvcr80.dll. Microsoft's writes `struct std::pair<int const ,long>`, that of wibo
`int const,long`. spaced(data) gives a COFF object the missing spaces: in the text, in its length and in the name of its symbol
(??_C@_1...). An object that cl.exe made on Windows stays as it is."""
import re
import struct
import zlib

MISSING = re.compile(r"(?<![*&]) const(?=[,>])")


def encoded(number):
    if 1 <= number <= 10:
        return str(number - 1)
    digits = ""
    while number:
        digits, number = chr(65 + number % 16) + digits, number // 16
    return digits + "@"


def symbol_of(raw, wide):
    """The name that Visual C++ gives a string literal: kind, length, checksum, and its first 32 characters."""
    crc = zlib.crc32(raw) ^ 0xFFFFFFFF
    checksum = ""
    while crc:
        checksum, crc = chr(65 + crc % 16) + checksum, crc // 16
    if wide:
        raw = b"".join(raw[i:i + 2][::-1] for i in range(0, len(raw), 2))
        shown = raw[:64]
    else:
        shown = raw[:32]
    text, special = "", b",/\\:. \n\t'-"
    for c in shown:
        if chr(c).isascii() and (chr(c).isalnum() or c in b"_$"):
            text += chr(c)
        elif c in special:
            text += "?" + str(special.index(c))
        else:
            text += "?$" + chr(65 + c // 16) + chr(65 + c % 16)
    return f"??_C@_{int(wide)}{encoded(len(raw))}{checksum}@{text}@"


def spaced(data):
    data = bytearray(data)
    sections, _, symbols, count, optional = struct.unpack_from("<H3IH", data, 2)
    strings, blob, names, index = symbols + count * 18, bytearray(), bytearray(), 0
    while index < count:
        at = symbols + index * 18
        value, section, _, _, aux = struct.unpack_from("<IhH2B", data, at + 8)
        if section > 0 and not value and data[at:at + 4] == b"\0\0\0\0":
            start = strings + struct.unpack_from("<I", data, at + 4)[0]
            if data[start:start + 6] == b"??_C@_":
                header = 20 + optional + (section - 1) * 40
                size, raw = struct.unpack_from("<2I", data, header + 16)
                wide = data[start + 6] == ord("1")
                coding = "utf-16le" if wide else "latin1"
                try:
                    text = bytes(data[raw:raw + size]).decode(coding)
                except UnicodeDecodeError:
                    text = ""
                new = MISSING.sub(" const ", text)
                if new != text and symbol_of(text.encode(coding), wide).encode() == data[start:data.index(b"\0", start)]:
                    new = new.encode(coding)
                    struct.pack_into("<2I", data, header + 16, len(new), symbols + len(blob))
                    blob += new
                    struct.pack_into("<I", data, at + 4, len(data) - strings + len(names))
                    names += symbol_of(new, wide).encode() + b"\0"
        index += 1 + aux
    if not blob:
        return bytes(data)
    struct.pack_into("<I", data, strings, len(data) - strings + len(names))
    struct.pack_into("<I", data, 8, symbols + len(blob))
    return bytes(data[:symbols] + blob + data[symbols:] + names)
