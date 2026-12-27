"""Synthetic native U: data for the original sep27 menu and file worker."""

import hmac
from pathlib import Path
import tempfile


def check_custom_profiles(run, env, storage, key):
    with tempfile.TemporaryDirectory(dir=storage.parent) as root:
        players = Path(root)
        # Reverse creation order so indices cannot depend on directory order.
        displays = ("Profile: \u9810\u8a2d", "Perfil: Sierra\U0001f680", "Profile: Short", "Profile: Long",
                    "Profile: Damaged", "Unknown: Other")
        for i in range(len(displays), 0, -1):
            display = displays[i - 1]
            name = display.split(": ")[1].encode("utf-16le")
            profile = bytearray(480)
            profile[8:8 + len(name)] = name
            profile[0x102] = 4 + i
            profile += hmac.digest(key, profile, "sha256")[:20]
            if i == 3:
                profile.pop()
            elif i == 4:
                profile.append(0)
            elif i == 5:
                profile[0x102] ^= 1
            (players / f"{i:012X}.name").write_bytes((display + "\0").encode("utf-16le"))
            (players / f"{i:012X}.profile").write_bytes(profile)
        prefix = "Profile: ".encode("utf-16le")
        malformed = (b"\0", b"A\0", bytes(256), b"A\0\0\0B\0\0\0",
                     prefix + b"\x00\xd8\0\0", prefix + b"\x00\xdc\0\0", prefix + b"\x00\xd8A\0\0\0")
        for i, bad in enumerate(malformed, 7):
            (players / f"{i:012X}.name").write_bytes(bad)
            (players / f"{i:012X}.profile").write_bytes(bytes(500))
        # A private save must never alias an unrelated host file.
        unrelated = players / "unrelated"
        unrelated.write_bytes("Profile: Alias\0".encode("utf-16le"))
        (players / "00000000000E.name").hardlink_to(unrelated)
        (players / "00000000000E.profile").write_bytes(bytes(500))
        (players / "00000000000F.profile").hardlink_to(unrelated)

        def snapshot():
            return {p.name: p.read_bytes() for p in players.iterdir()}

        original = snapshot()
        run(dict(env, OPENH2_TEST_WARM="1", OPENH2_PLAYER_ROOT=root), storage=storage, restart=True,
            diagnostic="Invalid UTF-16 dashboard name 00000000000B.name")
        if snapshot() != original:
            raise ValueError("Player profile discovery or reads changed a save")
        print("Verified custom profile discovery, UTF-16 names, queued reads, contention and menu reload")

    with tempfile.TemporaryDirectory(dir=storage.parent) as root:
        players = Path(root)
        run(dict(env, OPENH2_TEST_WARM="1", OPENH2_TEST_PROFILE_WRITES="1", OPENH2_PLAYER_ROOT=root),
            storage=storage, restart=True, diagnostic="failed to open newly created player profile")
        dashboard, = players.glob("*.name")
        profile = dashboard.with_suffix(".profile")
        if set(players.iterdir()) != {dashboard, profile, players / "player.lock"}:
            raise ValueError("Failed profile creation left files behind")
        name = "Orion\U0001f680\0"
        if dashboard.read_bytes() != ("Profile: " + name).encode("utf-16le"):
            raise ValueError("Incorrect dashboard name")
        record = profile.read_bytes()
        if (len(record) != 500 or not record[8:].startswith(name.encode("utf-16le")) or record[0x102] != 8 or
                record[480:] != hmac.digest(key, record[:480], "sha256")[:20]):
            raise ValueError("Profile name, queued settings or local signature differ")
        print("Verified profile creation, rollback, blocking and queued saves, menu reload and restart")

        # A valid save may have been created in a different menu language.
        dashboard.write_bytes(("Perfil: " + name).encode("utf-16le"))
        before = {p: p.read_bytes() for p in players.iterdir()}
        run(dict(env, OPENH2_TEST_WARM="1", OPENH2_TEST_PROFILE_WRITES="1", OPENH2_PLAYER_ROOT=root,
                 OPENH2_TEST_PROFILE_DASHBOARD=str(dashboard)), storage=storage)
        if before != {p: p.read_bytes() for p in players.iterdir()}:
            raise ValueError("A queued save changed a profile after its dashboard entry disappeared")
        print("Verified missing and replaced dashboard protection and save retry")

        profile.write_bytes(record[:-1] + bytes([record[-1] ^ 1]))
        before = {p: p.read_bytes() for p in players.iterdir()}
        run(dict(env, OPENH2_TEST_WARM="1", OPENH2_TEST_PROFILE_WRITES="1", OPENH2_PLAYER_ROOT=root,
                 OPENH2_TEST_DAMAGED_PROFILE=str(dashboard)), storage=storage,
            diagnostic="Cannot open private dashboard name")
        if before != {p: p.read_bytes() for p in players.iterdir()}:
            raise ValueError("Overwrote a damaged record or duplicated a busy dashboard name")
        print("Verified damaged profile protection and duplicate detection during contention")
