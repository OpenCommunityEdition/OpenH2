"""Exercise local TU script output with an isolated terminal."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUScriptOutput(unittest.TestCase):
    def test_print(self):
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stdio.h>
#include <string.h>
#define OPENH2_NATIVE
static int const global_real_argb_green = 1;
static char line[64];
static int calls;

static void terminal_printf(int color, char const *format, char const *text)
{
	assert(color == global_real_argb_green);
	assert(!strcmp(format, "%s"));
	assert(snprintf(line, sizeof(line), format, text) == (int)strlen(text));
	calls++;
}
""",
            section("hs/hs_library_external.cpp", "void hs_print("),
            r"""
int main()
{
	hs_print("Test");
	assert(!strcmp(line, "Test"));
	hs_print(nullptr);
	assert(calls == 1);
	hs_print("100% complete");
	assert(calls == 2 && !strcmp(line, "100% complete"));
}
""",
        )))
