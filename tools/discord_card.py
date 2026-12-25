#!/usr/bin/env python3
"""Write the Discord server's current member count into docs/discord.svg, the invite in README.md.

.github/workflows/discord.yml runs this every day.
"""

import json
import re
import urllib.request
from pathlib import Path

INVITE = "opence"
CARD = Path(__file__).resolve().parent.parent / "docs" / "discord.svg"


def main():
    request = urllib.request.Request(f"https://discord.com/api/v9/invites/{INVITE}?with_counts=true",
                                     headers={"User-Agent": "Mozilla/5.0"})
    with urllib.request.urlopen(request, timeout=20) as response:
        members = json.load(response)["approximate_member_count"]
    card = CARD.read_text(encoding="utf-8")
    updated, count = re.subn(r"[\d,]+ members", f"{members:,} members", card)
    if count != 1:
        raise SystemExit(f"{CARD}: expected one member count")
    CARD.write_text(updated, encoding="utf-8", newline="\n")
    print(f"{members:,} members")


if __name__ == "__main__":
    main()
