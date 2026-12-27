/* ---------- headers */

#include "cseries/cseries.h"
#include "ai/ai.h"
#include "ai/ai_debug.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "devices/device_machines.h"
#include "devices/devices.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/effects.h"
#include "effects/particle_systems.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_time.h"
#include "game/players.h"
#include "items/items.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/periodic_functions.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_deleted_procs.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/widgets/widgets.h"
#include "physics/collision_bsp.h"
#include "physics/collision_model_definitions.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/physics.h"
#include "physics/physics_definitions.h"
#include "physics/physics_models.h"
#include "render/old_render_debug.h"
#include "render/render_lod.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "sound/game_sound.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structure_runtime_decals.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/units.h"

#include <math.h>
#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\objects\\objects.cpp"

#ifdef _XBOX
#define OBJECT_MEMORY_DUMP_FILE_NAME "d:\\object_memory.txt"
#else
#define OBJECT_MEMORY_DUMP_FILE_NAME "object_memory.txt"
#endif

enum
{
	OBJECT_ITERATOR_SIGNATURE = 0x86868686,
	OBJECT_MEMORY_POOL_SIZE = 1024 * 1024,
	MAXIMUM_CLUSTERS_PER_OBJECT_SEARCH = 512,
	MAXIMUM_DUMPS = 1024,

	k_editor_object_memory_multiplier = 5,

	GARBAGE_LIMIT_FREE_MEMORY_CRITICAL = 26214,
	GARBAGE_LIMIT_FREE_MEMORY_TRIGGER = 52428,
	GARBAGE_LIMIT_FREE_MEMORY_TARGET = 104857,
	GARBAGE_LIMIT_FREE_OBJECTS_CRITICAL = 51,
	GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER = 102,
	GARBAGE_LIMIT_FREE_OBJECTS_TARGET = 204,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TRIGGER = 50,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TARGET = 30,
	k_garbage_collection_warning_ticks = 150
};

enum
{
	_pvs_activation_normal = 0,
	_pvs_activation_object,
	_pvs_activation_cluster,
	NUMBER_OF_OBJECT_PVS_ACTIVATION_TYPES
};

enum
{
	_garbage_collect_everything_unsafe = 0,
	_garbage_collect_everything,
	_garbage_collect_active_objects,
	_garbage_collect_for_space,
	NUMBER_OF_GARBAGE_COLLECTION_MODES
};

/* ---------- macros */

/* The index of a function of an object; 0 is none. */
#define OBJECT_INCOMING_FUNCTION_GET_VALUE(object, index) \
	((index) >= NUMBER_OF_INCOMING_OBJECT_FUNCTIONS + 1 ? \
		(object)->object.incoming_function_values[(index) - 1] : \
		(object)->object.incoming_function_values[(index) - 1])

/* ---------- types */

struct object_globals
{
	bool object_marker_initialized;
	bool connected_to_structure_bsp;
	bool force_garbage_collection;
	bool garbage_collection_unsafe;
	short active_garbage_object_count;
	long first_garbage_object_index;
	unsigned long last_active_cluster_bits[16];
	unsigned long active_cluster_bits[16];
	long last_garbage_warn_time;
	short pvs_activation_type;
	union
	{
		long object_index;
		short cluster_index;
	} pvs_activation;
};

/* Something else that gives memory back when no garbage is left. */
struct object_memory_release_function
{
	void (*init_function)(unsigned char *working_memory, short working_memory_size);
	bool (*function)(char *result_description, bool *more_to_release, unsigned char *working_memory, short working_memory_size);
};

struct dump_datum
{
	long definition_index;
	short object_type;
	short maximum_size;
	long total_size;
	short count;
	short active_count;
	short garbage_count;
	short dead_count;
	short outside_map_count;
	short at_rest_count;
};

/* ---------- classes */

/* A profile section for every type of object. */
class c_object_type_profile_section
{
public:
	c_object_type_profile_section(char const *prefix)
	{
		csmemset(m_sections, 0, sizeof(m_sections));

		for (long object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
		{
			csnzprintf(m_names[object_type], sizeof(m_names[object_type]), "%s%s", prefix, object_type_get_name((short)object_type));
			m_sections[object_type].name = m_names[object_type];
			m_sections[object_type].cookie = NONE;
			m_sections[object_type].active = false;
		}
	}

	void start(long object_type)
	{
		profile_enter(m_sections[object_type]);
	}

	void stop(long object_type)
	{
		profile_exit(m_sections[object_type]);
	}

private:
	profile_section m_sections[NUMBER_OF_OBJECT_TYPES];
	char m_names[NUMBER_OF_OBJECT_TYPES][64];
};

/* ---------- prototypes */

static void object_delete_initial_recursive(long object_index, bool delete_siblings);
static cluster_partition *object_get_cluster_partition(long object_index);
static void object_choose_variant(long object_index, string_id variant_name);
static void object_choose_initial_permutation(long object_index);
static long object_header_new(s_data_array *data, long index, short size);
static void object_header_delete(s_data_array *data, long object_index);
static bool object_update(long object_index);
static void object_postprocess_node_matrices(long object_index);
static void object_choose_random_change_colors(long object_index, real_rgb_color *placement_change_colors);
static void object_add_to_list(long *first_object_reference, long object_index);
static void object_remove_from_list(long *first_object_reference, long object_index);
static void object_delete_recursive(long object_index, bool delete_siblings);
static void object_create_attachments(long object_index);
static void object_delete_attachments(long object_index);
static void object_compute_change_colors(long object_index);
static void object_compute_function_values(long object_index);
static void attachments_new(long object_index);
static void attachments_delete(long object_index);
static void object_connect_lights(long object_index, bool disconnect, bool reconnect);
static void object_name_list_allocate(void);
static void object_name_list_free(void);
static void object_name_list_clear(void);
static void object_name_list_delete(long object_index);
static long object_name_list_lookup(short name_index);
static void object_name_list_new(long object_index, short name_index);
static long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices);
static int __cdecl sort_dumps(void const *vd1, void const *vd2);
static void object_add_to_dump(long object_index, dump_datum *dump);
static void object_dump_write(FILE *stream, dump_datum *dump);

/* ---------- globals */

bool debug_objects_bounding_spheres = true;
bool debug_objects_render_models = true;
bool debug_objects_collision_models = true;
bool debug_objects_physics_models = true;

cluster_partition noncollideable_object_cluster_partition;
cluster_partition collideable_object_cluster_partition;
bool object_memory_non_gamestate;
bool debug_object_garbage_collection;
long global_object_marker_secondary;
long global_object_marker_primary;
long global_object_marker_combined;
s_data_array *object_header_data;
bool debug_objects_position_velocity;
bool debug_objects_root_node;
bool debug_objects_physics;
bool debug_objects_pathfinding_spheres;
bool debug_objects_names;
bool debug_objects_functions;

static long *object_name_list;
static memory_pool *object_memory_pool;
static object_globals *object_globals;

static object_memory_release_function const object_memory_release_procs[] =
{
	{ NULL, ai_release_inactive_swarms },
	{ ai_find_inactive_encounters, ai_release_inactive_encounters },
	{ NULL, NULL }
};

/* ---------- public code */

void objects_initialize(void)
{
	match_assert(THIS_FILE, 251, NUMBER_OF_OBJECT_DATA_FLAGS<=LONG_BITS);
	match_assert(THIS_FILE, 252, NUMBER_OF_NEW_OBJECT_DATA_FLAGS<=LONG_BITS);

	damage_initialize();
	widgets_initialize();
	object_types_initialize();
	lights_initialize();

	if (!game_in_editor())
	{
		object_header_data = game_state_data_new("object", MAXIMUM_OBJECTS_PER_MAP, sizeof(object_header_datum));
		object_memory_pool = game_state_memory_pool_new("objects", OBJECT_MEMORY_POOL_SIZE);
		object_memory_non_gamestate = false;
	}
	else
	{
		object_header_data = data_new("object", MAXIMUM_OBJECTS_PER_MAP * k_editor_object_memory_multiplier, sizeof(object_header_datum));
		object_memory_pool = memory_pool_new("objects", OBJECT_MEMORY_POOL_SIZE * k_editor_object_memory_multiplier);
		object_memory_non_gamestate = true;
	}
	match_assert(THIS_FILE, 272, object_header_data && object_memory_pool);

	object_globals = (struct object_globals *)game_state_malloc("object globals", NULL, sizeof(*object_globals));
	match_assert(THIS_FILE, 275, object_globals);
	csmemset(object_globals, 0, sizeof(*object_globals));

	object_name_list_allocate();
	cluster_partition_new(&collideable_object_cluster_partition, "collideable object");
	cluster_partition_new(&noncollideable_object_cluster_partition, "noncollideable object");
}

void objects_dispose(void)
{
	widgets_dispose();
	object_types_dispose();
	lights_dispose();

	if (object_memory_non_gamestate)
	{
		memory_pool_dispose(object_memory_pool);
		data_dispose(object_header_data);
	}
	object_header_data = NULL;
	object_memory_pool = NULL;

	object_name_list_free();
	cluster_partition_delete(&collideable_object_cluster_partition);
	cluster_partition_delete(&noncollideable_object_cluster_partition);
}

void objects_initialize_for_new_map(void)
{
	damage_initialize_for_new_map();
	widgets_initialize_for_new_map();
	object_types_initialize_for_new_map();
	lights_initialize_for_new_map();

	data_make_valid(object_header_data);
	object_name_list_clear();
	cluster_partition_make_valid(&collideable_object_cluster_partition);
	cluster_partition_make_valid(&noncollideable_object_cluster_partition);

	csmemset(object_globals->last_active_cluster_bits, 0, sizeof(object_globals->last_active_cluster_bits));
	csmemset(object_globals->active_cluster_bits, 0, sizeof(object_globals->active_cluster_bits));
	object_globals->pvs_activation_type = _pvs_activation_normal;
	object_globals->object_marker_initialized = false;
	global_object_marker_combined = 0;
	global_object_marker_primary = 0;
	global_object_marker_secondary = 0;
	object_globals->first_garbage_object_index = NONE;
	object_globals->active_garbage_object_count = 0;
	object_globals->last_garbage_warn_time = 0;
}

void objects_dispose_from_old_map(void)
{
	damage_dispose_from_old_map();
	widgets_dispose_from_old_map();
	object_types_dispose_from_old_map();
	lights_dispose_from_old_map();

	if (object_header_data->valid)
	{
		for (long object_index = data_next_index(object_header_data, NONE); object_index != NONE; object_index = data_next_index(object_header_data, object_index))
		{
			object_header_delete(object_header_data, object_index);
		}
		data_make_invalid(object_header_data);
	}

	cluster_partition_make_invalid(&collideable_object_cluster_partition);
	cluster_partition_make_invalid(&noncollideable_object_cluster_partition);
}

void objects_initialize_for_new_structure_bsp(void)
{
	c_object_iterator<object_datum> iterator;

	object_globals->connected_to_structure_bsp = true;

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (object->object.parent_object_index == NONE && !TEST_FLAG(object->object.flags, _object_in_limbo_bit))
		{
			location location;

			scenario_location_from_point(&location, &object->object.bounding_sphere_center);
			if (location.cluster_index == NONE)
			{
				collision_bsp_test_sphere_result result;

				collision_bsp_test_sphere(global_collision_bsp_get(), 0, NULL, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius, &result);
				if (result.leaf_count)
				{
					location.leaf_index = result.leaf_indices[0];
					location.cluster_index = (short)scenario_cluster_index_from_leaf_index(location.leaf_index);
				}
				else
				{
					scenario_location_from_point(&location, &object->object.position);
				}
			}

			object_reconnect_to_map(iterator.get_index(), &location);
		}

		object_type_initialize_for_new_structure_bsp(iterator.get_index());
	}

	lights_initialize_for_new_structure_bsp();
}

void objects_dispose_from_old_structure_bsp(void)
{
	c_object_iterator<object_datum> iterator;

	lights_dispose_from_old_structure_bsp();

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		object_header_datum *object_header = object_header_get(iterator.get_index());
		object_datum *object = iterator.get_datum();

		if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit) && object->object.parent_object_index == NONE)
		{
			object_disconnect_from_map(iterator.get_index());
		}

		object_type_dispose_from_old_structure_bsp(iterator.get_index());

		object_header->cluster_index = NONE;
		object->object.location.cluster_index = NONE;
		object->object.location.leaf_index = NONE;
		scenario_location_award_bonus(&object->object.location);
		object_deactivate(iterator.get_index());
	}

	object_globals->connected_to_structure_bsp = false;
}

void objects_update(void)
{
	static profile_section profile_section_objects_update = { "objects_update", NONE, true };

	bool only_update_players = TEST_FLAG(game_time_get(), 0) && game_players_are_double_speed();
	unsigned long *old_cluster_bits;
	unsigned long *cluster_bits;
	short cluster_count;
	short absolute_index;
	object_header_datum *object_header;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_objects);
	profile_enter(profile_section_objects_update);

	object_globals->active_garbage_object_count = 0;

	old_cluster_bits = object_globals->last_active_cluster_bits;
	cluster_bits = object_globals->active_cluster_bits;
	cluster_count = (short)global_structure_bsp_get()->clusters.count;

	csmemcpy(old_cluster_bits, cluster_bits, BIT_VECTOR_SIZE_IN_LONGS(cluster_count) * sizeof(unsigned long));
	csmemcpy(cluster_bits, players_get_combined_pvs(), BIT_VECTOR_SIZE_IN_LONGS(cluster_count) * sizeof(unsigned long));

	if (csmemcmp(old_cluster_bits, cluster_bits, BIT_VECTOR_SIZE_IN_LONGS(cluster_count) * sizeof(unsigned long)))
	{
		short absolute_index;
		object_header_datum *object_header;

		for (absolute_index = 0, object_header = (object_header_datum *)object_header_data->data; absolute_index < object_header_data->count; absolute_index++, object_header++)
		{
			if (object_header->identifier
				&& TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit)
				&& TEST_FLAG(object_header->flags, _object_header_connected_to_map_bit))
			{
				if (TEST_FLAG(object_header->flags, _object_header_active_bit))
				{
					match_assert(THIS_FILE, 513, object_header->cluster_index!=NONE);

					if (!BIT_VECTOR_TEST_FLAG(cluster_bits, object_header->cluster_index))
					{
						if (TEST_FLAG(object_header->datum->object.flags, _object_deleted_when_deactivated_bit))
						{
							object_delete(absolute_index);
						}
						else
						{
							object_deactivate(absolute_index);
						}
					}
				}
				else if (!TEST_FLAG(object_header->flags, _object_header_child_bit)
					&& object_header->cluster_index != NONE
					&& BIT_VECTOR_TEST_FLAG(cluster_bits, object_header->cluster_index))
				{
					object_activate(absolute_index);
				}
			}
		}

		structure_decals_update(old_cluster_bits, cluster_bits, cluster_count);
	}

	for (absolute_index = 0, object_header = (object_header_datum *)object_header_data->data; absolute_index < object_header_data->count; absolute_index++, object_header++)
	{
		if (object_header->identifier
			&& TEST_FLAG(object_header->flags, _object_header_active_bit)
			&& !TEST_FLAG(object_header->flags, _object_header_being_created_bit))
		{
			long object_index = BUILD_DATUM_INDEX(object_header->identifier, absolute_index);

			match_assert(THIS_FILE, 560, object_get(object_index)->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 561, object_get(object_index)->object.next_object_index==NONE);

			if (!only_update_players
				|| (TEST_FLAG(_object_mask_unit, object_header->type) && unit_get(object_index)->unit.player_index != NONE))
			{
				object_update(object_index);
			}
		}
	}

	for (absolute_index = 0, object_header = (object_header_datum *)object_header_data->data; absolute_index < object_header_data->count; absolute_index++, object_header++)
	{
		if (object_header->identifier)
		{
			long object_index = BUILD_DATUM_INDEX(object_header->identifier, absolute_index);

			SET_FLAG(object_header->flags, _object_header_do_not_update_bit, false);

			if (TEST_FLAG(object_header->flags, _object_header_being_created_bit))
			{
				SET_FLAG(object_header->flags, _object_header_being_created_bit, false);
				object_update(object_index);
			}

			if (TEST_FLAG(object_header->flags, _object_header_being_deleted_bit))
			{
				object_delete_recursive(BUILD_DATUM_INDEX(object_header->identifier, absolute_index), false);
			}
		}
	}

	objects_garbage_collection();

	profile_exit(profile_section_objects_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_objects);
}

