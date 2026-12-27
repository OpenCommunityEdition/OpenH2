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
