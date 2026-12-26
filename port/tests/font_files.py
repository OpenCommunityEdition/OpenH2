"""Synthetic font tables and public headers for the sep27 shell."""

import os
import struct
import tempfile
from pathlib import Path

from test_retail_inventory import fixture, SECTOR
from retail_inventory import disc_files, read_at


def font_image(table=b"one Two one Two one Two one Two one Two one"):
    first = bytearray(65536)
    second = bytearray(65537)
    for height, data in enumerate((first, second), 10):
        struct.pack_into("<I4h5i", data, 512, 0xF0000001, height, 3, 1, 0, 1, 2, 4, 2, 4)
        data[-1] = height
    image = fixture([(b"font_table.txt", table), (b"one", first), (b"two", second),
                     (b"font_table_jpn.txt", b"two one two one two one two one two one two")])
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


def check_fonts(run, directory, env, retail):
    with tempfile.TemporaryDirectory(dir=directory) as folder:
        storage = Path(folder)
        image = storage / "fonts.iso"
        image.write_bytes(font_image())
        cold = dict(env, OPENH2_TEST_FONT_SAVE="1", OPENH2_TEST_FONT_FIXTURE="1")
        warm = dict(cold, OPENH2_TEST_FONT_WARM="1")
        run(cold, image=image, storage=storage)
        check_copies(image, storage)
        slots = sorted(storage.glob("z-font*.dat"))
        for path in slots:
            os.utime(path, (1_000_000_000, 1_000_000_000))
        run(warm, image=image, storage=storage)
        if any(path.stat().st_mtime != 1_000_000_000 for path in slots):
            raise ValueError("Warm start rewrote the font cache")
        for path, offset in zip(slots, (0, 512, None)):
            if offset is None:
                path.unlink()
            else:
                with path.open("r+b") as stream:
                    stream.seek(offset)
                    stream.write(b"!")
            run(warm, image=image, storage=storage)
            check_copies(image, storage)
        run(dict(warm, SDL_PREFERRED_LOCALES="de"), image=image, storage=storage)
        check_copies(image, storage)
        run(dict(env, OPENH2_TEST_FONT_WARM="1", SDL_PREFERRED_LOCALES="ja"), image=image, storage=storage)
        check_copies(image, storage, "_jpn")
        slots[1].unlink()
        slots[1].mkdir()
        run(env, image=image, storage=storage, fault="font_initialize", diagnostic="Failed to cache fonts")
        slots[1].rmdir()
        for table in (b"missing " * 11, b"one " * 12, b"../one " * 11, b"one One " + b"two " * 9):
            image.write_bytes(font_image(table))
            run(env, image=image, fault="font_initialize", diagnostic="Failed to cache fonts")
        image.write_bytes(fixture())
        run(env, image=image, fault="font_initialize", diagnostic="Failed to cache fonts")
    print("Verified font copies, duplicate IDs, warm reuse, recovery, language fallback and damaged media")
    if retail:
        image = Path(retail).resolve()
        for locale, suffix in (("en", ""), ("ja", "_jpn"), ("ko", "_kor"), ("zh", "_cht")):
            with tempfile.TemporaryDirectory(dir=directory) as folder:
                run(dict(env, SDL_PREFERRED_LOCALES=locale), image=image, storage=folder)
                check_copies(image, Path(folder), suffix)
        print("Verified four local retail font tables and all copied files through shell startup")
