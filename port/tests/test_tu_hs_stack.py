"""Check TU script frames and resumed evaluation with assertions disabled."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUScriptStack(unittest.TestCase):
    def test_stack(self):
        runtime = "hs/hs_runtime.cpp"
        header = "hs/hs.h"
        series = "cseries/cseries.h"
        run_probe("\n".join((
            r"""
#include <assert.h>
#include <stddef.h>
#include <stdexcept>
#include <string.h>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_script_assert(...) ((void)0)
#define match_assert(...) ((void)0)
#define csmemset memset
typedef unsigned char byte;
typedef unsigned short word;
""",
            section(series, "#define LONG_BITS ", "\n"),
            section(series, "#define LONG_BITS_BITS ", "\n"),
            section(series, "#define FLAG(", "\n"),
            section(series, "#define BIT_VECTOR_SIZE_IN_LONGS(", "\n\n"),
            section(header, "enum\n{\n\tHS_MAXIMUM_DYNAMIC_SOURCE_DATA_BYTES", "\n};"),
            section(header, "struct hs_stack_frame\n", "\n};"),
            section(header, "struct hs_thread\n", "\n};"),
            section(header, "struct hs_syntax_node\n", "\n};"),
            r"""
static hs_thread thread;
static hs_thread *hs_thread_get(long) { return &thread; }
static hs_syntax_node nodes[LONG_BITS + 3];
static hs_syntax_node *hs_syntax_get(long i)
{
	assert(i >= 0 && i < (long)(sizeof(nodes) / sizeof(nodes[0])));
	return nodes + i;
}
static long hs_syntax_nth(long start, long index) { return start + index; }
static short choices, returned;
#define _random_range(seed, name, file, line, first, count) ((count) - 1)
static void hs_evaluate(long, long index, long *value)
{
	assert(index == (choices ? choices + 1 : LONG_BITS + 1));
	*value = index;
	choices++;
}
static void hs_return(long, long value) { assert(value == LONG_BITS); returned++; }
""",
            section(runtime, "static long hs_stack_bytes_remaining("),
            section(runtime, "static void hs_stack_push(long thread_index)\n{"),
            section(runtime, "static void hs_stack_pop(long thread_index)\n{"),
            section(runtime, "static void *hs_stack_allocate(long thread_index, long size)\n{"),
            section(runtime, "void hs_evaluate_begin_random("),
            r"""
template<typename F> void rejected(F call)
{
	try { call(); assert(false); } catch (std::runtime_error const &) {}
}

int main()
{
	hs_stack_frame *root = (hs_stack_frame *)thread.stack_data;
	thread.stack = root;
	long capacity = HS_THREAD_STACK_SIZE - offsetof(hs_stack_frame, data);
	assert(hs_stack_allocate(0, capacity) == root->data);
	rejected([] { hs_stack_allocate(0, 1); });
	rejected([] { hs_stack_push(0); });
	assert(thread.stack == root && root->size == capacity);
	root->size = -1;
	rejected([] { hs_stack_allocate(0, 1); });
	root->size = 0;
	rejected([] { hs_stack_allocate(0, 0); });
	rejected([] { hs_stack_allocate(0, -1); });
	hs_stack_allocate(0, sizeof(long));
	hs_stack_push(0);
	assert(thread.stack->parent == root && !thread.stack->size);
	assert((byte *)thread.stack == thread.stack_data + sizeof(*root) + sizeof(long));
	hs_stack_pop(0);
	assert(thread.stack == root && root->size == sizeof(long));

	root->expression_index = 0;
	nodes[0].data = 1;
	auto run = [&](bool initialize)
	{
		root->size = 0;
		hs_evaluate_begin_random(0, 0, initialize);
	};
	nodes[1].next_node_index = NONE;
	rejected([&] { run(true); });
	for (long i = 1; i <= LONG_BITS + 1; i++)
		nodes[i].next_node_index = i + 1;
	rejected([&] { run(true); });
	*(short *)root->data = LONG_BITS + 1;
	rejected([&] { run(false); });
	assert(!choices && !returned);
	nodes[LONG_BITS + 1].next_node_index = NONE;
	run(true);
	for (long i = 0; i < LONG_BITS; i++)
		run(false);
	assert(choices == LONG_BITS && returned == 1);
}
""",
        )))
