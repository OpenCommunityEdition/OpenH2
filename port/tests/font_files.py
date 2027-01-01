"""Synthetic font tables and public headers for the desktop shell checks."""

import os
import struct
import tempfile
from pathlib import Path

from test_retail_inventory import fixture, SECTOR
from retail_inventory import disc_files, read_at


def font_file(height, extra):
    # Keep an exact multiple of the 64 KiB worker transfer and a one-byte tail.
    data = bytearray(5 * 65536 + extra)
    characters = 1024 + 65536 * 4
    pixels = characters + 64 * 16
    packed = len(data) - pixels
    struct.pack_into("<I4h6i", data, 512, 0xF0000001, height, 3, 1, 0, 64,
                     packed // 64 + extra, 1024, packed, 64 * 1024, 0)
    for i in range(64):
        size = packed // 64 + (extra if i == 63 else 0)
        struct.pack_into("<hH4hi", data, characters + i * 16, 16, size, 16, 32, 0, 0, pixels)
        pixels += size
    data[-1] = height
    return data


TABLE = b"one Two one Two one Two one Two one Two one"


def font_image(table=TABLE, *, first=None):
    if first is None:
        first = font_file(10, 0)
    second = font_file(11, 1)
    image = fixture([(b"font_table.txt", table), (b"one", first), (b"two", second),
                     (b"font_table_jpn.txt", b"two one two one two one two one two one two"),
                     (b"font_table_kor.txt", TABLE.replace(b" ", b"  ")),
                     (b"font_table_cht.txt", TABLE.lower())])
    struct.pack_into("<Q", image, 32 * SECTOR + 28, 0x100000002)
    return image


def check_copies(image, storage, suffix=""):
    with image.open("rb") as stream:
        files = disc_files(stream, image.stat().st_size)[1]

        def read(name):
            return read_at(stream, *files["maps/fonts/" + name.lower()])

        table = read(f"font_table{suffix}.txt")
        names = list(dict.fromkeys(table.decode("ascii").split()))
        for i in range(len(names) + 1):
            expected = read(names[i - 1]) if i else table + b"\0"
            if (storage / f"z-font{i:02}.dat").read_bytes() != expected:
                raise ValueError(f"Incorrect font copy in slot {i}")


def check_warm_copies(image, storage, launch, suffix=""):
    check_copies(image, storage, suffix)
    slots = sorted(storage.glob("z-font*.dat"))
    if len(slots) != 3 or any(p.is_symlink() or p.resolve().parent != storage.resolve() for p in slots):
        raise ValueError("Expected three local font slots for the generated table")
    for path in slots:
        os.utime(path, (1_000_000_000, 1_000_000_000))
    launch()
    if any(path.stat().st_mtime != 1_000_000_000 for path in slots):
        raise ValueError("Warm start rewrote the font cache")
    for path, offset in zip(slots, (0, 512, None)):
        if offset is None:
            path.unlink()
        else:
            with path.open("r+b") as stream:
                stream.seek(offset)
                stream.write(b"!")
        launch()
        check_copies(image, storage, suffix)


def check_fonts(run, directory, env, retail):
    with tempfile.TemporaryDirectory(dir=directory) as folder:
        storage = Path(folder)
        image = storage / "fonts.iso"
        image.write_bytes(font_image())
        cold = dict(env, OPENH2_TEST_FONT_SAVE="1", OPENH2_TEST_FONT_FIXTURE="1")
        warm = dict(cold, OPENH2_TEST_FONT_WARM="1")
        run(cold, image=image, storage=storage)
        check_warm_copies(image, storage, lambda: run(warm, image=image, storage=storage))
        run(dict(warm, SDL_PREFERRED_LOCALES="de"), image=image, storage=storage)
        check_copies(image, storage)
        run(dict(env, OPENH2_TEST_FONT_WARM="1", SDL_PREFERRED_LOCALES="ja"), image=image, storage=storage)
        check_copies(image, storage, "_jpn")

        def reject(data, settings=env):
            image.write_bytes(data)
            run(dict(settings, OPENH2_TEST_DAMAGED_MEDIA="1"), image=image, storage=storage,
                diagnostic="Failed to cache fonts")

        for failure in ("table", "header"):
            reject(font_image(), dict(env, OPENH2_TEST_FONT_READ=failure))
        slot = storage / "z-font01.dat"
        if slot.is_symlink() or slot.resolve().parent != storage.resolve():
            raise ValueError("Expected a local font slot")
        slot.unlink()
        slot.mkdir()
        reject(font_image())
        slot.rmdir()
        reject(font_image(first=font_file(10, 0)[:-1]))
        for offset, value in ((12, 0), (12, 0x7FFFFFFF), (24, -1), (32, 97)):
            first = font_file(10, 0)
            struct.pack_into("<i", first, 512 + offset, value)
            reject(font_image(first=first))
        for table in (b"missing " * 11, b"one " * 12, b"../one " * 11, b"one One " + b"two " * 9):
            reject(font_image(table))
        reject(fixture())
        # The worker reads at most 2047 bytes and leaves room for the terminator.
        last = TABLE.ljust(2047)
        reject(font_image(last + b" "))
        image.write_bytes(font_image(last))
        run(dict(env, OPENH2_TEST_FONT_FIXTURE="1"), image=image, storage=storage)
        check_copies(image, storage)
        image.write_bytes(font_image())
        run(cold, image=image, storage=storage)
        check_copies(image, storage)
    print("Verified font copies, duplicate IDs, warm reuse, recovery, language fallback and damaged media")
    if retail:
        image = Path(retail).resolve()
        for locale, suffix in (("en", ""), ("ja", "_jpn"), ("ko", "_kor"), ("zh", "_cht")):
            with tempfile.TemporaryDirectory(dir=directory) as folder:
                run(dict(env, SDL_PREFERRED_LOCALES=locale), image=image, storage=folder)
                check_copies(image, Path(folder), suffix)
        print("Verified four local retail font tables and all copied files through shell startup")
