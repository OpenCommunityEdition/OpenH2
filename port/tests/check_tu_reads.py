"""Exercise TU Debug cache reads on a generated disc and, locally, a retail ISO."""

import hashlib
import hmac
import os
import struct
import subprocess
import sys
import tempfile
from pathlib import Path

from check_tu_profiles import NAME, new_profile
from test_retail_inventory import SECTOR, fixture
from test_tu_cache import BAD_CHECKSUM_SLOTS, cached_header
from retail_inventory import disc_files, hash_extent, read_at


PAYLOAD = (bytes(range(251)) * 1088)[:0x42000]


def replay():
    """Check the original TU queue submission and callback with simulated kernel reads."""
    from tu_replay import STACK, TUReplay, require

    tu = TUReplay()
    task, count, done, buffer = STACK + 0x1000, STACK + 0x1100, STACK + 0x1104, STACK + 0x2000
    data = PAYLOAD
    pages, errors, reads = [], [], []
    position = 0

    def submit(priority, source, category, callback, flag, *_):
        require(callback == tu.target("async_read_position_callback") and flag == done, "wrong task")
        tu.cpu.mem_write(task, bytes(tu.cpu.mem_read(source, 40)))
        return 1

    def seek(file, offset, high, method, *_):
        nonlocal position
        if not file:
            return 0xFFFFFFFF
        if method == 0:
            position = offset
        return position

    def read(file, address, size, result, *_):
        nonlocal position
        chunk = data[position:position + size]
        reads.append((position, size))
        position += len(chunk)
        tu.cpu.mem_write(address, chunk)
        tu.write(result, len(chunk))
        return 1

    tu.service("async_task_add", submit)
    tu.service("_XQueryMemoryProtect@4", lambda address, *_: pages.append(address) or 4)
    tu.service("_SetFilePointer@16", seek)
    tu.service("_ReadFile@20", read)
    tu.service("_GetLastError@0", lambda *_: 6)
    tu.service("error", lambda priority, message, code, *_: errors.append((priority, code)))
    tu.service("system_milliseconds", lambda *_: 0)

    for handle, offset, size, expected, transfers in (
            (1, 512, 0x40200, 0x40200, [(512, 0x40000), (0x40200, 512)]),
            (1, len(data) - 512, 1024, 512, [(len(data) - 512, 1024)]),
            (0, 0, 512, 0xFFFFFFFF, [])):
        pages.clear()
        reads.clear()
        tu.write(count, 0xFFFFFFFF)
        tu.cpu.mem_write(buffer, b"\xCC" * size)
        require(tu.run("async_read_position", handle, buffer, size, offset, 0, 0, count, done) == 1, "task rejected")
        require(pages == list(range(buffer, buffer + size, 4096)), "wrong page checks")
        if len(transfers) == 2:
            require(tu.run("async_read_position_callback", task) == 0 and tu.words(count)[0] == 0x40000,
                    "expected a retry after 256 KiB")
        require(tu.run("async_read_position_callback", task) == 1, "expected completion")
        require(reads == transfers and tu.words(count)[0] == expected, "wrong transfer or count")
        chunk = data[offset:offset + size] if handle else b""
        require(tu.cpu.mem_read(buffer, size) == chunk.ljust(size, b"\xCC"), "wrong transfer contents")
        require(errors == ([] if handle else [(2, 6)]), "wrong TU error")
    print("Verified TU executable page checks, retry, short read and failed seek")


def check(exe, image, expected):
    with image.open("rb") as stream:
        base, files = disc_files(stream, stream.seek(0, 2))
        creation = int.from_bytes(read_at(stream, base + 32 * SECTOR + 28, 8), "little")
        scenarios = ["D:\\" + name.replace("/", "\\") for name, (offset, _) in files.items()
                     if name.endswith(".map") and int.from_bytes(read_at(stream, offset + 0x140, 2), "little") < 2]
    if len(scenarios) != expected:
        raise ValueError(f"Expected {expected} campaign and multiplayer maps, found {len(scenarios)}")
    subprocess.run([exe, image, str(creation), *scenarios], check=True, timeout=30)


def slot_fixture():
    # Add a multiplayer and a second campaign map to fill all six utility slots.
    data = fixture()
    names = ("mainmenu", "shared", "single_player_shared", "test", "arena", "second")
    for i, name in enumerate(names):
        sector = 36 + 2 * i
        path = (name + ".map").encode("ascii")
        right = (i + 1) * 16 if i + 1 < len(names) else 0
        struct.pack_into("<HHIIBB48s", data, 34 * SECTOR + i * 64, 0, right, sector, 2 * SECTOR, 0, len(path), path)
        start = sector * SECTOR
        if i >= 4:
            data.extend(data[42 * SECTOR:44 * SECTOR])
            struct.pack_into("<H", data, start + 0x140, int(i == 4))
        struct.pack_into("<I", data, start + 0x144, 100 + i)
        struct.pack_into("<I", data, start + SECTOR + 4, i)
        # Use the disc's creation dates in UI, multiplayer, campaign order.
        struct.pack_into("<3B", data, start + 0x174, i >= 1, i >= 2, i == 5)
        struct.pack_into("<4Q", data, start + 0x178, i + 1, 1, 2, 3)
    # Extend the final map across the TU transfer boundary.
    data[start + SECTOR:] = PAYLOAD[:0x40800]
    data[start + SECTOR + 28:start + SECTOR + 32] = b"sgat"
    struct.pack_into("<I", data, 34 * SECTOR + i * 64 + 8, len(data) - start)
    struct.pack_into("<I", data, start + 8, len(data) - start)
    # TU folds the aligned map body into the realtime checksum.
    for i in range(len(names)):
        start = (36 + 2 * i) * SECTOR
        size, = struct.unpack_from("<I", data, start + 8)
        checksum = 0
        for word, in struct.iter_unpack("<I", data[start + SECTOR:start + size]):
            checksum ^= word
        struct.pack_into("<I", data, start + 0x2D0, checksum)
    return data


