"""Asset-free checks for the M0 inventory and Profile vs Shipping audit."""

import hashlib
import io
import struct
import sys
import tempfile
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_retail_build import build_results, shipping_results, verify
from retail_inventory import SECTOR, inventory


def fixture(fonts=()):
    image = bytearray(44 * SECTOR)
    struct.pack_into("<20sII2000x20s", image, 32 * SECTOR,
                     b"MICROSOFT*XBOX*MEDIA", 33, SECTOR, b"MICROSOFT*XBOX*MEDIA")

    def directory(sector, entries):
        for index, (name, start, length, flags) in enumerate(entries):
            right = (index + 1) * 16 if index + 1 < len(entries) else 0
            struct.pack_into("<HHIIBB48s", image, sector * SECTOR + 64 * index,
                             0, right, start, length, flags, len(name), name)

    directory(33, [(b"default.xbe", 35, SECTOR, 0), (b"Maps", 34, SECTOR, 16)])
    maps = [(name, 36 + 2 * i, 2 * SECTOR, 0) for i, name in enumerate(
        (b"mainmenu.map", b"shared.map", b"single_player_shared.map", b"test.map"))]
    if fonts:
        maps.append((b"fonts", 44, SECTOR, 16))
        image.extend(bytes(SECTOR))
        entries = []
        for name, data in fonts:
            entries.append((name, len(image) // SECTOR, len(data), 0))
            image.extend(data)
            image.extend(bytes(-len(image) % SECTOR))
        directory(44, entries)
    directory(34, maps)
    xbe = 35 * SECTOR
    struct.pack_into("<4s256xII12xI", image, xbe, b"XBEH", 0x10000, SECTOR, 0x10200)
    struct.pack_into("<III", image, xbe + 0x200, 0xB0, 0, 0x4D530064)
    struct.pack_into("<4I", image, xbe + 0x2A0, 7, 99, 1, 3)
    for index, scenario in enumerate((2, 3, 4, 0)):
        start = (36 + 2 * index) * SECTOR
        struct.pack_into("<4s6i", image, start, b"daeh", 8, 2 * SECTOR, 0, SECTOR, 32, 32)
        struct.pack_into("<32sh", image, start + 0x120, b"02.09.27.09809", scenario)
        struct.pack_into("<Q", image, start + 0x178, index + 1)
        struct.pack_into("<4s28x4s", image, start + SECTOR - 4, b"toof", b"sgat")
    # Only the first two references are active. The third date must be ignored.
    struct.pack_into("<3Bx4Q", image, 42 * SECTOR + 0x174, 1, 1, 0, 4, 1, 2, 99)
    return image


class InventoryTests(unittest.TestCase):
    def test_inventory(self):
        image = fixture()
        result = inventory(io.BytesIO(image))
        self.assertEqual(result["image_sha256"], hashlib.sha256(image).hexdigest())
        self.assertEqual(result["image_sha1"], hashlib.sha1(image, usedforsecurity=False).hexdigest())
        self.assertFalse(result["matches_usa_europe_disc"])
        self.assertEqual(len(result["files"]), 5)
        self.assertEqual(result["executable"]["disc"], 1)
        self.assertEqual(result["executable"]["version"], 3)
        self.assertFalse(result["executable"]["matches_reference"])
        self.assertEqual(result["caches"]["maps/test.map"]["shared_creation_dates"],
                         {"maps/mainmenu.map": 1, "maps/shared.map": 2})

    def test_file_cannot_overlap_volume_or_directory(self):
        for sector in (32, 33, 34):
            with self.subTest(sector=sector):
                image = fixture()
                # Add an otherwise valid file beside the Maps directory.
                root = 33 * SECTOR
                struct.pack_into("<H", image, root + 64 + 2, 128 // 4)
                struct.pack_into("<HHIIBB4s", image, root + 128, 0, 0, sector, SECTOR, 0, 4, b"test")
                with self.assertRaisesRegex(ValueError, "overlapping"):
                    inventory(io.BytesIO(image))

    @staticmethod
    def invalid_images():
        for sector, offset, value, message in (
            (32, 0, b"!", "volume descriptor"),
            (33, 66, b"\x10", "directory tree"),
            (33, 68, b"\x21", "repeated directory"),
            (34, 4, b"\xff", "out-of-range extent"),
            (34, 4, b"\x23", "overlapping file"),
            (34, 14, b"/", "invalid name"),
            (34, 14, b"x", "missing maps/mainmenu"),
            (35, 0x118, b"\xff\xff", "certificate range"),
            (35, 0x208, b"\x00", "title certificate"),
            (36, 0x140, b"\x01", "unexpected shared cache type"),
            (42, 4, b"\x07", "signatures or version"),
            (42, 8, b"\x01", "cache size"),
            (42, 16, b"\xff" * 4, "tag extent"),
            (42, 24, b"\xff\xff", "tag extent"),
            (42, 0x120, b"1", "incompatible build"),
            (42, 0x140, b"\xff", "scenario type"),
            (42, 0x174, b"\x02", "resource flags"),
            (42, 0x180, b"\x03", "creation date differs"),
            (42, 0x198, b"x" * 32, "unterminated"),
            (43, 28, b"!", "tags signature"),
        ):
            image = fixture()
            start = sector * SECTOR + offset
            image[start:start + len(value)] = value
            yield image, message

    def test_invalid_image(self):
        for image, message in self.invalid_images():
            with self.subTest(message=message):
                with self.assertRaisesRegex(ValueError, message):
                    inventory(io.BytesIO(image))

    def test_unverified_executable_stops_before_emulation(self):
        with tempfile.TemporaryDirectory() as directory:
            image = Path(directory) / "fixture.iso"
            image.write_bytes(fixture())
            with self.assertRaisesRegex(ValueError, "addresses unverified"):
                shipping_results(image)

    def test_native_release_admission(self):
        verify("Native release replay", build_results(release=True), 4)

    def test_wrong_type_and_boundary(self):
        values = [2, 3, 9809, 9809, 1, 0, 0, 0, 0, 0, 0, 0, 1, 0, 1, 0]
        with self.assertRaisesRegex(ValueError, "Shipping type"):
            verify("Shipping", values, 4)
        values[1] = 4
        values[-1] = 1
        with self.assertRaisesRegex(ValueError, "4, 9810, 9810"):
            verify("Shipping", values, 4)
