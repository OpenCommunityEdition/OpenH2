"""Check TU team selection without a live session."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUTeamPicker(unittest.TestCase):
    def test_selection(self):
        picker = "networking/network_team_picker"
        source = "\n".join((
            r"""
#include <cassert>
#include <cstdio>
#include <cstring>
#define OPENH2_NATIVE
#define printf(...) ((void)0)
#define NONE (-1)
#define MIN(a,b) ((a)<(b)?(a):(b))
#define MAX(a,b) ((a)>(b)?(a):(b))
#define ABS(a) ((a)<0?-(a):(a))
#define csmemset std::memset
""",
            section(picker + ".h", "namespace network_team_picker"),
            section(picker + ".cpp", "namespace network_team_picker"),
            r"""
using namespace network_team_picker;
int main()
{
	long squads[16], skills[16], teams[16], imbalance = NONE;
	for (long i = 0; i < 16; i++)
	{
		squads[i] = i / 2;
		skills[i] = i;
		teams[i] = NONE;
	}

	assert(can_pick_teams(4, 4, false, 0, 0, true, 16, squads, &imbalance));
	assert(imbalance == 0);
	assert(can_add_squad(2, 4, 4, false, 0, 0, true, 0, 14, squads));
	assert(pick_teams(4, 4, false, 0, 0, true, 16, squads, skills, true, teams));
	long const expected[] = {0, 0, 1, 1, 2, 2, 3, 3, 3, 3, 2, 2, 1, 1, 0, 0};
	assert(!memcmp(teams, expected, sizeof(teams)));

	teams[0] = NONE;
	imbalance = NONE;
	assert(!can_pick_teams(0, 4, false, 0, 0, true, 4, squads, &imbalance));
	assert(!can_pick_teams(5, 2, false, 0, 0, true, 4, squads, &imbalance));
	assert(!can_pick_teams(4, 4, false, 0, 0, true, 17, squads, &imbalance));
	assert(!can_add_squad(3, 4, 4, false, 0, 0, true, 0, 14, squads));
	assert(!can_add_squad(1, 4, 4, false, 0, 0, true, 0, -1, squads));
	assert(!can_add_squad(2, 4, 4, true, 4, 3, true, 0, 14, squads));
	assert(!can_add_squad(2, 4, 4, false, 0, 0, true, -1, 14, squads));
	squads[13] = 15;
	assert(!can_add_squad(2, 4, 4, false, 0, 0, true, 0, 14, squads));
	squads[13] = 16;
	assert(!can_pick_teams(4, 4, false, 0, 0, true, 16, squads, &imbalance));
	squads[13] = NONE;
	assert(!pick_teams(4, 4, false, 0, 0, true, 16, squads, skills, true, teams));
	assert(imbalance == NONE && teams[0] == NONE);

	assert(pick_teams(2, 8, false, 0, 0, false, 16, NULL, skills, false, teams));
	squads[13] = 6;
	assert(pick_teams(4, 4, false, 0, 0, true, 16, squads, skills, true, teams));
	assert(!memcmp(teams, expected, sizeof(teams)));
}
""",
        ))
        for check in ("assert(expression)", "((void)0)"):
            with self.subTest(check=check):
                run_probe(f"#define match_assert(file, line, expression) {check}\n" + source)
