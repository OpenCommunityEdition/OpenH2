#!/usr/bin/env python3
"""Replay isolated sep27 scoring and random state against independent M0 expectations."""

import json
import subprocess
import sys
import tempfile
from pathlib import Path

from comparison_cases import matchmaking, simulation

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, sep27_section as section
from runner_space import runner_case
from compare import run


def source():
    leaderboard = "networking/logic/network_leaderboard.cpp"
    random = "math/random_math.h"
    return "\n".join([
        """
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define match_assert(file, line, condition) assert(condition)
#define NUMBEROF(a) (sizeof(a) / sizeof(*(a)))
#define NONE (-1)
#define csmemset memset
typedef unsigned char byte;
static_assert(sizeof(long) == 4 && sizeof(void *) == 4);
""",
        section("game/game.h", "enum\n{\n\tk_maximum_player_skill_level", "\n};"),
        section("networking/network_configuration.h", "struct s_logic_leaderboard_configuration\n", "\n};"),
        "struct s_logic_configuration { s_logic_leaderboard_configuration leaderboard; };",
        "static struct { s_logic_configuration logic; } g_network_configuration;",
        section(leaderboard, "static long network_leaderboard_calculate_experience_delta(\n", "\n}"),
        section(leaderboard, "long network_leaderboard_calculate_skill_level(\n", "\n}"),
        section(random, "#define RANDOM_A", "\n"),
        section(random, "#define RANDOM_C", "\n"),
        section(random, "#define advance_random_seed", "\n"),
        """
int main()
{
	s_logic_configuration *logic_configuration = &g_network_configuration.logic;
""",
        section("networking/network_configuration.cpp", "long experience_position;",
                "leaderboard_configuration->minimum_experience_delta = -200;"),
        r"""
	unsigned long seed = 42;
	for (long tick = 0; tick < 3; tick++)
		printf("%lu\n", advance_random_seed(&seed));
	for (long experience = 7749; experience <= 7751; experience++)
		printf("%ld\n", network_leaderboard_calculate_skill_level(20, experience));

	for (long skill = 0; skill < 50; skill++)
	{
		long threshold = leaderboard_configuration->experience_threshold[skill];
		printf("%ld %ld\n", threshold, network_leaderboard_calculate_skill_level(0, threshold));
		if (skill > 0)
		{
			long midpoint = (threshold + leaderboard_configuration->experience_threshold[skill - 1]) / 2;
			for (long experience = midpoint - 1; experience <= midpoint + 1; experience++)
				printf("%ld\n", network_leaderboard_calculate_skill_level(skill, experience));
		}
		for (long opponent = 0; opponent < 50; opponent++)
		{
			for (long standing = 0; standing < 3; standing++)
				printf("%ld\n", network_leaderboard_calculate_experience_delta(standing, skill, 1, opponent));
		}
	}
	return 0;
}
"""])


def check_scoring(values):
    # Independent sep27 expectations. Truncate the magnitude before applying the loss sign.
    loss = [0, 5, 10, 20, 35, 45, 55, 60, 65, 70, 75, 80, 85, 90, 95] + [100] * 35
    win = [100] * 41 + [95, 90, 85, 80, 70, 65, 60, 55, 50]
    thresholds = [0, 100, 200, 400, 600, 900, 1200, 1600] + list(range(2000, 18000, 500))
    thresholds += [18100, 18900, 20000, 21500, 23500, 26100, 29400, 33500, 38500, 44500]

    def expect(wanted, case):
        actual = next(values, None)
        if actual != wanted:
            raise ValueError(f"{case} expected {wanted}, observed {actual}")

    for skill, threshold in enumerate(thresholds):
        expect(threshold, f"threshold {skill}")
        expect(skill, f"entry at {threshold}")
        if skill:
            for offset in (-1, 0, 1):
                expect(skill if offset > 0 else skill - 1, f"skill {skill} midpoint offset {offset}")
        for opponent in range(50):
            gap = max(-8, min(8, skill - opponent))
            case = f"skill {skill} versus {opponent}"
            expect((100 - gap * 10) * win[skill] // 100, case + " win")
            expect(0, case + " tie")
            expect(-((100 + gap * 10) * loss[skill] // 100), case + " loss")
    if next(values, None) is not None:
        raise ValueError("unexpected scoring output")
    print("Verified 7,500 pairwise XP deltas, 50 skill entries and 49 demotion midpoints")


def main():
    with runner_case(128):
        values = iter(map(int, run_probe(source()).split()))
    revision = subprocess.check_output(["git", "rev-parse", "HEAD"], text=True,
                                       cwd=Path(__file__).resolve().parent).strip()
    for build, field in ((simulation, "random_seed"), (matchmaking, "skill_level")):
        reference, candidate = build(False), build(False)
        candidate["source_revision"] = revision
        candidate["configuration"] = "isolated sep27 Profile"
        for record in candidate["records"]:
            record[field] = next(values)
        with runner_case(8), tempfile.TemporaryDirectory() as directory:
            root = Path(directory)
            a, b = root / "reference.json", root / "candidate.json"
            a.write_text(json.dumps(reference), encoding="utf-8")
            b.write_text(json.dumps(candidate), encoding="utf-8")
            result = run(a, b, root / "result")
            if result["status"] != "pass":
                raise ValueError(result)
            print(f"Verified {field} against the {reference['tool']} fixture")
    check_scoring(values)


if __name__ == "__main__":
    main()