void object_activate(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (!TEST_FLAG(object_header->flags, _object_header_active_bit)
		&& !TEST_FLAG(object->object.flags, _object_cannot_be_activated_bit)
		&& object->object.parent_object_index == NONE)
	{
		SET_FLAG(object_header->flags, _object_header_active_bit, true);
	}
}

void object_deactivate(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	if (TEST_FLAG(object_header->flags, _object_header_active_bit))
	{
		SET_FLAG(object_header->flags, _object_header_active_bit, false);
	}
}

void object_reset(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.translational_velocity = *global_zero_vector3d;
	object->object.angular_velocity = *global_zero_vector3d;
	SET_FLAG(object->object.flags, _object_at_rest_bit, false);
	object_type_reset(object_index);
}

void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up)
{
	object_datum *object = object_get(object_index);
	bool connected_to_map = TEST_FLAG(object->object.flags, _object_connected_to_map_bit);

	if (connected_to_map)
	{
		object_disconnect_from_map(object_index);
	}

	if (position)
	{
		object->object.position = *position;
	}

	if (forward)
	{
		object->object.forward = *forward;
		if (up)
		{
			object->object.up = *up;
		}
		else
		{
			observer_up_from_forward(forward, &object->object.up);
		}
	}

	object_compute_node_matrices(object_index);

	if (connected_to_map)
	{
		object_reconnect_to_map(object_index, NULL);
	}

	havok_object_set_position(object_index, position, forward, up);
}

void object_set_scale(long object_index, real scale, short interpolation_time)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object->object.scale = scale;
		if (!TEST_FLAG(_object_mask_cannot_interpolate, object->object.type))
		{
			object_start_interpolation(object_index, interpolation_time);
		}
		object_compute_node_matrices(object_index);
	}
}

void object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_datum *object = object_get(object_index);

	if (translational_velocity)
	{
		object->object.translational_velocity = *translational_velocity;
	}

	if (angular_velocity)
	{
		object->object.angular_velocity = *angular_velocity;
	}

	havok_object_set_velocities(object_index, translational_velocity, angular_velocity);
}

void object_translate(long object_index, real_point3d const *new_position, location const *new_location)
{
	object_datum *object = object_get(object_index);

	match_assert_valid_real_point3d(THIS_FILE, 755, new_position);

	object_disconnect_from_map(object_index);
	object->object.position = *new_position;
	object_reconnect_to_map(object_index, new_location);
	havok_object_set_position(object_index, new_position, NULL, NULL);
}

void object_placement_data_new(object_placement_data *data, long definition_index, long owner_object_index)
{
	object_datum *object;
	long change_color_index;

	csmemset(data, 0, sizeof(*data));

	data->definition_index = definition_index;
	data->variant_name = _string_id_empty_string;
	data->flags = 0;
	data->forward = *global_forward3d;
	data->up = *global_up3d;

	object = object_try_and_get(owner_object_index);
	if (object)
	{
		data->owner_object_index = owner_object_index;
		data->owner_player_index = object->object.owner_player_index;
		data->owner_team_index = object->object.owner_team_index;
	}
	else
	{
		data->owner_object_index = NONE;
		data->owner_player_index = NONE;
		data->owner_team_index = NONE;
	}

	for (change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		data->change_colors[change_color_index] = *global_real_rgb_white;
	}
}

bool object_placement_data_valid(object_placement_data const *data)
{
	object_definition *object_definition = object_definition_get(data->definition_index);
	real_matrix4x3 matrix;
	real_point3d bounding_sphere_center;

	matrix4x3_from_point_and_vectors(&matrix, &data->position, &data->forward, &data->up);
	if (data->scale != 0.0f)
	{
		matrix.scale = data->scale;
	}
	matrix4x3_transform_point(&matrix, &object_definition->object.bounding_offset, &bounding_sphere_center);

	return scenario_leaf_index_from_point(&data->position) != NONE || scenario_leaf_index_from_point(&bounding_sphere_center) != NONE;
}

long object_new(object_placement_data *data)
{
	long object_index = NONE;
	long definition_index = data->definition_index;
	bool out_of_objects = false;

	match_assert_valid_real_point3d(THIS_FILE, 839, &data->position);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 840, &data->forward, &data->up);
	match_assert_valid_real_vector3d(THIS_FILE, 841, &data->angular_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 842, &data->translational_velocity);

	if (game_engine_running() && definition_index != NONE)
	{
		definition_index = game_engine_remap_object_definition(definition_index);
	}

	if (definition_index != NONE)
	{
		object_definition *object_definition = object_definition_get(definition_index);
		s_model_definition *model_definition = NULL;
		object_type_definition *type_definition = object_type_definition_get(object_definition->object.type);

		if (object_definition->object.model.index != NONE)
		{
			model_definition = model_definition_get(object_definition->object.model.index);
		}

		object_index = object_header_new(object_header_data, NONE, type_definition->game_datum_size);
		if (object_index == NONE)
		{
			out_of_objects = true;
		}
		else
		{
			object_header_datum *object_header = object_header_get(object_index);
			object_datum *object = object_get(object_index);
			bool success = true;

			SET_FLAG(object_header->flags, _object_header_being_created_bit, true);
			SET_FLAG(object_header->flags, _object_header_automatically_deactivate_bit, true);

			object_header->type = (byte)object_definition->object.type;
			object->definition_index = definition_index;
			object->object.type = object_definition->object.type;

			object_type_adjust_placement(object_index, data);

			object->object.scenario_datum_index = NONE;
			object->object.position = data->position;
			object->object.forward = data->forward;
			object->object.up = data->up;
			object->object.translational_velocity = data->translational_velocity;
			object->object.angular_velocity = data->angular_velocity;
			object->object.scale = data->scale;

			point_from_line3d(&object->object.position, &object->object.up, (data->height), &object->object.position);

			SET_FLAG(object->object.flags, _object_mirrored_bit, TEST_FLAG(data->flags, _new_object_mirrored_bit));

			object->object.location.cluster_index = NONE;
			object_header->cluster_index = NONE;

			object->object.magic_number = global_object_marker_combined - 1;
			object->object.first_cluster_reference_index = NONE;

			object->object.animation.reset_graph(NONE, false);
			if (model_definition && model_definition->animation_graph.index != NONE)
			{
				animation_graph *animation_graph = animation_graph_definition_get(model_definition->animation_graph.index);

				object->object.animation.reset_graph(animation_graph->animation2_graph_index, true);
				object->object.animation.next_impulse(NULL, _string_id_default, NULL);
			}

			object->object.parent_object_index = NONE;
			object->object.next_object_index = NONE;
			object->object.first_child_object_index = NONE;
			object->object.name_index = NONE;
			object->object.shield_damage_decay_timer = NONE;
			object->object.body_damage_decay_timer = NONE;

			if (TEST_FLAG(object_definition->object.flags, _object_does_not_cast_shadow_bit))
			{
				SET_FLAG(object->object.flags, _object_shadowless_bit, true);
			}

			SET_FLAG(object_header->flags, _object_header_collideable_bit, model_definition && model_definition->collision_model.index != NONE);
			SET_FLAG(object->object.flags, _object_dynamic_lighting_recompute_bit, object->object.animation.valid_graph());

			object_set_hidden(object_index, false);

			object->object.owner_team_index = (short)data->owner_team_index;
			object->object.owner_player_index = data->owner_player_index;
			object->object.owner_object_index = data->owner_object_index;
			object->object.model_variant_index = NONE;
			object->object.cached_render_state_index = NONE;
			object->object.forced_shader_permutation_index = object_definition->object.forced_shader_permutation_index;
			rendered_model_storage_initialize(&object->object.rendered_model_storage);

			{
				short node_count = 1;

				if (model_definition)
				{
					if (model_definition->runtime_nodes.count >= 1)
					{
						node_count = (short)model_definition->runtime_nodes.count;
					}
					else
					{
						error(_error_silent, "object '%s' model '%s' has invalid node count %d!", tag_get_name(definition_index), tag_get_name(object_definition->object.model.index), model_definition->runtime_nodes.count);
					}
				}

				if (object_header_block_allocate(object_index, offsetof(object_datum, object.node_matrices), (short)(node_count * sizeof(real_matrix4x3))))
				{
					if (!TEST_FLAG(_object_mask_cannot_interpolate, object_definition->object.type))
					{
						if (object_header_block_allocate(object_index, offsetof(object_datum, object.node_orientations), (short)(node_count * sizeof(real_orientation)))
							&& object_header_block_allocate(object_index, offsetof(object_datum, object.original_node_orientations), (short)(node_count * sizeof(real_orientation))))
						{
							/* everything is allocated */
						}
						else
						{
							success = false;
							out_of_objects = true;
						}
					}
				}
				else
				{
					success = false;
					out_of_objects = true;
				}
			}

			/* the allocations can have moved it */
			object = object_get(object_index);

			if (success && object_type_new(object_index))
			{
				bool deleted_when_deactivated = TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit);

				if (deleted_when_deactivated && TEST_FLAG(data->flags, _new_object_never_automatically_delete_bit))
				{
					SET_FLAG(object->object.flags, _object_deleted_when_deactivated_bit, false);
				}

				object_choose_random_change_colors(object_index, data->change_colors);
				object_choose_variant(object_index, data->variant_name);
				object_choose_initial_permutation(object_index);
				object_initialize_vitality(object_index, NULL, NULL);
				object_compute_node_matrices(object_index);

				if (objects_can_connect_to_map())
				{
					object_reconnect_to_map(object_index, NULL);
				}

				object_postprocess_node_matrices(object_index);
				object_type_export_function_values(object_index);
				object_compute_function_values(object_index);
				object_compute_change_colors(object_index);
				object_create_attachments(object_index);
				havok_object_new(object_index);

				SET_FLAG(object->object.flags, _object_deleted_when_deactivated_bit, deleted_when_deactivated);

				if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit)
					&& !TEST_FLAG(object_header->flags, _object_header_active_bit)
					&& objects_can_connect_to_map())
				{
					if (TEST_FLAG(data->flags, _new_object_never_automatically_delete_bit))
					{
						if (object->object.location.cluster_index != NONE)
						{
							object_delete(object_index);
						}
					}
					else
					{
						object_delete(object_index);
					}
				}
			}
			else
			{
				success = false;
			}

			if (!success)
			{
				object_type_delete(object_index);
				object_header_delete(object_header_data, object_index);
				object_index = NONE;
			}
			else if (object_definition->object.creation_effect.index != NONE)
			{
				effect_new_from_object(object_definition->object.creation_effect.index, object_index, object_index, 0.0f, 0.0f, NULL, NULL);
			}
		}
	}

	if (object_index == NONE && definition_index != NONE)
	{
		error(_error_silent, "%s: cannot create %s", out_of_objects ? "OUT OF OBJECTS" : "OBJECT CREATION FAILED", tag_name_strip_path(tag_get_name(definition_index)));
	}

	return object_index;
}

void object_delete(long object_index)
{
	object_delete_initial_recursive(object_index, false);
}

static void object_delete_initial_recursive(long object_index, bool delete_siblings)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (game_is_multiplayer() && object->object.type == _object_type_weapon)
	{
		match_assert(THIS_FILE, 1090, !(weapon_is_flag(object_index)));
	}

	object->object.scenario_datum_index = NONE;

	if (object->object.first_child_object_index != NONE)
	{
		object_delete_initial_recursive(object->object.first_child_object_index, true);
	}

	if (delete_siblings && object->object.next_object_index != NONE)
	{
		object_delete_initial_recursive(object->object.next_object_index, true);
	}

	SET_FLAG(object_header->flags, _object_header_being_deleted_bit, true);
	object_set_hidden(object_index, true);
	object_name_list_delete(object_index);
}

void object_delete_immediately(long object_index)
{
	object_delete_initial_recursive(object_index, false);
	object_delete_recursive(object_index, false);
}

void object_reconnect_to_map(long object_index, location const *location)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 1142, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 1143, !TEST_FLAG(object_header->flags, _object_header_connected_to_map_bit));
	match_assert(THIS_FILE, 1144, !TEST_FLAG(object->object.flags, _object_connected_to_map_bit));
	match_assert(THIS_FILE, 1145, !TEST_FLAG(object->object.flags, _object_in_limbo_bit));
	match_assert(THIS_FILE, 1146, objects_can_connect_to_map());

	if (object->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(object->object.parent_object_index);

		object_add_to_list(&parent_object->object.first_child_object_index, object_index);
		SET_FLAG(object_header->flags, _object_header_child_bit, true);
		object->object.location.cluster_index = NONE;
		object->object.location.leaf_index = NONE;
	}
	else
	{
		struct location computed_location;

		if (!location)
		{
			scenario_location_from_point(&computed_location, &object->object.bounding_sphere_center);
			location = &computed_location;
			if (location->cluster_index == NONE)
			{
				scenario_location_from_point(&computed_location, &object->object.position);
			}
		}

		if (location->cluster_index != NONE)
		{
			object->object.location = *location;
			object_header->cluster_index = object->object.location.cluster_index;
			SET_FLAG(object->object.flags, _object_outside_of_map_bit, false);
		}
		else
		{
			SET_FLAG(object->object.flags, _object_outside_of_map_bit, true);
		}

		SET_FLAG(object_header->flags, _object_header_child_bit, false);

		cluster_partition_reconnect(
			object_get_cluster_partition(object_index),
			object_index,
			&object->object.first_cluster_reference_index,
			&object->object.bounding_sphere_center,
			object->object.bounding_sphere_radius,
			&object->object.location);

		if (TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit))
		{
			if (object_header->cluster_index != NONE && BIT_VECTOR_TEST_FLAG(players_get_combined_pvs(), object_header->cluster_index))
			{
				object_activate(object_index);
			}
			else if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit))
			{
				object_delete(object_index);
			}
		}
	}

	SET_FLAG(object->object.flags, _object_connected_to_map_bit, true);
	SET_FLAG(object_header->flags, _object_header_connected_to_map_bit, true);

	if (!TEST_FLAG(object->object.flags, _object_hidden_bit))
	{
		object_connect_lights(object_index, false, true);
	}
}

static cluster_partition *object_get_cluster_partition(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	return TEST_FLAG(object_header->flags, _object_header_collideable_bit) ? &collideable_object_cluster_partition : &noncollideable_object_cluster_partition;
}

void object_disconnect_from_map(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 1230, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 1231, TEST_FLAG(object_header->flags, _object_header_connected_to_map_bit));
	match_assert(THIS_FILE, 1232, TEST_FLAG(object->object.flags, _object_connected_to_map_bit));
	match_assert(THIS_FILE, 1233, !TEST_FLAG(object->object.flags, _object_in_limbo_bit));
	match_assert(THIS_FILE, 1234, objects_can_connect_to_map());

	if (!TEST_FLAG(object->object.flags, _object_hidden_bit))
	{
		object_connect_lights(object_index, true, false);
	}

	if (object->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(object->object.parent_object_index);

		object_remove_from_list(&parent_object->object.first_child_object_index, object_index);
	}
	else
	{
		cluster_partition_disconnect(object_get_cluster_partition(object_index), object_index, &object->object.first_cluster_reference_index);
		if (TEST_FLAG(object_header->flags, _object_header_automatically_deactivate_bit))
		{
			object_deactivate(object_index);
		}
	}

	SET_FLAG(object->object.flags, _object_connected_to_map_bit, false);
	SET_FLAG(object_header->flags, _object_header_connected_to_map_bit, false);
}

bool objects_can_connect_to_map(void)
{
	return object_globals && object_globals->connected_to_structure_bsp;
}

long cluster_get_first_noncollideable_object(long *reference_index, long cluster_reference)
{
	long first_object_index = cluster_partition_get_first_datum(&noncollideable_object_cluster_partition, reference_index, (short)cluster_reference);

	return first_object_index;
}

long cluster_get_next_noncollideable_object(long *reference_index)
{
	long next_object_index = cluster_partition_get_next_datum(&noncollideable_object_cluster_partition, reference_index);

	return next_object_index;
}

long cluster_get_first_collideable_object(long *reference_index, long cluster_reference)
{
	long first_object_index = cluster_partition_get_first_datum(&collideable_object_cluster_partition, reference_index, (short)cluster_reference);

	return first_object_index;
}

