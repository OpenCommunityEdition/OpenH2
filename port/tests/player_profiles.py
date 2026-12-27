"""Synthetic native U: data for the original sep27 menu and file worker."""

import hmac
from pathlib import Path
import tempfile


def check_custom_profiles(run, env, storage, key):
    with tempfile.TemporaryDirectory(dir=storage.parent) as root:
        players = Path(root)
        # Reverse creation order so indices cannot depend on directory order.
        displays = ("Profile: \u9810\u8a2d", "Perfil: Sierra", "Profile: Short", "Profile: Long",
                    "Profile: Damaged", "Unknown: Other")
        for i in range(len(displays), 0, -1):
            display = displays[i - 1]
            name = display.split(": ")[1]
            profile = bytearray(480)
            profile[8:8 + 2 * len(name)] = name.encode("utf-16le")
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
        for i, bad in enumerate((b"\0", b"A\0", bytes(256), b"A\0\0\0B\0\0\0"), 7):
            (players / f"{i:012X}.name").write_bytes(bad)
            (players / f"{i:012X}.profile").write_bytes(bytes(500))
        # A private save must never alias an unrelated host file.
        unrelated = players / "unrelated"
        unrelated.write_bytes("Profile: Alias\0".encode("utf-16le"))
        (players / "00000000000B.name").hardlink_to(unrelated)
        (players / "00000000000B.profile").write_bytes(bytes(500))

        def snapshot():
            return {p.name: p.read_bytes() for p in players.iterdir()}

        original = snapshot()
        run(dict(env, OPENH2_TEST_WARM="1", OPENH2_PLAYER_ROOT=root), storage=storage, restart=True)
        if snapshot() != original:
            raise ValueError("Player profile discovery or reads changed a save")
        print("Verified custom profile discovery, queued reads, damaged saves and menu reload")
