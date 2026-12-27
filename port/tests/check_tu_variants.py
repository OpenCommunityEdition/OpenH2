"""Check complete TU playlist entries against the original executable replay."""

import hashlib
import subprocess
import sys

from test_tu_matchmaking import COUNTS, ENTRIES


def check_variants(exe):
    active = [str(i) for i, count in enumerate(COUNTS) if count]
    output = subprocess.check_output([exe, *active], text=True, timeout=15)
    lines = iter(output.splitlines())
    entries = hashlib.sha256()
    for slot, count in enumerate(COUNTS):
        if not count:
            continue
        if next(lines, None) != str(count):
            raise ValueError(f"expected {count} entries in TU playlist {slot}")
        for index in range(count):
            record = bytes.fromhex(next(lines, ""))
            if len(record) != 892:
                raise ValueError(f"invalid TU playlist {slot} entry {index}")
            entries.update(record)
    if next(lines, None) is not None or entries.hexdigest() != ENTRIES:
        raise ValueError("TU playlist entries differ from the executable replay")
    print(f"TU verified {sum(COUNTS)} complete entries across {len(active)} built-in playlists")


if __name__ == "__main__":
    check_variants(sys.argv[1])