def check_copies(exe, image):
    with tempfile.TemporaryDirectory() as temp, image.open("rb") as stream:
        files = disc_files(stream, stream.seek(0, 2))[1]
        paths = ["maps/mainmenu.map", "maps/shared.map", "maps/single_player_shared.map"]
        paths.extend(name for name in files if name.endswith(".map") and name not in paths)
        requests = ["d:\\" + name.replace("/", "\\") for name in paths]
        subprocess.run([exe, image, "--copy", temp, *requests], check=True, timeout=300)
        result = subprocess.run([exe, image, "--slots", temp], check=True, timeout=30,
                                stdout=subprocess.PIPE, text=True)
        if result.stdout.strip() != "111111 18":
            raise ValueError("Incomplete cache on restart after TU map copies")


def preferences(exe, image, temp, operation):
    subprocess.run([exe, image, "--preferences", temp, operation], check=True, timeout=15)


def check_preference_remount(exe, image):
    with tempfile.TemporaryDirectory() as first, tempfile.TemporaryDirectory() as second:
        subprocess.run([exe, image, "--remount", first, second], check=True, timeout=30)
        print("Verified TU preferences across utility drive changes and restart")
        print("Verified TU saved game memory across map modes, allocation failure and restart")
        print("Verified TU temporary game state files, open and resize retry, direct and queued saves and readback")


def check_preferences(exe, image):
    with tempfile.TemporaryDirectory() as temp:
        record = Path(temp) / "z-preferences.dat"
        key = Path(temp) / "preferences.key"
        preferences(exe, image, temp, "defaults")
        saved = record.read_bytes()
        if len(saved) != 508 or struct.unpack_from("<I", saved, 20)[0] != 8:
            raise ValueError("Wrong TU preferences size or version")
        local_key = key.read_bytes()
        if hmac.digest(local_key, saved[20:], "sha256")[:20] != saved[:20]:
            raise ValueError("Wrong local preferences signature")
        preferences(exe, image, temp, "reload")
        if record.read_bytes() != saved:
            raise ValueError("Reading preferences changed them")

        # Use the temporary installation's key to isolate the version check.
        old = struct.pack("<I", 7) + saved[24:]
        previous = hmac.digest(local_key, old, "sha256")[:20] + old
        for damaged in (saved[:-1], bytes([saved[0] ^ 1]) + saved[1:], previous):
            record.write_bytes(damaged)
            preferences(exe, image, temp, "defaults")
            preferences(exe, image, temp, "reload")

        record.write_bytes(saved + b"!")
        preferences(exe, image, temp, "unavailable")
        if record.read_bytes() != saved + b"!":
            raise ValueError("Oversize preferences changed")
        record.write_bytes(saved)
        key.rename(key.with_suffix(".held"))
        preferences(exe, image, temp, "unavailable")
        if key.exists() or record.read_bytes() != saved:
            raise ValueError("Preferences changed without their key")
        print("Verified TU preferences defaults, queued writes, reload and recovery")