long cluster_get_next_collideable_object(long *reference_index)
{
	long next_object_index = cluster_partition_get_next_datum(&collideable_object_cluster_partition, reference_index);

	return next_object_index;
}

short object_get_first_cluster(object_cluster_iterator *iterator, long object_index)
{
	long ultimate_parent_index = object_get_ultimate_parent(object_index);
	short cluster_index;

	iterator->cluster_partition = object_get_cluster_partition(ultimate_parent_index);
	cluster_index = (short)cluster_partition_get_first_cluster(iterator->cluster_partition, &iterator->reference_index, object_get(ultimate_parent_index)->object.first_cluster_reference_index);

	return cluster_index;
}

short object_get_next_cluster(object_cluster_iterator *iterator, long object_index)
{
	short cluster_index;

	match_assert(THIS_FILE, 1337, iterator->cluster_partition==&collideable_object_cluster_partition || iterator->cluster_partition==&noncollideable_object_cluster_partition);
	cluster_index = (short)cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

real_matrix4x3 *object_get_node_matrix(long object_index, short node_index)
{
	match_assert(THIS_FILE, 1348, object_has_node(object_index, node_index));

	return &object_get_node_matrices(object_index)[node_index];
}

real_matrix4x3 *object_get_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);

	return (real_matrix4x3 *)object_header_block_get(object_index, &object->object.node_matrices);
}

string_id object_get_attachment_marker_name(long object_index, short attachment_index)
{
	string_id result = _string_id_invalid;
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (attachment_index >= 0 && attachment_index < object_definition->object.attachments.count)
	{
		object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&object_definition->object.attachments, attachment_index, object_attachment_definition);

		result = attachment->marker_name.m_id;
	}

	return result;
}

short object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short marker_count = 0;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

		marker_count = (short)render_model_get_markers_by_string_id(
			model_definition->render_model.index,
			name,
			object->object.region_states,
			NULL,
			NONE,
			object_get_node_matrices(object_index),
			TEST_FLAG(object->object.flags, _object_mirrored_bit),
			markers,
			maximum_marker_count);
	}

	if (marker_count == 0)
	{
		match_assert(THIS_FILE, 1408, maximum_marker_count>0);

		markers[0].node_index = 0;
		matrix4x3_identity(&markers[0].node_matrix);
		markers[0].matrix = *object_get_node_matrix(object_index, 0);

		if (TEST_FLAG(object->object.flags, _object_mirrored_bit))
		{
			negate_vector3d(&markers[0].matrix.left, &markers[0].matrix.left);
		}

		if (name == _string_id_empty_string)
		{
			marker_count = 1;
		}
	}

	return marker_count;
}

short object_get_markers_by_name(long object_index, char const *name, object_marker *markers, short maximum_marker_count)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short marker_count = 0;

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

		marker_count = (short)render_model_get_markers_by_string(
			model_definition->render_model.index,
			name,
			object->object.region_states,
			NULL,
			NONE,
			object_get_node_matrices(object_index),
			TEST_FLAG(object->object.flags, _object_mirrored_bit),
			markers,
			maximum_marker_count);
	}

	if (marker_count == 0)
	{
		match_assert(THIS_FILE, 1449, maximum_marker_count>0);

		markers[0].node_index = 0;
		matrix4x3_identity(&markers[0].node_matrix);
		markers[0].matrix = *object_get_node_matrix(object_index, 0);

		if (TEST_FLAG(object->object.flags, _object_mirrored_bit))
		{
			negate_vector3d(&markers[0].matrix.left, &markers[0].matrix.left);
		}

		if (name && name[0] == '\0')
		{
			marker_count = 1;
		}
	}

	return marker_count;
}

void object_attach_to_marker(long parent_object_index, string_id parent_marker_name, long child_object_index, string_id child_marker_name)
{
	object_marker parent_marker;
	object_marker child_marker;
	object_datum *child_object = object_get(child_object_index);
	bool connected_to_map = TEST_FLAG(child_object->object.flags, _object_connected_to_map_bit);

	object_get_markers_by_string_id(parent_object_index, parent_marker_name, &parent_marker, 1);
	object_get_markers_by_string_id(child_object_index, child_marker_name, &child_marker, 1);

	if (connected_to_map)
	{
		object_disconnect_from_map(child_object_index);
	}

	if (child_marker_name != NONE && child_marker_name != _string_id_empty_string)
	{
		object_align_marker_to_matrix(child_object, &child_marker, &parent_marker.matrix);
	}
	else
	{
		real_matrix4x3 inverted_matrix;

		matrix4x3_inverse(&child_marker.node_matrix, &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, &parent_marker.matrix.position, &child_object->object.position);
		matrix4x3_transform_normal(&inverted_matrix, &parent_marker.matrix.forward, &child_object->object.forward);
		matrix4x3_transform_normal(&inverted_matrix, &parent_marker.matrix.up, &child_object->object.up);
	}

	object_attach_to_node(parent_object_index, child_object_index, parent_marker.node_index);

	if (connected_to_map)
	{
		object_reconnect_to_map(child_object_index, NULL);
	}
}

void object_align_marker_to_matrix(object_datum *object, object_marker const *child_marker, real_matrix4x3 const *destination_matrix)
{
	real_matrix4x3 marker_transform_matrix;
	real_matrix4x3 final_matrix;
	real_vector3d left;

	match_assert(THIS_FILE, 1516, object);
	match_assert(THIS_FILE, 1517, child_marker);
	match_assert(THIS_FILE, 1518, destination_matrix);
	match_assert(THIS_FILE, 1520, valid_real_matrix4x3(destination_matrix));

	matrix4x3_from_point_and_vectors(&final_matrix, &object->object.position, &object->object.forward, &object->object.up);
	matrix4x3_inverse(&final_matrix, &marker_transform_matrix);
	matrix4x3_multiply(&marker_transform_matrix, &child_marker->matrix, &marker_transform_matrix);
	matrix4x3_inverse(&marker_transform_matrix, &marker_transform_matrix);
	matrix4x3_multiply(destination_matrix, &marker_transform_matrix, &final_matrix);

	object->object.position = final_matrix.position;
	object->object.forward = final_matrix.forward;
	cross_product3d(cross_product3d(&final_matrix.forward, &final_matrix.up, &left), &final_matrix.forward, &object->object.up);

	normalize3d(&object->object.forward);
	normalize3d(&object->object.up);
}

void object_attach_to_node(long parent_object_index, long child_object_index, short parent_node_index)
{
	bool valid = true;

	{
		long object_index = parent_object_index;

		while (object_index != NONE)
		{
			object_datum *object = object_get(object_index);

			if (object_index == child_object_index)
			{
				valid = false;
				break;
			}

			object_index = object->object.parent_object_index;
		}
	}

	match_vassert(THIS_FILE, 1568, valid, "cannot attach an object to one of its children");

	if (valid)
	{
		object_datum *child_object = object_get(child_object_index);
		bool connected_to_map = TEST_FLAG(child_object->object.flags, _object_connected_to_map_bit);
		real_matrix4x3 inverse_node_matrix;

		match_assert(THIS_FILE, 1575, object_has_node(parent_object_index, parent_node_index));
		match_assert(THIS_FILE, 1576, !TEST_FLAG(child_object->object.flags, _object_in_limbo_bit));

		if (connected_to_map)
		{
			object_disconnect_from_map(child_object_index);
		}

		matrix4x3_inverse(object_get_node_matrix(parent_object_index, parent_node_index), &inverse_node_matrix);
		matrix4x3_transform_point(&inverse_node_matrix, &child_object->object.position, &child_object->object.position);
		matrix4x3_transform_normal(&inverse_node_matrix, &child_object->object.forward, &child_object->object.forward);
		matrix4x3_transform_normal(&inverse_node_matrix, &child_object->object.up, &child_object->object.up);

		child_object->object.parent_object_index = parent_object_index;
		child_object->object.parent_node_index = (char)parent_node_index;

		if (connected_to_map)
		{
			object_reconnect_to_map(child_object_index, NULL);
		}

		object_deactivate(child_object_index);
		{
			object_header_datum *child_object_header = object_header_get(child_object_index);

			SET_FLAG(child_object_header->flags, _object_header_do_not_update_bit, true);
		}
		object_compute_node_matrices(child_object_index);
	}
}

void object_detach(long child_object_index)
{
	object_datum *child_object = object_get(child_object_index);
	object_datum *parent_object = object_get(child_object->object.parent_object_index);

	object_disconnect_from_map(child_object_index);

	{
		real_matrix4x3 object_translation_matrix;
		real_matrix4x3 matrix;
		real_matrix4x3 object_rotation_matrix;
		real_matrix4x3 *node_matrix = object_get_node_matrix(child_object->object.parent_object_index, child_object->object.parent_node_index);

		matrix4x3_translation(&object_translation_matrix, &child_object->object.position);
		matrix4x3_rotation_from_vectors(&object_rotation_matrix, &child_object->object.forward, &child_object->object.up);
		matrix4x3_multiply(node_matrix, &object_translation_matrix, &matrix);
		matrix4x3_multiply(&matrix, &object_rotation_matrix, &matrix);
		matrix4x3_to_point_and_vectors(&matrix, &child_object->object.position, &child_object->object.forward, &child_object->object.up);
	}

	child_object->object.translational_velocity = parent_object->object.translational_velocity;
	child_object->object.angular_velocity = parent_object->object.angular_velocity;
	child_object->object.parent_node_index = NONE;
	child_object->object.parent_object_index = NONE;

	object_reconnect_to_map(child_object_index, NULL);
	object_activate(child_object_index);
}

bool object_has_node(long object_index, short node_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	bool has_node = false;

	if (node_index == 0)
	{
		has_node = true;
	}
	else if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

		if (model_definition && node_index >= 0 && node_index < model_definition->runtime_nodes.count)
		{
			has_node = true;
		}
	}

	return has_node;
}

void object_set_automatic_deactivation(long object_index, bool automatic_deactivation)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	SET_FLAG(object_header->flags, _object_header_automatically_deactivate_bit, automatic_deactivation);

	if (automatic_deactivation)
	{
		if (object->object.parent_object_index == NONE && object->object.location.cluster_index == NONE)
		{
			object_deactivate(object_index);
		}
	}
	else if (!TEST_FLAG(object_header->flags, _object_header_active_bit))
	{
		object_activate(object_index);
	}
}

void object_set_hidden(long object_index, bool hidden)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(object_header->flags, _object_header_connected_to_map_bit))
	{
		if (hidden && !TEST_FLAG(object->object.flags, _object_hidden_bit))
		{
			object_connect_lights(object_index, true, false);
		}
		else if (!hidden && TEST_FLAG(object->object.flags, _object_hidden_bit))
		{
			object_connect_lights(object_index, false, true);
		}
	}

	SET_FLAG(object->object.flags, _object_hidden_bit, hidden);
}

real_point3d *object_get_origin(long object_index, real_point3d *origin)
{
	object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		*origin = object->object.position;
	}
	else
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_transform_point(parent_node_matrix, &object->object.position, origin);
	}

	return origin;
}

void object_get_orientation(long object_index, real_vector3d *forward, real_vector3d *up)
{
	object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		if (forward)
		{
			*forward = object->object.forward;
		}

		if (up)
		{
			*up = object->object.up;
		}
	}
	else
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		if (forward)
		{
			matrix4x3_transform_normal(parent_node_matrix, &object->object.forward, forward);
		}

		if (up)
		{
			matrix4x3_transform_normal(parent_node_matrix, &object->object.up, up);
		}
	}

	if (forward && up)
	{
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1780, forward, up);
	}
}

real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix)
{
	object_datum *object = object_get(object_index);

	matrix4x3_from_point_and_vectors(matrix, &object->object.position, &object->object.forward, &object->object.up);

	if (object->object.parent_object_index != NONE)
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_multiply(parent_node_matrix, matrix, matrix);
	}

	return matrix;
}

void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity)
{
	object_datum *object = object_get(object_index);

	while (object->object.parent_object_index != NONE)
	{
		object = object_get(object->object.parent_object_index);
	}

	if (translational_velocity)
	{
		*translational_velocity = object->object.translational_velocity;
	}

	if (angular_velocity)
	{
		*angular_velocity = object->object.angular_velocity;
	}
}

location *object_get_location(long object_index, location *location)
{
	*location = object_get(object_get_ultimate_parent(object_index))->object.location;

	return location;
}

void object_start_interpolation(long object_index, short frame_count)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	match_assert(THIS_FILE, 1839, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

	if ((real)frame_count >= object->object.animation.m_interpolation_duration - object->object.animation.m_interpolation_time)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

		object->object.animation.m_interpolation_time = 0.0f;
		object->object.animation.m_interpolation_duration = (real)frame_count;
		csmemcpy(
			object_header_block_get(object_index, &object->object.original_node_orientations),
			object_header_block_get(object_index, &object->object.node_orientations),
			model_definition->runtime_nodes.count * sizeof(real_orientation));
	}
}

void object_reset_interpolation(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.animation.m_interpolation_duration = 0.0f;
	object->object.animation.m_interpolation_time = 0.0f;
}

void object_offset_interpolation(long object_index, real_vector3d *offset)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1875, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

	if (object->object.animation.m_interpolation_duration > 0.0f)
	{
		real_orientation *orientation = (real_orientation *)object_header_block_get(object_index, &object->object.original_node_orientations);

		orientation->translation.x += offset->i;
		orientation->translation.y += offset->j;
		orientation->translation.z += offset->k;
	}
}

void object_set_region_permutation_direct(long object_index, string_id region_name, string_id permutation_name)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		long region_index = model_find_region_by_name(object_definition->object.model.index, region_name);
		long permutation_index = model_find_permutation_by_name(object_definition->object.model.index, region_index, permutation_name);

		if (region_index != NONE && permutation_index != NONE)
		{
			model_set_region_permutation_direct(object_definition->object.model.index, region_index, permutation_index, object->object.region_states, object->object.region_permutations);
		}
	}
}

long object_get_variant_index(long object_index)
{
	object_datum *object = object_get(object_index);

	return object->object.model_variant_index;
}

long object_lookup_variant_index_from_name(long object_index, string_id variant_name)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (variant_name == _string_id_empty_string)
	{
		variant_name = object_definition->object.default_model_variant.m_id;
	}

	return model_find_variant_by_name(object_definition->object.model.index, variant_name);
}

static void object_choose_variant(long object_index, string_id variant_name)
{
	object_datum *object = object_get(object_index);

	object->object.model_variant_index = object_lookup_variant_index_from_name(object_index, variant_name);
}

static void object_choose_initial_permutation(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		model_select_initial_permutation(object_definition->object.model.index, object->object.model_variant_index, object->object.region_states, object->object.region_permutations);
	}
	else
	{
		csmemset(object->object.region_states, 0, sizeof(object->object.region_states));
		csmemset(object->object.region_permutations, NONE, sizeof(object->object.region_permutations));
	}
}

void object_set_model_state(long object_index, long region_index, long model_state)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		model_set_state(object_definition->object.model.index, object->object.model_variant_index, region_index, model_state, object->object.region_states, object->object.region_permutations);
	}
}

