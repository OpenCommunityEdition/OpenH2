"""Exercise TU bitstream position and description lifetimes on x86."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUBitstream(unittest.TestCase):
    def test_nesting(self):
        header = "memory/bitstream.h"
        stream = "memory/bitstream.cpp"
        run_probe("\n".join((
            r"""
#include <cassert>
#include <cstring>
#include <stdexcept>
#define OPENH2_NATIVE
#define NONE (-1)
#define match_assert(...) ((void)0)
#define error(...) assert(false)
#define csnzprintf(...) assert(false)
#define csmemset memset
#define MAX(a,b) ((a) > (b) ? (a) : (b))
#define CHAR_BITS 8
#define LONG_BITS 32
typedef unsigned char byte;
typedef unsigned short word;
""",
            section(header, "enum\n{\n\t_bitstream_state_none", "\n};"),
            section(stream, "enum\n{\n\tk_bitstream_debug_sentinel", "\n};"),
            "struct c_bitstream {",
            section(header, "static long const k_bitstream_maximum_structure_count",
                    "void reset(long state);"),
            r"""
	bool reading() const;
	bool writing() const;
	bool overflowed() const;
	bool error_occurred() const;
	void push_position();
	void pop_position(bool);
	void push_structure_internal(char const *, long, unsigned long, e_bitstream_value_type);
	void pop_structure_internal(char const *, long, e_bitstream_value_type);
	void generate_read_error(char const *, ...) { assert(false); }
	unsigned long read_value_internal(long) { return 0; }
""",
            section(header, "byte *m_data;\n", "\n};"),
            section(header, "inline bool c_bitstream::reading()"),
            section(header, "inline bool c_bitstream::writing()"),
            section(stream, "bool c_bitstream::overflowed()"),
            section(stream, "bool c_bitstream::error_occurred()"),
            section(stream, "void c_bitstream::reset("),
            section(stream, "static void bitstream_check_stack("),
            section(stream, "void c_bitstream::push_position("),
            section(stream, "void c_bitstream::pop_position("),
            section(stream, "void c_bitstream::push_structure_internal("),
            section(stream, "void c_bitstream::pop_structure_internal("),
            r"""
int main()
{
	byte data[16] = {};
	c_bitstream stream = {};
	stream.m_data = data;
	stream.m_data_size_bytes = sizeof(data);
	stream.m_structure_descriptions_enabled = true;
	auto reject = [&](auto operation) {
		try { operation(); assert(false); } catch (std::runtime_error const &) {}
		assert(stream.error_occurred());
	};
	auto push = [&] { stream.push_structure_internal("item", NONE, 0, c_bitstream::_bitstream_value_none); };
	auto pop = [&] { stream.pop_structure_internal("item", NONE, c_bitstream::_bitstream_value_none); };
	auto positions = stream.k_bitstream_maximum_position_stack_size;
	auto structures = stream.k_bitstream_maximum_structure_stack_size;
	for (int pass = 0; pass < 2; pass++)
	{
		long state = pass ? _bitstream_state_read : _bitstream_state_write;
		stream.reset(state);
		reject([&] { stream.pop_position(false); });
		stream.reset(state);
		for (long i = 0; i < positions; i++)
			stream.push_position();
		reject([&] { stream.push_position(); });
		assert(stream.m_position_stack_depth == positions);
		stream.reset(state);
		assert(!stream.error_occurred());
		stream.push_position();
		stream.m_current_bit_position = 4;
		stream.pop_position(true);
		assert(!stream.m_position_stack_depth && !stream.m_current_bit_position);

		if (pass)
		{
			push();
			pop();
			assert(!stream.m_structure_stack_depth);
			stream.m_structure_descriptions_available = true;
		}
		reject(pop);
		stream.reset(state);
		for (long i = 0; i < structures; i++)
			push();
		reject(push);
		assert(stream.m_structure_stack_depth == structures);
		stream.reset(state);
		assert(!stream.m_structure_stack_depth && !stream.error_occurred());
		for (long i = 0; i < structures; i++)
			push();
		for (long i = 0; i < structures; i++)
			pop();
		assert(!stream.m_structure_stack_depth && !stream.error_occurred());
	}
}
""",
        )))