def check_slots(exe, image, scenarios, replay_tags=None):
    names = ["shared", "single_player_shared", "mainmenu", *scenarios]
    with tempfile.TemporaryDirectory() as temp, image.open("rb") as stream:
        files = disc_files(stream, stream.seek(0, 2))[1]
        paths = [f"maps/{name}.map" for name in names]
        headers = [cached_header(path, read_at(stream, files[path][0], SECTOR)) for path in paths]
        slots = [Path(temp) / f"{'z' if i < 2 else 'n'}-cache{i:03d}.map" for i in range(6)]

        def inspect(expected, on_disk, tasks=18):
            result = subprocess.run([exe, image, "--slots", temp], check=True, timeout=30,
                                    stdout=subprocess.PIPE, text=True)
            if result.stdout.strip() != f"{expected} {tasks}":
                raise ValueError(f"Expected {expected} in {tasks} tasks, got {result.stdout.strip()}")

            for slot, header in zip(slots, on_disk):
                with slot.open("rb") as cache:
                    if cache.read(SECTOR) != header:
                        raise ValueError(f"Unexpected header in {slot.name}")

        def put(index, header):
            with slots[index].open("r+b") as cache:
                cache.write(header)

        # Cold slots queue create, size query, resize and write. Warm slots
        # queue create, size query and read. Only populate the header sectors.
        empty = [bytes(SECTOR)] * len(slots)
        inspect("000000", empty, 24)
        for change in (None, "language", "build"):
            if change:
                preferences(exe, image, temp, change)
                inspect("000000", empty, 24)
            for i, header in enumerate(headers):
                put(i, header)
            inspect("111111", headers)
        for i, header in enumerate(headers):
            changed = bytearray(header)
            changed[0x144] ^= 1
            put(i, changed)
            on_disk = headers.copy()
            on_disk[i] = changed
            inspect(BAD_CHECKSUM_SLOTS[i], on_disk)
            put(i, header)
        inspect("111111", headers)
        print("Verified TU startup and recovery after six independent slot checksum changes")

        def worker(requested, slot, offset, size, short_read=False):
            # The replay owns map selection and header publication.
            for i, path in enumerate(requested):
                if paths[i] != path:
                    headers[i] = cached_header(path, read_at(stream, files[path][0], SECTOR))
                    put(i, headers[i])
                    paths[i] = path
            base, length = files[requested[slot]]
            if offset < SECTOR or not 0 < size <= length - offset:
                raise ValueError("Transfer outside map data")
            if short_read:
                # A short read must leave the final sector untouched.
                copied = read_at(stream, base + offset + 512, 0x40000)
                expected = copied + b"\xcc" * SECTOR
                with slots[slot].open("r+b") as cache:
                    cache.seek(offset)
                    cache.write(b"\xcc" * size)
            else:
                expected = read_at(stream, base + offset, size)

            # Only the native worker transfers the requested data into the slot.
            request = struct.pack("<iiii", slot, offset, size, short_read)
            result = subprocess.run([exe, image, "--read", temp], input=request,
                                    stdout=subprocess.PIPE, check=True, timeout=30)
            with slots[slot].open("rb") as cache:
                if read_at(cache, offset, size) != expected or read_at(cache, 0, SECTOR) != headers[slot]:
                    raise ValueError("Unexpected cached range or header after TU copy")
            if result.stdout != expected:
                raise ValueError(f"Worker returned different data for {requested[slot]} at {offset}")
            return result.stdout

        if replay_tags:
            replay_tags(stream, worker)
        else:
            for slot in range(len(slots)):
                worker(paths, slot, SECTOR, 512)
            worker(paths, 5, SECTOR, 0x40800, short_read=True)
            worker(paths, 5, SECTOR, 0x40800)
            print("Verified six TU slot copies and reads, including retry and short copy")


def profile_files(temp):
    profile, = Path(temp).glob("*.profile")
    name, = Path(temp).glob("*.name")
    if any(f.is_symlink() or not f.is_file() or f.resolve().parent != Path(temp).resolve() for f in (profile, name)):
        raise ValueError("profile fixture outside the temporary folder")
    if name != profile.with_suffix(".name") or any(Path(temp).glob("*.tmp")):
        raise ValueError("unexpected profile files after save")
    if name.read_bytes() != f"Profile: {NAME}\0".encode("utf-16le"):
        raise ValueError("wrong profile display name")
    return profile, name