void object_inverse_kinematics(long hand_object_index, string_id hand_marker_name, long grip_object_index, string_id grip_marker_name, real_matrix4x3 *node_matrices)
{
	object_datum *hand_object = object_get(hand_object_index);
	object_marker hand_marker;
	object_marker grip_marker;

	if (object_get_markers_by_string_id(hand_object_index, hand_marker_name, &hand_marker, 1)
		&& object_get_markers_by_string_id(grip_object_index, grip_marker_name, &grip_marker, 1))
	{
		object_definition *hand_object_definition = object_definition_get(hand_object->definition_index);
		s_model_definition *hand_model = model_definition_get(hand_object_definition->object.model.index);
		render_model_definition *hand_render_model = render_model_definition_get(hand_model->render_model.index);
		short hand_node_index;
		render_model_node *hand_node;
		short elbow_node_index;
		short shoulder_node_index;

		match_assert(THIS_FILE, 2013, hand_render_model);

		hand_node_index = hand_marker.node_index;
		hand_node = TAG_BLOCK_GET_ELEMENT(&hand_render_model->nodes, hand_node_index, render_model_node);
		elbow_node_index = hand_node->parent_node_index;
		shoulder_node_index = NONE;

		if (elbow_node_index != NONE)
		{
			render_model_node *elbow_node = TAG_BLOCK_GET_ELEMENT(&hand_render_model->nodes, elbow_node_index, render_model_node);

			shoulder_node_index = elbow_node->parent_node_index;
		}

		if (shoulder_node_index != NONE)
		{
			real_matrix4x3 inverse_hand_matrix;
			real_matrix4x3 desired_hand_matrix;
			real_matrix4x3 hand_movement_matrix;

			matrix4x3_inverse(&hand_marker.node_matrix, &desired_hand_matrix);
			matrix4x3_multiply(&grip_marker.matrix, &desired_hand_matrix, &desired_hand_matrix);
			matrix4x3_inverse(&node_matrices[hand_node_index], &inverse_hand_matrix);
			inverse_kinematics_adjust_matrices(&desired_hand_matrix, &node_matrices[shoulder_node_index], &node_matrices[elbow_node_index], &node_matrices[hand_node_index]);
			matrix4x3_multiply(&node_matrices[hand_node_index], &inverse_hand_matrix, &hand_movement_matrix);
			model_adjust_node_matrices_children_recursive(hand_render_model, &hand_movement_matrix, hand_node_index, node_matrices);
		}
	}
}

bool object_get_function_value(long object_index, short function_index, real *value_reference)
{
	object_datum *object = object_get(object_index);
	bool active;

	if (function_index == NONE)
	{
		*value_reference = 1.0f;
		active = true;
	}
	else
	{
		match_assert(THIS_FILE, 2069, function_index>=0 && function_index<NUMBER_OF_OUTGOING_OBJECT_FUNCTIONS);

		*value_reference = object->object.outgoing_function_values[function_index];
		active = TEST_FLAG(object->object.functions_active_flags, function_index);
	}

	return active;
}

void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags)
{
	object_header_datum *object_header = (object_header_datum *)datum_try_and_get(object_header_data, object_index);
	void *object = NULL;

	if (object_header && TEST_FLAG(valid_type_flags, object_header->type))
	{
		object = object_header->datum;
	}

	return object;
}

#ifdef DEBUG
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags)
{
	object_datum *object = object_header_get(object_index)->datum;

	match_vassert(THIS_FILE, 2105, TEST_FLAG(valid_type_flags, object->object.type),
		csprintf(temporary, "got an object type we didn't expect (expected one of 0x%08x but got #%d).", valid_type_flags, object->object.type));

	return object;
}
#endif

void object_iterator_begin(s_object_iterator *iterator, unsigned long type_mask, unsigned char header_mask)
{
	data_verify(object_header_data);

	iterator->signature = OBJECT_ITERATOR_SIGNATURE;
	iterator->type_mask = type_mask ? type_mask : _object_mask_all;
	iterator->header_mask = header_mask;
	iterator->absolute_index = 0;
	iterator->index = NONE;
}

object_datum *object_iterator_next(s_object_iterator *iterator)
{
	object_datum *object = NULL;
	short absolute_index;
	object_header_datum *header;

	match_vassert(THIS_FILE, 2135, iterator->signature==OBJECT_ITERATOR_SIGNATURE, "uninitialized iterator passed to object_iterator_next()");
	data_verify(object_header_data);

	absolute_index = iterator->absolute_index;
	header = (object_header_datum *)object_header_data->data + absolute_index;

	while (absolute_index < object_header_data->count)
	{
		long object_index = BUILD_DATUM_INDEX(header->identifier, absolute_index);

		absolute_index += 1;

		if (header->identifier
			&& (header->flags & iterator->header_mask) == iterator->header_mask
			&& TEST_FLAG(iterator->type_mask, header->type))
		{
			iterator->index = object_index;
			object = header->datum;
			break;
		}

		header++;
	}

	iterator->absolute_index = absolute_index;

	return object;
}

long object_count(long object_type_flags, long object_header_flags)
{
	long count = 0;
	c_object_iterator<object_datum> iterator;

	iterator.begin(object_type_flags, (unsigned char)object_header_flags);
	while (iterator.next())
	{
		count++;
	}

	return count;
}

long object_get_ultimate_parent(long object_index)
{
	long ultimate_parent_object_index = NONE;

	while (object_index != NONE)
	{
		ultimate_parent_object_index = object_index;
		object_index = object_get(object_index)->object.parent_object_index;
	}

	return ultimate_parent_object_index;
}

bool object_owns_object(long potential_owner_object_index, long potential_owned_object_index)
{
	long object_index = potential_owned_object_index;
	long parent_object_index = NONE;

	while (object_index != NONE && parent_object_index != potential_owner_object_index)
	{
		parent_object_index = object_index;
		object_index = object_get(object_index)->object.parent_object_index;
	}

	return potential_owner_object_index != NONE && parent_object_index == potential_owner_object_index;
}

short objects_in_sphere(unsigned long class_flags, unsigned long type_flags, location const *location, real_point3d const *center, real radius, long *object_indices, short maximum_count)
{
	short object_count = 0;
	short temporary_object_count;
	short cluster_count;
	short cluster_object_index;
	short cluster_indices[MAXIMUM_CLUSTERS_PER_OBJECT_SEARCH];
	long temporary_object_indices[MAXIMUM_OBJECTS_PER_MAP];

	match_assert(THIS_FILE, 2226, location);
	match_assert(THIS_FILE, 2227, center);
	match_assert(THIS_FILE, 2228, object_indices);

	if (!type_flags)
	{
		type_flags = _object_mask_all;
	}

	cluster_count = structure_clusters_in_sphere(location->cluster_index, center, radius, NUMBEROF(cluster_indices), cluster_indices);
	temporary_object_count = objects_in_clusters_by_indices(class_flags, cluster_count, cluster_indices, NUMBEROF(temporary_object_indices), temporary_object_indices);

	for (cluster_object_index = 0; cluster_object_index < temporary_object_count && object_count < maximum_count; cluster_object_index++)
	{
		object_datum *object = object_get(temporary_object_indices[cluster_object_index]);

		if (TEST_FLAG(type_flags, object->object.type) && point_in_sphere(center, &object->object.bounding_sphere_center, (object->object.bounding_sphere_radius) + radius))
		{
			object_indices[object_count++] = temporary_object_indices[cluster_object_index];
		}
	}

	return object_count;
}

short objects_in_clusters_by_indices(unsigned long class_flags, short cluster_count, short const *cluster_indices, short maximum_object_count, long *object_indices)
{
	short count = 0;
	short cluster_index_index;

	if (!class_flags)
	{
		class_flags = NONE;
	}

	object_marker_begin();

	for (cluster_index_index = 0; cluster_index_index < cluster_count; cluster_index_index++)
	{
		short cluster_index = cluster_indices[cluster_index_index];

		if (TEST_FLAG(class_flags, _object_class_collideable))
		{
			long reference;
			long object_index;

			for (object_index = cluster_get_first_collideable_object(&reference, cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&reference))
			{
				if (object_mark_function(object_index))
				{
					if (count < maximum_object_count)
					{
						object_indices[count++] = object_index;
					}
					else
					{
						object_marker_end();
						return count;
					}
				}
			}
		}

		if (TEST_FLAG(class_flags, _object_class_noncollideable))
		{
			long reference;
			long object_index;

			for (object_index = cluster_get_first_noncollideable_object(&reference, cluster_index); object_index != NONE; object_index = cluster_get_next_noncollideable_object(&reference))
			{
				if (object_mark_function(object_index))
				{
					if (count < maximum_object_count)
					{
						object_indices[count++] = object_index;
					}
					else
					{
						object_marker_end();
						return count;
					}
				}
			}
		}
	}

	object_marker_end();

	return count;
}

void object_add_scenario_permutation(long object_index, s_scenario_object_permutation *permutation)
{
}

long object_new_by_name(short name_index, bool displace_previous_object)
{
	long previous_object_index = object_name_list_lookup(name_index);
	long object_index = NONE;

	if (displace_previous_object && previous_object_index != NONE)
	{
		object_name_list_delete(previous_object_index);
		previous_object_index = NONE;
	}

	if (previous_object_index == NONE)
	{
		scenario *scenario = global_scenario_get();
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, name_index, scenario_object_name);
		long placement_tag_block_element_size;
		tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, object_name->runtime_object_type, &placement_tag_block_element_size);
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_name->runtime_object_type);
		s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object_name->runtime_scenario_datum_index, placement_tag_block_element_size);

		object_index = object_new_from_scenario(object_name->runtime_object_type, object_name->runtime_scenario_datum_index, scenario_object, scenario_palette);
	}
	else
	{
		error(_error_silent, "an object with the name '%s' already exists!", TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, scenario_object_name)->name);
	}

	return object_index;
}

long object_index_from_name_index(short name_index)
{
	return object_name_list_lookup(name_index);
}

void object_set_object_index_for_name_index(short name_index, long object_index)
{
	if (name_index >= 0 && name_index < global_scenario_get()->object_names.count)
	{
		object_name_list[name_index] = object_index;
	}
}

void objects_fix_for_deleted_object(long deleted_object_index)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		object_type_handle_deleted_object(iterator.get_index(), deleted_object_index);
	}
}

void object_set_garbage(long object_index, bool garbage)
{
	object_datum *object = object_get(object_index);

	{
		long garbage_object_index = object_globals->first_garbage_object_index;

		while (garbage_object_index != NONE)
		{
			object_datum *garbage_object = object_get(garbage_object_index);

			match_assert(THIS_FILE, 2417, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));
			garbage_object_index = garbage_object->object.next_garbage_object_index;
		}
	}

	if (garbage)
	{
		if (!TEST_FLAG(object->object.flags, _object_garbage_bit) && !TEST_FLAG(object->object.flags, _object_cannot_be_garbage_bit))
		{
			object->object.next_garbage_object_index = object_globals->first_garbage_object_index;
			object_globals->first_garbage_object_index = object_index;
			SET_FLAG(object->object.flags, _object_garbage_bit, true);
		}
	}
	else if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		long *garbage_object_index_reference = &object_globals->first_garbage_object_index;

		while (*garbage_object_index_reference != object_index)
		{
			object_datum *garbage_object = object_get(*garbage_object_index_reference);

			garbage_object_index_reference = &garbage_object->object.next_garbage_object_index;
		}

		*garbage_object_index_reference = object->object.next_garbage_object_index;
		object->object.next_garbage_object_index = NONE;
		SET_FLAG(object->object.flags, _object_garbage_bit, false);
	}

	{
		long garbage_object_index = object_globals->first_garbage_object_index;

		while (garbage_object_index != NONE)
		{
			object_datum *garbage_object = object_get(garbage_object_index);

			match_assert(THIS_FILE, 2471, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));
			garbage_object_index = garbage_object->object.next_garbage_object_index;
		}
	}
}

void object_set_in_limbo(long object_index, bool in_limbo)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 2487, object->object.parent_object_index==NONE);

	if (in_limbo && TEST_FLAG(object->object.flags, _object_connected_to_map_bit))
	{
		object_disconnect_from_map(object_index);
	}

	SET_FLAG(object->object.flags, _object_in_limbo_bit, in_limbo);

	if (!in_limbo && !TEST_FLAG(object->object.flags, _object_connected_to_map_bit) && objects_can_connect_to_map())
	{
		object_reconnect_to_map(object_index, NULL);
	}
}

bool object_visible_to_any_player(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);
	bool visible = false;

	if (TEST_FLAG(object_header->flags, _object_header_active_bit)
		&& TEST_FLAG(object->object.flags, _object_connected_to_map_bit)
		&& !TEST_FLAG(object->object.flags, _object_outside_of_map_bit))
	{
		unsigned long const *pvs = players_get_combined_pvs();
		object_cluster_iterator iterator;
		short cluster_index;

		for (cluster_index = object_get_first_cluster(&iterator, object_index); cluster_index != NONE; cluster_index = object_get_next_cluster(&iterator, object_index))
		{
			if (BIT_VECTOR_TEST_FLAG(pvs, cluster_index))
			{
				break;
			}
		}

		if (cluster_index != NONE)
		{
			real radius_squared = object->object.bounding_sphere_radius * object->object.bounding_sphere_radius;
			long player_index;

			for (player_index = data_next_index(player_data, NONE); player_index != NONE; player_index = data_next_index(player_data, player_index))
			{
				player_datum *player = player_get(player_index);

				if (player->unit_index != NONE)
				{
					real_point3d player_position;

					unit_get_head_position(player->unit_index, &player_position);

					if (distance_squared3d(&player_position, &object->object.bounding_sphere_center) < radius_squared)
					{
						visible = true;
						break;
					}
					else
					{
						unit_datum *unit = unit_get(player->unit_index);
						real sloppy_maximum_field_of_view = 0.78539816f;
						real_vector3d eye_to_point;
						real distance;

						vector_from_points3d(&player_position, &object->object.bounding_sphere_center, &eye_to_point);
						distance = normalize3d(&eye_to_point);

						if (dot_product3d(&eye_to_point, &unit->unit.desired_aiming_vector) > cosine(arctangent(object->object.bounding_sphere_radius, distance) + sloppy_maximum_field_of_view))
						{
							visible = true;
							break;
						}
					}
				}
			}
		}
	}

	return visible;
}

void garbage_collect_now(void)
{
	object_globals->force_garbage_collection = true;
	object_globals->garbage_collection_unsafe = false;
}

void garbage_collect_unsafe(void)
{
	object_globals->force_garbage_collection = true;
	object_globals->garbage_collection_unsafe = true;
}

void objects_information_get(objects_information *information)
{
	short absolute_index;
	object_header_datum *object_header;

	csmemset(information, 0, sizeof(*information));

	for (absolute_index = 0, object_header = (object_header_datum *)object_header_data->data; absolute_index < object_header_data->count; absolute_index++, object_header++)
	{
		if (object_header->identifier)
		{
			information->object_count += 1;
			if (TEST_FLAG(object_header->flags, _object_header_active_bit))
			{
				information->active_object_count += 1;
			}
		}
	}

	information->used_memory = 1.0f - (real)memory_pool_get_contiguous_free_size(object_memory_pool) / (real)OBJECT_MEMORY_POOL_SIZE;
}

void object_pvs_activate(long object_index)
{
	object_pvs_set_object(object_index);
}

void object_pvs_set_object(long object_index)
{
	if (object_index == NONE)
	{
		object_globals->pvs_activation_type = _pvs_activation_normal;
	}
	else
	{
		object_globals->pvs_activation_type = _pvs_activation_object;
		object_globals->pvs_activation.object_index = object_index;
	}
}

void object_pvs_set_camera_point(short camera_point_index)
{
	if (camera_point_index == NONE)
	{
		object_globals->pvs_activation_type = _pvs_activation_normal;
	}
	else
	{
		scenario_cutscene_camera_point *camera_point = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_camera_points, camera_point_index, scenario_cutscene_camera_point);
		location location;

		scenario_location_from_point(&location, &camera_point->position);
		if (location.cluster_index == NONE)
		{
			error(_error_silent, "object_pvs_set_camera_point: camera point %s is outside the map", camera_point->name);
			object_globals->pvs_activation_type = _pvs_activation_normal;
		}
		else
		{
			object_globals->pvs_activation_type = _pvs_activation_cluster;
			object_globals->pvs_activation.cluster_index = location.cluster_index;
		}
	}
}

void object_pvs_clear(void)
{
	object_globals->pvs_activation_type = _pvs_activation_normal;
}

short objects_get_activating_cluster_index(void)
{
	short cluster_index = NONE;

	switch (object_globals->pvs_activation_type)
	{
	case _pvs_activation_cluster:
		cluster_index = object_globals->pvs_activation.cluster_index;
		break;
	case _pvs_activation_object:
		if (object_try_and_get(object_globals->pvs_activation.object_index))
		{
			object_datum *parent_object = object_get(object_get_ultimate_parent(object_globals->pvs_activation.object_index));

			if (TEST_FLAG(parent_object->object.flags, _object_connected_to_map_bit) && parent_object->object.location.cluster_index != NONE)
			{
				match_assert(THIS_FILE, 2714, parent_object->object.location.cluster_index>=0 && parent_object->object.location.cluster_index<global_structure_bsp_get()->clusters.count);
				cluster_index = parent_object->object.location.cluster_index;
			}
		}
		else
		{
			object_pvs_clear();
		}
		break;
	}

	return cluster_index;
}

