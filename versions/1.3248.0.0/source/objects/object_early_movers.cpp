#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "models/model_definitions.h"
#include "objects/object_definitions.h"
#include "objects/object_early_movers.h"
#include "objects/objects.h"
#include "physics/havok_component.h"
#include "physics/physics_model_definitions.h"
#include "saved_games/game_state.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\object_early_movers.cpp"

enum
{
	MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP = 32,
	MAXIMUM_OBJECTS_PER_EARLY_MOVER = 1024
};

/* ---------- types */

struct s_object_early_movers_globals
{
	struct s_meta
	{
		real_point3d last_frame_center_of_mass;
		real_point3d frame_center_of_mass;
		real_vector3d last_frame_linear_velocity;
		real_vector3d frame_linear_velocity;
		real_vector3d last_frame_angular_velocity;
		real_vector3d frame_angular_velocity;
		real_matrix4x3 last_frame_transform;
		real_matrix4x3 frame_transform;
		real_matrix4x3 step_transform;
		bool valid_last_frame_transform;
		bool valid_frame_transform;
	};

	s_meta meta[MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP];
	long object_indexes[MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP];
	long object_index_count;
	bool map_initialized;
};

/* ---------- globals */

s_object_early_movers_globals *g_object_early_movers_globals;

/* ---------- public code */

void object_early_movers_dispose(void)
{
	match_assert(THIS_FILE, 62, g_object_early_movers_globals!=NULL);

	g_object_early_movers_globals = NULL;
}

void object_early_movers_dispose_from_old_map(void)
{
	match_assert(THIS_FILE, 85, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 86, g_object_early_movers_globals->map_initialized);

	g_object_early_movers_globals->map_initialized = false;
}

void object_early_mover_new(long early_mover_object_index)
{
	match_assert(THIS_FILE, 96, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 97, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 98, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	object_datum *object = object_get(early_mover_object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 102, object_definition);

	if (object_definition->object.flags.test(_object_early_mover_bit))
	{
		if (g_object_early_movers_globals->object_index_count < MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP)
		{
			object->object.physics_flags.set(_object_is_early_mover_bit, true);
			g_object_early_movers_globals->object_indexes[g_object_early_movers_globals->object_index_count++] = early_mover_object_index;
		}
		else
		{
			error(_error_silent, "you have register 1 too many early movers for this map, %s will not be an early mover", object_describe(early_mover_object_index));
		}
	}
}

void object_early_mover_delete(long early_mover_object_index)
{
	match_assert(THIS_FILE, 124, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 125, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 126, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	object_datum *early_mover_object = object_get(early_mover_object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);
	match_assert(THIS_FILE, 130, object_definition);

	if (object_definition->object.flags.test(_object_early_mover_bit))
	{
		bool found = false;

		for (long object_index_array_index = 0; object_index_array_index < g_object_early_movers_globals->object_index_count; object_index_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[object_index_array_index] == early_mover_object_index)
			{
				early_mover_object->object.physics_flags.set(_object_is_early_mover_bit, false);
				g_object_early_movers_globals->object_indexes[object_index_array_index] = g_object_early_movers_globals->object_indexes[g_object_early_movers_globals->object_index_count - 1];
				g_object_early_movers_globals->object_index_count--;
				found = true;
				break;
			}
		}

		if (found)
		{
			c_data_iterator<object_header_datum> object_header_iterator;

			object_header_iterator.begin(object_header_data);
			while (object_header_iterator.next())
			{
				long object_index = object_header_iterator.get_index();
				object_header_datum *object_header = object_header_iterator.get_datum();
				object_datum *object = object_get(object_index);

				if (TEST_BIT(object_header->flags, _object_header_active_bit)
					&& !TEST_BIT(object_header->flags, _object_header_being_deleted_bit)
					&& (object->object.physics_flags.test(_object_was_in_local_physics_bit) || object->object.physics_flags.test(_object_in_local_physics_bit))
					&& object->object.local_physics_space_object_index == early_mover_object_index)
				{
					if (TEST_MASK(FLAG(object_header->type), _object_mask_item))
					{
						object_set_at_rest(object_index, false);
						object_wake(object_index);
					}
					else if (TEST_MASK(FLAG(object_header->type), _object_mask_biped))
					{
						biped_notify_early_mover_deleted(object_index);
						object_set_at_rest(object_index, false);
						object_wake(object_index);
					}
				}
			}
		}
	}
}

void object_get_early_movers(long const **object_early_movers, long *object_early_movers_count)
{
	match_assert(THIS_FILE, 192, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 193, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 194, object_early_movers!=NULL);
	match_assert(THIS_FILE, 195, object_early_movers_count!=NULL);
	match_assert(THIS_FILE, 196, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	*object_early_movers = g_object_early_movers_globals->object_indexes;
	*object_early_movers_count = g_object_early_movers_globals->object_index_count;
}

void object_early_mover_move(long early_mover_object_index, long early_mover_arrary_index);

bool early_mover_local_space_velcotiy(long early_mover_object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only)
{
	match_assert(THIS_FILE, 500, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 501, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 502, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	bool result = false;

	if (early_mover_object_index != NONE)
	{
		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_array_index];

				*local_space_velocity = meta->frame_linear_velocity;
				result = true;
				break;
			}
		}
	}

	return result;
}

