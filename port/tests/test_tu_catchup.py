"""Check the TU synchronous catch-up queue without a network transport."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUCatchup(unittest.TestCase):
    def test_update_queue(self):
        view = "simulation/simulation_view.cpp"
        messages = "networking/messages/network_messages_simulation_synchronous.h"
        source = "\n".join((
            r"""
#include <assert.h>
#include <string.h>
#define OPENH2_NATIVE
#define match_assert(file, line, expression) assert(expression)
#define match_unreachable(file, line) assert(false)
#define NETWORK_EVENT(level, message) ((void)0)
#define NONE (-1)
#define MIN(a, b) ((a) < (b) ? (a) : (b))
#define csmemcpy memcpy
#define csmemset memset
typedef unsigned char byte;
struct simulation_update { long update_number; };
enum { _network_message_synchronous_join, _network_message_synchronous_gamestate,
	_network_message_synchronous_update, _simulation_view_reason_synchronous_catchup_fail };
""",
            section("cseries/cseries.h", "#define SHORT_MAX ", "\n"),
            section("networking/messages/network_message_type_collection.h", "enum\n{\n\tk_network_message_maximum_size", "\n};"),
            section(messages, "struct s_network_message_synchronous_update\n", "\n};"),
            section(messages, "struct s_network_message_synchronous_join\n", "\n};"),
            section("networking/messages/network_messages.h", "struct s_network_message_synchronous_gamestate\n", "\n};"),
            section("memory/ring_buffer.cpp", "enum\n{\n\tk_ring_stream_block_signature", "long block_size;\n};"),
            section("memory/ring_buffer.h", "class c_ring_stream\n", "\n};"),
            section("memory/ring_buffer.cpp", "void c_ring_stream::attach(", "csmemcpy(read_data + first_read_length, storage, second_read_length);\n\t}\n}"),
            "#ifdef DEBUG",
            section("memory/ring_buffer.cpp", "void c_ring_stream::write_garbage_internal("),
            "#endif",
            section(view, "enum\n{\n\tk_synchronous_client_maximum_block_milliseconds", "long item_value;\n};"),
            r"""
struct c_network_channel { long get_message_space_available() { return 1536; } };
static c_network_channel channel;
static auto *network_channel_get(long) { return &channel; }
static long length;
static bool simulation_update_write_to_buffer(const simulation_update *, long size, byte *bytes, long *out)
{
	assert(size >= length);
	memset(bytes, 1, length);
	*out = length;
	return true;
}
static bool simulation_update_read_from_buffer(simulation_update *, long size, byte *bytes)
{
	assert(size == length && bytes[0] == 1 && bytes[size - 1] == 1);
	return true;
}
struct c_simulation_view
{
	long m_channel_index, m_synchronous_catchup_stream_items;
	c_ring_stream m_synchronous_catchup_stream;
	bool killed;
	long sent;
	bool synchronous_catchup_in_progress() { return true; }
	bool established() { return true; }
	void kill_view(long) { killed = true; }
	void send_message(long, long, void *) { sent++; }
	bool synchronous_catchup_submit_simulation_update(const simulation_update *);
	void synchronous_catchup_send_data();
};
""",
            section(view, "bool c_simulation_view::synchronous_catchup_submit_simulation_update("),
            section(view, "void c_simulation_view::synchronous_catchup_send_data("),
            r"""
int main()
{
	static byte data[SHORT_MAX + sizeof(s_synchronous_catchup_item_header) + 2 * sizeof(s_ring_stream_block_signature)];
	c_simulation_view view = {};
	auto &stream = view.m_synchronous_catchup_stream;
	stream.attach(sizeof(data), data);
	simulation_update update = {};
	length = SHORT_MAX + 1;
	assert(!view.synchronous_catchup_submit_simulation_update(&update));
	assert(stream.empty() && !view.m_synchronous_catchup_stream_items);
	for (long i = 0; i < 2; i++)
	{
		length = i ? SHORT_MAX : k_synchronous_catchup_maximum_gamestate_block_size;
		assert(view.synchronous_catchup_submit_simulation_update(&update));
		view.synchronous_catchup_send_data();
		assert(view.sent == i + 1 && !view.killed && stream.empty() && !view.m_synchronous_catchup_stream_items);
	}
	s_synchronous_catchup_item_header finish = {_synchronous_catchup_item_gamestate, 0};
	assert(stream.add_block(sizeof(finish), &finish) != NONE);
	view.m_synchronous_catchup_stream_items++;
	view.synchronous_catchup_send_data();
	assert(view.sent == 3 && !view.killed);
	finish.item_size = 1;
	assert(stream.add_block(sizeof(finish), &finish) != NONE);
	view.m_synchronous_catchup_stream_items++;
	view.synchronous_catchup_send_data();
	assert(view.killed && view.sent == 3);
	assert(stream.empty());
	view.killed = false;
	view.m_synchronous_catchup_stream_items = 1;
	finish.item_size = 2;
	assert(stream.add_block(sizeof(finish), &finish) != NONE);
	assert(stream.add_block(1, &finish) != NONE);
#ifdef DEBUG
	// A second queued block must not count towards the first.
	assert(stream.add_block(1, &finish) != NONE);
#endif
	view.synchronous_catchup_send_data();
	assert(view.killed && view.sent == 3 && !stream.empty());
}
""",
        ))
        run_probe(source)
        run_probe("#define DEBUG\n" + source)