void object_definition_predict(long definition_index)
{
#ifndef TAG_BUILD
	if (definition_index != NONE)
	{
		predicted_resources_precache(&object_definition_get(definition_index)->object.predicted_resources);
	}
#endif
}

void object_predict(long object_index)
{
	while (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		object_definition_predict(object->definition_index);
		object_predict(object->object.first_child_object_index);
		object_index = object->object.next_object_index;
	}
}

void object_cinematic_lod(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		SET_FLAG(object_get(object_index)->object.flags, _object_cinematic_lod_bit, beautiful);
	}
}

void object_cinematic_collision(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		SET_FLAG(object_get(object_index)->object.flags, _object_cinematic_collision_bit, beautiful);
	}
}

void objects_paparazzi(void)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (TEST_FLAG(object->object.flags, _object_cinematic_lod_bit))
		{
			object_delete(iterator.get_index());
		}
	}
}

bool object_force_inside_bsp(long object_index, real_point3d const *known_good_point)
{
	object_datum *object = object_get(object_index);
	bool success = false;
	collision_result collision;

	collision_log_begin_user(THIS_FILE, 2812, _collision_user_objects);

	if (collision_test_line(0x800E9, known_good_point, &object->object.position, NONE, &collision)
		|| object->object.location.cluster_index == NONE)
	{
		if (collision.location.cluster_index != NONE)
		{
			object_translate(object_index, &collision.point, &collision.location);
			object_compute_node_matrices(object_index);
			success = true;
		}
	}
	else
	{
		success = true;
	}

	collision_log_end_user(THIS_FILE, 2834);

	return success;
}

static long object_header_new(s_data_array *data, long index, short size)
{
	long object_index = index == NONE ? datum_new(data) : datum_new_at_index(data, index);

	if (object_index != NONE)
	{
		object_header_datum *object_header = DATUM_GET(data, object_index, object_header_datum);

		if (memory_pool_block_allocate(object_memory_pool, (void **)&object_header->datum, size))
		{
			object_header->data_size = size;
			csmemset(object_header->datum, 0, size);
		}
		else
		{
			datum_delete(data, object_index);
			object_index = NONE;
		}
	}

	return object_index;
}

static void object_header_delete(s_data_array *data, long object_index)
{
	object_header_datum *object_header = DATUM_GET(data, object_index, object_header_datum);

	object_header->flags = 0;
	if (object_header->datum)
	{
		memory_pool_block_free(object_memory_pool, (void **)&object_header->datum);
		object_header->datum = NULL;
	}
	datum_delete(data, object_index);
}

#ifdef DEBUG
void *object_header_block_get(long object_index, object_header_block_reference *reference)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 2894, reference->offset>0);
	match_assert(THIS_FILE, 2895, reference->offset+reference->size<=object_header->data_size);

	return (byte *)object + reference->offset;
}
#endif

bool object_header_block_allocate(long object_index, short block_reference_offset, short size)
{
	object_header_datum *object_header = object_header_get(object_index);
	bool success = false;

	match_assert(THIS_FILE, 2910, size>=0);
	match_assert(THIS_FILE, 2911, object_header->data_size+size<=SHORT_MAX);
	match_assert(THIS_FILE, 2913, block_reference_offset>=0);
	match_assert(THIS_FILE, 2914, block_reference_offset+sizeof(struct object_header_block_reference)<=object_header->data_size);

	if (memory_pool_block_reallocate(object_memory_pool, (void **)&object_header->datum, object_header->data_size + size))
	{
		short original_size = object_header->data_size;
		object_header_block_reference *reference;

		object_header->data_size += size;
		reference = (object_header_block_reference *)((byte *)object_get(object_index) + block_reference_offset);
		reference->offset = original_size;
		reference->size = size;
		csmemset((byte *)object_header->datum + original_size, 0, size);
		success = true;
	}

	return success;
}

static bool object_update(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);
	bool awake = false;

	if (!TEST_FLAG(object_header->flags, _object_header_do_not_update_bit))
	{
		if (TEST_FLAG(object->object.flags, _object_garbage_bit))
		{
			object_globals->active_garbage_object_count += 1;
		}

		if (object->object.animation.m_interpolation_duration > 0.0f)
		{
			match_assert(THIS_FILE, 2956, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

			object->object.animation.m_interpolation_time += 1.0f;
			if (object->object.animation.m_interpolation_time >= object->object.animation.m_interpolation_duration)
			{
				object->object.animation.m_interpolation_duration = 0.0f;
			}
		}

		if (object_type_update(object_index))
		{
			awake = true;
		}

		if (TEST_FLAG(_object_mask_unit, object->object.type))
		{
			unit_action_update(object_index);
			unit_animation_update_navigators(object_index);
		}

		object_damage_update(object_index);
		object_type_export_function_values(object_index);

		if (!TEST_FLAG(object->object.flags, _object_do_not_recompute_node_matrices_bit))
		{
			object_compute_node_matrices(object_index);
		}

		object_compute_function_values(object_index);
		object_compute_change_colors(object_index);

		if (TEST_FLAG(object->object.flags, _object_dynamic_lighting_recompute_bit) && !TEST_FLAG(object->object.flags, _object_hidden_bit))
		{
			object_connect_lights(object_index, true, true);
		}

		if (object->object.first_child_object_index != NONE && object_update(object->object.first_child_object_index))
		{
			awake = true;
		}

		if (object->object.parent_object_index != NONE && object->object.next_object_index != NONE && object_update(object->object.next_object_index))
		{
			awake = true;
		}

		object_postprocess_node_matrices(object_index);
		awake = true;
	}
	else
	{
		awake = true;
	}

	havok_object_update(object_index);

	return awake;
}

void object_export_function_values(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short function_index;

	for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
	{
		if (object_definition->object.function_modes[function_index])
		{
			real value = 0.0f;

			switch (object_definition->object.function_modes[function_index])
			{
			case _object_function_recent_body_damage:
				value = object->object.current_body_damage;
				break;
			case _object_function_recent_shield_damage:
				value = object->object.current_shield_damage;
				break;
			case _object_function_body_vitality:
				value = object->object.body_vitality;
				break;
			case _object_function_shield_vitality:
				value = object->object.shield_vitality;
				if (value > 1.0f)
				{
					value = 1.0f;
				}
				break;
			case _object_function_random_constant:
				if (object->object.incoming_function_values[function_index] == 1.0f)
				{
					value = _real_random(get_global_random_seed_address(), THIS_FILE, 3065);
				}
				break;
			case _object_function_alive:
				value = TEST_FLAG(object->object.damage_flags, _object_dead_bit) ? 0.0f : 1.0f;
				break;
			case _object_function_compass:
				{
					real_matrix4x3 *node_matrix = object_get_node_matrix(object_index, 0);

					if (fabs(node_matrix->forward.k) < 0.995f)
					{
						real angle = arctangent(node_matrix->forward.i, node_matrix->forward.j);

						angle = signed_angular_difference(global_scenario_get()->local_north, angle);
						value = 0.15915494f * angle + 0.5f;
						value = PIN(value, 0.0f, 1.0f);
					}
					else
					{
						value = object->object.incoming_function_values[function_index];
					}
				}
				break;
			default:
				{
					real const region_damage_scale = 1.0f / 255.0f;
					short region_index = object_definition->object.function_modes[function_index] - _object_function_first_region_damage;

					match_assert(THIS_FILE, 3097, region_index>=0 && region_index<MAXIMUM_REGIONS_PER_MODEL);
					value = object->object.region_damage[region_index] * region_damage_scale;
				}
				break;
			}

			object->object.incoming_function_values[function_index] = value;
		}
	}
}

void object_compute_node_matrices_recursive(long object_index)
{
	object_datum *object = object_get(object_index);

	object_compute_node_matrices(object_index);

	for (object_index = object->object.first_child_object_index; object_index != NONE; object_index = object->object.next_object_index)
	{
		object = object_get(object_index);
		object_compute_node_matrices_recursive(object_index);
	}
}

void object_compute_node_matrices(long object_index)
{
	static profile_section profile_section_object_compute_node_matrices = { "object_compute_node_matrices", NONE, true };
	static profile_section profile_section_ocnm_base_animation = { "ocnm_base_animation", NONE, true };
	static profile_section profile_section_ocnm_overlay_animation = { "ocnm_overlay_animation", NONE, true };
	static profile_section profile_section_ocnm_type_preprocess = { "ocnm_type_preprocess", NONE, true };
	static profile_section profile_section_ocnm_interpolate = { "ocnm_interpolate", NONE, true };
	static profile_section profile_section_ocnm_root_setup = { "ocnm_root_setup", NONE, true };
	static profile_section profile_section_ocnm_convert_q_to_m = { "ocnm_convert_q_to_m", NONE, true };
	static profile_section profile_section_ocnm_reconnect = { "ocnm_reconnect", NONE, true };

	profile_enter(profile_section_object_compute_node_matrices);
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = object_definition_get(object->definition_index);
		bool computed = false;
		real_orientation cannot_interpolate_node_orientations_storage[MAXIMUM_NODES_PER_MODEL];
		real_orientation *node_orientations;
		real_matrix4x3 *node_matrices;

		static c_object_type_profile_section ocnm("ocnm_");
		ocnm.start(object->object.type);

		node_matrices = (real_matrix4x3 *)object_header_block_get(object_index, &object->object.node_matrices);
		if (TEST_FLAG(_object_mask_cannot_interpolate, object->object.type))
		{
			node_orientations = cannot_interpolate_node_orientations_storage;
		}
		else
		{
			node_orientations = (real_orientation *)object_header_block_get(object_index, &object->object.node_orientations);
		}

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

			if (model_definition->render_model.index != NONE)
			{
				render_model_definition *render_model = render_model_definition_get(model_definition->render_model.index);
				physics_definition *physics = model_definition->physics.index != NONE ? physics_definition_get(model_definition->physics.index) : NULL;
				real_matrix4x3 *parent_node_matrix = object->object.parent_object_index == NONE ? NULL : object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
				bool world_relative = false;

				static c_object_type_profile_section ocnm_type_base("ocnm_type_base_");
				ocnm_type_base.start(object->object.type);
				profile_enter(profile_section_ocnm_base_animation);

				if (object->object.animation.valid_impulse())
				{
					animation const *animation = object->object.animation.get_animation();

					if (animation)
					{
						short frame_index;

						if (TEST_FLAG(object->object.flags, _object_animates_automatically_bit) && animation->frame_count > 0)
						{
							frame_index = (short)((object_index + game_time_get()) % (unsigned long)animation->frame_count);
							match_assert(THIS_FILE, 3185, frame_index>=0);
						}
						else
						{
							frame_index = (short)object->object.animation.get_frame_index();
						}

						object->object.animation.set_frame_time((real)frame_index);
						world_relative = TEST_FLAG(object->object.animation.get_animation()->flags, _animation_world_relative_bit);
						object->object.animation.get_node_orientations(render_model, 1.0f, node_orientations);
					}
				}
				else
				{
					model_get_node_orientations(render_model, node_orientations);
				}

				profile_exit(profile_section_ocnm_base_animation);
				ocnm_type_base.stop(object->object.type);

				static c_object_type_profile_section ocnm_overlay("ocnm_overlay_");
				ocnm_overlay.start(object->object.type);
				profile_enter(profile_section_ocnm_overlay_animation);

				if (object->object.animation.valid_graph())
				{
					short overlay_index;
					c_animation2_rig_definition *rig;

					object->object.animation.get_graph_classes(NULL, &rig);

					for (overlay_index = 0; overlay_index < rig->m_fulltime_parallel_impulse_list.m_elements.count; overlay_index++)
					{
						c_animation2_impulse_navigator impulse_navigator;

						impulse_navigator.reset();
						impulse_navigator.set_impulse(&object->object.animation, NULL, *rig->m_fulltime_parallel_impulse_list.get_element(overlay_index));

						if (impulse_navigator.valid())
						{
							c_animation2_impulse_definition *impulse = impulse_navigator.get_impulse(&object->object.animation);

							if (TEST_FLAG(impulse->m_flags, _impulse_function_extension_bit) && impulse->m_object_function_index < object_definition->object.functions.count)
							{
								object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&object_definition->object.functions, impulse->m_object_function_index, object_function_definition);
								animation const *overlay_animation = impulse_navigator.get_animation(&object->object.animation);
								real overlay_value = object->object.outgoing_function_values[impulse->m_object_function_index];
								real animation_time = TEST_FLAG(function->flags, _object_function_additive_bit) ? overlay_animation->frame_count * overlay_value : (overlay_animation->frame_count - 1) * overlay_value;

								impulse_navigator.set_frame_time(animation_time);
								impulse_navigator.get_node_orientations(&object->object.animation, render_model, 1.0f, node_orientations);
							}
						}
					}
				}

				profile_exit(profile_section_ocnm_overlay_animation);
				ocnm_overlay.stop(object->object.type);

				if (object->object.scale > 0.0f)
				{
					node_orientations[0].scale *= object->object.scale;
					node_orientations[0].translation.x *= object->object.scale;
					node_orientations[0].translation.y *= object->object.scale;
					node_orientations[0].translation.z *= object->object.scale;
				}

				static c_object_type_profile_section ocnm_type_preproc("ocnm_type_preproc_");
				ocnm_type_preproc.start(object->object.type);
				profile_enter(profile_section_ocnm_type_preprocess);

				if (object->object.animation.valid_graph())
				{
					object_type_preprocess_node_orientations(object_index, node_orientations);
				}

				profile_exit(profile_section_ocnm_type_preprocess);
				ocnm_type_preproc.stop(object->object.type);

				static c_object_type_profile_section ocnm_lerp("ocnm_lerp_");
				ocnm_lerp.start(object->object.type);
				profile_enter(profile_section_ocnm_interpolate);

				if (object->object.animation.m_interpolation_duration > 0.0f)
				{
					match_assert(THIS_FILE, 3288, !TEST_FLAG(_object_mask_cannot_interpolate, object->object.type));

					interpolate_node_orientations(
						(short)render_model->nodes.count,
						(real_orientation *)object_header_block_get(object_index, &object->object.original_node_orientations),
						node_orientations,
						(short)object->object.animation.m_interpolation_time,
						(short)object->object.animation.m_interpolation_duration);
				}

				profile_exit(profile_section_ocnm_interpolate);
				ocnm_lerp.stop(object->object.type);

				if (!world_relative)
				{
					match_vassert(THIS_FILE, 3299, valid_real_point3d(&object->object.position),
						csprintf(temporary, "%s had a bad position before compute_node_matrices (%f,%f,%f)",
							tag_get_name(object->definition_index),
							object->object.position.x,
							object->object.position.y,
							object->object.position.z));
					match_vassert(THIS_FILE, 3300, valid_real_vector3d_axes2(&object->object.forward, &object->object.up),
						csprintf(temporary, "%s had a bad forward and up before compute_node_matrices (%f,%f,%f)x(%f,%f,%f)",
							tag_get_name(object->definition_index),
							object->object.forward.i,
							object->object.forward.j,
							object->object.forward.k,
							object->object.up.i,
							object->object.up.j,
							object->object.up.k));
				}

				if (render_model->nodes.count == 0)
				{
					csmemset(node_orientations, 0, sizeof(*node_orientations));
				}

				static c_object_type_profile_section ocnm_root("ocnm_root_");
				ocnm_root.start(object->object.type);
				profile_enter(profile_section_ocnm_root_setup);
				{
					short node_index = 0;
					real_matrix4x3 node_matrix;

					matrix4x3_from_orientation(&node_matrix, &node_orientations[node_index]);

					if (!world_relative)
					{
						real_matrix4x3 object_translation_matrix;
						real_matrix4x3 object_rotation_matrix;

						matrix4x3_translation(&object_translation_matrix, &object->object.position);
						matrix4x3_rotation_from_vectors(&object_rotation_matrix, &object->object.forward, &object->object.up);

						if (TEST_FLAG(object->object.flags, _object_mirrored_bit))
						{
							object_rotation_matrix.left.i = -object_rotation_matrix.left.i;
							object_rotation_matrix.left.j = -object_rotation_matrix.left.j;
							object_rotation_matrix.left.k = -object_rotation_matrix.left.k;
						}

						if (physics)
						{
							real_point3d center;
							real_matrix4x3 center_matrix;

							set_real_point3d(&center, -physics->center_of_mass.x, -physics->center_of_mass.y, -physics->center_of_mass.z);
							matrix4x3_translation(&center_matrix, &center);
							matrix4x3_multiply(&object_rotation_matrix, &center_matrix, &object_rotation_matrix);
						}

						{
							real_matrix4x3 offset_matrix;

							matrix4x3_translation(&offset_matrix, &object_definition->object.origin_offset);
							matrix4x3_multiply(&object_rotation_matrix, &offset_matrix, &object_rotation_matrix);
						}

						if (parent_node_matrix)
						{
							real_matrix4x3 parent_node_matrix_no_scale_no_mirror;

							if (parent_node_matrix->scale != 1.0f)
							{
								object_translation_matrix.position.x *= parent_node_matrix->scale;
								object_translation_matrix.position.y *= parent_node_matrix->scale;
								object_translation_matrix.position.z *= parent_node_matrix->scale;

								parent_node_matrix_no_scale_no_mirror = *parent_node_matrix;
								parent_node_matrix = &parent_node_matrix_no_scale_no_mirror;
								parent_node_matrix->scale = 1.0f;
							}

							if (TEST_FLAG(object_get(object->object.parent_object_index)->object.flags, _object_mirrored_bit))
							{
								if (parent_node_matrix != &parent_node_matrix_no_scale_no_mirror)
								{
									parent_node_matrix_no_scale_no_mirror = *parent_node_matrix;
									parent_node_matrix = &parent_node_matrix_no_scale_no_mirror;
								}

								negate_vector3d(&parent_node_matrix->left, &parent_node_matrix->left);
							}

							match_assert_valid_real_matrix4x3_named(THIS_FILE, 3378, parent_node_matrix,
								csprintf(temporary, "%s as parent node of %s", tag_get_name(object_get(object->object.parent_object_index)->definition_index), tag_get_name(object->definition_index)));

							matrix4x3_multiply(parent_node_matrix, &object_translation_matrix, &node_matrices[node_index]);
							matrix4x3_multiply(&node_matrices[node_index], &object_rotation_matrix, &node_matrices[node_index]);
							matrix4x3_multiply(&node_matrices[node_index], &node_matrix, &node_matrices[node_index]);
						}
						else
						{
							matrix4x3_multiply(&object_translation_matrix, &object_rotation_matrix, &node_matrices[node_index]);
							matrix4x3_multiply(&node_matrices[node_index], &node_matrix, &node_matrices[node_index]);
						}
					}
					else
					{
						node_matrices[node_index] = node_matrix;
					}

					if (!valid_real_matrix4x3(&node_matrices[node_index]))
					{
						error(_error_silent, "object_compute_node_matrices FAILURE on root node of %s", tag_get_name(object->definition_index));
						error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f",
							object->object.position.x,
							object->object.position.y,
							object->object.position.z,
							object->object.forward.i,
							object->object.forward.j,
							object->object.forward.k,
							object->object.up.i,
							object->object.up.j,
							object->object.up.k);

						if (physics)
						{
							error(_error_silent, "  center-of-mass translation %f %f %f", -physics->center_of_mass.x, -physics->center_of_mass.y, -physics->center_of_mass.z);
						}
						error(_error_silent, "  origin-offset %f %f %f", object_definition->object.origin_offset.x, object_definition->object.origin_offset.y, object_definition->object.origin_offset.z);

						if (parent_node_matrix)
						{
							error(_error_silent, "  parent-node matrix fwd  %f %f %f", parent_node_matrix->forward.i, parent_node_matrix->forward.j, parent_node_matrix->forward.k);
							error(_error_silent, "                     left %f %f %f", parent_node_matrix->left.i, parent_node_matrix->left.j, parent_node_matrix->left.k);
							error(_error_silent, "                     up   %f %f %f", parent_node_matrix->up.i, parent_node_matrix->up.j, parent_node_matrix->up.k);
							error(_error_silent, "                     posn %f %f %f", parent_node_matrix->position.x, parent_node_matrix->position.y, parent_node_matrix->position.z);
							error(_error_silent, "                     scale (jason's ugly secret) %f", parent_node_matrix->scale);
						}
						else
						{
							error(_error_silent, "  no parent node");
						}

						error(_error_silent, "");
						error(_error_silent, "computed matrix fwd  %f %f %f", node_matrices[node_index].forward.i, node_matrices[node_index].forward.j, node_matrices[node_index].forward.k);
						error(_error_silent, "                left %f %f %f", node_matrices[node_index].left.i, node_matrices[node_index].left.j, node_matrices[node_index].left.k);
						error(_error_silent, "                up   %f %f %f", node_matrices[node_index].up.i, node_matrices[node_index].up.j, node_matrices[node_index].up.k);
						error(_error_silent, "                posn %f %f %f", node_matrices[node_index].position.x, node_matrices[node_index].position.y, node_matrices[node_index].position.z);
						error(_error_silent, "                scale %f", node_matrices[node_index].scale);

						match_assert_valid_real_matrix4x3_named(THIS_FILE, 3427, &node_matrices[node_index], "object_compute_node_matrices root node matrix");
					}
				}
				profile_exit(profile_section_ocnm_root_setup);
				ocnm_root.stop(object->object.type);

				static c_object_type_profile_section ocnm_q_to_m("ocnm_q_to_m_");
				ocnm_q_to_m.start(object->object.type);
				profile_enter(profile_section_ocnm_convert_q_to_m);

				if (render_model->nodes.count)
				{
					short node_stack[MAXIMUM_NODES_PER_MODEL];
					short stack_index = 0;
					short node_count = 1;

					node_stack[0] = 0;

					while (stack_index != node_count)
					{
						short node_index = node_stack[stack_index++];
						render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

						if (node_index != 0)
						{
							matrix4x3_from_orientation(&node_matrices[node_index], &node_orientations[node_index]);
							match_assert(THIS_FILE, 3456, node->parent_node_index!=NONE);
							matrix4x3_multiply(&node_matrices[node->parent_node_index], &node_matrices[node_index], &node_matrices[node_index]);
						}

						if (node->next_sibling_node_index != NONE)
						{
							node_stack[node_count++] = node->next_sibling_node_index;
						}

						if (node->first_child_node_index != NONE)
						{
							node_stack[node_count++] = node->first_child_node_index;
						}
					}
				}

				profile_exit(profile_section_ocnm_convert_q_to_m);
				ocnm_q_to_m.stop(object->object.type);

				computed = true;
			}
		}

		if (!computed)
		{
			node_matrices[0].scale = 1.0f;
			node_matrices[0].forward = object->object.forward;
			node_matrices[0].up = object->object.up;
			cross_product3d(&node_matrices[0].up, &node_matrices[0].forward, &node_matrices[0].left);
			node_matrices[0].position = object->object.position;
		}

		static c_object_type_profile_section ocnm_reconnect("ocnm_reconnect_");
		ocnm_reconnect.start(object->object.type);
		profile_enter(profile_section_ocnm_reconnect);
		{
			real_point3d bounding_sphere_center;
			bool needs_reconnect;

			matrix4x3_transform_point(node_matrices, &object_definition->object.bounding_offset, &bounding_sphere_center);
			object->object.bounding_sphere_radius = object_definition->object.bounding_radius;
			if (object->object.scale > 0.0f)
			{
				object->object.bounding_sphere_radius *= object->object.scale;
			}

			needs_reconnect = true;
			needs_reconnect &= TEST_FLAG(object->object.flags, _object_connected_to_map_bit);
			needs_reconnect &= TEST_FLAG(object->object.flags, _object_reconnect_when_moved_bit);
			needs_reconnect &= distance_squared3d(&bounding_sphere_center, &object->object.bounding_sphere_center) > 0.0f;
			needs_reconnect &= object->object.parent_object_index == NONE;

			if (needs_reconnect)
			{
				object_disconnect_from_map(object_index);
			}

			object->object.bounding_sphere_center = bounding_sphere_center;

			if (needs_reconnect)
			{
				object_reconnect_to_map(object_index, NULL);
			}
		}
		profile_exit(profile_section_ocnm_reconnect);
		ocnm_reconnect.stop(object->object.type);

		ocnm.stop(object->object.type);
	}
	profile_exit(profile_section_object_compute_node_matrices);
}