def check_interrupted_profile(exe, image):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)

        def record_bytes(path):
            if path.is_symlink() or not path.is_file() or path.resolve().parent != root.resolve():
                raise ValueError("unexpected file in profile fixture")
            return path.read_bytes()

        def run(operation, interrupted=0):
            mode = "--interrupt-profile" if interrupted else "--profile"
            result = subprocess.run([exe, image, mode, temp, operation], timeout=15)
            if result.returncode != interrupted:
                raise ValueError(f"unexpected exit during {operation}: {result.returncode}")

        # The first write has a complete record but no visible dashboard name.
        run("new", 91)
        orphan, = root.glob("*.profile")
        pending_name, = root.glob("*.tmp")
        if any(root.glob("*.name")) or not pending_name.name.startswith(orphan.with_suffix(".name").name + "."):
            raise ValueError("interrupted profile became visible")
        first = record_bytes(orphan)
        display = record_bytes(pending_name)
        if len(first) != 500 or first[:480] != new_profile(3) or display != f"Profile: {NAME}\0".encode("utf-16le"):
            raise ValueError("interruption missed first publication")

        # Restart with the abandoned files in place and reuse the display name.
        run("new")
        name, = root.glob("*.name")
        profile = name.with_suffix(".profile")
        if profile == orphan or record_bytes(name) != display or record_bytes(profile) != first:
            raise ValueError("same-name retry failed after interruption")
        run("save-blocking")
        before = record_bytes(profile)
        if before[:480] != new_profile(7):
            raise ValueError("unexpected profile before interrupted replacement")

        # The isolated worker starts with the same temporary name on each launch.
        pending = {}
        for suffix in range(2):
            run("save-queued", 92)
            staged = root / f"{profile.name}.{suffix}.tmp"
            replacement = record_bytes(staged)
            if record_bytes(profile) != before or replacement[:480] != new_profile(8):
                raise ValueError("interrupted replacement changed the published record")
            pending[staged] = replacement

        # TU must still read sensitivity 7 before queuing the same change.
        run("save-queued")
        if record_bytes(profile) != replacement or record_bytes(name) != display:
            raise ValueError("replacement retry failed after interruption")
        if record_bytes(orphan) != first or record_bytes(pending_name) != display:
            raise ValueError("retry changed an abandoned file")
        if {p: record_bytes(p) for p in root.glob(profile.name + ".*.tmp")} != pending:
            raise ValueError("retry changed the abandoned replacements")
        print("Verified TU restart after interrupted profile creation and replacement")

        campaign = profile.with_suffix(".auxilary.bin")
        key = (root / "preferences.key").read_bytes()

        def snapshot(value):
            body = b"\x51" * 0x1288 + bytes([value]) * (0x3FE000 - 0x1288)
            return body + hmac.digest(key, body, "sha256")[:20]

        # Publication must fail if the destination is already a directory.
        campaign.mkdir()
        run("save-campaign-busy")
        if list(root.glob(campaign.name + ".*.tmp")):
            raise ValueError("failed reservation left an unpublished record")
        campaign.rmdir()

        # A full set of occupied names must fail without reusing any of them.
        occupied = [root / f"{campaign.name}.{i}.tmp" for i in range(16)]
        for path in occupied:
            with path.open("xb") as stream:
                stream.write(b"busy")
        run("save-campaign-occupied")
        if campaign.exists() or any(record_bytes(path) != b"busy" for path in occupied):
            raise ValueError("reservation changed an occupied staging file")
        for path in occupied:
            path.unlink()

        run("save-campaign-reserve", 91)
        if campaign.exists():
            raise ValueError("interrupted campaign reservation became visible")
        run("save-campaign-reserve")
        if record_bytes(campaign) != bytes(0x3FE000 + 20):
            raise ValueError("campaign reservation is not empty")
        run("save-campaign-first")
        run("save-campaign-reserve")
        if record_bytes(campaign) != snapshot(0x42):
            raise ValueError("campaign reservation changed the previous checkpoint")
        run("save-campaign-replace", 92)
        if record_bytes(campaign) != snapshot(0x42):
            raise ValueError("interrupted campaign replacement changed the previous checkpoint")
        run("save-campaign-replace")
        current = record_bytes(campaign)
        if current != snapshot(0x62) or record_bytes(profile) != replacement:
            raise ValueError("campaign replacement changed the profile or saved incorrect data")
        for damaged in (current[:-1], current[:-21] + b"\0" + current[-20:]):
            campaign.write_bytes(damaged)
            run("save-campaign-reject")
            if record_bytes(campaign) != damaged:
                raise ValueError("campaign write replaced damaged data")
        print("Verified TU campaign reservation, queued saves and interrupted replacement")

        campaign.write_bytes(current)
        run("save-campaign-snapshot")
        stored = record_bytes(campaign)
        run("save-campaign-resume")
        if record_bytes(campaign) != stored or record_bytes(profile) != replacement:
            raise ValueError("campaign restore changed the saved checkpoint or profile")
        print("Verified TU campaign load after restart with the desktop worker")

        # Stop after the checkpoint copy, immediately before publishing the new name.
        run("save-rename", 91)
        run("save-campaign-resume")
        if list(root.glob("*.name")) != [name] or record_bytes(name) != display or record_bytes(profile) != replacement:
            raise ValueError("interrupted rename changed the visible profile")
        copy, = (p for p in root.glob("*.auxilary.bin") if p != campaign)
        if record_bytes(campaign) != stored or record_bytes(copy) != stored:
            raise ValueError("interrupted rename changed the checkpoint")
        print("Verified TU restart after interrupted profile rename")

        run("delete-before-name", 93)
        run("save-campaign-resume")
        if record_bytes(name) != display or record_bytes(profile) != replacement or record_bytes(campaign) != stored:
            raise ValueError("interruption before removal changed the published save")

        # After the dashboard name disappears, reuse the name in a new slot.
        # Check all the unlisted files again after saving to the new slot.
        unlisted = {}
        for operation in ("delete-before-campaign", "delete-before-profile"):
            previous = record_bytes(profile)
            run(operation, 93)
            if name.exists() or record_bytes(profile) != previous:
                raise ValueError("unexpected dashboard or profile after interruption")
            unlisted[profile] = previous
            if operation == "delete-before-campaign":
                unlisted[campaign] = stored
            elif campaign.exists():
                raise ValueError("interrupted removal left the old campaign in place")
            run("new")
            name, = root.glob("*.name")
            if record_bytes(name) != display or name.with_suffix(".profile") in unlisted:
                raise ValueError("restart reused an abandoned profile")
            profile = name.with_suffix(".profile")
            campaign = name.with_suffix(".auxilary.bin")
            if record_bytes(profile) != first or campaign.exists():
                raise ValueError("new profile inherited an old save")
            run("save-campaign-first")
            if record_bytes(campaign) != snapshot(0x42):
                raise ValueError("new profile could not save after interrupted deletion")
            if any(record_bytes(path) != data for path, data in unlisted.items()):
                raise ValueError("saving after restart changed an unlisted file")
        print("Verified TU restart after interrupted profile removal")


