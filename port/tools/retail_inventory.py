#!/usr/bin/env python3
"""Read an original Xbox Halo 2 disc image and print a local JSON inventory."""

import argparse
import hashlib
import json
import os
import struct
from collections import Counter
from pathlib import Path


ROOT = Path(__file__).resolve().parents[2]
SECTOR = 2048
MAGIC = b"MICROSOFT*XBOX*MEDIA"
BUILD = "02.09.27.09809"
# Identity of the reference in docs/phase-1.md. Never select game behaviour by hash.
REFERENCE_XBE = "03215919bb7163259257d361f4c7bf802a7ab12aa85e2689436369b5c427935d"
# Redump MS-100 USA/Europe full DVD, as catalogued in docs/m0-retail.md.
REFERENCE_DISC_SHA1 = "8335b9010b651b07fb0ca4cb9d0b2f0adf2cbd21"

# e_scenario_type and cache_file_get_maximum_size in sep27 order.
SCENARIOS = ("solo", "multiplayer", "main_menu", "multiplayer_shared", "single_player_shared")
MAX_SIZES = (0x11800000, 0x5000000, 0x5000000, 0xB400000, 0x20800000)
SHARED = ("maps/mainmenu.map", "maps/shared.map", "maps/single_player_shared.map")


def read_at(stream, offset, length):
    stream.seek(offset)
    data = stream.read(length)
    if len(data) != length:
        raise ValueError(f"short read at {offset:#x}")
    return data


def hash_extent(stream, offset, length, *digests):
    while length:
        block = read_at(stream, offset, min(length, 4 * 1024 * 1024))
        for digest in digests:
            digest.update(block)
        length -= len(block)
        offset += len(block)
    return tuple(digest.hexdigest() for digest in digests)


def disc_files(stream, size):
    """Walk XDVDFS directory trees without using disc paths on the host."""
    for base in (0, 0x18300000):  # Game partition alone, or original Xbox DVD.
        offset = base + 32 * SECTOR
        if offset + SECTOR <= size:
            header = read_at(stream, offset, SECTOR)
            if header.startswith(MAGIC) and header.endswith(MAGIC):
                break
    else:
        raise ValueError("no supported XDVDFS volume descriptor")

    files = {}
    directories = set()
    extents = [(offset, SECTOR)]  # Volume descriptor.
    paths = set()
    pending = [("", *struct.unpack_from("<II", header, 20))]
    while pending:
        prefix, sector, length = pending.pop()
        # Bound work on malformed images independently of the engine's limits.
        if sector in directories or not 0 < length <= 1024 * 1024 or len(directories) >= 256:
            raise ValueError(f"invalid or repeated directory at sector {sector}")
        directories.add(sector)
        position = base + sector * SECTOR
        extents.append((position, length))
        table = read_at(stream, position, length)
        offsets = [0]
        visited = set()
        while offsets:
            offset = offsets.pop()
            if offset in visited or offset + 14 > length or len(paths) >= 4096:
                raise ValueError(f"invalid directory tree at sector {sector}, offset {offset}")
            visited.add(offset)
            left, right, start, count, flags, n = struct.unpack_from("<HHIIBB", table, offset)
            offsets.extend(child * 4 for child in (left, right) if child)
            name = table[offset + 14:offset + 14 + n].decode("ascii")
            if len(name) != n or name in ("", ".", "..") or any(c in name for c in "/\\\0"):
                raise ValueError(f"invalid name at sector {sector}, offset {offset}")
            path = prefix + name.lower()
            position = base + start * SECTOR
            if path in paths or position + count > size:
                raise ValueError(f"duplicate path or out-of-range extent: {path}")
            paths.add(path)
            if flags & 0x10:
                pending.append((path + "/", start, count))
            else:
                files[path] = (position, count)
                if count:
                    extents.append((position, count))
    end = 0
    for start, length in sorted(extents):
        if start < end:
            raise ValueError(f"overlapping file or filesystem metadata at {start:#x}")
        end = start + length
    return base, files


def executable_info(data):
    if len(data) < 0x14C or data[:4] != b"XBEH":
        raise ValueError("invalid default.xbe header")
    base, headers = struct.unpack_from("<II", data, 0x104)
    certificate = struct.unpack_from("<I", data, 0x118)[0] - base
    if certificate < 0x14C or certificate + 0xB0 > headers or headers > len(data):
        raise ValueError("invalid XBE certificate range")
    length, _, title = struct.unpack_from("<III", data, certificate)
    if length < 0xB0 or certificate + length > headers or title != 0x4D530064:
        raise ValueError("invalid Halo 2 title certificate")
    region, _, disc, version = struct.unpack_from("<4I", data, certificate + 0xA0)
    return dict(title_id=f"{title:08X}", region_mask=region, disc=disc, version=version,
                pe_timestamp=struct.unpack_from("<I", data, 0x148)[0],
                contains_sep27_string=BUILD.encode() + b"\0" in data,
                matches_reference=hashlib.sha256(data).hexdigest() == REFERENCE_XBE)


