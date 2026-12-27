"""Check the two temporary game state files through the original shell."""

import os
import tempfile
from pathlib import Path


def check_game_state(run, directory, env):
    with tempfile.TemporaryDirectory(dir=directory) as folder:
        storage = Path(folder)
        first = storage / "n-savegame0.bin"
        second = storage / "n-savegame1.bin"
        # Inspect the failed launch before a retry can create either file.
        run(dict(env, OPENH2_TEST_STATE_MEMORY="1"), storage=storage, fault="game_state_initialize", restart=False)
        if first.exists() or second.exists():
            raise ValueError("Game state opened files after running out of memory")
        run(dict(env, OPENH2_TEST_STATE_WRITE="1"), storage=storage, fault="rasterizer_initialize")
        with second.open("rb") as f:
            f.seek(0x3FE000 - 1)
            if f.read(2) != b"\x71\x00":
                raise ValueError("Game state closed before the last write completed")
        for i, path in enumerate((first, second)):
            if path.stat().st_size != 0x40B000:
                raise ValueError("Unexpected temporary game state file size")
            path.write_bytes(bytes([0xA0 + i]) * 2048)
        warm = dict(env, OPENH2_TEST_STATE_WARM="1")
        run(dict(warm, OPENH2_TEST_STATE_RESIZE="1"), storage=storage,
            diagnostic="Cannot resize temporary game state file")
        if first.read_bytes() != b"\xA0" * 2048:
            raise ValueError("A failed resize damaged the first temporary slot")
        run(warm, storage=storage)
        with first.open("r+b") as f:
            f.seek(0, 2)
            f.write(b"!")
        rejected = dict(warm, OPENH2_TEST_STATE_REJECT="1")
        diagnostic = "Cannot open temporary game state file n-savegame0.bin"
        run(rejected, storage=storage, diagnostic=diagnostic)
        if first.stat().st_size != 0x40B001:
            raise ValueError("Oversized game state file was truncated")
        first.unlink()
        other = storage / "unrelated"
        other.write_bytes(b"keep")
        os.link(other, first)
        run(rejected, storage=storage, diagnostic=diagnostic)
        if other.read_bytes() != b"keep":
            raise ValueError("Linked file was changed")
    print("Verified game state memory, temporary files, restart and rejected storage")