static void object_postprocess_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model_definition = model_definition_get(object_definition->object.model.index);

		if (model_definition->render_model.index != NONE && model_definition->animation_graph.index != NONE)
		{
			real_matrix4x3 *node_matrices = (real_matrix4x3 *)object_header_block_get(object_index, &object->object.node_matrices);

			object_type_postprocess_node_matrices(object_index, node_matrices);
		}
	}
}

static void object_choose_random_change_colors(long object_index, real_rgb_color *placement_change_colors)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short change_color_index;

	for (change_color_index = 0; change_color_index < NUMBER_OF_OBJECT_CHANGE_COLORS; change_color_index++)
	{
		object->object.base_change_colors[change_color_index] = placement_change_colors[change_color_index];

		if (change_color_index < object_definition->object.change_colors.count)
		{
			object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&object_definition->object.change_colors, change_color_index, object_change_color_definition);
			real random_weight = fmod(
				fabs(
					object->object.position.x * 315.89313f +
					object->object.position.y * 587.12946f +
					object->object.position.z * 744.12415f +
					change_color_index * 431.12894f),
				1.0f);
			short permutation_index;

			for (permutation_index = 0; permutation_index < change_color->permutations.count; permutation_index++)
			{
				object_change_color_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&change_color->permutations, permutation_index, object_change_color_permutation);

				if (random_weight <= permutation->weight)
				{
					rgb_colors_interpolate(
						&object->object.base_change_colors[change_color_index],
						FLAG(0),
						&permutation->color_lower_bound,
						&permutation->color_upper_bound,
						fmod(fabs(object->object.position.y) + change_color_index * 0.71211f, 1.0f));
					break;
				}
			}
		}

		object->object.outgoing_change_colors[change_color_index].red = PIN(object->object.base_change_colors[change_color_index].red, 0.0f, 1.0f);
		object->object.outgoing_change_colors[change_color_index].green = PIN(object->object.base_change_colors[change_color_index].green, 0.0f, 1.0f);
		object->object.outgoing_change_colors[change_color_index].blue = PIN(object->object.base_change_colors[change_color_index].blue, 0.0f, 1.0f);
	}
}

static void object_add_to_list(long *first_object_reference, long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.next_object_index = *first_object_reference;
	*first_object_reference = object_index;
}

static void object_remove_from_list(long *first_object_reference, long object_index)
{
	while (*first_object_reference != NONE)
	{
		object_datum *object = object_get(*first_object_reference);

		if (*first_object_reference == object_index)
		{
			*first_object_reference = object->object.next_object_index;
			object->object.next_object_index = NONE;
			break;
		}

		first_object_reference = &object->object.next_object_index;
		match_assert(THIS_FILE, 3617, *first_object_reference!=NONE);
	}
}

static void object_delete_recursive(long object_index, bool delete_siblings)
{
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		object_set_garbage(object_index, false);
	}

	object_deleted_procs_call(object_index);

	if (object->object.first_child_object_index != NONE)
	{
		object_delete_recursive(object->object.first_child_object_index, true);
	}

	if (delete_siblings && object->object.next_object_index != NONE)
	{
		object_delete_recursive(object->object.next_object_index, true);
	}

	object_deactivate(object_index);
	havok_object_delete(object_index);
	object_delete_attachments(object_index);

	if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit))
	{
		object_disconnect_from_map(object_index);
	}

	object_type_delete(object_index);
	object_header_delete(object_header_data, object_index);
}

static void object_create_attachments(long object_index)
{
	widgets_new(object_index);
	attachments_new(object_index);
}

static void object_delete_attachments(long object_index)
{
	widgets_delete(object_index);
	attachments_delete(object_index);
}

static void object_compute_change_colors(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);

	if (TEST_FLAG(object_definition->object.runtime_flags, _object_runtime_scaled_change_colors_bit))
	{
		short change_color_index;

		for (change_color_index = 0; change_color_index < object_definition->object.change_colors.count; change_color_index++)
		{
			object_change_color_definition *change_color = TAG_BLOCK_GET_ELEMENT(&object_definition->object.change_colors, change_color_index, object_change_color_definition);

			if (change_color->scaled_by)
			{
				rgb_colors_interpolate(
					&object->object.outgoing_change_colors[change_color_index],
					change_color->scale_flags,
					&change_color->color_lower_bound,
					&change_color->color_upper_bound,
					OBJECT_INCOMING_FUNCTION_GET_VALUE(object, change_color->scaled_by));
			}

			if (change_color->darken_by)
			{
				real scale = OBJECT_INCOMING_FUNCTION_GET_VALUE(object, change_color->darken_by);

				object->object.outgoing_change_colors[change_color_index].red *= scale;
				object->object.outgoing_change_colors[change_color_index].green *= scale;
				object->object.outgoing_change_colors[change_color_index].blue *= scale;
			}

			object->object.outgoing_change_colors[change_color_index].red = PIN(object->object.outgoing_change_colors[change_color_index].red, 0.0f, 1.0f);
			object->object.outgoing_change_colors[change_color_index].green = PIN(object->object.outgoing_change_colors[change_color_index].green, 0.0f, 1.0f);
			object->object.outgoing_change_colors[change_color_index].blue = PIN(object->object.outgoing_change_colors[change_color_index].blue, 0.0f, 1.0f);
		}
	}
}

static void object_compute_function_values(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short function_index;
	long time_in_ticks = game_time_get() + DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index) * 57;
	real time = time_in_ticks * (1.0f / 30.0f);

	for (function_index = 0; function_index < object_definition->object.functions.count; function_index++)
	{
		object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&object_definition->object.functions, function_index, object_function_definition);
		bool function_is_active = true;
		real period = function->runtime_one_over_period;
		real value;

		if (function->scale_period_by_function_index)
		{
			real scale = OBJECT_INCOMING_FUNCTION_GET_VALUE(object, function->scale_period_by_function_index);

			if (scale > 0.0f)
			{
				period /= scale;
			}
		}

		value = periodic_function_evaluate(function->function_type, time * period);

		if (function->scale_function_by_function_index)
		{
			value *= OBJECT_INCOMING_FUNCTION_GET_VALUE(object, function->scale_function_by_function_index);
		}

		if (TEST_FLAG(function->flags, _object_function_invert_bit))
		{
			value = 1.0f - value;
		}

		if (function->wobble_magnitude != 0.0f)
		{
			value += 2.0f * function->wobble_magnitude * (periodic_function_evaluate(function->wobble_function_type, time * function->wobble_period) - 0.5f);
		}

		if (function->square_wave_threshold != 0.0f)
		{
			value = value > function->square_wave_threshold ? 1.0f : 0.0f;
		}

		if (function->step_count > 1)
		{
			value = floor(function->step_count * value) * function->runtime_reciprocal_step_count;
		}

		if (function->runtime_reciprocal_sawtooth_count > 0.0f)
		{
			value = fmod(value, function->runtime_reciprocal_sawtooth_count);
		}

		if (function->add_function_index)
		{
			value += OBJECT_INCOMING_FUNCTION_GET_VALUE(object, function->add_function_index);
			if (value > 1.0f)
			{
				value = 1.0f;
			}
		}

		if (function->scale_result_by_function_index)
		{
			value *= OBJECT_INCOMING_FUNCTION_GET_VALUE(object, function->scale_result_by_function_index);
		}

		value = transition_function_evaluate(function->map_result_to_transition_function, value);

		if (function->scale_by > 0.0f)
		{
			value *= function->scale_by;
		}

		if (function->bounds_mode == _object_function_scale_to_fit_bounds)
		{
			value = (function->upper_bound - function->lower_bound) * value + function->lower_bound;
			if (value <= function->lower_bound + _real_epsilon)
			{
				function_is_active = TEST_FLAG(function->flags, _object_function_always_active_bit);
			}
		}
		else
		{
			if (value <= function->lower_bound + _real_epsilon)
			{
				value = function->lower_bound;
				function_is_active = TEST_FLAG(function->flags, _object_function_always_active_bit);
			}

			if (value > function->upper_bound)
			{
				value = function->upper_bound;
			}

			if (function->bounds_mode == _object_function_clip_to_bounds_and_normalize)
			{
				value = (value - function->lower_bound) * function->runtime_reciprocal_bounds_range;
			}
		}

		if (function->turn_off_with_function_index != NONE && !TEST_FLAG(object->object.functions_active_flags, function->turn_off_with_function_index))
		{
			function_is_active = false;
		}

		if (TEST_FLAG(function->flags, _object_function_additive_bit))
		{
			value = fmod(value + object->object.outgoing_function_values[function_index], 1.0f);
		}

		object->object.outgoing_function_values[function_index] = value;
		SET_FLAG(object->object.functions_active_flags, function_index, function_is_active);
	}
}

