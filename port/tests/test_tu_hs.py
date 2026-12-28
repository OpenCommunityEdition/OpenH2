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

    def test_inspect(self):
        runtime = "hs/hs_runtime.cpp"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define match_assert(file, line, condition) assert(condition)
#define TEST_BIT(value, bit) ((value) & (1 << (bit)))
static char *strncpy_debug(char *destination, char const *source, unsigned int size)
{
	assert(strlen(source) < size);
	return (char *)memcpy(destination, source, strlen(source) + 1);
}
enum { _hs_function_inspect = 1, _hs_type_string = 0, _hs_thread_display_expression_bit = 0, MAXIMUM_STRING_SIZE = 4096 };

struct hs_syntax_node { long data, next_node_index; short type; };
struct frame { long expression_index; };
struct hs_thread { frame *stack; long flags; };
static hs_syntax_node nodes[] = {{1}, {0, 2}, {}};
static frame stack;
static hs_thread thread = {&stack, 1};
static long result, lines, returns;
static char const text[] = "Progress 100% complete";

static hs_thread *hs_thread_get(long) { return &thread; }
static hs_syntax_node *hs_syntax_get(long index) { return &nodes[index]; }
static void *hs_stack_allocate(long, long size) { assert(size == sizeof(result)); return &result; }
static void hs_evaluate(long, long index, long *destination)
{
	assert(index == 2);
	*destination = (long)text;
}
static void hs_return(long, long value) { assert(!value); returns++; }
static void console_printf(char const *format, char const *line)
{
	assert(!strcmp(format, "%s") && !strcmp(line, text));
	lines++;
}
""",
            section("cseries/cseries.cpp", "char *csstrnzcpy(char *s1, char const *s2, unsigned int size)\n{"),
            section(runtime, "static void hs_inspect_string(short type, long value, char *buffer, long buffer_size)\n{"),
            "static void (*hs_type_inspectors[])(short, long, char *, long) = {hs_inspect_string};",
            section(runtime, "void hs_evaluate_inspect("),
            r"""
int main()
{
	hs_evaluate_inspect(_hs_function_inspect, 0, true);
	assert(!lines && !returns && result == (long)text);
	hs_evaluate_inspect(_hs_function_inspect, 0, false);
	assert(lines == 1 && returns == 1 && result == (long)text);
	thread.flags = 0;
	hs_evaluate_inspect(_hs_function_inspect, 0, true);
	hs_evaluate_inspect(_hs_function_inspect, 0, false);
	assert(lines == 1 && returns == 2 && result == (long)text);
}
""",
        )))

    def test_standard_error(self):
        output = run_probe("\n".join((
            r"""
#include <stdio.h>
#define OPENH2_NATIVE
#undef stderr
#define stderr stdout
int main()
{
	struct { bool display_to_standard_error; } error_globals = {true};
	char buffer[] = "Progress 100% complete";
""",
            section("cseries/cseries_errors.cpp", "if (error_globals.display_to_standard_error)", "\n\t\t\t\t\t}"),
            "}",
        )))
        self.assertEqual(output, "Progress 100% complete")