def check_profile_rename(exe, image):
    for state in ("none", "reserved", "saved"):
        with tempfile.TemporaryDirectory() as temp:
            root = Path(temp)

            def run(operation):
                subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

            run("new")
            profile, name = profile_files(temp)
            original = profile.read_bytes()
            campaign = profile.with_suffix(".auxilary.bin")
            checkpoint = None
            if state != "none":
                run("save-campaign-reserve")
                if state == "saved":
                    run("save-campaign-first")
                checkpoint = campaign.read_bytes()
                for record in (checkpoint[:-1], checkpoint + b"\0", checkpoint):
                    campaign.write_bytes(record)
                    run("save-rename-short" if record == checkpoint else "save-rename-reject")
                    if profile_files(temp) != (profile, name) or profile.read_bytes() != original:
                        raise ValueError("failed rename changed the original profile")
                    if list(root.glob("*.auxilary.bin")) != [campaign] or campaign.read_bytes() != record:
                        raise ValueError("failed rename changed the campaign")

            run("save-rename-unload" if state == "reserved" else "save-rename")
            run("save-renamed")
            target, = root.glob("*.profile")
            entry, = root.glob("*.name")
            if target == profile or entry != target.with_suffix(".name") or any(root.glob("*.tmp")):
                raise ValueError("unexpected profile directory after rename")
            if entry.read_bytes() != "Profile: New\0".encode("utf-16le"):
                raise ValueError("incorrect renamed dashboard entry")
            expected = bytearray(original[:480])
            expected[8:20] = "New".encode("utf-16le").ljust(12, b"\0")
            if target.read_bytes()[:480] != expected:
                raise ValueError("renaming changed other profile settings")
            files = list(root.glob("*.auxilary.bin"))
            if checkpoint is None:
                if files:
                    raise ValueError("renaming created a campaign")
            elif files != [target.with_suffix(".auxilary.bin")] or files[0].read_bytes() != checkpoint:
                raise ValueError("renaming changed campaign data")
    print("Verified TU profile rename and campaign transfer across restart")


def check_variant_rename(exe, image, expected, retail):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)

        def run(operation):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

        def slots():
            return {path: path.read_bytes() for path in root.glob("????????????.*")}

        run("variant-retail" if retail else "variant-new")
        original, = root.glob("*.slayer")
        if not retail:
            before = slots()
            for case in ("variant-rename-missing", "variant-rename-damaged"):
                run(case)
                if slots() != before:
                    raise ValueError("rejected rename changed a variant or left an incomplete slot")
            # Generated image bytes exercise the writer but cannot verify an existing image.
            original.with_suffix(".SaveImage.xbx").unlink()
        run("variant-rename-retail" if retail else "variant-rename-fixture")
        record, = root.glob("*.slayer")
        key = (root / "preferences.key").read_bytes()
        data = record.read_bytes()
        if record == original or len(data) != 324 or data[304:] != hmac.digest(key, data[:304], "sha256")[:20]:
            raise ValueError("rename did not publish a new signed variant")
        renamed = {record: data, record.with_suffix(".name"): "Slayer: Renamed\0".encode("utf-16le"),
                   record.with_suffix(".SaveImage.xbx"): expected}
        if slots() != renamed:
            raise ValueError("incorrect dashboard metadata or leftover variant after rename")
        run("variant-rename-restart")
        if slots() != renamed:
            raise ValueError("restart changed the renamed variant")
        print("Verified TU variant rename, rollback and restart", "retail" if retail else "fixture")


def check_variant_creation(exe, image, retail=False):
    if not retail:
        with tempfile.TemporaryDirectory() as temp:
            subprocess.run([exe, image, "--profile", temp, "variant-collision"], check=True, timeout=15)
            occupied, = Path(temp).glob("*.SaveImage.xbx")
            dashboard, = Path(temp).glob("*.name")
            if (set(Path(temp).glob("????????????.*")) != {occupied, dashboard} or occupied.read_bytes() != b"busy" or
                    dashboard.read_bytes() != "Slayer: Other\0".encode("utf-16le")):
                raise ValueError("slot collision changed a file owned by another save")

    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)

        def run(operation):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

        if retail:
            with image.open("rb") as stream:
                executable = disc_files(stream, stream.seek(0, 2))[1]["default.xbe"]
                expected = read_at(stream, executable[0] + 0x444B18, 4096)
        else:
            run("variant-missing")
            if any(root.glob("????????????.*")):
                raise ValueError("missing variant image left a partial slot")
            expected = bytes(range(256)) * 16
        run("variant-retail" if retail else "variant-new")
        record, = root.glob("*.slayer")
        name = record.with_suffix(".name")
        icon = record.with_suffix(".SaveImage.xbx")
        if set(root.glob("????????????.*")) != {record, name, icon} or icon.read_bytes() != expected:
            raise ValueError("variant image or rollback differs from the requested slot")
        if name.read_bytes() != f"Slayer: {NAME}\0".encode("utf-16le"):
            raise ValueError("unexpected variant dashboard name")
        key = (root / "preferences.key").read_bytes()
        data = record.read_bytes()
        if len(data) != 324 or data[304:] != hmac.digest(key, data[:304], "sha256")[:20]:
            raise ValueError("incorrect variant record")
        run("variant-load")
        if record.read_bytes() != data or icon.read_bytes() != expected:
            raise ValueError("reopening a variant changed its files")
        # Sort the profile after the variant so its controller index must move.
        profile = new_profile(7)
        other = {root / "FFFFFFFFFFFF.profile": profile + hmac.digest(key, profile, "sha256")[:20],
                 root / "FFFFFFFFFFFF.name": f"Profile: {NAME}\0".encode("utf-16le")}
        for path, content in other.items():
            with path.open("xb") as output:
                output.write(content)
        if not retail:
            # A generated image has the right size but is not the TU resource.
            run("variant-damaged")
            if icon.read_bytes() != expected or record.read_bytes() != data:
                raise ValueError("deletion changed a slot with an unknown image")
            icon.unlink()
            for offset, value in ((4, ord("B")), (68, 1), (68, 255)):
                different = bytearray(data[:304])
                different[offset] = value
                signed = different + hmac.digest(key, different, "sha256")[:20]
                record.write_bytes(signed)
                run("variant-damaged")
                if record.read_bytes() != signed:
                    raise ValueError("deletion changed a different variant")
            record.write_bytes(data[:-1])
            run("variant-damaged")
            if record.read_bytes() != data[:-1]:
                raise ValueError("deletion changed a damaged record")
            record.write_bytes(data)
        run("variant-delete")
        if {path: path.read_bytes() for path in root.glob("????????????.*")} != other:
            raise ValueError("deletion failed to remove only the selected variant")
        run("delete-restart")
        print("Verified TU variant deletion, controller indices and profile restart")
    check_variant_rename(exe, image, expected, retail)
    print("Verified TU variant creation, image, failed first write and restart", "retail" if retail else "fixture")