void object_scripting_set_collideable(long object_index, bool collideable)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		SET_FLAG(object->object.flags, _object_no_collisions_bit, !collideable);
	}
}

void object_scripting_set_shield_effect(long object_index, real shield_value, real shield_time)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (shield_value == 0.0f && shield_time == 0.0f)
		{
			SET_FLAG(object->object.damage_flags, _object_shield_damage_scripted_bit, false);
			object->object.current_shield_damage = 0.0f;
			object->object.recent_shield_damage = 0.0f;
			object->object.shield_damage_decay_timer = NONE;
		}
		else
		{
			object->object.shield_damage_decay_timer = real_to_long_round(shield_time * 30.0f);
			if ((real)object->object.shield_damage_decay_timer == 0.0f)
			{
				object->object.current_shield_damage = shield_value;
				object->object.recent_shield_damage = 0.0f;
			}
			else
			{
				object->object.recent_shield_damage = (shield_value - object->object.current_shield_damage) / object->object.shield_damage_decay_timer;
			}
			SET_FLAG(object->object.damage_flags, _object_shield_damage_scripted_bit, true);
		}
	}
}

void objects_scripting_set_scale(long object_index, real scale, short interpolation_frame_count)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		long child_object_index = object->object.first_child_object_index;

		object_set_scale(object_index, scale, interpolation_frame_count);

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			objects_scripting_set_scale(child_object_index, scale, interpolation_frame_count);
			child_object_index = child_object->object.next_object_index;
		}
	}
}

void objects_scripting_attach(long parent_object_index, char const *parent_marker_name, long child_object_index, char const *child_marker_name)
{
	if (parent_object_index != NONE && child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);

		if (child_object->object.parent_object_index == NONE)
		{
			object_attach_to_marker(parent_object_index, string_id_exists(parent_marker_name), child_object_index, string_id_exists(child_marker_name));
		}
	}
}

void objects_scripting_detach(long parent_object_index, long child_object_index)
{
	if (parent_object_index != NONE && child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);

		if (child_object->object.parent_object_index == parent_object_index)
		{
			object_detach(child_object_index);
		}
	}
}

void object_scripting_set_velocity(long object_index, real i)
{
	object_scripting_set_velocity2(object_index, i, 0.0f, 0.0f);
}

void object_scripting_set_velocity2(long object_index, real i, real j, real k)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		real_vector3d forward;
		real_vector3d left;
		real_vector3d up;

		cross_product3d(&object->object.up, &object->object.forward, &left);
		scale_vector3d(&object->object.forward, i / 30.0f, &forward);
		scale_vector3d(&left, j / 30.0f, &left);
		scale_vector3d(&object->object.up, k / 30.0f, &up);
		add_vectors3d(&forward, &left, &object->object.translational_velocity);
		add_vectors3d(&object->object.translational_velocity, &up, &object->object.translational_velocity);
		SET_FLAG(object->object.flags, _object_at_rest_bit, false);
	}
}

bool object_is_or_contains_player(long object_index)
{
	object_datum *object = object_get(object_index);
	bool result = false;

	result = player_index_from_unit_index(object_index) != NONE;

	if (!result)
	{
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (object_is_or_contains_player(child_object_index))
			{
				result = true;
				break;
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	if (!result)
	{
		long parent_object_index = object->object.parent_object_index;

		while (parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(parent_object_index);

			if (player_index_from_unit_index(parent_object_index) != NONE)
			{
				result = true;
				break;
			}

			parent_object_index = parent_object->object.parent_object_index;
		}
	}

	if (!result && TEST_FLAG(_object_mask_item, object->object.type))
	{
		item_datum *item = (item_datum *)object;

		if (TEST_FLAG(item->item.flags, _item_belongs_to_player_bit))
		{
			result = true;
		}
	}

	return result;
}

void object_marker_begin(void)
{
	match_assert(THIS_FILE, 4058, !object_globals->object_marker_initialized);

	/* one for the low word and one for the high word */
	global_object_marker_combined += 0x10001;
	global_object_marker_primary = global_object_marker_combined & 0x0000FFFF;
	global_object_marker_secondary = global_object_marker_combined & 0xFFFF0000;
	object_globals->object_marker_initialized = true;
}

void object_marker_end(void)
{
	match_assert(THIS_FILE, 4073, object_globals->object_marker_initialized);

	object_globals->object_marker_initialized = false;
}

bool object_unmarked_function_secondary(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4085, object_globals->object_marker_initialized);

	if ((object->object.magic_number & 0xFFFF0000) != global_object_marker_secondary)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool object_mark_function_secondary(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4102, object_globals->object_marker_initialized);

	if ((object->object.magic_number & 0xFFFF0000) != global_object_marker_secondary)
	{
		object->object.magic_number = (object->object.magic_number & 0x0000FFFF) | global_object_marker_secondary;
		return true;
	}
	else
	{
		return false;
	}
}

bool object_unmarked_function(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4121, object_globals->object_marker_initialized);

	if ((object->object.magic_number & 0x0000FFFF) != global_object_marker_primary)
	{
		return true;
	}
	else
	{
		return false;
	}
}

bool object_mark_function(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4138, object_globals->object_marker_initialized);

	if ((object->object.magic_number & 0x0000FFFF) != global_object_marker_primary)
	{
		object->object.magic_number = (object->object.magic_number & 0xFFFF0000) | global_object_marker_primary;
		return true;
	}
	else
	{
		return false;
	}
}

void object_render_debug(long object_index)
{
	bool is_first_person_object;

	render_object_should_be_visible(object_index, &is_first_person_object);

	if (!is_first_person_object)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = object_definition_get(object->definition_index);
		s_model_definition *model_definition = object_definition->object.model.index != NONE ? model_definition_get(object_definition->object.model.index) : NULL;

		if (debug_objects_root_node)
		{
			OLD_render_debug_matrix(true, object_get_node_matrix(object_index, 0), object->object.bounding_sphere_radius);
		}

		if (debug_objects_names)
		{
			char string[512] = "";

			if (object_definition->object.model.index != NONE)
			{
				strncat(string, object_definition->object.model.name, sizeof(string));
				strncat(string, "|n", sizeof(string));
			}

			if (object->object.name_index != NONE)
			{
				scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, object->object.name_index, scenario_object_name);

				strncat(string, object_name->name, sizeof(string));
			}

			if (strlen(string) > 0)
			{
				real_point3d origin;

				object_get_origin(object_index, &origin);
				OLD_render_debug_string_at_point(&origin, string, global_real_argb_purple);
			}
		}

		if (debug_objects_position_velocity)
		{
			real_matrix4x3 world_matrix;
			real_vector3d velocity;

			object_get_world_matrix(object_index, &world_matrix);
			object_get_velocities(object_index, &velocity, NULL);
			OLD_render_debug_string_at_point(&world_matrix.position, tag_name_strip_path(object_definition->object.model.name), global_real_argb_orange);
			OLD_render_debug_matrix(true, &world_matrix, object->object.bounding_sphere_radius);
			OLD_render_debug_vector(true, &world_matrix.position, &velocity, 1.0f, global_real_argb_yellow);
		}

		if (debug_objects_functions)
		{
			char string[512];
			real_point3d string_origin;
			long function_index;

			string[0] = '\0';
			for (function_index = 0; function_index < NUMBER_OF_INCOMING_OBJECT_FUNCTIONS; function_index++)
			{
				csnzappendf(string, sizeof(string), "%c: %.2f", 'A' + function_index, object->object.incoming_function_values[function_index]);
				if (TEST_FLAG(object->object.functions_active_flags, function_index))
				{
					csnzappendf(string, sizeof(string), ", %.2f", object->object.outgoing_function_values[function_index]);
				}
				csstrnzcat(string, "|n", sizeof(string));
			}

			object_get_origin(object_index, &string_origin);
			OLD_render_debug_string_at_point(&string_origin, string, global_real_argb_green);
		}

		if (debug_objects_bounding_spheres && model_definition && (model_definition->render_model.index != NONE || model_definition->collision_model.index != NONE))
		{
			real_argb_color const *color;

			if (object->object.bounding_sphere_radius <= 0.0f)
			{
				color = global_real_argb_red;
			}
			else if (TEST_FLAG(object_header_get(object_index)->flags, _object_header_active_bit))
			{
				color = global_real_argb_yellow;
			}
			else if (TEST_FLAG(object->object.flags, _object_outside_of_map_bit))
			{
				color = global_real_argb_orange;
			}
			else
			{
				color = global_real_argb_blue;
			}

			OLD_render_debug_sphere(true, &object->object.bounding_sphere_center, object->object.bounding_sphere_radius > 0.0f ? object->object.bounding_sphere_radius : 1.0f, color);
		}

		if (debug_objects_collision_models)
		{
			collision_model_instance instance;

			if (collision_model_instance_new(&instance, object_index))
			{
				render_debug_collision_model(&instance);
			}
		}

		if (debug_objects_render_models)
		{
			OLD_render_debug_box_outline(true, &object->object.bounds, global_real_argb_pink);
		}

		if (debug_objects_physics)
		{
			physics_instance instance;

			if (physics_instance_new(&instance, object_index))
			{
				render_debug_physics(&instance);
			}
		}

		if (debug_objects_physics_models)
		{
			s_physics_model_instance instance;

			if (physics_model_instance_new(&instance, object_index))
			{
				render_debug_physics_model(&instance);
			}
		}

		if (debug_objects_pathfinding_spheres
			&& !TEST_FLAG(object->object.flags, _object_hidden_bit)
			&& !TEST_FLAG(object->object.damage_flags, _object_dead_bit)
			&& (object->object.type != _object_type_machine
				|| (TEST_FLAG(((machine_definition *)object_definition)->machine.flags, _machine_is_pathfinding_obstacle_bit)
					&& (!TEST_FLAG(((machine_definition *)object_definition)->machine.flags, _machine_is_not_pathfinding_obstacle_when_open_bit)
						|| ((machine_datum *)object)->device.position != 1.0f)))
			&& model_definition
			&& model_definition->collision_model.index != NONE)
		{
			collision_model_definition *collision_model = collision_model_definition_get(model_definition->collision_model.index);
			real_matrix4x3 world_matrix;
			short sphere_index;

			object_get_world_matrix(object_index, &world_matrix);

			for (sphere_index = 0; sphere_index < collision_model->pathfinding_spheres.count; sphere_index++)
			{
				collision_model_pathfinding_sphere *sphere = TAG_BLOCK_GET_ELEMENT(&collision_model->pathfinding_spheres, sphere_index, collision_model_pathfinding_sphere);
				real_point3d center;
				real radius;

				if (sphere->node_index != NONE)
				{
					real_matrix4x3 *node_matrix = object_get_node_matrix(object_index, sphere->node_index);

					matrix4x3_transform_point(node_matrix, &sphere->center, &center);
					radius = node_matrix->scale * sphere->radius;
				}
				else
				{
					matrix4x3_transform_point(&world_matrix, &sphere->center, &center);
					radius = world_matrix.scale * sphere->radius;
				}

				OLD_render_debug_sphere(true, &center, sphere->radius, global_real_argb_blue);
			}
		}
	}
}

