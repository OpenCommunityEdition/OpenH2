#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "game/game.h"
#include "memory/static_arrays.h"
#include "main/main_game.h"
#include "memory/bitstream.h"
#include "memory/data.h"
#include "networking/network_event.h"
#include "objects/objects.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\simulation\\simulation_gamestate_entities.cpp"

enum
{
	k_maximum_simulation_gamestate_entities = 2048,
	k_simulation_gamestate_index_bits = 11
};

/* ---------- types */

struct s_simulation_gamestate_entity
{
	short identifier;
	long simulation_entity_index;
	long object_index;
	bool marked_for_deletion;
};

static_assert(sizeof(s_simulation_gamestate_entity) == 0x10, "s_simulation_gamestate_entity");

/* ---------- globals */

s_data_array *simulation_gamestate_entity_data;

/* ---------- public code */

void simulation_gamestate_entities_initialize()
{
	simulation_gamestate_entity_data = data_new("sim. gamestate entities", k_maximum_simulation_gamestate_entities, sizeof(s_simulation_gamestate_entity), 0, THIS_FILE, 43, g_normal_allocation);
	match_assert(THIS_FILE, 45, simulation_gamestate_entity_data != NULL);
}

void simulation_gamestate_entities_dispose()
{
	if (simulation_gamestate_entity_data != NULL)
	{
		data_dispose(simulation_gamestate_entity_data, THIS_FILE, 55);
		simulation_gamestate_entity_data = NULL;
	}
}

void simulation_gamestate_entities_initialize_for_new_map()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:gamestate: initialize for new map, wiping everything"));
	data_make_valid(simulation_gamestate_entity_data);
	data_delete_all(simulation_gamestate_entity_data);
}

void simulation_gamestate_entities_dispose_from_old_map()
{
	if (!main_game_reset_in_progress())
	{
		data_make_invalid(simulation_gamestate_entity_data);
	}
}

void simulation_gamestate_entities_reset()
{
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:gamestate: simulation world has been reset, clearing all entity index referenced"));
	c_data_iterator<s_simulation_gamestate_entity> iterator;
	iterator.begin(simulation_gamestate_entity_data);
	while (iterator.next())
	{
		iterator.get_datum()->simulation_entity_index = NONE;
	}
}

long simulation_gamestate_entity_create()
{
	long gamestate_index = datum_new(simulation_gamestate_entity_data);
	if (gamestate_index == NONE)
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:gamestate: failed to allocate simulation gamestate entity"));
	}
	else
	{
		s_simulation_gamestate_entity *gamestate_entity = DATUM_GET(simulation_gamestate_entity_data, gamestate_index, s_simulation_gamestate_entity);
		gamestate_entity->simulation_entity_index = NONE;
		gamestate_entity->object_index = NONE;
		gamestate_entity->marked_for_deletion = false;
	}

	return gamestate_index;
}

long simulation_gamestate_entity_create_at_index(long gamestate_index)
{
	match_assert(THIS_FILE, 203, gamestate_index != NONE);

	long new_index = datum_new_at_index(simulation_gamestate_entity_data, gamestate_index);
	if (new_index == NONE)
	{
		datum_delete(simulation_gamestate_entity_data, gamestate_index);
		new_index = datum_new_at_index(simulation_gamestate_entity_data, gamestate_index);
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:gamestate: had to delete an entity to create at index 0x%8X", gamestate_index));
	}

	if (new_index != NONE)
	{
		s_simulation_gamestate_entity *gamestate_entity = DATUM_GET(simulation_gamestate_entity_data, new_index, s_simulation_gamestate_entity);
		gamestate_entity->simulation_entity_index = NONE;
		gamestate_entity->object_index = NONE;
		gamestate_entity->marked_for_deletion = false;
	}

	return gamestate_index;
}

void simulation_gamestate_entity_delete(long gamestate_index)
{
	match_assert(THIS_FILE, 229, gamestate_index != NONE);
	datum_delete(simulation_gamestate_entity_data, gamestate_index);
}

long simulation_gamestate_entity_get_object_index(long gamestate_index)
{
	match_assert(THIS_FILE, 242, gamestate_index != NONE);
	s_simulation_gamestate_entity *gamestate_entity = (s_simulation_gamestate_entity *)datum_try_and_get(simulation_gamestate_entity_data, gamestate_index);
	return gamestate_entity ? gamestate_entity->object_index : NONE;
}