def cache_info(stream, offset, size):
    """Check the on-disc fields of s_cache_file_header before following offsets."""
    if size < SECTOR:
        raise ValueError("truncated cache header")
    header = read_at(stream, offset, SECTOR)
    version, declared, _, tags, table, payload = struct.unpack_from("<6i", header, 4)
    scenario = struct.unpack_from("<h", header, 0x140)[0]
    if header[:4] != b"daeh" or header[-4:] != b"toof" or version != 8:
        raise ValueError("bad cache signatures or version")
    if not 0 <= scenario < len(SCENARIOS) or declared != size or size > MAX_SIZES[scenario]:
        raise ValueError("bad scenario type or cache size")
    if tags < SECTOR or table < 32 or payload < 0 or tags + table + payload > size:
        raise ValueError("invalid tag extent")
    if read_at(stream, offset + tags + 28, 4) != b"sgat":
        raise ValueError("bad tags signature")
    build = header[0x120:0x140].split(b"\0", 1)[0].decode("ascii")
    if build != BUILD or b"\0" not in header[0x198:0x1B8]:
        raise ValueError(f"incompatible build {build!r} or unterminated cache name")
    usage = header[0x174:0x177]
    if any(flag > 1 for flag in usage):
        raise ValueError("invalid shared resource flags")
    created, *dates = struct.unpack_from("<4Q", header, 0x178)
    shared = {path: date for path, date, used in zip(SHARED, dates, usage) if used}
    return dict(build=build, version=version, scenario=SCENARIOS[scenario],
                language=struct.unpack_from("<i", header, 0x1B8)[0],
                creation_date=created, shared_creation_dates=shared)


def read_executable(stream, files):
    if "default.xbe" not in files:
        raise ValueError("missing default.xbe")
    offset, length = files["default.xbe"]
    if length > 64 * 1024 * 1024:
        raise ValueError("default.xbe exceeds the inventory read limit")
    return read_at(stream, offset, length)


def inventory(stream):
    size = stream.seek(0, os.SEEK_END)
    base, files = disc_files(stream, size)
    executable = executable_info(read_executable(stream, files))
    caches = {}
    for name, extent in files.items():
        if name.startswith("maps/") and name.endswith(".map"):
            try:
                caches[name] = cache_info(stream, *extent)
            except ValueError as exc:
                raise ValueError(f"{name}: {exc}") from exc
    for index, name in enumerate(SHARED):
        if name not in caches:
            raise ValueError(f"missing {name}")
        if caches[name]["scenario"] != SCENARIOS[index + 2]:
            raise ValueError(f"{name}: unexpected shared cache type")
    for name, cache in caches.items():
        for shared, date in cache["shared_creation_dates"].items():
            if date != caches[shared]["creation_date"]:
                raise ValueError(f"{name}: shared creation date differs for {shared}")

    manifest = {}
    for name, (start, length) in sorted(files.items(), key=lambda item: item[1]):
        digest, = hash_extent(stream, start, length, hashlib.sha256())
        manifest[name] = dict(offset=start, size=length, sha256=digest)
    sha256, sha1 = hash_extent(stream, 0, size, hashlib.sha256(), hashlib.sha1(usedforsecurity=False))
    return dict(image_size=size, image_sha256=sha256, image_sha1=sha1, partition_offset=base,
                matches_usa_europe_disc=sha1 == REFERENCE_DISC_SHA1,
                executable=executable, files=manifest, caches=caches,
                scenario_counts=Counter(c["scenario"] for c in caches.values()))


def main():
    parser = argparse.ArgumentParser(description=__doc__)
    parser.add_argument("image", type=Path, nargs="?", default=ROOT / "orig/retail/Halo 2.iso")
    args = parser.parse_args()
    try:
        with args.image.open("rb") as stream:
            print(json.dumps(inventory(stream), indent=2, sort_keys=True))
    except (ValueError, OSError) as exc:
        parser.exit(1, f"Inventory failed: {exc}\n")


if __name__ == "__main__":
    main()