static void attachments_new(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short attachment_index;

	for (attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
	{
		object_attachment_definition *attachment = TAG_BLOCK_GET_ELEMENT(&object_definition->object.attachments, attachment_index, object_attachment_definition);
		short type = NONE;
		long index = NONE;

		if (attachment->type.index != NONE)
		{
			switch (attachment->type.group_tag)
			{
			case LIGHT_DEFINITION_TAG:
				type = _object_attachment_type_light;
				break;
			case CONTRAIL_DEFINITION_TAG:
				type = _object_attachment_type_contrail;
				break;
			case PARTICLE_SYSTEM_DEFINITION_TAG:
				type = _object_attachment_type_particle_system;
				break;
			case EFFECT_DEFINITION_TAG:
				type = _object_attachment_type_effect;
				break;
			case LOOPING_SOUND_DEFINITION_TAG:
				type = _object_attachment_type_looping_sound;
				break;
			}
		}

		switch (type)
		{
		case _object_attachment_type_light:
			index = light_new_attached(attachment->type.index, object_index, attachment_index, attachment->primary_scale_function_reference - 1, attachment->change_color_reference - 1);
			if (index != NONE)
			{
				SET_FLAG(object->object.flags, _object_has_attached_lights_bit, true);
			}
			break;
		case _object_attachment_type_looping_sound:
			index = game_looping_sound_new(object_index, attachment->type.index, attachment->marker_name.get_string(), attachment->primary_scale_function_reference - 1);
			if (index != NONE)
			{
				SET_FLAG(object->object.flags, _object_has_attached_looping_sounds_bit, true);
			}
			break;
		case _object_attachment_type_effect:
			index = effect_new_looping(attachment->type.index, object_index, attachment->primary_scale_function_reference - 1, attachment->secondary_scale_function_reference - 1, attachment->change_color_reference - 1);
			break;
		case _object_attachment_type_contrail:
			index = contrail_new(attachment->type.index, object_index, attachment_index);
			break;
		case _object_attachment_type_particle_system:
			index = particle_system_new_attached(attachment->type.index, object_index, attachment_index);
			break;
		}

		object->object.attachment_types[attachment_index] = (char)type;
		object->object.attachment_indices[attachment_index] = index;
	}
}

static void attachments_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	short attachment_index;

	for (attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
	{
		if (object->object.attachment_types[attachment_index] != NONE && object->object.attachment_indices[attachment_index] != NONE)
		{
			switch (object->object.attachment_types[attachment_index])
			{
			case _object_attachment_type_light:
				light_delete(object->object.attachment_indices[attachment_index]);
				break;
			case _object_attachment_type_looping_sound:
				game_looping_sound_delete(object->object.attachment_indices[attachment_index]);
				break;
			case _object_attachment_type_effect:
				effect_delete(object->object.attachment_indices[attachment_index]);
				break;
			case _object_attachment_type_contrail:
				object_compute_node_matrices(object_index);
				contrail_owner_collision(object->object.attachment_indices[attachment_index], true, 0.0f);
				break;
			case _object_attachment_type_particle_system:
				particle_system_orphan(object->object.attachment_indices[attachment_index]);
				break;
			}

			object->object.attachment_indices[attachment_index] = NONE;
		}
	}
}

static void object_connect_lights(long object_index, bool disconnect, bool reconnect)
{
	object_datum *object = object_get(object_index);

	if (TEST_FLAG(object->object.flags, _object_has_attached_lights_bit))
	{
		object_definition *object_definition = object_definition_get(object->definition_index);

		for (long attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
		{
			if (object->object.attachment_types[attachment_index] == _object_attachment_type_light && object->object.attachment_indices[attachment_index] != NONE)
			{
				if (disconnect)
				{
					light_disconnect_from_map(object->object.attachment_indices[attachment_index]);
				}

				if (reconnect)
				{
					light_reconnect_to_map(object->object.attachment_indices[attachment_index]);
				}
			}
		}
	}
}

static void object_name_list_allocate(void)
{
	object_name_list = (long *)game_state_malloc("object name list", NULL, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
	match_assert(THIS_FILE, 4746, object_name_list);
}

static void object_name_list_free(void)
{
}

static void object_name_list_clear(void)
{
	csmemset(object_name_list, NONE, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
}

static void object_name_list_delete(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.name_index != NONE)
	{
		scenario *scenario = global_scenario_get();
		short name_index;

		object->object.name_index = NONE;

		for (name_index = 0; name_index < scenario->object_names.count; name_index++)
		{
			if (object_name_list[name_index] == object_index)
			{
				object_name_list[name_index] = NONE;
			}
		}
	}
}

static long object_name_list_lookup(short name_index)
{
	if (name_index >= 0 && name_index < MAXIMUM_OBJECT_NAMES_PER_SCENARIO)
	{
		return object_name_list[name_index];
	}
	else
	{
		return NONE;
	}
}

long object_new_from_scenario(short object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette)
{
	long object_index = NONE;

	if (scenario_object->header.palette_entry_index != NONE
		&& (scenario_object->header.name_index == NONE || object_name_list_lookup(scenario_object->header.name_index) == NONE))
	{
		object_placement_data placement_data;

		if (object_placement_data_new_from_scenario_object(object_type, scenario_object, palette, &placement_data))
		{
			object_index = object_new(&placement_data);

			if (object_index != NONE)
			{
				object_datum *object = object_get(object_index);

				object->object.scenario_datum_index = scenario_datum_index;
				object_type_place(object_index, scenario_object);

				if (scenario_object->header.name_index != NONE)
				{
					object_name_list_new(object_index, scenario_object->header.name_index);
				}
			}
		}
	}

	return object_index;
}

static void object_name_list_new(long object_index, short name_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4773, name_index>=0 && name_index<MAXIMUM_OBJECT_NAMES_PER_SCENARIO);

	if (object_name_list[name_index] == NONE)
	{
		object_name_list[name_index] = object_index;
		object->object.name_index = name_index;
	}
	else
	{
		error(_error_silent, "an object with the name '%s' already exists!", TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, name_index, scenario_object_name)->name);
	}
}

void objects_memory_compact(void)
{
	objects_garbage_collection();
	memory_pool_compact(object_memory_pool);
}

void objects_garbage_collection(void)
{
	short mode = NONE;

	if (object_globals->force_garbage_collection)
	{
		mode = object_globals->garbage_collection_unsafe ? _garbage_collect_everything_unsafe : _garbage_collect_everything;
	}
	else if (memory_pool_get_contiguous_free_size(object_memory_pool) <= GARBAGE_LIMIT_FREE_MEMORY_TRIGGER)
	{
		memory_pool_compact(object_memory_pool);

		if (memory_pool_get_contiguous_free_size(object_memory_pool) <= GARBAGE_LIMIT_FREE_MEMORY_TARGET)
		{
			mode = _garbage_collect_for_space;
		}
	}
	else if (MAXIMUM_OBJECTS_PER_MAP - object_header_data->actual_count <= GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER)
	{
		mode = _garbage_collect_for_space;
	}
	else if (object_globals->active_garbage_object_count >= GARBAGE_LIMIT_ACTIVE_GARBAGE_TRIGGER)
	{
		mode = _garbage_collect_active_objects;
	}

	if (mode != NONE)
	{
		short garbage_object_count = 0;
		bool garbage_collection_satisfied = false;
		long garbage_object_indices[MAXIMUM_OBJECTS_PER_MAP];

		if (debug_object_garbage_collection)
		{
			console_printf("#%d objects using 0x%x bytes (0x%x contiguous free)",
				object_header_data->actual_count,
				OBJECT_MEMORY_POOL_SIZE - memory_pool_get_free_size(object_memory_pool),
				memory_pool_get_contiguous_free_size(object_memory_pool));
		}

		{
			long garbage_object_index = object_globals->first_garbage_object_index;

			while (garbage_object_index != NONE)
			{
				object_datum *garbage_object = object_get(garbage_object_index);

				match_assert(THIS_FILE, 4952, garbage_object_count<MAXIMUM_OBJECTS_PER_MAP);
				garbage_object_indices[garbage_object_count++] = garbage_object_index;
				garbage_object_index = garbage_object->object.next_garbage_object_index;
			}
		}

		while (true)
		{
			long object_index;
			object_header_datum *object_header;
			bool can_delete;

			switch (mode)
			{
			case _garbage_collect_everything_unsafe:
			case _garbage_collect_everything:
				garbage_collection_satisfied = false;
				break;
			case _garbage_collect_active_objects:
				garbage_collection_satisfied = object_globals->active_garbage_object_count <= GARBAGE_LIMIT_ACTIVE_GARBAGE_TARGET;
				break;
			case _garbage_collect_for_space:
				garbage_collection_satisfied = memory_pool_get_free_size(object_memory_pool) >= GARBAGE_LIMIT_FREE_MEMORY_TARGET
					&& MAXIMUM_OBJECTS_PER_MAP - object_header_data->count >= GARBAGE_LIMIT_FREE_OBJECTS_TARGET;
				break;
			default:
				match_unreachable(THIS_FILE, 4978);
				break;
			}

			if (garbage_collection_satisfied)
			{
				break;
			}

			if (garbage_object_count == 0)
			{
				break;
			}

			object_index = garbage_object_indices[--garbage_object_count];
			object_header = object_header_get(object_index);
			can_delete = true;

			if (mode == _garbage_collect_active_objects)
			{
				can_delete = TEST_FLAG(object_header->flags, _object_header_active_bit);
			}

			if (mode == _garbage_collect_everything_unsafe)
			{
				/* delete it no matter who is looking */
			}
			else if (object_visible_to_any_player(object_index))
			{
				can_delete = false;
			}

			if (can_delete)
			{
				object_datum *object = object_get(object_index);

				if (TEST_FLAG(_object_mask_unit, object->object.type) && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
				{
					error(_error_silent, "WARNING: garbage collecting a living unit (%s)", ai_debug_describe_actor(NONE, object_index, true, temporary, 256));
				}

				if (TEST_FLAG(object_header->flags, _object_header_active_bit))
				{
					object_globals->active_garbage_object_count -= 1;
				}

				object_set_garbage(object_index, false);
				object_delete_immediately(object_index);
			}
		}

		memory_pool_compact(object_memory_pool);

		if (debug_object_garbage_collection)
		{
			console_printf("compacted to #%d with 0x%x contiguous bytes free", object_header_data->actual_count, memory_pool_get_contiguous_free_size(object_memory_pool));
		}

		if (!garbage_collection_satisfied)
		{
			object_memory_release_function const *release_function = object_memory_release_procs;
			bool release_function_initialized = false;
			unsigned char release_proc_working_memory[4096];
			bool released = false;
			char warningbuf[512];
			bool print_enable = object_globals->last_garbage_warn_time == NONE || object_globals->last_garbage_warn_time + k_garbage_collection_warning_ticks < game_time_get();
			bool printed = false;
			bool critical;
			bool warn;

			do
			{
				warn = false;
				critical = false;

				switch (mode)
				{
				case _garbage_collect_for_space:
					{
						long memory_free = memory_pool_get_contiguous_free_size(object_memory_pool);
						long free_objects = MAXIMUM_OBJECTS_PER_MAP - object_header_data->count;
						bool slots_low = false;

						if (memory_free <= GARBAGE_LIMIT_FREE_MEMORY_CRITICAL)
						{
							warn = critical = true;
						}
						else if (free_objects <= GARBAGE_LIMIT_FREE_OBJECTS_CRITICAL)
						{
							warn = critical = true;
							slots_low = true;
						}
						else if (memory_free <= GARBAGE_LIMIT_FREE_MEMORY_TRIGGER)
						{
							warn = true;
						}
						else if (free_objects <= GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER)
						{
							warn = true;
							slots_low = true;
						}

						warningbuf[0] = '\0';
						if (slots_low)
						{
							sprintf(warningbuf, "%d slots free", free_objects);
						}
						else
						{
							sprintf(warningbuf, "%4.2f%% memory free", (memory_free * 100.0f) / OBJECT_MEMORY_POOL_SIZE);
						}
					}
					break;
				}

				if (critical || released)
				{
					error(_error_silent, "garbage collection %scritical (%s)", released ? (critical ? "still " : "not ") : "", warningbuf);
					printed = true;
				}
				else if (warn && print_enable)
				{
					error(_error_silent, "garbage collection warning (%s)", warningbuf);
					printed = true;
				}

				if (critical)
				{
					bool released_something;

					if (!release_function->function)
					{
						break;
					}

					released_something = false;
					while (release_function->function && !released_something)
					{
						bool more_to_release = false;
						char released_resultbuf[512];

						if (!release_function_initialized && release_function->init_function)
						{
							release_function->init_function(release_proc_working_memory, sizeof(release_proc_working_memory));
							release_function_initialized = true;
						}

						released_something = release_function->function(released_resultbuf, &more_to_release, release_proc_working_memory, sizeof(release_proc_working_memory));
						if (released_something)
						{
							error(_error_log, "removing objects: %s", released_resultbuf);
						}

						if (!more_to_release)
						{
							release_function++;
							release_function_initialized = false;
						}
					}

					if (released_something)
					{
						released = true;
						memory_pool_compact(object_memory_pool);
					}
					else
					{
						break;
					}
				}
			}
			while (critical);

			if (printed)
			{
				object_globals->last_garbage_warn_time = game_time_get();
			}
		}
	}

	object_globals->force_garbage_collection = false;
	object_globals->garbage_collection_unsafe = false;
}

long find_objects_from_point_vector(real_point3d const *position, real_vector3d const *direction, bool (*add_object_function)(long, void *), void *custom_data, long maximum_object_count, long *object_indices)
{
	long object_count = 0;
	short cluster_index = (short)scenario_cluster_index_from_leaf_index(scenario_leaf_index_from_point(position));

	if (cluster_index != NONE)
	{
		unsigned long *visible_cluster_flags;
		short long_cluster_count;
		short long_cluster_index;

		object_marker_begin();

		visible_cluster_flags = structure_bsp_get_cluster_pvs(global_structure_bsp_get(), cluster_index);
		long_cluster_count = (short)BIT_VECTOR_SIZE_IN_LONGS(global_structure_bsp_get()->clusters.count);

		for (long_cluster_index = 0; long_cluster_index < long_cluster_count; long_cluster_index++)
		{
			if (visible_cluster_flags[long_cluster_index])
			{
				short first_cluster_index = long_cluster_index << LONG_BITS_BITS;
				short last_cluster_index = (short)MIN(first_cluster_index + LONG_BITS, global_structure_bsp_get()->clusters.count);
				short visible_cluster_index;

				for (visible_cluster_index = first_cluster_index; visible_cluster_index < last_cluster_index; visible_cluster_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(visible_cluster_flags, visible_cluster_index))
					{
						long state;
						long object_index;

						for (object_index = cluster_get_first_collideable_object(&state, visible_cluster_index); object_index != NONE; object_index = cluster_get_next_collideable_object(&state))
						{
							if (object_mark_function(object_index))
							{
								object_count = recursive_object_adder(object_index, add_object_function, custom_data, object_count, maximum_object_count, object_indices);
							}
						}
					}
				}
			}
		}

		object_marker_end();
	}

	return object_count;
}

static long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices)
{
	object_datum *object = object_get(object_index);

	if (object_count >= maximum_count)
	{
		goto exit;
	}

	if (!add_object_function || add_object_function(object_index, custom_data))
	{
		object_indices[object_count++] = object_index;
	}

	if (object->object.first_child_object_index != NONE)
	{
		object_count = recursive_object_adder(object->object.first_child_object_index, add_object_function, custom_data, object_count, maximum_count, object_indices);
	}

	if (object->object.next_object_index != NONE)
	{
		object_count = recursive_object_adder(object->object.next_object_index, add_object_function, custom_data, object_count, maximum_count, object_indices);
	}

exit:
	return object_count;
}

void objects_dump_memory(void)
{
	short dump_count = 0;
	short overflowed_count = 0;
	dump_datum dumps[MAXIMUM_DUMPS];
	dump_datum dumps_by_type[NUMBER_OF_OBJECT_TYPES];

	csmemset(dumps, 0, sizeof(dumps));
	csmemset(dumps_by_type, 0, sizeof(dumps_by_type));

	for (short object_type = 0; object_type < NUMBER_OF_OBJECT_TYPES; object_type++)
	{
		dumps_by_type[object_type].object_type = object_type;
		dumps_by_type[object_type].definition_index = NONE;
	}

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(_object_mask_all, 0);
		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();
			short dump_index = NONE;

			for (short index = 0; index < dump_count; index++)
			{
				if (dumps[index].definition_index == object->definition_index)
				{
					dump_index = index;
					break;
				}
			}

			if (dump_index == NONE)
			{
				if (dump_count < MAXIMUM_DUMPS)
				{
					dump_index = dump_count++;
					dumps[dump_index].object_type = NONE;
					dumps[dump_index].definition_index = object->definition_index;
				}
				else
				{
					overflowed_count += 1;
				}
			}

			{
				object_header_datum *header = object_header_get(iterator.get_index());

				if (dump_index != NONE)
				{
					object_add_to_dump(iterator.get_index(), &dumps[dump_index]);
				}

				match_assert(THIS_FILE, 5574, (header->type >= 0) && (header->type < NUMBER_OF_OBJECT_TYPES));
				object_add_to_dump(iterator.get_index(), &dumps_by_type[header->type]);
			}
		}
	}

	qsort(dumps, dump_count, sizeof(dump_datum), sort_dumps);
	qsort(dumps_by_type, NUMBER_OF_OBJECT_TYPES, sizeof(dump_datum), sort_dumps);

	{
		FILE *file = fopen(OBJECT_MEMORY_DUMP_FILE_NAME, "a+b");
		if (file)
		{
			{
				objects_information information;

				objects_information_get(&information);
				fprintf(file, "#%d objects (#%d active) using %3.2f%% of available memory\n\n", information.object_count, information.active_object_count, 100.0f * information.used_memory);
			}

			fprintf(file, "OBJECTS BY TYPE\n");
			fprintf(file, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");
			for (short type_index = 0; type_index < NUMBER_OF_OBJECT_TYPES; type_index++)
			{
				object_dump_write(file, &dumps_by_type[type_index]);
			}
			fprintf(file, "\n");

			fprintf(file, "OBJECTS BY DEFINITION\n");
			fprintf(file, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");
			for (short index = 0; index < dump_count; index++)
			{
				object_dump_write(file, &dumps[index]);
			}
			fprintf(file, "\n");

			if (overflowed_count > 0)
			{
				fprintf(file, "WARNING: overflowed MAXIMUM_DUMPS (%d), this dump does not include %d objects that would not fit!\n", MAXIMUM_DUMPS, overflowed_count);
			}
			fprintf(file, "\n");
			fclose(file);
		}
	}
}

static int __cdecl sort_dumps(void const *vd1, void const *vd2)
{
	dump_datum const *dump1 = (dump_datum const *)vd1;
	dump_datum const *dump2 = (dump_datum const *)vd2;

	if (dump1->total_size < dump2->total_size)
	{
		return 1;
	}
	else if (dump1->total_size > dump2->total_size)
	{
		return -1;
	}
	else
	{
		return 0;
	}
}

static void object_add_to_dump(long object_index, dump_datum *dump)
{
	object_header_datum *header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (header->data_size > dump->maximum_size)
	{
		dump->maximum_size = header->data_size;
	}

	dump->total_size += header->data_size;
	dump->count += 1;

	if (TEST_FLAG(header->flags, _object_header_active_bit))
	{
		dump->active_count += 1;
	}

	if (TEST_FLAG(object->object.flags, _object_garbage_bit))
	{
		dump->garbage_count += 1;
	}

	if (TEST_FLAG(object->object.damage_flags, _object_dead_bit))
	{
		dump->dead_count += 1;
	}

	if (TEST_FLAG(object->object.flags, _object_at_rest_bit))
	{
		dump->at_rest_count += 1;
	}

	{
		long parent_index = object_get_ultimate_parent(object_index);
		object_datum *parent = object_get(parent_index);

		if (TEST_FLAG(parent->object.flags, _object_outside_of_map_bit) || parent->object.location.cluster_index == NONE)
		{
			dump->outside_map_count += 1;
		}
	}
}

static void object_dump_write(FILE *stream, dump_datum *dump)
{
	char const *name = "unknown";

	if (dump->definition_index != NONE)
	{
		name = tag_get_name(dump->definition_index);
	}
	else if (dump->object_type != NONE)
	{
		name = object_type_get_name(dump->object_type);
	}

	fprintf(stream, "% 6d (% 6d) [% 7d/% 7d/% 7d/% 7d] % 7d % 7d %s\r\n",
		dump->count,
		dump->active_count,
		dump->garbage_count,
		dump->dead_count,
		dump->outside_map_count,
		dump->at_rest_count,
		dump->maximum_size,
		dump->total_size,
		name);
}