def check_playlist_reads(exe, image):
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)

        def run(operation):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

        run("create")
        key = (root / "preferences.key").read_bytes()
        playlist = root / "000000000001.playlist"
        with playlist.with_suffix(".name").open("xb") as dashboard:
            dashboard.write(f"Spielliste: {NAME}\0".encode("utf-16le"))

        def signed(data):
            return data + hmac.digest(key, data, "sha256")[:20]

        def check(record, operation="playlist-damaged"):
            playlist.write_bytes(record)
            before = {path: path.read_bytes() for path in root.iterdir()}
            run(operation)
            if {path: path.read_bytes() for path in root.iterdir()} != before:
                raise ValueError("playlist lookup changed a save")

        data = bytearray(72 + 100 * 892)
        struct.pack_into("<64s", data, 4, NAME.encode("utf-16le"))
        check(signed(data), "playlist-empty")
        struct.pack_into("<i", data, 68, 100)
        for index in range(100):
            entry = 72 + index * 892
            struct.pack_into("<i", data, entry + 4, index + 1)
            struct.pack_into("<64s", data, entry + 8 + 8 * 64, "Map".encode("utf-16le"))
            struct.pack_into("<64si", data, entry + 588 + 4, "Slayer".encode("utf-16le"), 2)
        record = signed(data)
        check(record, "playlist-full")
        for damaged in (record[:-1], record + b"\0", data + bytes(20)):
            check(damaged)
        # Exercise the last entry and language with a complete signed record.
        last = 72 + 99 * 892
        for offset, value in ((68, -1), (68, 101), (last + 588 + 68, 255)):
            changed = data.copy()
            struct.pack_into("<i", changed, offset, value)
            check(signed(changed))
        for offset in (4, last + 8 + 8 * 64, last + 588 + 4):
            changed = data.copy()
            changed[offset:offset + 64] = b"x" * 64
            check(signed(changed))
        check(record, "playlist-full")
        print("Verified TU local playlist discovery, queued reads, rejection and retry")