bool object_is_valid_early_mover(long early_mover_object_index, bool localized_phyiscs_early_movers_only)
{
	match_assert(THIS_FILE, 529, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 530, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 531, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));

	bool found = false;

	if (early_mover_object_index != NONE)
	{
		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				object_datum *early_mover_object = object_get(early_mover_object_index);
				object_definition const *early_mover_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);

				if (!localized_phyiscs_early_movers_only || match_assert_return(THIS_FILE, 545, early_mover_object_definition)->object.flags.test(_object_early_mover_localized_physics_bit))
				{
					found = true;
				}
				break;
			}
		}
	}

	return found;
}

bool object_get_early_mover_local_space_velcotiy(long object_index, real_vector3d *local_space_velocity, bool localized_physics_early_movers_only)
{
	match_assert(THIS_FILE, 450, g_object_early_movers_globals!=NULL);
	match_assert(THIS_FILE, 451, g_object_early_movers_globals->map_initialized);
	match_assert(THIS_FILE, 452, IN_RANGE(g_object_early_movers_globals->object_index_count, 0, MAXIMUM_OBJECT_EARLY_MOVERS_PER_MAP));
	match_assert(THIS_FILE, 453, local_space_velocity!=NULL);

	long ultimate_object_index = object_get_ultimate_parent(object_index);
	object_datum *moving_object = object_get(ultimate_object_index);
	bool result = false;

	if (moving_object->object.physics_flags.test(_object_was_in_local_physics_bit) || moving_object->object.physics_flags.test(_object_in_local_physics_bit))
	{
		long early_mover_object_index = moving_object->object.local_physics_space_object_index;

		for (long early_mover_array_index = 0; early_mover_array_index < g_object_early_movers_globals->object_index_count; early_mover_array_index++)
		{
			if (g_object_early_movers_globals->object_indexes[early_mover_array_index] == early_mover_object_index)
			{
				s_object_early_movers_globals::s_meta *meta = &g_object_early_movers_globals->meta[early_mover_array_index];
				object_datum *early_mover_object = object_get(early_mover_object_index);
				object_definition const *early_mover_object_definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, early_mover_object->definition_index);

				if (!localized_physics_early_movers_only || match_assert_return(THIS_FILE, 473, early_mover_object_definition)->object.flags.test(_object_early_mover_localized_physics_bit))
				{
					if (meta->valid_frame_transform)
					{
						real_vector3d frame_relative_position;
						real_point3d position;

						object_get_origin(object_index, &position);
						vector_from_points3d(&meta->frame_center_of_mass, &position, &frame_relative_position);
						cross_product3d(&meta->frame_angular_velocity, &frame_relative_position, local_space_velocity);
						add_vectors3d(local_space_velocity, &meta->frame_linear_velocity, local_space_velocity);
						result = true;
					}
				}
			}
		}
	}

	return result;
}