long simulation_gamestate_entity_get_object_index_checked(long gamestate_index, unsigned long type_mask)
{
	if (gamestate_index != NONE)
	{
		s_simulation_gamestate_entity *gamestate_entity = (s_simulation_gamestate_entity *)datum_try_and_get(simulation_gamestate_entity_data, gamestate_index);
		if (gamestate_entity && gamestate_entity->object_index != NONE)
		{
			long object_index = gamestate_entity->object_index;
			long type = DATUM_GET(object_header_data, object_index, object_header_datum)->type;
			if (TEST_BIT(type_mask, type))
			{
				return object_index;
			}

			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:objects: gamestate_index 0x%08X is object 0x%08X type %d but expected type mask 0x%04X, returning NONE", gamestate_index, object_index, type, type_mask));
		}
		else
		{
			NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:objects: tried to get object from gamestate_index 0x%08X with no object", gamestate_index));
		}
	}
	else
	{
		NETWORK_EVENT(_network_event_level_warning, ("networking:simulation:objects: tried to get object from gamestate_index NONE"));
	}

	return NONE;
}

void simulation_gamestate_entity_set_object_index(long gamestate_index, long object_index)
{
	match_assert(THIS_FILE, 298, gamestate_index != NONE);
	s_simulation_gamestate_entity *gamestate_entity = DATUM_GET(simulation_gamestate_entity_data, gamestate_index, s_simulation_gamestate_entity);
	gamestate_entity->object_index = object_index;
}

long simulation_gamestate_entity_get_simulation_entity_index(long gamestate_index)
{
	match_assert(THIS_FILE, 312, gamestate_index != NONE);
	s_simulation_gamestate_entity *gamestate_entity = DATUM_GET(simulation_gamestate_entity_data, gamestate_index, s_simulation_gamestate_entity);
	return gamestate_entity->simulation_entity_index;
}

void simulation_gamestate_entity_set_simulation_entity_index(long gamestate_index, long entity_index)
{
	match_assert(THIS_FILE, 326, gamestate_index != NONE);
	s_simulation_gamestate_entity *gamestate_entity = DATUM_GET(simulation_gamestate_entity_data, gamestate_index, s_simulation_gamestate_entity);
	gamestate_entity->simulation_entity_index = entity_index;
}

void simulation_gamestate_index_encode(c_bitstream *bitstream, long gamestate_index)
{
	match_assert(THIS_FILE, 360, bitstream);
	match_assert(THIS_FILE, 361, gamestate_index != NONE);

	bitstream->write_integer("gamestgate-index-id", (word)DATUM_INDEX_TO_IDENTIFIER(gamestate_index), 16);
	bitstream->write_integer("gamestate-index-absolute", DATUM_INDEX_TO_ABSOLUTE_INDEX(gamestate_index), k_simulation_gamestate_index_bits);
}

void simulation_gamestate_index_decode(c_bitstream *bitstream, long *gamestate_index_out)
{
	match_assert(THIS_FILE, 376, bitstream);
	match_assert(THIS_FILE, 377, gamestate_index_out);

	long identifier = bitstream->read_integer("gamestgate-index-id", 16);
	long absolute_index = bitstream->read_integer("gamestate-index-absolute", k_simulation_gamestate_index_bits);
	*gamestate_index_out = BUILD_DATUM_INDEX(identifier, absolute_index);
}

void simulation_gamestate_entities_delete_by_flags(c_static_flags<k_maximum_simulation_gamestate_entities> const *flags)
{
	long count = 0;
	for (long index = 0; index < k_maximum_simulation_gamestate_entities; index++)
	{
		if (flags->test(index))
		{
			s_simulation_gamestate_entity *gamestate_entity = DATUM_GET_ABSOLUTE(simulation_gamestate_entity_data, index, s_simulation_gamestate_entity);
			long gamestate_index = BUILD_DATUM_INDEX(gamestate_entity->identifier, index);

			if (!game_is_playback())
			{
				match_assert(THIS_FILE, 126, gamestate_entity->simulation_entity_index == NONE);
				match_assert(THIS_FILE, 127, gamestate_entity->marked_for_deletion);
			}

			datum_delete(simulation_gamestate_entity_data, gamestate_index);
			count++;
		}
	}

	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:gamestate: deleted %d gamestate entities by flags", count));
}

#undef memset

void simulation_gamestate_entities_build_delete_flags(c_static_flags<k_maximum_simulation_gamestate_entities> *flags)
{
	long count = 0;
	long already_marked_count = 0;
	memset(flags, 0, sizeof(*flags));

	c_data_iterator<s_simulation_gamestate_entity> iterator;
	iterator.begin(simulation_gamestate_entity_data);
	while (iterator.next())
	{
		s_simulation_gamestate_entity *gamestate_entity = iterator.get_datum();
		if (!gamestate_entity->marked_for_deletion)
		{
			flags->set(iterator.get_absolute_index(), true);
			gamestate_entity->marked_for_deletion = true;
			count++;
		}
		else
		{
			already_marked_count++;
		}
	}
	NETWORK_EVENT(_network_event_level_message, ("networking:simulation:gamestate: build clear flags found %d gamestate entities to clear [%d already marked]", count, already_marked_count));
	if (already_marked_count > 0)
	{
		NETWORK_EVENT(_network_event_level_error, ("networking:simulation:gamestate: foung %d entities already marked for deletion, which I don't think should happen", already_marked_count));
	}
}