def check_variants(exe, image):
    types = (("slayer", "Showdown", 2), ("koth", "King of the Hill", 4), ("race", "Race", 5),
             ("oddball", "Oddball", 3), ("juggernaut", "Juggernaut", 7), ("headhunter", "Headhunter", 6),
             ("ctf", "Capture the Flag", 1), ("assault", "Assault", 9), ("territories", "Territories", 8))
    with tempfile.TemporaryDirectory() as temp:
        root = Path(temp)

        def run(operation):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

        def snapshot():
            return {path.name: path.read_bytes() for path in root.iterdir()}

        def signed(data):
            return data + hmac.digest(key, data, "sha256")[:20]

        run("create")
        key = (root / "preferences.key").read_bytes()
        # Share a display name with the profile. Slayer uses the German dashboard prefix.
        for index, (suffix, prefix, engine) in enumerate(types, 1):
            slot = root / f"{index:012X}"
            slot.with_suffix(".name").write_bytes(f"{prefix}: {NAME}\0".encode("utf-16le"))
            data = bytearray(304)
            struct.pack_into("<64sI8xI", data, 4, NAME.encode("utf-16le"), engine, index)
            slot.with_suffix("." + suffix).write_bytes(signed(data))
        run("variants-read")
        slayer = root / "000000000001.slayer"
        record = slayer.read_bytes()
        for damaged in (record[:-1], record + b"\0", bytes(304) + record[304:]):
            slayer.write_bytes(damaged)
            before = snapshot()
            run("variants-corrupt")
            run("variants-reject")
            if snapshot() != before:
                raise ValueError("variant transfer modified a damaged save")
        invalid = bytearray(record[:-20])
        struct.pack_into("<i", invalid, 76, -1)  # Invalid round setting, valid transfer.
        slayer.write_bytes(signed(invalid))
        run("variants-invalid")
        slayer.write_bytes(record)
        run("variants-read")
        print("Verified TU variant discovery and queued reads across all nine file types")

        # A different name or game engine with a valid signature belongs to another save.
        for offset, value in ((4, ord("B")), (68, 1)):
            other = bytearray(record[:-20])
            other[offset] = value
            slayer.write_bytes(signed(other))
            before = snapshot()
            run("variants-reject")
            if snapshot() != before:
                raise ValueError("save replaced another variant")
        slayer.write_bytes(record)
        before = snapshot()
        result = subprocess.run([exe, image, "--interrupt-profile", temp, "variants-save"], timeout=15)
        if result.returncode != 92:
            raise ValueError("variant save did not stop immediately before replacement")
        pending, = root.glob("*.slayer.*.tmp")
        staged = bytearray(record[:-20])
        struct.pack_into("<i", staged, 80, 25)
        run("variants-read")
        if snapshot() != {**before, pending.name: signed(staged)}:
            raise ValueError("interrupted variant save changed the published record")

        expected = snapshot()
        for index, (suffix, _, _) in enumerate(types, 1):
            if suffix in ("race", "headhunter"):
                continue
            filename = f"{index:012X}.{suffix}"
            saved = bytearray(expected[filename][:-20])
            struct.pack_into("<i", saved, 80, 50)
            expected[filename] = signed(saved)
        run("variants-save")
        if snapshot() != expected:
            raise ValueError("variant save changed unrelated files or wrote incorrect settings")
        run("variants-reopen")
        print("Verified TU blocking and queued variant saves, rejection and restart")


def check_profile_io(exe, image):
    check_profile_rename(exe, image)
    with tempfile.TemporaryDirectory() as temp:
        original = None
        for operation, sensitivity in (("new", 3), ("save-blocking", 7), ("save-queued", 8)):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)
            profile, _ = profile_files(temp)
            if original is None:
                original = profile
            elif profile != original:
                raise ValueError("saving changed the profile directory")
            record = profile.read_bytes()
            if len(record) != 500 or record[:480] != new_profile(sensitivity):
                raise ValueError(f"unexpected profile after {operation}")
        print("Verified TU profile creation, first write rollback, blocking and queued saves")

    for operation, suffix in (("collision", ".name"), ("campaign-collision", ".auxilary.bin")):
        with tempfile.TemporaryDirectory() as temp:
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)
            root = Path(temp)
            occupied, = root.glob("*" + suffix)
            if occupied.read_bytes() != b"busy" or any(root.glob("*.profile")) or any(root.glob("*.tmp")):
                raise ValueError("failed profile publication changed existing data or left a partial save")
            if suffix != ".name" and any(root.glob("*.name")):
                raise ValueError("new profile inherited an existing campaign")

    with tempfile.TemporaryDirectory() as temp:
        def run(operation):
            subprocess.run([exe, image, "--profile", temp, operation], check=True, timeout=15)

        run("create")
        profile, name = profile_files(temp)
        dashboard = name.read_bytes()
        before = profile.read_bytes()
        run("replace")
        after = profile.read_bytes()
        if len(before) != 500 or len(after) != 500 or before[0x102] != 7 or after[0x102] != 8:
            raise ValueError("profile did not persist")
        run("read")

        for damaged in (after[:-1], after[:0x102] + b"\x09" + after[0x103:], after + b"\0"):
            profile.write_bytes(damaged)
            run("corrupt")
            if profile.read_bytes() != damaged or name.read_bytes() != dashboard:
                raise ValueError("damaged profile replaced")
        profile.rename(profile.with_suffix(".damaged"))
        run("missing")
        if profile.exists() or name.read_bytes() != dashboard:
            raise ValueError("unexpected profile publication")
        profile.write_bytes(after)
        run("read")

        run("create-other")
        run("select")

        def profile_records():
            return {path: path.read_bytes() for pattern in ("*.profile", "*.name") for path in Path(temp).glob(pattern)}

        previous = profile_records()
        run("save-rename-failure")
        run("select")
        if profile_records() != previous:
            raise ValueError("failed rename changed a profile or its dashboard name")
        print("Verified TU profile rename rejection and worker restart")

        campaign = profile.with_suffix(".auxilary.bin")
        body = b"\x51" * 0x1288 + b"\x62" * (0x3FE000 - 0x1288)
        key = (Path(temp) / "preferences.key").read_bytes()
        record = body + hmac.digest(key, body, "sha256")[:20]
        for operation, content in (
            ("select-damaged-campaign", record[:-1]),
            ("select-damaged-campaign", record[:-21] + b"\0" + record[-20:]),
            ("select-campaign", record),
        ):
            campaign.write_bytes(content)
            run(operation)
            if campaign.read_bytes() != content or list(Path(temp).glob("*.auxilary.bin")) != [campaign]:
                raise ValueError("campaign read changed player storage")
            if operation == "select-damaged-campaign":
                run("delete-damaged")
                if campaign.read_bytes() != content or profile.read_bytes() != after or name.read_bytes() != dashboard:
                    raise ValueError("deleting a profile with a damaged campaign changed the save")
        campaign.unlink()
        campaign.mkdir()
        run("delete-damaged")
        if not campaign.is_dir() or profile.read_bytes() != after or name.read_bytes() != dashboard:
            raise ValueError("inaccessible campaign treated as missing")
        campaign.rmdir()
        print("Verified TU campaign header, cancellation, full read and damaged body")
        profile.write_bytes(after[:-1])
        run("select-corrupt")
        run("delete-damaged")
        if profile.read_bytes() != after[:-1] or name.read_bytes() != dashboard:
            raise ValueError("selection or deletion changed a damaged save")
        profile.rename(profile.with_suffix(".short"))
        run("select-missing")
        if profile.exists() or name.read_bytes() != dashboard:
            raise ValueError("selecting a missing profile changed the save")
        profile.write_bytes(after)
        run("select")
        first, second = sorted(Path(temp).glob("*.profile"))
        other = second if first == profile else first
        swapped = other.read_bytes()
        profile.write_bytes(swapped)
        run("delete-damaged")
        if profile.read_bytes() != swapped or name.read_bytes() != dashboard or other.read_bytes() != swapped:
            raise ValueError("deleting a mismatched profile changed a save")
        profile.write_bytes(after)
        first_name = first.with_suffix(".name")
        checkpoint = first.with_suffix(".auxilary.bin")
        keep = second, second.with_suffix(".name"), second.with_suffix(".auxilary.bin")
        other_body = b"\x37" * len(body)
        keep[2].write_bytes(other_body + hmac.digest(key, other_body, "sha256")[:20])
        survivor = [path.read_bytes() for path in keep]
        original = first.read_bytes(), first_name.read_bytes()
        for content in (None, bytes(len(record)), record):
            if content is not None:
                first.write_bytes(original[0])
                first_name.write_bytes(original[1])
                checkpoint.write_bytes(content)
            run("delete-first")
            run("delete-restart")
            if first.exists() or first_name.exists() or checkpoint.exists():
                raise ValueError("deleted profile or campaign is still present")
            if [path.read_bytes() for path in keep] != survivor:
                raise ValueError("deletion changed the surviving profile or campaign")
        print("Verified TU profile deletion, index fixup and restart")
        print("Verified TU preferred profiles across restart, failed loads and recovery")
        print("Verified TU queued profile I/O, worker failures and restart")
        print("Verified TU profile discovery, campaign reads and refreshed menu indices")


