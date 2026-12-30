"""Exercise persistent slot discovery through the TU and sep27 shells."""

import tempfile
from pathlib import Path

from font_files import font_image
from retail_inventory import disc_files, read_at
from test_retail_inventory import SECTOR


def check_slot_headers(storage, image, start, campaign=False):
    names = {0: "shared", 1: "single_player_shared", 2: "mainmenu"}
    if campaign:
        names[4] = "test"
    headers = {}
    with image.open("rb") as stream:
        files = disc_files(stream, image.stat().st_size)[1]
        for i, name in names.items():
            path = f"maps/{name}.map"
            header = bytearray(read_at(stream, files[path][0], SECTOR))
            # The copy path records the canonical DVD path in the slot.
            header[0x20:0x120] = ("d:\\" + path.replace("/", "\\")).encode().ljust(256, b"\0")
            slot = storage / f"{'z' if i < 2 else 'n'}-cache{i:03d}.map"
            if slot.is_symlink() or slot.resolve().parent != storage.resolve():
                raise ValueError("Expected a private map slot")
            with slot.open("r+b") as target:
                target.write(header)
            headers[slot] = header
    start("111010" if campaign else "111000")
    for slot, header in headers.items():
        with slot.open("rb") as stream:
            if stream.read(SECTOR) != header:
                raise ValueError(f"Warm startup rewrote {slot.name}")
    return headers


def check_tag_files(run, directory, env, retail):
    for source in (None, retail) if retail else (None,):
        with tempfile.TemporaryDirectory(dir=directory) as folder:
            storage = Path(folder)
            image = Path(source).resolve() if source else storage / "maps.iso"
            if not source:
                image.write_bytes(font_image())

            def start(slots, **options):
                run(dict(env, OPENH2_TEST_MAP_SLOTS=slots, **options), storage=storage, image=image)

            # Let the shell size the files and save the actual language and build.
            run(dict(env, OPENH2_TEST_MAP_SAVE="1"), storage=storage, image=image)
            headers = check_slot_headers(storage, image, start, campaign=not source)
            if source:
                print("Verified tag file startup with three local retail cache headers")
                continue

            for name, offset, value, expected in (
                ("n-cache004.map", 0, b"!", "111000"),
                ("n-cache004.map", 0x20, b"x" * 256, "111000"),
                ("n-cache004.map", 0x144, b"\xFF", "111010"),
                ("n-cache004.map", 0x188, bytes(8), "111010"),
                ("z-cache001.map", 0x144, b"\xFF", "101010"),
            ):
                slot = storage / name
                with slot.open("r+b") as stream:
                    stream.seek(offset)
                    stream.write(value)
                start(expected)
                with slot.open("r+b") as stream:
                    stream.write(headers[slot])
            start("000000", SDL_PREFERRED_LOCALES="de")
            start("000000")
            print("Verified tag file restart, Shipping slot checks, malformed headers and language invalidation")
