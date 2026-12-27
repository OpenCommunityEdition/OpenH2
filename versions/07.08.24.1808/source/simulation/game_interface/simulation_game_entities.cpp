/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "models/model_definitions.h"
#include "networking/network_event.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/simulation.h"
#include "simulation/simulation_entity_database.h"
#include "simulation/simulation_world.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\simulation\\game_interface\\simulation_game_entities.cpp"

/* ---------- public code */

long simulation_entity_create(long entity_type, long object_index)
{
	c_simulation_world *world = simulation_get_world();
	long entity_index = NONE;

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		entity_index = entity_database->entity_create(entity_type);
		if (entity_index != NONE)
		{
			s_simulation_entity *entity = entity_database->entity_get(entity_index);
			entity->object_index = object_index;
		}
		else
		{
			NETWORK_EVENT(_network_event_level_error, ("simulation:entities: failed to create entity (type %d/%s object [0x%08x])", entity_type, simulation_entity_type_get_name(entity_type), object_index));
		}
	}

	return entity_index;
}

bool simulation_entity_create_collection(long entity_count, long const *entity_types, long const *object_indices, long *out_entity_indices)
{
	c_simulation_world *world = simulation_get_world();
	bool success = false;

	match_assert(THIS_FILE, 63, entity_count>1);
	match_assert(THIS_FILE, 64, entity_types);
	match_assert(THIS_FILE, 65, object_indices);
	match_assert(THIS_FILE, 66, out_entity_indices);

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_create_collection(entity_count, entity_types, out_entity_indices))
		{
			for (long entity_index = 0; entity_index < entity_count; entity_index++)
			{
				s_simulation_entity *entity = entity_database->entity_get(out_entity_indices[entity_index]);
				entity->object_index = object_indices[entity_index];
			}
			success = true;
		}
		else
		{
			char description[256];

			csnzprintf(description, sizeof(description), "%d types/objects", entity_count);
			for (long entity_index = 0; entity_index < entity_count; entity_index++)
			{
				csnzappendf(description, sizeof(description), " %d/%s/0x%08X", entity_types[entity_index], simulation_entity_type_get_name(entity_types[entity_index]), object_indices[entity_index]);
			}

			NETWORK_EVENT(_network_event_level_error, ("simulation:entities: failed to create entity collection (%s)", description));
		}
	}

	return success;
}

void simulation_entity_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, false);
		}
	}
}

/* Sends the update also to views that would skip it. The name is a guess. */
void simulation_entity_force_update(long entity_index, long object_index, unsigned long flags)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed() && world->is_authority())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();

		if (entity_database->entity_is_local(entity_index))
		{
			entity_database->entity_update(entity_index, flags, true);
		}
	}
}

void simulation_entity_delete(long entity_index, long object_index)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();
		s_simulation_entity *entity = entity_database->entity_get(entity_index);

		match_assert(THIS_FILE, 164, entity->object_index==object_index);
		match_assert(THIS_FILE, 165, entity->exists_in_gameworld);

		if (entity_database->entity_is_local(entity_index))
		{
			entity->object_index = NONE;
			entity->exists_in_gameworld = false;
			entity_database->entity_delete(entity_index);
		}
		else
		{
#ifdef DEBUG
			if (simulation_reset_in_progress() || !game_in_progress())
			{
				// a non-local entity is expected to be deleted here during a reset or outside a game
			}
			else if (object_index != NONE)
			{
				object_datum *object = object_get(object_index);
				match_vassert(THIS_FILE, 192, false, csnzprintf(temporary, sizeof(temporary), "simulation:entity: object 0x%08x (%s) deleted with non-local entity 0x%08x type %d", object_index, tag_name_strip_path(tag_get_name(object->definition_index)), entity_index, entity->entity_type));
			}
			else
			{
				match_vassert(THIS_FILE, 197, false, csnzprintf(temporary, sizeof(temporary), "simulation:entity: game engine entity deleted with non-local entity 0x%08x type %d", entity_index, entity->entity_type));
			}
#endif

			entity->object_index = NONE;
			entity->exists_in_gameworld = false;
		}
	}
}

void simulation_entity_object_detatch(long entity_index)
{
	c_simulation_world *world = simulation_get_world();

	if (world->is_distributed())
	{
		c_simulation_entity_database *entity_database = world->get_entity_database();
		s_simulation_entity *entity = entity_database->entity_get(entity_index);

		if (entity->object_index == NONE)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:entities: attempting to detatch an object from an entity that was not attached, 0x%08x type %d", entity_index, entity->entity_type));
		}

		if (!entity->exists_in_gameworld)
		{
			NETWORK_EVENT(_network_event_level_warning, ("simulation:entities: attempting to detatch an object from an entity that did not exist in the gameworld, 0x%08x type %d", entity_index, entity->entity_type));
		}

		entity->exists_in_gameworld = false;
		entity->object_index = NONE;
	}
}

long simulation_entity_type_from_object_creation(long object_definition_index, bool top_level)
{
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);

	match_assert(THIS_FILE, 249, object_definition);

	long entity_type = NONE;
	switch (object_definition->object.type)
	{
	case _object_type_biped:
		entity_type = _simulation_entity_type_unit;
		break;

	case _object_type_weapon:
		if (top_level)
		{
			entity_type = _simulation_entity_type_weapon;
		}
		break;

	case _object_type_vehicle:
		if (top_level)
		{
			entity_type = _simulation_entity_type_vehicle;
		}
		else
		{
			entity_type = _simulation_entity_type_parented_vehicle;
		}
		break;

	case _object_type_equipment:
	case _object_type_garbage:
		entity_type = _simulation_entity_type_item;
		break;

	case _object_type_crate:
		entity_type = _simulation_entity_type_generic;
		break;

	case _object_type_projectile:
		entity_type = _simulation_entity_type_projectile;
		break;

	case _object_type_machine:
	case _object_type_control:
		entity_type = _simulation_entity_type_device;
		break;

	case _object_type_scenery:
		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			if (model->damage_info.count > 0)
			{
				s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model->damage_info, 0, s_model_damage_info);
				if (damage_info->damage_sections.count > 0 || damage_info->damage_constraint_infos.count > 0)
				{
					entity_type = _simulation_entity_type_generic;
				}
			}
		}
		break;
	}

	return entity_type;
}

long simulation_entity_type_from_game_engine()
{
	return game_engine_globals_get_simulation_entity_type();
}

char const *simulation_entity_type_get_name(long entity_type)
{
	char const *entity_type_name = NULL;
	c_simulation_world *world = simulation_get_world();
	c_simulation_entity_database *entity_database = world->get_entity_database();

	entity_type_name = entity_database->get_entity_type_name(entity_type);

	return entity_type_name;
}

bool simulation_entity_indices_are_equivalent(long entity1_index, long entity2_index)
{
	return ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity1_index) == ENTITY_INDEX_TO_ABSOLUTE_INDEX(entity2_index);
}