def main(exe):
    with tempfile.TemporaryDirectory() as temp:
        image = Path(temp) / "fixture.iso"
        data = fixture()
        struct.pack_into("<Q", data, 32 * SECTOR + 28, 0x0123456789ABCDEF)
        # Extend the last directory entry beyond the TU callback's 256 KiB limit.
        data.extend(PAYLOAD)
        size = len(data) - 42 * SECTOR
        struct.pack_into("<I", data, 34 * SECTOR + 3 * 64 + 8, size)
        struct.pack_into("<I", data, 42 * SECTOR + 8, size)
        image.write_bytes(data)
        check(exe, image, 1)
        subprocess.run([exe, image, "--variant-image", "missing"], check=True, timeout=15)
        # Give default.xbe its own full-length, empty extent after the maps.
        start = (len(data) + SECTOR - 1) // SECTOR
        size = 0x4A3000
        struct.pack_into("<II", data, 33 * SECTOR + 4, start, size)
        with image.open("wb") as stream:
            stream.write(data)
            stream.truncate(start * SECTOR + size)
        subprocess.run([exe, image, "--variant-image", "changed"], check=True, timeout=15)
        image.write_bytes(slot_fixture())
        check_variant_creation(exe, image)
        check_variants(exe, image)
        check_playlist_reads(exe, image)
        check_profile_io(exe, image)
        check_interrupted_profile(exe, image)
        check_preferences(exe, image)
        check_preference_remount(exe, image)
        check_slots(exe, image, ["arena", "test", "second"])
        check_copies(exe, image)

    if "OPENH2_TEST_ISO" in os.environ:
        from check_tu_startup import DISC_SHA256, replay as replay_tags
        image = Path(os.environ["OPENH2_TEST_ISO"])
        with image.open("rb") as stream:
            if hash_extent(stream, 0, stream.seek(0, 2), hashlib.sha256())[0] != DISC_SHA256:
                raise ValueError("Expected the reference retail ISO")
        subprocess.run([exe, image, "--variant-image", "retail"], check=True, timeout=15)
        print("Verified TU game variant image on the retail disc")
        check_variant_creation(exe, image, retail=True)
        replay()
        check(exe, image, 27)
        check_slots(exe, image, ["ascension", "00a_introduction", "01a_tutorial"], replay_tags)
        check_copies(exe, image)


if __name__ == "__main__":
    main(sys.argv[1])
