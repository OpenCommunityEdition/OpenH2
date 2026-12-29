"""Check TU composition field order and publication using an in-memory field list."""

import sys
import unittest
from pathlib import Path

sys.path.insert(0, str(Path(__file__).resolve().parents[1] / "tools"))
from check_x86 import run_probe, tu_section as section


class TUComposition(unittest.TestCase):
    def test_composition(self):
        session = "networking/session/network_session.cpp"
        group = "networking/network_game_definitions.cpp"
        header = "networking/logic/logic_matchmaking_composition.h"
        def reader(kind, tail):
            code = section("networking/messages/network_messages_session_parameters.cpp",
                           f"bool c_network_message_parameters_{kind}::decode(")
            first = code.index("message->matchmaking_composition_valid =")
            last = code.index(";", code.index(f"message->{tail}_valid =", first))
            return f"""
static bool {kind}(c_bitstream *packet, parameters *message)
{{
    {code[first:last+1]}
    return true;
}}
"""

        run_probe("\n".join((
            r"""
#include <cassert>
#include <cstring>
#include <vector>
#define OPENH2_NATIVE
#define match_assert(...) ((void)0)
#define NONE (-1)
#define SIZEOF_BITS(value) (8 * sizeof(value))
#define csmemset memset
typedef unsigned long dword;
typedef long e_network_game_hopper;
typedef long s_transport_secure_nonce;
typedef long s_clan_identifier;
typedef long s_player_identifier;
static bool clan_identifier_is_valid(long const *id) { return *id != NONE; }
static void clan_identifier_invalidate(long *id) { *id = NONE; }

class c_bitstream
{
	struct field { char const *name; long bits; unsigned long value; };
public:
	std::vector<field> fields;
	size_t cursor = 0;
	bool error = false;
	char const *closed = nullptr;
	void pop_structure(char const *name, long instance) { assert(!closed && instance == NONE); closed = name; }
	bool error_occurred() const { return error; }
	void write_integer(char const *name, unsigned long value, long bits)
	{
		fields.push_back({name, bits, value});
	}
	void write_bool(char const *name, bool value) { write_integer(name, value, 1); }
	void write_raw_data(char const *name, void const *data, long bits)
	{
		unsigned long value;
		assert(bits == SIZEOF_BITS(value));
		memcpy(&value, data, sizeof(value));
		write_integer(name, value, bits);
	}
	unsigned long read_integer(char const *name, long bits)
	{
		if (cursor == fields.size())
		{
			error = true;
			return 0;
		}
		auto const &f = fields[cursor++];
		assert(f.bits == bits && !strcmp(name, f.name));
		return f.value;
	}
	bool read_bool(char const *name) { return read_integer(name, 1) != 0; }
	void read_raw_data(char const *name, void *data, long bits)
	{
		auto value = read_integer(name, bits);
		assert(bits == SIZEOF_BITS(value));
		memcpy(data, &value, sizeof(value));
	}
};
""",
            section("game/game.h", "enum\n{\n\tk_maximum_player_skill_level", "\n};"),
            section(header, "enum\n{\n\tk_maximum_network_matchmaking_composition_squads", "\n};"),
            section(header, "class c_network_matchmaking_composition\n", "\n};"),
            section(session, "enum\n{\n\tk_network_matchmaking_composition_squad_count_bits", "\n};"),
            section(session, "bool c_network_matchmaking_composition::valid()"),
            section(session, "void c_network_matchmaking_composition::encode("),
            section(session, "bool c_network_matchmaking_composition::decode("),
            section(session, "bool c_network_matchmaking_composition::decode_fields("),
            section("networking/network_constants.h", "enum\n{\n\tk_network_maximum_machines_per_session", "\n};"),
            "enum { " + section("networking/network_game_definitions.h", "k_network_maximum_squads_per_group_session =", ",") + " };",
            r"""
static bool accepts(c_network_matchmaking_composition const *matchmaking_composition)
{
""",
            section(group, "/* port: check the session composition", "\n#endif").split("#endif")[0],
            r"""
	return true;
}
struct parameters
{
	bool matchmaking_composition_valid, matchmaking_composition_exists, round_id_valid, map_valid;
	c_network_matchmaking_composition matchmaking_composition;
};
""",
            reader("update", "round_id"),
            reader("request", "map"),
            r"""
int main()
{
	c_network_matchmaking_composition source = {}, current = {};
	c_bitstream empty;
	source.encode(&empty);
	assert(current.decode(&empty) && current.valid());
	source.m_player_count = k_maximum_network_matchmaking_composition_players;
	source.m_squad_count = k_maximum_network_matchmaking_composition_squads;
	for (long i = 0; i < source.m_player_count; i++)
	{
		source.m_squad_nonces[i] = 10 + i;
		source.m_squad_clan_identifiers[i] = i ? i : NONE;
		source.m_player_identifiers[i] = 20 + i;
		source.m_player_squad_indices[i] = i;
		source.m_player_skill_levels[i] = i ? k_maximum_player_skill_level : NONE;
		source.m_player_experiences[i] = i ? NONE : k_maximum_player_experience;
	}
	assert(source.valid() && accepts(&source));
	c_bitstream fields;
	source.encode(&fields);
	for (auto decode : {update, request})
	{
		bool updating = decode == update;
		parameters message = {};
		c_bitstream packet;
		packet.write_bool("matchmaking-composition-valid", true);
		packet.write_bool("matchmaking-composition-exists", true);
		source.encode(&packet);
		packet.write_bool(updating ? "round-id-valid" : "map-valid", true);
		auto invalid = packet;
		invalid.fields[2].value++;
		assert(!decode(&invalid, &message));
		assert(invalid.cursor == 3 && invalid.closed);
		assert(!strcmp(invalid.closed, updating ? "parameters-update" : "parameters-request"));
		assert(decode(&packet, &message) && !packet.closed && packet.cursor == packet.fields.size());
		assert(updating ? message.round_id_valid : message.map_valid);
	}
	current.m_squad_count = 1;
	current.m_squad_nonces[0] = 77;
	auto reject = [&](c_bitstream input) {
		assert(!current.decode(&input));
		assert(current.m_squad_count == 1 && current.m_squad_nonces[0] == 77 && !current.m_player_count);
	};
	auto partial = fields;
	partial.fields.pop_back();
	reject(partial);
	for (auto name : {"squad-count", "player-count", "player-squad-index"})
	{
		auto invalid = fields;
		for (auto &f : invalid.fields)
			if (!strcmp(f.name, name))
				f.value++;
		reject(invalid);
	}
	assert(current.decode(&fields) && fields.cursor == fields.fields.size());
	assert(current.valid() && accepts(&current));
	assert(current.m_player_count == source.m_player_count && current.m_squad_count == source.m_squad_count);
	for (long i = 0; i < current.m_player_count; i++)
	{
		assert(current.m_player_squad_indices[i] == i && current.m_player_identifiers[i] == 20 + i);
		assert(current.m_squad_nonces[i] == 10 + i && current.m_squad_clan_identifiers[i] == source.m_squad_clan_identifiers[i]);
		assert(current.m_player_skill_levels[i] == source.m_player_skill_levels[i]);
		assert(current.m_player_experiences[i] == source.m_player_experiences[i]);
	}
	current.m_squad_count++;
	assert(!accepts(&current));
}
""",
        )))
