#define TRANSFORM_COMPARISON_WITH_LOCALS /* see physics/havok_math.h */

/* ---------- headers */

#include "cseries/cseries.h"
#include "architect/architect_directories.h"
#include "ai/ai.h"
#include "ai/event_handling.h"
#include "ai/sector.h"
#include "animations/animation_channel.h"
#include "animations/animation_constants.h"
#include "animations/animation_definitions.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cache/geometry_cache.h"
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "camera/observer.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "devices/device_definitions.h"
#include "editor/editor_stubs.h"
#include "effects/contrails.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_engine.h"
#include "game/game_options.h"
#include "game/game_time.h"
#include "game/players.h"
#include "hs/object_lists.h"
#include "items/items.h"
#include "items/weapons.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/memory_pool.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/damage_owner.h"
#include "objects/lights.h"
#include "objects/object_definitions.h"
#include "objects/object_deleted_procs.h"
#include "objects/object_early_movers.h"
#include "objects/object_lights.h"
#include "objects/object_placement.h"
#include "objects/object_scenario_definitions.h"
#include "objects/object_scripting.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "objects/scenery.h"
#include "objects/widgets/widgets.h"
#include "physics/collision_bsp.h"
#include "physics/collision_models.h"
#include "physics/collision_usage.h"
#include "physics/collisions.h"
#include "physics/havok.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics/havok_memory.h"
#include "physics/havok_utilities.h"
#include "physics/physics_models.h"
#include "rasterizer/rasterizer_lens_flares.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "render/render_objects.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_allocation.h"
#include "saved_games/player_profile.h"
#include "scenario/scenario.h"
#include "scenario/scenario_constants.h"
#include "simulation/game_interface/simulation_game_action.h"
#include "simulation/game_interface/simulation_game_entities.h"
#include "simulation/game_interface/simulation_game_object_constants.h"
#include "sound/game_sound.h"
#include "structures/cluster_partitions.h"
#include "structures/structure_bsp_definitions.h"
#include "structures/structures.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/bipeds.h"
#include "units/emotion_animation.h"
#include "units/lipsync_animation.h"
#include "units/unit_action_system.h"
#include "units/unit_animation.h"
#include "units/units.h"

#include <stddef.h>
#include <stdio.h>
#include <stdlib.h>

/* ---------- constants */

#define THIS_FILE "..\\objects\\objects.cpp"

enum
{
	OBJECT_MEMORY_POOL_SIZE = 1024 * 1024
};

enum
{
	_garbage_collect_everything_unsafe = 0,
	_garbage_collect_everything,
	_garbage_collect_active_objects,
	_garbage_collect_for_space,
	NUMBER_OF_GARBAGE_COLLECTION_MODES
};

enum
{
	k_scripted_object_function_count = 4
};

enum
{
	k_maximum_object_override_count = 16
};

enum
{
	k_maximum_fake_lightprobes_per_structure_bsp = 2048
};

enum
{
	k_maximum_objects_in_editor = 5 * k_maximum_objects_per_map,
	OBJECT_MEMORY_POOL_SIZE_IN_EDITOR = 5 * OBJECT_MEMORY_POOL_SIZE
};

static real const k_maximum_scenario_dimension = 32768.0f;
static real const k_object_bounding_sphere_motion_distance = 0.1f;

enum
{
	OBJECT_ITERATOR_SIGNATURE = 0x86868686
};

static real const k_object_default_maximum_visibility_distance = 40.0f;
static real const k_object_maximum_visibility_distance_multiplier = 1.2f;

enum
{
	MAXIMUM_OBJECT_DUMP_FILE_SIZE = 64 * 1024 * 1024
};

enum
{
	GARBAGE_LIMIT_FREE_MEMORY_CRITICAL = 26214,
	GARBAGE_LIMIT_FREE_MEMORY_TRIGGER = 52428,
	GARBAGE_LIMIT_FREE_MEMORY_TARGET = 104857,
	GARBAGE_LIMIT_FREE_OBJECTS_CRITICAL = 51,
	GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER = 102,
	GARBAGE_LIMIT_FREE_OBJECTS_TARGET = 204,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TRIGGER = 50,
	GARBAGE_LIMIT_ACTIVE_GARBAGE_TARGET = 30,
	GARBAGE_WARNING_SECONDS = 5
};

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

#ifdef _XBOX
#define OBJECT_DUMP_DIRECTORY "d:\\"
#else
#define OBJECT_DUMP_DIRECTORY ""
#endif

/* ---------- types */

struct s_object_globals
{
	bool connected_to_structure_bsp;
	bool force_garbage_collection;
	bool garbage_collection_unsafe;
	bool garbage_collection_cannot_run;
	short active_garbage_object_count;
	long first_garbage_object_index;
	long last_garbage_warn_time;
	long last_garbage_fail_time;
	long last_loud_noise_time;
	long object_identifier_salt;
	render_lighting cinematic_lighting;
	real scripted_object_functions[k_scripted_object_function_count];
	bool custom_animations_hold_on_last_frame;
	bool custom_animations_prevent_lipsync_head_movement;
	bool warthog_chaingun_light_disabled;
};

struct object_render_debug_data
{
	word total_nodes_solved;
	byte calls_to_compute_render_only_nodes;
	byte calls_to_compute_simulation_nodes;
	real time_to_compute_render_only_nodes;
	real time_to_compute_simulation_nodes;
};

struct s_object_override
{
	bool valid;
	long object_index;
	long shader_index;
};

struct s_object_override_globals
{
	s_object_override overrides[k_maximum_object_override_count];
};

struct s_object_marker_globals
{
	bool object_marker_initialized;
	long marker_magic_number;
	long object_magic_numbers[k_maximum_objects_per_map];
};

struct object_garbage_storage
{
	long garbage_object_count;
	long garbage_object_indices[k_maximum_objects_per_map];
};

struct s_object_dump_globals
{
	bool initialized;
	char name[256];
	object_header_datum *cached_object_headers;
	byte *cached_object_datum_storage;
	short changed_object_indices[k_maximum_objects_per_map];
	short changed_object_count;
	FILE *file;
	long file_index;
	long file_size;
};

/* What a dump file has for every tick, followed by an s_object_header and the datum of each object that changed. */
struct s_object_dump_header
{
	long time;
	unsigned long random_seed;
	short unused;
	short changed_object_count;
};

struct s_object_header
{
	short absolute_index;
	short datum_size;
};

/* The ways to free object memory, tried in order until enough is free. */
struct object_memory_release_function
{
	unsigned long mode_flags;
	bool critical_only;
	void (*initialize_function)(long mode, byte *working_memory, long working_memory_size);
	long (*function)(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
};

struct dump_datum
{
	long definition_index;
	e_object_type object_type;
	short maximum_size;
	long total_size;
	short count;
	short active_count;
	short garbage_count;
	short dead_count;
	short outside_map_count;
	short at_rest_count;
};

/* ---------- prototypes */

static bool object_find_initial_location(long object_index, location *location);
static void object_debug_record_node_orientations_computed(long object_index, bool render_only_nodes, long node_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_flags, real elapsed_time);
static void object_debug_clear_node_orientation_records(long object_index);
static void object_find_structure_bsp_fake_lightprobe_index(long object_index);
static void objects_garbage_find(long mode, byte *working_memory, long working_memory_size);
static long objects_garbage_release(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
static long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
#ifdef DEBUG
static void objects_garbage_verify(void);
#else
#define objects_garbage_verify() ((void)0)
#endif
static void object_compute_origin_matrix(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale, bool mirrored, real_matrix4x3 const *parent_node_matrix, bool parent_mirrored, real_matrix4x3 *out_matrix);
static void object_disconnect_from_map(long object_index);
static void object_reconnect_to_map(long object_index, location const *location);
static void object_render_debug_internal(long object_index);
static void attachments_new(long object_index);
static void attachments_delete(long object_index);
static void cluster_build_object_payload(long object_index, s_object_cluster_payload *payload);
#ifdef DEBUG
static void cluster_verify_object_payload(long object_index, s_object_cluster_payload const *payload);
#else
#define cluster_verify_object_payload(object_index, payload) ((void)0)
#endif
static long object_get_marker_object(long object_index);
static void object_prepare_axis_vectors(long object_index, real_vector3d *forward, real_vector3d *up);
static void object_detach_internal(long child_object_index);
static bool object_set_position_internal(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool update_node_matrices, bool update_havok_component, bool is_editor_update, bool ignore_map_attachment);
static void object_add_to_list(long *first_object_reference, long object_index);
static void object_remove_from_list(long *first_object_reference, long object_index);
static void object_connect_lights(long object_index, bool disconnect, bool reconnect);
static void object_choose_variant(long object_index, string_id variant_name);
static void object_choose_initial_permutation(long object_index, long disabled_regions);
static void object_model_state_changed(long object_index, long old_region_count, char const *old_region_permutation_indices);
static bool object_function_get_function_value(long object_index, s_object_function_definition *function, real *out_function_magnitude);
static long object_name_list_lookup(short name_index);
static void object_name_list_delete(long object_index);
static void object_connect_lights_recursive(long object_index, bool disconnect, bool reconnect, bool connect_siblings, bool child_of_unhidden_parent);
static void object_compute_node_matrices_non_recursive(long object_index);
static void objects_dump_initialize_for_new_map(void);
static void objects_dump_dispose_from_old_map(void);
static void objects_dump_open(void);
static void objects_dump_close(void);
static void objects_dump_update(void);
static void object_name_list_allocate(void);
static void object_name_list_free(void);
static void object_name_list_clear(void);
static void object_name_list_new(long object_index, short name_index);
static long object_new_from_scenario_internal(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool test_simulation_object_placement, bool force_physically_simulated_objects_at_rest);
static bool object_predict(long object_index, bool predict_low);
static long object_header_new(short size);
static void object_header_delete(long object_index);
static bool object_update(long object_index);
static void recursive_wake_children_awoken_by_movement(long object_index);
static void object_move(long object_index);
static void object_respond_to_physics(long object_index);
static void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only);
static bool object_compute_bounding_sphere(long object_index);
static void object_postprocess_node_matrices(long object_index);
static bool object_compute_change_colors(long object_index);
static bool object_should_be_active(long object_index, unsigned long const *cluster_activation);
static void object_set_position_direct(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool is_editor_update);
static void object_pre_delete_recursive(long object_index, bool top_level_of_deletion);
static void object_delete_recursive(long object_index, bool top_level_of_deletion);
static real compute_electrical_power(long object_index);
static real compute_all_quiet(void);
static real compute_time_hours(void);
static real compute_time_minutes(void);
static real compute_time_seconds(void);
static real compute_holiday(void);
static real compute_morse_code(void);
static void object_create_attachments(long object_index);
static void object_delete_attachments(long object_index);
static bool objects_garbage_should_collect(long mode, bool *out_garbage_critical, char *out_description, long description_size);
static long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices);
static s_object_override *object_override_get(long override_index);
static long object_override_create(long object_index);
static long object_override_find(long object_index);
static void objects_setup_structure_bsp_fake_lightprobes(void);
static void internal_object_compute_animated_node_orientations(long object_index, render_model_definition const *render_model, c_animation_manager *animation_manager, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_mask, long node_orientations_count, real_orientation *node_orientations);
static bool object_compute_emblem_function_value(long object_index, string_id function, real *value);
static int __cdecl sort_dumps(void const *vd1, void const *vd2);
static void object_add_to_dump(long object_index, dump_datum *dump);
static void object_dump_write(FILE *stream, dump_datum *dump);
static void resursive_add_child_objects_to_list(long object_index, long object_definition_index, long object_list_index);

/* ---------- globals */

static s_damage_owner const k_damage_owner_unknown = { NONE, NONE, NONE };
s_damage_owner const *global_damage_owner_unknown = &k_damage_owner_unknown;

bool debug_objects_bounding_spheres = true;
bool debug_objects_render_models = true;
bool debug_objects_collision_models = true;
bool debug_objects_early_movers = true;
bool debug_objects_physics_models = true;
bool debug_objects_sound_spheres = true;

long debug_last_out_of_memory_dump_game_time;

bool debug_object_dump_log;
bool debug_object_garbage_collection;

static s_object_override_globals object_override_globals;
static s_object_dump_globals object_dump_globals;
static object_render_debug_data g_object_render_debug_data[k_maximum_objects_per_map];
static real_matrix4x3 g_render_time_node_matrices[MAXIMUM_NODES_PER_MODEL];
static real_orientation g_node_orientations_scratch[MAXIMUM_NODES_PER_MODEL];

cluster_partition noncollideable_object_cluster_partition;
cluster_partition collideable_object_cluster_partition;
bool object_memory_non_gamestate;
s_data_array *object_header_data;

bool debug_objects_names;
bool debug_objects_full_names;
bool debug_objects_functions;
bool debug_objects_position_velocity;
bool debug_objects_origin;
bool debug_objects_root_node;
bool debug_objects_dynamic_render_bounding_spheres;
bool debug_objects_model_targets;
bool debug_objects_contact_points;
bool debug_objects_constraints;
bool debug_objects_vehicle_physics;
bool debug_objects_mass;
bool debug_objects_pathfinding;
bool debug_objects_profile_times;
bool debug_objects_node_bounds;
bool debug_objects_indices;
bool debug_objects_garbage;
bool debug_objects_active_nodes;
bool debug_objects_animation_times;
bool allow_all_sounds_on_player;
bool debug_objects_sentinel_physics_ignore_lag;
bool debug_objects_ignore_node_masks;
bool debug_objects_force_awake;
bool debug_objects_force_render_time_node_processing;
bool debug_objects_disable_node_animation;

static long *g_object_name_list;

static s_memory_pool *object_memory_pool;
static s_object_globals *object_globals;
static s_object_marker_globals object_marker_globals;

static profile_section object_move_postprocess_matrices = { "object_move_postprocess_matrices", NONE, true };
static profile_section object_move_object_move = { "object_move_object_move", NONE, true };
static profile_section object_move_connect_lights = { "object_move_connect_lights", NONE, true };
static profile_section object_move_bounding_sphere = { "object_move_bounding_sphere", NONE, true };
static profile_section object_move_type_move = { "object_move_type_move", NONE, true };
static profile_section object_move_compute_node_matrices = { "object_move_compute_node_matrices", NONE, true };
static profile_section object_move_respond_to_physics = { "object_move_respond_to_physics", NONE, true };
static profile_section object_move_collision_damage = { "object_move_collision_damage", NONE, true };

static profile_section profile_section_internal_object_compute_animated_node_orientations = { "internal_object_compute_animated_node_orientations", NONE, true };

static object_memory_release_function const object_memory_release_functions[] =
{
	{ FLAG(_garbage_collect_for_space), false, NULL, objects_garbage_compact },
	{ MASK(NUMBER_OF_GARBAGE_COLLECTION_MODES), false, objects_garbage_find, objects_garbage_release },
	{ FLAG(_garbage_collect_for_space), false, NULL, objects_garbage_compact },
	{ FLAG(_garbage_collect_for_space), true, NULL, ai_release_inactive_swarms },
	{ FLAG(_garbage_collect_for_space), true, ai_find_inactive_squads, ai_release_inactive_squads },
	{ 0, false, NULL, NULL }
};

/* ---------- code */

void objects_initialize(void)
{
	damage_initialize();
	widgets_initialize();
	object_types_initialize();
	lights_initialize();

	if (!game_in_editor())
	{
		object_header_data = data_new("object", k_maximum_objects_per_map, sizeof(object_header_datum), 0, THIS_FILE, 545, g_gamestate_allocation);
		object_memory_pool = game_state_memory_pool_new("objects", OBJECT_MEMORY_POOL_SIZE);
		object_memory_non_gamestate = false;
	}
	else
	{
		object_header_data = data_new("object", k_maximum_objects_in_editor, sizeof(object_header_datum), 0, THIS_FILE, 552, g_normal_allocation);
		object_memory_pool = memory_pool_new("objects", OBJECT_MEMORY_POOL_SIZE_IN_EDITOR, g_normal_allocation);
		object_memory_non_gamestate = true;
	}
	match_assert(THIS_FILE, 556, object_header_data && object_memory_pool);

	object_globals = (s_object_globals *)game_state_malloc("object globals", NULL, sizeof(s_object_globals));
	match_malloc_assert(THIS_FILE, 559, object_globals);

	csmemset(object_globals, 0, sizeof(s_object_globals));
	csmemset(&object_marker_globals, 0, sizeof(object_marker_globals));

	object_name_list_allocate();

	cluster_partition_new(&collideable_object_cluster_partition, "collideable object", sizeof(s_object_cluster_payload));
	cluster_partition_new(&noncollideable_object_cluster_partition, "noncollideable object", sizeof(s_object_cluster_payload));
}

void objects_dispose(void)
{
	widgets_dispose();
	object_types_dispose();
	lights_dispose();

	if (object_memory_non_gamestate)
	{
		memory_pool_dispose(object_memory_pool);
		data_dispose(object_header_data, THIS_FILE, 582);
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
	objects_dump_initialize_for_new_map();

	data_make_valid(object_header_data);

	object_name_list_clear();

	cluster_partition_make_valid(&collideable_object_cluster_partition);
	cluster_partition_make_valid(&noncollideable_object_cluster_partition);

	object_globals->garbage_collection_cannot_run = false;
	object_globals->first_garbage_object_index = NONE;
	object_globals->active_garbage_object_count = 0;
	object_globals->last_garbage_warn_time = 0;
	object_globals->last_garbage_fail_time = 0;
	object_globals->last_loud_noise_time = 0;
	object_globals->custom_animations_prevent_lipsync_head_movement = false;
	object_globals->custom_animations_hold_on_last_frame = false;

	csmemset(&object_override_globals, 0, sizeof(object_override_globals));

	debug_last_out_of_memory_dump_game_time = NONE;
}

void objects_dispose_from_old_map(void)
{
	objects_dump_dispose_from_old_map();
	damage_dispose_from_old_map();
	widgets_dispose_from_old_map();
	object_types_dispose_from_old_map();
	lights_dispose_from_old_map();

	if (object_header_data->valid)
	{
		for (long object_header_index = data_next_index(object_header_data, NONE); object_header_index != NONE; object_header_index = data_next_index(object_header_data, object_header_index))
		{
			object_header_delete(object_header_index);
		}

		data_make_invalid(object_header_data);
	}

	cluster_partition_make_invalid(&collideable_object_cluster_partition);
	cluster_partition_make_invalid(&noncollideable_object_cluster_partition);

	objects_dump_close();
}

void objects_initialize_for_new_structure_bsp(void)
{
	c_object_iterator<object_datum> iterator;

	object_globals->connected_to_structure_bsp = true;

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();
		long object_index = iterator.get_index();

		if (object->object.parent_object_index == NONE && !object->object.flags.test(_object_in_limbo_bit))
		{
			location location;

			object_find_initial_location(object_index, &location);
			object_reconnect_to_map(object_index, &location);
		}

		object_type_initialize_for_new_structure_bsp(object_index);

		if (object->object.name_index != NONE)
		{
			object_new_by_name(object->object.name_index, false);
		}
	}

	objects_setup_structure_bsp_fake_lightprobes();
	lights_initialize_for_new_structure_bsp();
}

void objects_dispose_from_old_structure_bsp(void)
{
	c_object_iterator<object_datum> iterator;

	lights_dispose_from_old_structure_bsp();

	iterator.begin(0, 0);
	while (iterator.next())
	{
		object_header_datum *object_header = object_header_get(iterator.get_index());
		object_datum *object = iterator.get_datum();

		object_deactivate(iterator.get_index());

		if (object->object.flags.test(_object_connected_to_map_bit))
		{
			match_assert(THIS_FILE, 725, object->object.parent_object_index==NONE);
			object_disconnect_from_map(iterator.get_index());
		}

		object_type_dispose_from_old_structure_bsp(iterator.get_index());

		object_header->cluster_index = NONE;
		scenario_location_clear(&object->object.location);
	}

	object_globals->connected_to_structure_bsp = false;
}

void objects_activation(unsigned long const *old_cluster_activation, unsigned long const *new_cluster_activation, long cluster_bitvector_size)
{
	c_data_iterator<object_header_datum> object_header_iterator;

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(object_header->flags, _object_header_connected_to_map_bit))
		{
			bool should_be_active = object_should_be_active(object_index, new_cluster_activation);

			if (TEST_BIT(object_header->flags, _object_header_active_bit))
			{
				match_assert(THIS_FILE, 794, object_header->cluster_index!=NONE);

				if (!should_be_active)
				{
					object_datum *object = object_get(object_index);

#ifndef TAG_BUILD
					if (simulation_query_object_is_predicted(object_index))
					{
						/* the server decides */
					}
					else
#endif
					if (object->object.flags.test(_object_deleted_when_deactivated_bit))
					{
						object_delete(object_index);
					}
					else if (!object->object.flags.test(_object_always_active_bit))
					{
						object_deactivate(object_index);
						havok_component_notify_havok_object_deactivated(object->object.havok_component_index);
					}
				}
			}
			else if (should_be_active)
			{
				object_datum *object = object_get(object_index);

				object_activate(object_index);
				havok_component_notify_havok_object_activated(object->object.havok_component_index);
			}
		}
	}
}

static bool object_should_be_active(long object_index, unsigned long const *cluster_activation)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);
	bool active = false;

	match_assert(THIS_FILE, 751, cluster_activation);
	match_assert(THIS_FILE, 752, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 753, TEST_BIT(object_header->flags, _object_header_connected_to_map_bit));

	if (object->object.flags.test(_object_always_active_bit))
	{
		active = true;
	}
	else if (TEST_BIT(_object_mask_machine, object_header->type) && object_type_compute_activation(object_index, cluster_activation, &active))
	{
		/* the object decided for itself */
	}
	else if (object_header->cluster_index != NONE)
	{
		match_assert(THIS_FILE, 766, object_header->cluster_index>=0 && object_header->cluster_index<global_structure_bsp_get()->clusters.count);
		active = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 767, cluster_activation), object_header->cluster_index);
	}

	return active;
}

void objects_update(void)
{
	static profile_section profile_section_objects_update = { "objects_update", NONE, true };
	c_data_iterator<object_header_datum> object_header_iterator;
	long const *object_early_mover_indexes;
	long object_early_mover_indexes_count;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_object_update);
	profile_enter(profile_section_objects_update);

	object_get_early_movers(&object_early_mover_indexes, &object_early_mover_indexes_count);
	object_profile_reset();
	objects_dump_update();

	object_globals->garbage_collection_cannot_run = true;
	objects_garbage_verify();

	if (debug_objects_force_awake)
	{
		object_header_iterator.begin(object_header_data);
		while (object_header_iterator.next())
		{
			object_header_datum *object_header = object_header_iterator.get_datum();

			SET_BIT(object_header->flags, _object_header_awake_bit, true);
		}
	}

	for (long object_index_array_index = 0; object_index_array_index < object_early_mover_indexes_count; object_index_array_index++)
	{
		long object_index = object_early_mover_indexes[object_index_array_index];
		object_header_datum *object_header = object_header_get(object_index);

		if (TEST_BIT(object_header->flags, _object_header_active_bit)
			&& TEST_BIT(object_header->flags, _object_header_awake_bit)
			&& !TEST_BIT(object_header->flags, _object_header_post_update_bit))
		{
			object_update(object_index);
			match_assert(THIS_FILE, 890, TEST_FLAG(object_header->datum->object.physics_flags, _object_is_early_mover_bit));

			if (TEST_BIT(object_header->flags, _object_header_requires_motion_bit) && !TEST_BIT(object_header->flags, _object_header_post_update_bit))
			{
				object_early_mover_notify_local_objects(object_index);
			}
		}
	}

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(object_header->flags, _object_header_active_bit)
			&& TEST_BIT(object_header->flags, _object_header_awake_bit)
			&& !TEST_BIT(object_header->flags, _object_header_post_update_bit))
		{
			object_datum *object = object_get(object_index);

			match_assert(THIS_FILE, 913, object->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 914, object->object.next_object_index==NONE);

			if (TEST_FLAG(object->object.flags, _object_in_limbo_bit))
			{
				weapon_datum *weapon = weapon_get(object_header_iterator.get_index());

				match_assert(THIS_FILE, 924, TEST_FLAG(weapon->item.flags, _item_in_unit_inventory_bit));
				match_assert(THIS_FILE, 925, TEST_FLAG(weapon->item.flags, _item_hidden_in_unit_inventory_bit));
			}

			if (!TEST_FLAG(object->object.physics_flags, _object_is_early_mover_bit))
			{
				object_update(object_index);
			}
		}
	}

	object_globals->garbage_collection_cannot_run = false;

	profile_exit(profile_section_objects_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_object_update);
}

void objects_move(void)
{
	static profile_section profile_section_objects_move = { "objects_move", NONE, true };
	c_data_iterator<object_header_datum> object_header_iterator;
	long const *object_early_mover_indexes;
	long object_early_mover_indexes_count;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_object_move);
	profile_enter(profile_section_objects_move);

	object_get_early_movers(&object_early_mover_indexes, &object_early_mover_indexes_count);

	object_globals->garbage_collection_cannot_run = true;

	for (long object_index_array_index = 0; object_index_array_index < object_early_mover_indexes_count; object_index_array_index++)
	{
		long object_index = object_early_mover_indexes[object_index_array_index];
		object_header_datum *object_header = object_header_get(object_index);

		if (TEST_BIT(object_header->flags, _object_header_requires_motion_bit) && !TEST_BIT(object_header->flags, _object_header_post_update_bit))
		{
			match_assert(THIS_FILE, 970, TEST_BIT(object_header->flags, _object_header_active_bit));
			match_assert(THIS_FILE, 971, TEST_BIT(object_header->flags, _object_header_awake_bit));
			match_assert(THIS_FILE, 972, object_get(object_index)->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 973, object_get(object_index)->object.next_object_index==NONE);
			match_assert(THIS_FILE, 975, TEST_FLAG(object_header->datum->object.physics_flags, _object_is_early_mover_bit));

			object_move(object_index);
			object_early_mover_move(object_index, object_index_array_index);
		}
	}

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(object_header->flags, _object_header_requires_motion_bit) && !TEST_BIT(object_header->flags, _object_header_post_update_bit))
		{
			match_assert(THIS_FILE, 992, TEST_BIT(object_header->flags, _object_header_active_bit));
			match_assert(THIS_FILE, 993, TEST_BIT(object_header->flags, _object_header_awake_bit));
			match_assert(THIS_FILE, 994, object_get(object_index)->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 995, object_get(object_index)->object.next_object_index==NONE);

			if (!TEST_FLAG(object_header->datum->object.physics_flags, _object_is_early_mover_bit))
			{
				object_move(object_index);
			}
		}
	}

	weapons_fire_barrels();

	object_globals->garbage_collection_cannot_run = false;

	profile_exit(profile_section_objects_move);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_object_move);
}

void objects_post_update(void)
{
	static profile_section profile_section_objects_post_update = { "objects_post_update", NONE, true };
	c_data_iterator<object_header_datum> object_header_iterator;

	profile_attribute_enter_private(_profile_system_game, _profile_game_subsystem_object_postupdate);
	profile_enter(profile_section_objects_post_update);

	object_globals->garbage_collection_cannot_run = true;

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		SET_BIT(object_header->flags, _object_header_do_not_update_bit, false);

		if (TEST_BIT(object_header->flags, _object_header_post_update_bit)
			&& TEST_BIT(object_header->flags, _object_header_active_bit)
			&& TEST_BIT(object_header->flags, _object_header_awake_bit)
			&& !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			match_assert(THIS_FILE, 1043, object_get(object_index)->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 1044, object_get(object_index)->object.next_object_index==NONE);

			SET_BIT(object_header->flags, _object_header_post_update_bit, false);
			object_update(object_index);

			if (TEST_BIT(object_header->flags, _object_header_requires_motion_bit))
			{
				match_assert(THIS_FILE, 1053, TEST_BIT(object_header->flags, _object_header_active_bit));
				match_assert(THIS_FILE, 1054, TEST_BIT(object_header->flags, _object_header_awake_bit));

				object_move(object_index);
			}
		}
	}

	weapons_fire_barrels();

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		long object_index = object_header_iterator.get_index();
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
		{
			object_delete_immediately(object_index);
		}
	}

	object_globals->garbage_collection_cannot_run = false;
	objects_garbage_collection();

	profile_exit(profile_section_objects_post_update);
	profile_attribute_exit_private(_profile_system_game, _profile_game_subsystem_object_postupdate);
}

void object_activate(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	if (!TEST_BIT(object_header->flags, _object_header_active_bit) && object_header->cluster_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (object->object.parent_object_index == NONE)
		{
			SET_BIT(object_header->flags, _object_header_active_bit, true);

			if (TEST_BIT(_object_mask_physically_simulated, object_header->type))
			{
				havok_object_activate(object_index);
			}

			if (object->object.flags.test(_object_garbage_bit))
			{
				match_assert(THIS_FILE, 1115, object_globals->active_garbage_object_count<k_maximum_objects_per_map);
				object_globals->active_garbage_object_count += 1;
			}
		}
	}
}

void object_deactivate(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	if (TEST_BIT(object_header->flags, _object_header_active_bit))
	{
		object_datum *object = object_get(object_index);

		SET_BIT(object_header->flags, _object_header_active_bit, false);
		SET_BIT(object_header->flags, _object_header_requires_motion_bit, false);

		if (TEST_BIT(_object_mask_physically_simulated, object_header->type))
		{
			havok_object_deactivate(object_index);
		}

		if (object->object.flags.test(_object_garbage_bit))
		{
			match_assert(THIS_FILE, 1145, object_globals->active_garbage_object_count>0);
			object_globals->active_garbage_object_count -= 1;
		}
	}
}

void object_set_always_active(long object_index, bool always_active)
{
	object_datum *object = object_get(object_index);

	if (object->object.flags.test(_object_always_active_bit) != always_active)
	{
		object->object.flags.set(_object_always_active_bit, always_active);

		if (always_active)
		{
			object_wake(object_index);
			object_activate(object_index);
		}
	}
}

void object_wake(long object_index)
{
	object_header_datum *child_object_header = object_header_get(object_index);

	if (!TEST_BIT(child_object_header->flags, _object_header_awake_bit))
	{
		while (object_index != NONE)
		{
			object_header_datum *object_header = object_header_get(object_index);

			SET_BIT(object_header->flags, _object_header_awake_bit, true);
			object_index = object_get(object_index)->object.parent_object_index;
		}
	}
}

void object_reset(long object_index)
{
	object_set_velocities(object_index, global_zero_vector3d, global_zero_vector3d);
	object_set_at_rest(object_index, false);
	havok_object_delete(object_index);
	object_type_reset(object_index);
	havok_object_new(object_index);
}

void object_set_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location)
{
	object_set_position_direct(object_index, position, forward, up, location, false);
}

static void object_set_position_direct(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool is_editor_update)
{
	real_point3d fixed_position_storage;
	real_point3d *fixed_position = NULL;
	real_vector3d fixed_forward_storage;
	real_vector3d *fixed_forward = NULL;
	real_vector3d fixed_up_storage;
	real_vector3d *fixed_up = NULL;

	match_assert(THIS_FILE, 1347, object_get(object_index)->object.parent_object_index==NONE);

	if (position)
	{
		fixed_position_storage = *position;
		fixed_position = &fixed_position_storage;
	}

	if (forward)
	{
		fixed_forward_storage = *forward;
		fixed_forward = &fixed_forward_storage;
	}

	if (up)
	{
		fixed_up_storage = *up;
		fixed_up = &fixed_up_storage;
	}

	object_type_fix_transform(object_index, fixed_position, fixed_forward, fixed_up);

	if (object_set_position_internal(object_index, fixed_position, fixed_forward, fixed_up, location, true, true, is_editor_update, false))
	{
		/* it is still inside the map */
	}
#ifndef TAG_BUILD
	else if (simulation_query_object_is_predicted(object_index))
	{
		/* the server decides */
	}
#endif
	else
	{
		object_datum *object = object_get(object_index);

		error(_error_silent, "WARNING: %s went outside of the map at (%f %f %f) and was erased",
			object_describe(object_index),
			object->object.relative_position.x,
			object->object.relative_position.y,
			object->object.relative_position.z);
		object_delete(object_index);
	}

	object_wake(object_index);
}

static bool object_set_position_internal(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool update_node_matrices, bool update_havok_component, bool is_editor_update, bool ignore_map_attachment)
{
	object_datum *object = object_get(object_index);
	bool attached_to_map = object->object.flags.test(_object_connected_to_map_bit);
	bool valid_position = true;

#ifdef DEBUG
	{
		real_point3d desired_position = position ? *position : object->object.relative_position;
		real_vector3d desired_forward = forward ? *forward : object->object.forward;
		real_vector3d desired_up = up ? *up : object->object.up;

		match_assert_valid_real_point3d(THIS_FILE, 1231, &desired_position);
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1232, &desired_forward, &desired_up);

		{
			real_matrix4x3 matrix;

			matrix4x3_from_point_and_vectors(&matrix, &desired_position, &desired_forward, &desired_up);
			match_assert_valid_real_matrix4x3_named(THIS_FILE, 1242, &matrix, "object_set_position with an invalid position");
		}

		{
			real_matrix4x3 const *parent_node_matrix = NULL;
			bool parent_mirrored = false;
			real_matrix4x3 matrix;

			if (object->object.parent_object_index != NONE)
			{
				parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
				parent_mirrored = object_get(object->object.parent_object_index)->object.flags.test(_object_mirrored_bit);
			}

			object_compute_origin_matrix(object_index, &desired_position, &desired_forward, &desired_up, object->object.scale,
				object->object.flags.test(_object_mirrored_bit), parent_node_matrix, parent_mirrored, &matrix);
			match_assert_valid_real_matrix4x3_named(THIS_FILE, 1271, &matrix, "object_set_position with an invalid position");
		}
	}
#endif

	if (attached_to_map && !ignore_map_attachment)
	{
		object_disconnect_from_map(object_index);
	}

	if (position)
	{
		if (object->object.parent_object_index == NONE && !point_in_bounds(position, k_maximum_scenario_dimension))
		{
			valid_position = false;
		}

		if (valid_position)
		{
			object->object.relative_position = *position;
			simulation_action_object_update(object_index, FLAG(_simulation_object_update_position_bit));
		}
	}

	if (forward)
	{
		match_assert(THIS_FILE, 1301, up);

		object->object.forward = *forward;
		object->object.up = *up;
		simulation_action_object_update(object_index, FLAG(_simulation_object_update_forward_and_up_bit));
	}

	if (update_havok_component)
	{
		havok_object_set_position(object_index, position == NULL, is_editor_update);
	}

	if (update_node_matrices)
	{
		object_compute_node_matrices(object_index);
	}

	if (attached_to_map && !ignore_map_attachment)
	{
		object_reconnect_to_map(object_index, location);
	}

	return valid_position;
}

void object_set_position_in_editor(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location)
{
	object_set_position_direct(object_index, position, forward, up, location, true);

	if (TEST_BIT(_object_mask_physically_simulated, object_get_type(object_index)))
	{
		object_set_at_rest(object_index, false);
	}
}

void object_move_position(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location)
{
	match_assert(THIS_FILE, 1445, object_get(object_index)->object.parent_object_index==NONE);

	object_set_position_internal(object_index, position, forward, up, location, false, true, false, false);
	object_set_requires_motion(object_index);
}

void object_set_scale(long object_index, real scale, real interpolation_time)
{
	if (object_index != NONE && scale > 0.0f)
	{
		object_datum *object = object_get(object_index);
		real old_scale = object->object.scale;

		object->object.scale = scale;

		if (object_can_interpolate(object_index))
		{
			object_start_interpolation(object_index, interpolation_time);

			long original_node_orientation_count;
			real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 1478, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
			match_assert(THIS_FILE, 1479, original_node_orientations);
			real counter_scale = old_scale / scale;

			original_node_orientations->scale *= counter_scale;
			original_node_orientations->translation.x *= counter_scale;
			original_node_orientations->translation.y *= counter_scale;
			original_node_orientations->translation.z *= counter_scale;
		}

		object_compute_node_matrices(object_index);
	}
}

void object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_set_velocities_direct(object_index, translational_velocity, angular_velocity);

	if ((translational_velocity != NULL && magnitude_squared3d(translational_velocity) > 0.0001f)
		|| (angular_velocity != NULL && magnitude_squared3d(angular_velocity) > 0.0001f))
	{
		object_set_at_rest(object_index, false);
		object_wake(object_index);
		object_set_requires_motion(object_index);
	}
}

void object_set_velocities_direct(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity)
{
	object_set_velocities_internal(object_index, translational_velocity, angular_velocity, false);
	havok_object_set_velocities(object_index, translational_velocity, angular_velocity, true);
}

static void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only)
{
	object_datum *object = object_get(object_index);
#ifndef TAG_BUILD
	unsigned long simulation_updated_flags = 0;
#endif

	if (translational_velocity != NULL)
	{
		object->object.translational_velocity = *translational_velocity;
#ifndef TAG_BUILD
		SET_BIT(simulation_updated_flags, _simulation_object_update_translational_velocity_bit, true);
#endif
	}

	if (angular_velocity != NULL)
	{
		object->object.angular_velocity = *angular_velocity;
#ifndef TAG_BUILD
		SET_BIT(simulation_updated_flags, _simulation_object_update_angular_velocity_bit, true);
#endif
	}

#ifndef TAG_BUILD
	if (desired_velocities_only)
	{
	}
	else if (simulation_updated_flags != 0)
	{
		simulation_action_object_update(object_index, simulation_updated_flags);
	}
#endif
}

void object_set_desired_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active)
{
	object_set_velocities_internal(object_index, translational_velocity, angular_velocity, true);
	havok_object_set_velocities(object_index, translational_velocity, angular_velocity, force_active);
}

void object_apply_acceleration(long object_index, long node_index, real_point3d const *location, real_vector3d const *acceleration, real_vector3d const *angular_acceleration)
{
	long accelerated_object_index;
	real_vector3d new_translational_velocity;
	real_vector3d new_angular_velocity;

	if (havok_object_apply_acceleration(object_index, node_index, location, acceleration, angular_acceleration, &accelerated_object_index, &new_translational_velocity, &new_angular_velocity))
	{
		object_datum *accelerated_object = object_get(accelerated_object_index);

		accelerated_object->object.physics_flags.set(_object_at_rest_bit, false);
		object_wake(accelerated_object_index);
		object_set_requires_motion(accelerated_object_index);
		accelerated_object->object.translational_velocity = new_translational_velocity;
		accelerated_object->object.angular_velocity = new_angular_velocity;
	}
}

void object_placement_data_new(object_placement_data *data, long definition_index, long creator_object_index, s_damage_owner const *damage_owner)
{
	csmemset(data, 0, sizeof(object_placement_data));

	data->definition_index = definition_index;
	data->variant_name = _string_id_empty_string;
	data->flags = 0;
	data->forward = *global_forward3d;
	data->up = *global_up3d;
	data->scale = 1.0f;
	data->change_color_override_mask = 0;
	data->ai_state_type = NONE;
	data->bsp_placement_policy = _object_bsp_placement_policy_always;

	object_datum *creator_object = object_try_and_get(creator_object_index);

	if (creator_object != NULL)
	{
		data->creator_object_index = creator_object_index;
		data->creator_player_index = NONE;
		data->creator_team_index = NONE;
		SET_BIT(data->flags, _new_object_in_local_physics_bit, TEST_FLAG(creator_object->object.physics_flags, _object_in_local_physics_bit));

		if (TEST_BIT(_object_mask_unit, creator_object->object.object_identifier.get_type()))
		{
			unit_datum *creator_unit = (unit_datum *)creator_object;

			data->creator_player_index = creator_unit->unit.player_index;
			data->creator_team_index = creator_unit->unit.team_index;
		}
	}
	else
	{
		data->creator_object_index = NONE;
		data->creator_player_index = NONE;
		data->creator_team_index = NONE;
	}

	if (damage_owner != NULL)
	{
		data->damage_owner = *damage_owner;
	}
	else
	{
		data->damage_owner.damage_owner_object_index = NONE;
		data->damage_owner.damage_owner_player_index = NONE;
		data->damage_owner.damage_owner_team_index = NONE;
	}

	data->object_identifier.clear();
	data->scenario_datum_index = NONE;
	data->location_valid = false;
}

void object_placement_data_set_location(object_placement_data *data, location *location)
{
	match_assert(THIS_FILE, 1676, data!=NULL);
	match_assert(THIS_FILE, 1677, location!=NULL);

	data->location = *location;
	data->location_valid = true;
}

void object_get_dynamic_rendering_bounding_sphere(long object_index, real_point3d *center, real *radius)
{
	object_datum *object = object_get(object_index);
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	match_assert(THIS_FILE, 1668, center);
	match_assert(THIS_FILE, 1669, radius);

	if (definition->object.dynamic_light_bounding_sphere_radius > 0.0f)
	{
		point_from_line3d(&object->object.bounding_sphere_center, (real_vector3d const *)&definition->object.dynamic_light_bounding_sphere_offset, 1.0f, center);
		*radius = definition->object.dynamic_light_bounding_sphere_radius * object->object.scale;
	}
	else
	{
		*center = object->object.bounding_sphere_center;
		*radius = object->object.bounding_sphere_radius;
	}
}

void c_object_identifier::create_dynamic(e_object_type type)
{
	object_globals->object_identifier_salt++;

	m_type = type;
	m_source = _object_source_dynamic;
	m_origin_bsp_index = NONE;
	m_unique_id = object_globals->object_identifier_salt;
}

void c_object_identifier::create_from_scenario(e_object_type type, long unique_id)
{
	m_type = type;
	m_source = _object_source_editor;
	m_origin_bsp_index = NONE;
	m_unique_id = unique_id;
}

void c_object_identifier::create_from_structure(e_object_type type, short origin_bsp_index, long unique_id)
{
	m_type = type;
	m_source = _object_source_structure_object;
	m_origin_bsp_index = origin_bsp_index;
	m_unique_id = unique_id;
}

#ifdef TAG_BUILD
void c_object_identifier::create_legacy(e_object_type type, long unique_id)
{
	m_type = type;
	m_source = _object_source_legacy;
	m_origin_bsp_index = NONE;
	m_unique_id = unique_id;
}

long c_object_identifier::get_unique_id() const
{
	return m_unique_id;
}

long c_object_identifier::get_legacy_unique_id() const
{
	match_assert(THIS_FILE, 1745, get_source()==_object_source_legacy);

	return m_unique_id;
}

long c_object_identifier::get_structure_object_unique_id() const
{
	match_assert(THIS_FILE, 1752, get_source()==_object_source_structure_object);

	return m_unique_id;
}

long c_object_identifier::get_editor_unique_id() const
{
	match_assert(THIS_FILE, 1759, get_source()==_object_source_editor);

	return m_unique_id;
}

void c_object_identifier::set_origin_bsp(short origin_bsp_index)
{
	m_origin_bsp_index = origin_bsp_index;
}
#endif

s_scenario_object *c_object_identifier::find_scenario_object(long *out_scenario_object_index) const
{
	s_scenario_object *result = NULL;
	e_object_source source = get_source();

	if (source == _object_source_editor || source == _object_source_structure_object)
	{
		object_type_definition *type_definition = object_type_definition_get(get_type());

		if (type_definition->placement_tag_block_offset != NONE)
		{
			long datum_size = 0;
			tag_block *scenario_object_block = scenario_get_object_type_scenario_datums(global_scenario_get(), get_type(), &datum_size);

			for (long scenario_object_index = 0; scenario_object_index < scenario_object_block->count; scenario_object_index++)
			{
				s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_object_block, scenario_object_index, datum_size);

				if (scenario_object->object.object_identifier.is_equal(this))
				{
					result = scenario_object;

					if (out_scenario_object_index != NULL)
					{
						*out_scenario_object_index = scenario_object_index;
					}

					break;
				}
			}
		}
	}

	return result;
}

void c_object_identifier::clear_for_deletion()
{
	m_source = _object_source_none;
	m_origin_bsp_index = NONE;
	m_unique_id = NONE;
}

void c_object_identifier::clear()
{
	m_type = NONE;
	m_source = _object_source_none;
	m_origin_bsp_index = NONE;
	m_unique_id = NONE;
}

long object_new(object_placement_data *data)
{
	long object_index = NONE;
	bool out_of_memory = false;

	match_assert_valid_real_point3d(THIS_FILE, 1834, &data->position);
	match_assert_valid_real_vector3d_axes2(THIS_FILE, 1835, &data->forward, &data->up);
	match_assert_valid_real_vector3d(THIS_FILE, 1836, &data->angular_velocity);
	match_assert_valid_real_vector3d(THIS_FILE, 1837, &data->translational_velocity);
	match_assert(THIS_FILE, 1838, data->scale>0.0f);

	if (!TEST_BIT(data->flags, _new_object_exact_placement_bit) && data->definition_index != NONE)
	{
		object_type_adjust_placement(data);
	}

	if (data->definition_index != NONE)
	{
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, data->definition_index);
		s_model_definition *model_definition = NULL;
		object_type_definition *type_definition = object_type_definition_get((e_object_type)object_definition->object.type);

		if (object_definition->object.model.index != NONE)
		{
			model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		}

#ifdef DEBUG
		if (data->object_identifier.is_scenario_object())
		{
			long old_object_index = data->object_identifier.find_object_index();

			match_vassert(THIS_FILE, 1864, old_object_index == NONE, g_temporary_string.print("object_new creating duplicate of 0x%x", old_object_index));
		}
#endif

		if (TEST_BIT(_object_mask_physically_simulated, object_definition->object.type))
		{
			havok_memory_garbage_collect();
		}

		object_index = object_header_new(type_definition->game_datum_size);

		if (object_index == NONE)
		{
			out_of_memory = true;
		}
		else
		{
			object_header_datum *object_header = object_header_get(object_index);
			object_datum *object = object_get(object_index);
			bool object_blocks_initialized = false;
			bool object_type_initialized = false;
			bool success = true;
			bool has_animation = false;

			SET_BIT(object_header->flags, _object_header_post_update_bit, true);
			object_header->type = (byte)object_definition->object.type;
			object->definition_index = data->definition_index;

			if (data->object_identifier.get_source() == _object_source_none)
			{
				object->object.object_identifier.create_dynamic((e_object_type)object_definition->object.type);
				object->object.scenario_datum_index = NONE;
				object->object.structure_bsp_index = (char)global_structure_bsp_index_get();
			}
			else
			{
				if (object->object.object_identifier.is_scenario_object())
				{
					match_assert(THIS_FILE, 1906, data->scenario_datum_index!=NONE);
				}

				match_assert(THIS_FILE, 1909, data->object_identifier.get_type() == object_definition->object.type);

				object->object.object_identifier = data->object_identifier;
				object->object.scenario_datum_index = (short)data->scenario_datum_index;
				object->object.structure_bsp_index = (char)object->object.object_identifier.get_origin_bsp();
			}

			object->object.relative_position = data->position;
			object->object.forward = data->forward;
			object->object.up = data->up;
			object->object.translational_velocity = data->translational_velocity;
			object->object.angular_velocity = data->angular_velocity;
			object->object.scale = data->scale;
			object->object.flags.set(_object_mirrored_bit, TEST_BIT(data->flags, _new_object_mirrored_bit));
			object->object.flags.set(_object_uses_collidable_list_bit, model_definition != NULL && model_definition->collision_model.index != NONE);

			{
				long render_model_index;
				long collision_model_index;

				object->object.flags.set(_object_is_prt_and_lightmapped_bit, object_is_prt_and_lightmapped(object_index, &render_model_index, &collision_model_index));
			}

			object_header->cluster_index = NONE;
			scenario_location_clear(&object->object.location);
			object->object.first_cluster_reference_index = NONE;
			object->object.bsp_placement_policy = data->bsp_placement_policy;
			object->object.parent_object_index = NONE;
			object->object.next_object_index = NONE;
			object->object.first_child_object_index = NONE;
			object->object.name_index = NONE;
			object->object.multiplayer_spawn_monitor_index = NONE;
			object->object.shield_damage_decay_timer = NONE;
			object->object.body_damage_decay_timer = NONE;

			if (TEST_FLAG(object_definition->object.flags, _object_does_not_cast_shadow_bit))
			{
				object->object.flags.set(_object_shadowless_bit, true);
			}

			object_set_hidden(object_index, false);

			object->object.owner_team_index = data->damage_owner.damage_owner_team_index;
			object->object.owner_player_index = data->damage_owner.damage_owner_player_index;
			object->object.owner_object_index = data->damage_owner.damage_owner_object_index;
			object->object.model_variant_index = NONE;
			object->object.cached_render_state_index = NONE;
			object->object.structure_bsp_fake_lightprobe_block_index = NONE;
			object->object.physics_flags.clear();
			object->object.physics_flags.set(_object_at_rest_bit, TEST_BIT(data->flags, _new_object_at_rest_bit));
			object->object.havok_component_index = NONE;
			object->object.simulation_entity_index = NONE;
			object->object.simulation_flags.clear();
			object->object.destroyed_constraints = data->destroyed_constraints;
			object->object.loosened_constraints = data->loosened_constraints;

			{
				long node_count = 1;
				long region_count = 1;
				long damage_section_count = 0;
				bool can_interpolate = false;

				if (model_definition != NULL)
				{
					if (model_definition->runtime_nodes.count >= 1)
					{
						node_count = model_definition->runtime_nodes.count;
					}
					else
					{
						error(_error_category_objects, _error_silent, "object '%s' model '%s' has invalid node count %d!",
							tag_get_name(data->definition_index),
							tag_get_name(object_definition->object.model.index),
							model_definition->runtime_nodes.count);
					}

					if (model_definition->runtime_regions.count >= 1)
					{
						region_count = model_definition->runtime_regions.count;
					}
					else
					{
						error(_error_category_objects, _error_silent, "object '%s' model '%s' has invalid region count %d!",
							tag_get_name(data->definition_index),
							tag_get_name(object_definition->object.model.index),
							model_definition->runtime_regions.count);
					}

					if (model_definition->damage_info.count > 0)
					{
						s_model_damage_info *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);

						damage_section_count = damage_info->damage_sections.count;
					}

					if (model_definition->animation_graph.index != NONE)
					{
						c_animation_manager temp_manager;

						if (temp_manager.reset_graph(model_definition->animation_graph.index, object_definition->object.model.index, true))
						{
							has_animation = true;
							can_interpolate = !TEST_BIT(_object_mask_cannot_interpolate, object_definition->object.type);

							if (TEST_BIT(_object_mask_device, object_definition->object.type))
							{
								device_definition *device_definition = (struct device_definition *)tag_get(DEVICE_DEFINITION_TAG, data->definition_index);

								if (TEST_BIT(device_definition->device.flags, _device_allow_interpolation_bit))
								{
									can_interpolate = true;
								}
							}
						}
						else
						{
							error(_error_category_animation, _error_silent, "graph '%s' is not compatible with model '%s'",
								tag_name_strip_path(tag_get_name(model_definition->animation_graph.index)),
								tag_name_strip_path(tag_get_name(object_definition->object.model.index)));
						}
					}
				}

				match_vassert(THIS_FILE, 2069, object_definition->object.attachments.count <= SHORT_MAX/sizeof(s_object_attachment), "object_definition->object.attachments.count <= SHORT_MAX/sizeof(struct object_attachment)");
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.attachments), object_definition->object.attachments.count * sizeof(s_object_attachment), 0);
				match_assert(THIS_FILE, 2072, damage_section_count <= SHORT_MAX/sizeof(struct object_damage_section));
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.damage_sections), damage_section_count * sizeof(object_damage_section), 0);
				match_assert(THIS_FILE, 2075, object_definition->object.change_colors.count <= SHORT_MAX/(2*sizeof(real_rgb_color)));
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.change_colors), 2 * object_definition->object.change_colors.count * sizeof(real_rgb_color), 0);
				match_assert(THIS_FILE, 2078, node_count <= SHORT_MAX/(sizeof(real_matrix4x3)));
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.node_matrices), node_count * sizeof(real_matrix4x3), 0);
				match_assert(THIS_FILE, 2081, region_count <= SHORT_MAX/(2*sizeof(char)+sizeof(struct object_region_information)));
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.region_information), region_count * (2 * sizeof(char) + sizeof(object_region_information)), 0);
				match_assert(THIS_FILE, 2084, !can_interpolate || node_count <= SHORT_MAX/(sizeof(real_orientation)));
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.node_orientations), can_interpolate ? node_count * sizeof(real_orientation) : 0, 4);
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.original_node_orientations), can_interpolate ? node_count * sizeof(real_orientation) : 0, 4);
				success = success && object_header_block_allocate(object_index, offsetof(object_datum, object.animation_manager), has_animation ? sizeof(c_animation_manager) : 0, 0);
				success = success && havok_can_allocate_space_for_instance_of_object_definition(data->definition_index);
			}

			if (!success)
			{
				out_of_memory = true;
			}

			object = object_get(object_index);

			if (success)
			{
				if (has_animation)
				{
					match_assert(THIS_FILE, 2106, model_definition);
					match_assert(THIS_FILE, 2107, model_definition->animation_graph.index!=NONE);

					c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 2109, object)->object.animation_manager);

					animation_manager->initialize();

					bool graph_reset = animation_manager->reset_graph(model_definition->animation_graph.index, object_definition->object.model.index, true);

					match_assert(THIS_FILE, 2117, graph_reset);
					object->object.flags.set(_object_dynamic_lighting_recompute_bit, graph_reset);
				}

				if (object_definition->object.attachments.count > 0)
				{
					long attachment_count;
					s_object_attachment *attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 2133, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

					csmemset(attachments, NONE, attachment_count * sizeof(s_object_attachment));
				}

				object_blocks_initialized = true;
			}

			if (success)
			{
				success = success && object_type_new(object_index, data, &out_of_memory);
				object_type_initialized = true;
				object = object_get(object_index);
			}

			if (success)
			{
				bool automatically_deleted = TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit);

				if (TEST_BIT(data->flags, _new_object_disable_automatic_deletion_bit)
					|| TEST_BIT(data->flags, _new_object_disable_automatic_deletion_outside_map_bit))
				{
					object->object.flags.set(_object_deleted_when_deactivated_bit, false);
				}

				object_choose_variant(object_index, data->variant_name);
				object_choose_initial_permutation(object_index, data->disabled_regions);
				object_set_initial_change_colors(object_index, data->change_color_override_mask, data->change_color_overrides);
				object_initialize_vitality(object_index, NULL, NULL);
				object_compute_change_colors(object_index);
				object->object.emblem_info = data->emblem_info;

				if (object_has_animation_manager(object_index))
				{
					object_reset_interpolation(object_index);
				}

				object_compute_node_matrices(object_index);

				if (objects_can_connect_to_map())
				{
					if (!data->location_valid)
					{
						data->location_valid = object_find_initial_location(object_index, &data->location);
					}

					object_reconnect_to_map(object_index, data->location_valid ? &data->location : NULL);
				}

				object_postprocess_node_matrices(object_index);
				object_wake(object_index);
				object->object.physics_flags.set(_object_was_in_local_physics_bit, TEST_BIT(data->flags, _new_object_in_local_physics_bit));
				object_reconnect_to_physics(object_index);
				object_create_attachments(object_index);
				object_type_create_children(object_index);

				if (object_definition->object.creation_effect.index != NONE)
				{
					effect_new_from_object(object_definition->object.creation_effect.index, &data->damage_owner, object_index, 0.0f, 0.0f, NULL, NULL);
				}

				rasterizer_lens_flares_clear_for_object(object_index);
				object->object.flags.set(_object_deleted_when_deactivated_bit, automatically_deleted);
				object_early_mover_new(object_index);

				if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit)
					&& !TEST_BIT(object_header->flags, _object_header_active_bit)
					&& objects_can_connect_to_map())
				{
					if (TEST_BIT(data->flags, _new_object_disable_automatic_deletion_bit))
					{
					}
					else if (TEST_BIT(data->flags, _new_object_disable_automatic_deletion_outside_map_bit))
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

			if (!success)
			{
				if (object_type_initialized)
				{
					object_type_delete(object_index);
				}

				object_header_delete(object_index);
				object_index = NONE;
			}
		}
	}

	if (object_index == NONE && data->definition_index != NONE)
	{
		error(_error_category_objects, _error_log, "%s: cannot create %s",
			out_of_memory ? "OUT OF OBJECTS" : "OBJECT CREATION FAILED",
			tag_name_strip_path(tag_get_name(data->definition_index)));

		if (debug_last_out_of_memory_dump_game_time == NONE
			|| game_seconds_integer_to_ticks(5) + debug_last_out_of_memory_dump_game_time >= game_time_get())
		{
			objects_dump_memory();
			debug_last_out_of_memory_dump_game_time = game_time_get();
		}
	}

	return object_index;
}

void object_reinitialize_from_placement(long object_index, object_placement_data *data)
{
	match_assert(THIS_FILE, 2279, data);

	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	object->object.bsp_placement_policy = data->bsp_placement_policy;
	object->object.physics_flags.set(_object_at_rest_bit, TEST_BIT(data->flags, _new_object_at_rest_bit));
	object_choose_variant(object_index, data->variant_name);
	object_choose_initial_permutation(object_index, data->disabled_regions);
	object_set_initial_change_colors(object_index, data->change_color_override_mask, data->change_color_overrides);
	object->object.emblem_info = data->emblem_info;
}

void object_delete(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	if (!object_is_hidden(object_index) && object_is_connected_to_map(object_index))
	{
		object_connect_lights(object_index, true, false);
	}

	SET_BIT(object_header->flags, _object_header_being_deleted_bit, true);
	object_update_collision_culling(object_index);

	if (TEST_BIT(_object_mask_scenery, object_header->type))
	{
		scenery_detach_from_physics(object_index);
	}

	object_name_list_delete(object_index);
	object->object.object_identifier.clear_for_deletion();

	if (object->object.multiplayer_spawn_monitor_index != NONE)
	{
		game_engine_spawn_monitor_detach(object->object.multiplayer_spawn_monitor_index, object_index);
		match_assert(THIS_FILE, 2437, object->object.multiplayer_spawn_monitor_index==NONE);
	}

	object_early_mover_delete(object_index);
	object_set_garbage(object_index, false, NONE);
	simulation_action_object_delete(object_index);
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 2450, object->object.simulation_entity_index==NONE);
#endif
	object_scripting_clear_all_function_variables(object_index);
}

void object_delete_immediately(long object_index)
{
	object_pre_delete_recursive(object_index, true);
	object_delete_recursive(object_index, true);
}

static void object_pre_delete_recursive(long object_index, bool top_level_of_deletion)
{
	object_datum *object = object_get(object_index);

	object_delete(object_index);
	match_assert(THIS_FILE, 2306, !TEST_FLAG(object->object.flags, _object_garbage_bit));
	object_deleted_procs_call(object_index);

	for (long child_object_index = object->object.first_child_object_index; child_object_index != NONE;)
	{
		object_datum *child_object = object_get(child_object_index);
		long next_child_object_index = child_object->object.next_object_index;

#ifndef TAG_BUILD
		if (simulation_query_object_is_predicted(child_object_index))
		{
			object_stop_having_parent(child_object_index);
		}
		else
#endif
		{
			object_pre_delete_recursive(child_object_index, false);
		}

		child_object_index = next_child_object_index;
	}
}

static void object_delete_recursive(long object_index, bool top_level_of_deletion)
{
	object_datum *object = object_get(object_index);

	if (top_level_of_deletion)
	{
		if (object->object.parent_object_index != NONE)
		{
			object_detach_internal(object_index);
		}

		object_deactivate(object_index);

		if (TEST_FLAG(object->object.flags, _object_connected_to_map_bit))
		{
			object_disconnect_from_map(object_index);
		}
	}

	object_delete_attachments(object_index);

	for (long child_object_index = object->object.first_child_object_index; child_object_index != NONE;)
	{
		object_datum *child_object = object_get(child_object_index);
		long next_child_object_index = child_object->object.next_object_index;

		object_delete_recursive(child_object_index, false);
		child_object_index = next_child_object_index;
	}

	havok_object_delete(object_index);
	object_type_delete(object_index);
	object_header_delete(object_index);
}

static void object_reconnect_to_map(long object_index, location const *location)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;
	struct location computed_location;
	bool const was_outside_of_map = object_header->cluster_index == NONE;

	match_assert(THIS_FILE, 2481, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 2482, object->object.parent_object_index==NONE);
	match_assert(THIS_FILE, 2483, !TEST_BIT(object_header->flags, _object_header_connected_to_map_bit));
	match_assert(THIS_FILE, 2484, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 2485, !TEST_FLAG(object->object.flags, _object_connected_to_map_bit));
	match_assert(THIS_FILE, 2486, !TEST_FLAG(object->object.flags, _object_in_limbo_bit));
	match_assert(THIS_FILE, 2487, objects_can_connect_to_map());

	if (location == NULL)
	{
		scenario_location_from_point(&computed_location, &object->object.attached_bounds_center);
		location = &computed_location;

		if (location->cluster_index == NONE)
		{
			scenario_location_from_point(&computed_location, &object->object.relative_position);
		}
	}

	if (location->cluster_index != NONE)
	{
		object->object.location = *location;
		object_header->cluster_index = object->object.location.cluster_index;
		object->object.flags.set(_object_outside_of_map_bit, false);
	}
	else
	{
		object->object.flags.set(_object_outside_of_map_bit, true);
	}

	{
		unsigned long cluster_bitvector[BIT_VECTOR_SIZE_IN_LONGS(MAXIMUM_CLUSTERS_PER_STRUCTURE)];
		unsigned long const *override_cluster_bitvector = NULL;
		bool cluster_overflow = false;

		if (TEST_FLAG(object->object.flags, _object_cinematic_visibility_bit))
		{
			structure_bsp *structure_bsp = global_structure_bsp_get();

			csmemset(cluster_bitvector, NONE, BIT_VECTOR_SIZE_IN_LONGS(structure_bsp->clusters.count) * sizeof(unsigned long));
			override_cluster_bitvector = cluster_bitvector;
		}

		{
			s_object_cluster_payload payload;

			cluster_build_object_payload(object_index, &payload);
			cluster_partition_reconnect(
				TEST_FLAG(object->object.flags, _object_uses_collidable_list_bit) ? &collideable_object_cluster_partition : &noncollideable_object_cluster_partition,
				object_index,
				&object->object.first_cluster_reference_index,
				&object->object.attached_bounds_center,
				object->object.attached_bounds_radius,
				&object->object.location,
				override_cluster_bitvector,
				sizeof(payload),
				&payload,
				&cluster_overflow);
		}

		object->object.flags.set(_object_connected_to_map_bit, true);
		SET_BIT(object_header->flags, _object_header_connected_to_map_bit, true);

		if (cluster_overflow)
		{
			error(_error_category_objects, _error_silent, "### WARNING object %s touched too many clusters", tag_get_name(object->definition_index));
		}
	}

	object_connect_lights(object_index, false, true);

	{
		bool active = object_should_be_active(object_index, game_get_cluster_activation());

		if (active)
		{
			object_activate(object_index);
		}
#ifdef TAG_BUILD
		else if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit))
#else
		else if (TEST_FLAG(object->object.flags, _object_deleted_when_deactivated_bit) && !simulation_query_object_is_predicted(object_index))
#endif
		{
			object_delete(object_index);
		}
		else
		{
			object_deactivate(object_index);
		}
	}

	if (was_outside_of_map && object_header->cluster_index != NONE)
	{
		havok_object_new_recursive(object_index);
	}
}

static void object_disconnect_from_map(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 2593, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 2594, object->object.parent_object_index==NONE);
	match_assert(THIS_FILE, 2595, TEST_BIT(object_header->flags, _object_header_connected_to_map_bit));
	match_assert(THIS_FILE, 2596, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 2597, TEST_FLAG(object->object.flags, _object_connected_to_map_bit));
	match_assert(THIS_FILE, 2598, !TEST_FLAG(object->object.flags, _object_in_limbo_bit));
	match_assert(THIS_FILE, 2599, objects_can_connect_to_map());

	object_connect_lights(object_index, true, false);
	cluster_partition_disconnect(
		TEST_FLAG(object->object.flags, _object_uses_collidable_list_bit) ? &collideable_object_cluster_partition : &noncollideable_object_cluster_partition,
		object_index,
		&object->object.first_cluster_reference_index);

	object->object.flags.set(_object_connected_to_map_bit, false);
	SET_BIT(object_header->flags, _object_header_connected_to_map_bit, false);
}

bool objects_can_connect_to_map(void)
{
	return object_globals && object_globals->connected_to_structure_bsp;
}

void object_disconnect_from_physics(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 2628, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 2629, object->object.parent_object_index==NONE);
	match_assert(THIS_FILE, 2630, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 2631, TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit));

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		havok_component->disconnect_from_havok_world();
	}

	object->object.physics_flags.set(_object_connected_to_physics_bit, false);
}

void object_reconnect_to_physics(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;

	match_assert(THIS_FILE, 2652, DATUM_INDEX_TO_IDENTIFIER(object_index));
	match_assert(THIS_FILE, 2653, object->object.parent_object_index==NONE);
	match_assert(THIS_FILE, 2654, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 2655, !TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit));

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		havok_component->connect_to_havok_world();
	}

	object->object.physics_flags.set(_object_connected_to_physics_bit, true);
}

void object_notify_in_local_physics_object(long object_index, long local_physics_space_object_index)
{
	object_datum *object = object_get(object_index);

	object->object.physics_flags.set(_object_in_local_physics_bit, true);
	object->object.local_physics_space_object_index = local_physics_space_object_index;
}

long cluster_get_first_noncollideable_object(long *reference_index, long cluster_reference)
{
	long first_object_index = cluster_partition_get_first_datum_index(&noncollideable_object_cluster_partition, reference_index, cluster_reference);

	return first_object_index;
}

long cluster_get_next_noncollideable_object(long *reference_index)
{
	long next_object_index = cluster_partition_get_next_datum_index(&noncollideable_object_cluster_partition, reference_index);

	return next_object_index;
}

long cluster_get_first_collideable_object(long *reference_index, long cluster_reference)
{
	long first_object_index = cluster_partition_get_first_datum_index(&collideable_object_cluster_partition, reference_index, cluster_reference);

	return first_object_index;
}

long cluster_get_next_collideable_object(long *reference_index)
{
	long next_object_index = cluster_partition_get_next_datum_index(&collideable_object_cluster_partition, reference_index);

	return next_object_index;
}

static void cluster_build_object_payload(long object_index, s_object_cluster_payload *payload)
{
	object_datum const *object = object_get(object_index);
	word collision_cull_flags = 0;

	if (object->object.flags.test(_object_uses_collidable_list_bit))
	{
		collision_cull_flags = collision_compute_object_cull_flags(object_index);
	}

	match_assert(THIS_FILE, 2736, payload);

	payload->object_type = object->object.object_identifier.get_type();
	payload->object_collision_cull_flags = collision_cull_flags;
	payload->bounding_sphere_center = object->object.attached_bounds_center;
	payload->bounding_sphere_radius = object->object.attached_bounds_radius;
}

long cluster_get_first_collideable_object_and_payload(long *reference_index, long cluster_reference, s_object_cluster_payload const **payload)
{
	long first_object_index = cluster_partition_get_first_datum_and_payload(&collideable_object_cluster_partition, reference_index, cluster_reference, sizeof(s_object_cluster_payload), (void const **)payload);

	cluster_verify_object_payload(first_object_index, *payload);

	return first_object_index;
}

#ifdef DEBUG
static void cluster_verify_object_payload(long object_index, s_object_cluster_payload const *payload)
{
	if (object_index != NONE)
	{
		s_object_cluster_payload verify_payload;

		cluster_build_object_payload(object_index, &verify_payload);

		match_assert(THIS_FILE, 2758, payload->object_type==verify_payload.object_type);
		match_assert(THIS_FILE, 2759, payload->object_collision_cull_flags==verify_payload.object_collision_cull_flags);
		match_assert(THIS_FILE, 2760, realpoint3dcmp(&payload->bounding_sphere_center, &verify_payload.bounding_sphere_center));
		match_assert(THIS_FILE, 2761, realcmp(payload->bounding_sphere_radius, verify_payload.bounding_sphere_radius));
	}
}
#endif

long cluster_get_next_collideable_object_and_payload(long *reference_index, s_object_cluster_payload const **payload)
{
	long next_object_index = cluster_partition_get_next_datum_and_payload(&collideable_object_cluster_partition, reference_index, sizeof(s_object_cluster_payload), (void const **)payload);

	cluster_verify_object_payload(next_object_index, *payload);

	return next_object_index;
}

long cluster_get_first_noncollideable_object_and_payload(long *reference_index, long cluster_reference, s_object_cluster_payload const **payload)
{
	long first_object_index = cluster_partition_get_first_datum_and_payload(&noncollideable_object_cluster_partition, reference_index, cluster_reference, sizeof(s_object_cluster_payload), (void const **)payload);

	cluster_verify_object_payload(first_object_index, *payload);

	return first_object_index;
}

long cluster_get_next_noncollideable_object_and_payload(long *reference_index, s_object_cluster_payload const **payload)
{
	long next_object_index = cluster_partition_get_next_datum_and_payload(&noncollideable_object_cluster_partition, reference_index, sizeof(s_object_cluster_payload), (void const **)payload);

	cluster_verify_object_payload(next_object_index, *payload);

	return next_object_index;
}

short object_get_first_cluster(object_cluster_iterator *iterator, long object_index)
{
	short cluster_index;
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_datum const *parent_object = object_get(parent_object_index);

	iterator->cluster_partition = parent_object->object.flags.test(_object_uses_collidable_list_bit)
		? &collideable_object_cluster_partition
		: &noncollideable_object_cluster_partition;

	cluster_index = cluster_partition_get_first_cluster(iterator->cluster_partition, &iterator->reference_index, parent_object->object.first_cluster_reference_index);

	return cluster_index;
}

short object_get_next_cluster(object_cluster_iterator *iterator, long object_index)
{
	short cluster_index;

	match_assert(THIS_FILE, 2847, iterator->cluster_partition==&collideable_object_cluster_partition || iterator->cluster_partition==&noncollideable_object_cluster_partition);

	cluster_index = cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

void object_update_collision_culling(long object_index)
{
	object_header_datum const *object_header = object_header_get(object_index);
	object_datum const *object = object_header->datum;

	if (TEST_BIT(object_header->flags, _object_header_connected_to_map_bit) && object->object.flags.test(_object_uses_collidable_list_bit))
	{
		s_object_cluster_payload payload;

		cluster_build_object_payload(object_index, &payload);
		cluster_partition_update_payload(&collideable_object_cluster_partition, object_index, object->object.first_cluster_reference_index, sizeof(payload), &payload);
	}
}

real_matrix4x3 *object_get_node_matrix(long object_index, short node_index)
{
	long node_count;
	real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);

	match_assert(THIS_FILE, 2882, node_index>=0 && node_index<node_count);

	return &node_matrices[node_index];
}

real_matrix4x3 *object_get_node_matrices(long object_index, long *out_node_count)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 2892, out_node_count);

	return (real_matrix4x3 *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 2893, object)->object.node_matrices, sizeof(real_matrix4x3), out_node_count);
}

string_id object_get_attachment_marker_name(long object_index, short attachment_index)
{
	string_id result = _string_id_invalid;
	object_datum const *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	if (attachment_index >= 0 && attachment_index < match_assert_return(THIS_FILE, 2904, object_definition)->object.attachments.count)
	{
		object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2906, object_definition)->object.attachments, attachment_index, object_attachment_definition const);

		result = attachment->marker_name;
	}

	return result;
}

short internal_object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count, bool local_markers_only)
{
	long marker_object_index = object_index;
	short marker_count = 0;

	if (!local_markers_only)
	{
		marker_object_index = object_get_marker_object(object_index);
	}

	if (marker_object_index != NONE)
	{
		object_datum const *object = object_get(marker_object_index);
		struct object_definition const *object_definition = (struct object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 2961, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition const *model_definition = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
			long region_count;
			char *region_permutation_indices;
			long node_count;
			real_matrix4x3 const *node_matrices;

			object_get_region_information(marker_object_index, &region_count, &region_permutation_indices, NULL, NULL);
			node_matrices = object_get_node_matrices(marker_object_index, &node_count);

			match_assert(THIS_FILE, 2973, region_count==model_definition->runtime_regions.count);
			match_assert(THIS_FILE, 2974, node_count==model_definition->runtime_nodes.count);

			marker_count = render_model_get_markers_by_name(
				model_definition->render_model.index,
				name,
				region_permutation_indices,
				NONE,
				NULL,
				node_count,
				node_matrices,
				object->object.flags.test(_object_mirrored_bit),
				markers,
				maximum_marker_count);
		}
	}

	if (marker_count == 0)
	{
		object_datum const *object = object_get(object_index);

		match_assert(THIS_FILE, 2994, maximum_marker_count>0);

		markers->node_index = 0;
		matrix4x3_identity(&markers->node_matrix);
		markers->matrix = *object_get_node_matrix(object_index, 0);
		markers->radius = 0.0f;

		if (object->object.flags.test(_object_mirrored_bit))
		{
			negate_vector3d(&markers->matrix.left, &markers->matrix.left);
		}

		if (name == _string_id_empty_string)
		{
			marker_count = 1;
		}
	}

	return marker_count;
}

static long object_get_marker_object(long object_index)
{
	object_datum const *object = object_get(object_index);
	long marker_object_index;

	if (object->object.parent_object_index != NONE &&
		((object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index))->object.flags.test(_object_is_extension_of_parent_bit))
	{
		marker_object_index = object_get_marker_object(object->object.parent_object_index);
	}
	else if (object->object.flags.test(_object_hidden_bit) &&
		TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_item) &&
		item_in_hand(object_index))
	{
		marker_object_index = ((item_datum const *)object)->item.inventory_unit_index;
	}
	else
	{
		marker_object_index = object_index;
	}

	return marker_object_index;
}

short object_get_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count)
{
	return internal_object_get_markers_by_string_id(object_index, name, markers, maximum_marker_count, false);
}

short object_get_local_markers_by_string_id(long object_index, string_id name, object_marker *markers, short maximum_marker_count)
{
	return internal_object_get_markers_by_string_id(object_index, name, markers, maximum_marker_count, true);
}

void object_attach_to_marker(long parent_object_index, string_id parent_marker_name, long child_object_index, string_id child_marker_name)
{
	object_datum const *child_object = object_get(child_object_index);
	object_marker parent_marker;
	object_marker child_marker;

	match_assert(THIS_FILE, 3036, child_object->object.parent_object_index==NONE);

	object_deactivate(child_object_index);
	if (child_object->object.flags.test(_object_connected_to_map_bit))
	{
		object_disconnect_from_map(child_object_index);
	}

	object_get_markers_by_string_id(parent_object_index, parent_marker_name, &parent_marker, 1);
	object_get_markers_by_string_id(child_object_index, child_marker_name, &child_marker, 1);

	if (child_marker_name != NONE && child_marker_name != _string_id_empty_string)
	{
		object_align_marker_to_matrix(child_object_index, &child_marker, &parent_marker.matrix);
	}
	else
	{
		real_matrix4x3 inverted_matrix;
		real_point3d new_position;
		real_vector3d new_forward;
		real_vector3d new_up;

		matrix4x3_inverse(&child_marker.node_matrix, &inverted_matrix);
		matrix4x3_transform_point(&inverted_matrix, &parent_marker.matrix.position, &new_position);
		matrix4x3_transform_normal(&inverted_matrix, &parent_marker.matrix.forward, &new_forward);
		matrix4x3_transform_normal(&inverted_matrix, &parent_marker.matrix.up, &new_up);
		object_prepare_axis_vectors(child_object_index, &new_forward, &new_up);
		object_set_position_internal(child_object_index, &new_position, &new_forward, &new_up, NULL, true, true, false, false);
	}

	object_attach_to_node(parent_object_index, child_object_index, parent_marker.node_index);
}

static void object_prepare_axis_vectors(long object_index, real_vector3d *forward, real_vector3d *up)
{
	real_vector3d temp_right;

	match_assert(THIS_FILE, 3086, forward);
	match_assert(THIS_FILE, 3087, up);

	cross_product3d(forward, up, &temp_right);
	cross_product3d(&temp_right, forward, up);

	if (normalize3d(forward) > 0.0f)
	{
		if (normalize3d(up) > 0.0f)
		{
		}
		else
		{
			generate_up_vector3d(forward, up);
		}
	}
	else
	{
		object_datum const *object = object_get(object_index);

		*forward = object->object.forward;
		*up = object->object.up;
	}
}

void object_align_marker_to_matrix(long object_index, object_marker const *child_marker, real_matrix4x3 const *destination_matrix)
{
	object_datum const *object = object_get(object_index);
	real_matrix4x3 marker_transform_matrix;
	real_matrix4x3 final_matrix;

	match_assert(THIS_FILE, 3124, object);
	match_assert(THIS_FILE, 3125, child_marker);
	match_assert(THIS_FILE, 3126, destination_matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 3128, destination_matrix);

	matrix4x3_from_point_and_vectors(&final_matrix, &object->object.relative_position, &object->object.forward, &object->object.up);
	matrix4x3_inverse(&final_matrix, &marker_transform_matrix);
	matrix4x3_multiply(&marker_transform_matrix, &child_marker->matrix, &marker_transform_matrix);
	matrix4x3_inverse(&marker_transform_matrix, &marker_transform_matrix);
	matrix4x3_multiply(destination_matrix, &marker_transform_matrix, &final_matrix);

	{
		real_vector3d new_forward = final_matrix.forward;
		real_vector3d new_up = final_matrix.up;

		object_prepare_axis_vectors(object_index, &new_forward, &new_up);
		object_set_position_internal(object_index, &final_matrix.position, &new_forward, &new_up, NULL, true, true, false, false);
	}
}

void object_attach_to_node(long parent_object_index, long child_object_index, short parent_node_index)
{
	object_datum *child_object = object_get(child_object_index);
	bool valid_attach = true;

	if (child_object->object.parent_object_index != NONE || child_object->object.next_object_index != NONE)
	{
		match_vassert(THIS_FILE, 3168, child_object->object.parent_object_index == NONE, "cannot attach an object that is already a child");
		match_vassert(THIS_FILE, 3169, child_object->object.next_object_index == NONE, "cannot attach an object that is already part of a sibling chain");
		valid_attach = false;
	}

	if (TEST_BIT(_object_mask_item, child_object->object.object_identifier.get_type()))
	{
		item_datum const *child_item = (item_datum const *)child_object;

		if (child_item->item.flags.test(_item_in_unit_inventory_bit) && child_item->item.inventory_unit_index != parent_object_index)
		{
			match_vassert(THIS_FILE, 3181, child_item->item.inventory_unit_index == parent_object_index, "cannot attach an item that is in some other object's inventory");
			valid_attach = false;
		}
	}

	for (long object_index = parent_object_index; object_index != NONE;)
	{
		object_datum const *object = object_get(object_index);

		if (object_index == child_object_index)
		{
			valid_attach = false;
			break;
		}

		object_index = object->object.parent_object_index;
	}

	match_vassert(THIS_FILE, 3203, valid_attach, "cannot attach an object to one of its children");

	if (valid_attach)
	{
		object_header_datum *child_object_header = object_header_get(child_object_index);
		object_datum *parent_object = object_get(parent_object_index);
		real_matrix4x3 const *parent_node_matrix;
		bool child_requires_motion = TEST_BIT(child_object_header->flags, _object_header_requires_motion_bit);

		if (child_object->object.flags.test(_object_in_limbo_bit))
		{
			object_set_in_limbo(child_object_index, false);
		}

		object_deactivate(child_object_index);

		if (child_object->object.flags.test(_object_connected_to_map_bit))
		{
			object_disconnect_from_map(child_object_index);
		}

		if (child_object->object.physics_flags.test(_object_connected_to_physics_bit) &&
			!TEST_MASK(FLAG(child_object_header->type), _object_mask_machine))
		{
			object_disconnect_from_physics(child_object_index);
		}

		match_assert(THIS_FILE, 3238, !TEST_FLAG(child_object->object.flags, _object_in_limbo_bit));
		match_assert(THIS_FILE, 3239, !TEST_FLAG(child_object->object.flags, _object_connected_to_map_bit));
		match_assert(THIS_FILE, 3240, !TEST_BIT(child_object_header->flags, _object_header_active_bit));
		match_assert(THIS_FILE, 3241, !TEST_BIT(child_object_header->flags, _object_header_requires_motion_bit));

		parent_node_matrix = object_get_node_matrix(parent_object_index, parent_node_index);
		child_object->object.parent_object_index = parent_object_index;
		child_object->object.parent_node_index = parent_node_index;
		object_add_to_list(&parent_object->object.first_child_object_index, child_object_index);
		SET_BIT(child_object_header->flags, _object_header_child_bit, true);
		scenario_location_clear(&child_object->object.location);

		{
			real_matrix4x3 inverted_matrix;
			real_point3d new_position;
			real_vector3d new_forward;
			real_vector3d new_up;

			matrix4x3_inverse(parent_node_matrix, &inverted_matrix);
			matrix4x3_transform_point(&inverted_matrix, &child_object->object.relative_position, &new_position);
			matrix4x3_transform_normal(&inverted_matrix, &child_object->object.forward, &new_forward);
			matrix4x3_transform_normal(&inverted_matrix, &child_object->object.up, &new_up);
			object_prepare_axis_vectors(child_object_index, &new_forward, &new_up);
			object_set_position_internal(child_object_index, &new_position, &new_forward, &new_up, NULL, true, true, false, false);
		}

		object_set_at_rest(child_object_index, true);

		if (object_is_connected_to_map(parent_object_index))
		{
			object_connect_lights(child_object_index, false, true);
		}

		object_compute_node_matrices(child_object_index);
		SET_BIT(child_object_header->flags, _object_header_do_not_update_bit, true);

		{
			long ultimate_parent_object_index = object_get_ultimate_parent(child_object_index);
			object_header_datum const *ultimate_parent_header = object_header_get(ultimate_parent_object_index);

			if (!TEST_BIT(ultimate_parent_header->flags, _object_header_active_bit) &&
				ultimate_parent_header->cluster_index != NONE &&
				BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 3302, game_get_cluster_activation()), ultimate_parent_header->cluster_index))
			{
				object_activate(ultimate_parent_object_index);
			}

			if (child_requires_motion && !TEST_BIT(ultimate_parent_header->flags, _object_header_requires_motion_bit))
			{
				object_set_requires_motion(ultimate_parent_object_index);
			}
		}

		object_wake(parent_object_index);
		object_wake(child_object_index);

		if (child_object->object.havok_component_index == NONE)
		{
			havok_object_new_recursive(child_object_index);
		}
	}
}

static void object_detach_internal(long child_object_index)
{
	object_datum *child_object = object_get(child_object_index);
	object_header_datum *child_object_header = object_header_get(child_object_index);
	object_datum *parent_object = object_get(child_object->object.parent_object_index);

	object_remove_from_list(&parent_object->object.first_child_object_index, child_object_index);
	SET_BIT(child_object_header->flags, _object_header_child_bit, false);
	child_object->object.parent_object_index = NONE;
	child_object->object.parent_node_index = NONE;
}

void object_detach_from_node(long object_index, real_matrix4x3 const *parent_node_matrix)
{
	object_datum const *child_object = object_get(object_index);
	real_matrix4x3 object_translation_matrix;
	real_matrix4x3 object_rotation_matrix;
	real_matrix4x3 matrix;

	match_assert(THIS_FILE, 3359, child_object->object.parent_object_index==NONE);

	matrix4x3_translation(&object_translation_matrix, &child_object->object.relative_position);
	matrix4x3_rotation_from_vectors(&object_rotation_matrix, &child_object->object.forward, &child_object->object.up);
	matrix4x3_multiply(parent_node_matrix, &object_translation_matrix, &matrix);
	matrix4x3_multiply(&matrix, &object_rotation_matrix, &matrix);
	object_set_position(object_index, &matrix.position, &matrix.forward, &matrix.up, NULL);
}

void object_stop_having_parent(long object_index)
{
	object_datum const *object = object_get(object_index);

	if (object->object.parent_object_index != NONE)
	{
		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit))
		{
			unit_detach_from_parent(object_index);
		}
		else
		{
			object_detach(object_index);
		}

		match_assert(THIS_FILE, 3389, object->object.parent_object_index==NONE);
	}
}

void object_detach(long object_index)
{
	object_datum *child_object = object_get(object_index);
	object_datum const *parent_object = object_get(child_object->object.parent_object_index);
	bool attached_to_map = object_is_connected_to_map(child_object->object.parent_object_index);
	real_matrix4x3 const *parent_node_matrix = object_get_node_matrix(child_object->object.parent_object_index, child_object->object.parent_node_index);

	if (attached_to_map)
	{
		object_connect_lights(object_index, true, false);
	}

	object_detach_internal(object_index);
	object_detach_from_node(object_index, parent_node_matrix);

	if (attached_to_map)
	{
		object_reconnect_to_map(object_index, NULL);
	}

	if (!child_object->object.physics_flags.test(_object_disable_physics_bit) &&
		!TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_machine))
	{
		object_reconnect_to_physics(object_index);
	}

	object_set_velocities(object_index, &parent_object->object.translational_velocity, &parent_object->object.angular_velocity);
	object_activate(object_index);
	object_wake(object_index);
	child_object->object.flags.set(_object_created_with_parent_bit, false);
}

void object_set_at_rest(long object_index, bool at_rest)
{
	e_object_type object_type = object_get_type(object_index);
	object_datum *object = object_get(object_index);

	if (TEST_MASK(FLAG(object_type), _object_mask_physically_simulated) &&
		object->object.physics_flags.test(_object_connected_to_physics_bit) &&
		object->object.havok_component_index != NONE)
	{
		if (at_rest)
		{
		}
		else
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

			havok_component->force_activate();
			object->object.physics_flags.set(_object_at_rest_bit, false);
		}
	}
	else
	{
		object->object.physics_flags.set(_object_at_rest_bit, at_rest);
	}

	if (!at_rest)
	{
		object_wake(object_index);
	}

#ifndef TAG_BUILD
	if (TEST_MASK(FLAG(object_type), _object_mask_item))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_item_update_at_rest_bit));
	}
	else if (TEST_MASK(FLAG(object_type), _object_mask_projectile))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_projectile_update_at_rest_bit));
	}
#endif
}

bool object_is_at_rest(long object_index)
{
	object_datum const *object = object_get(object_index);

	return object->object.physics_flags.test(_object_at_rest_bit);
}

void object_set_hidden(long object_index, bool hidden)
{
	object_datum *object = object_get(object_index);

#ifdef DEBUG
	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_item))
	{
		item_datum const *item = (item_datum const *)object;

		if (item->item.flags.test(_item_in_unit_inventory_bit))
		{
			bool hidden_in_inventory = item->item.flags.test(_item_hidden_in_unit_inventory_bit);

			if (unit_does_not_show_readied_weapon(item->item.inventory_unit_index))
			{
				match_assert(THIS_FILE, 3521, hidden || !hidden_in_inventory);
			}
			else
			{
				match_assert(THIS_FILE, 3525, hidden==hidden_in_inventory);
			}
		}
	}
#endif

	if (hidden && !object->object.flags.test(_object_hidden_bit))
	{
		if (object_is_connected_to_map(object_index))
		{
			object_connect_lights(object_index, true, false);
		}

		object->object.flags.set(_object_hidden_bit, true);
		object_update_collision_culling(object_index);
	}
	else if (!hidden && object->object.flags.test(_object_hidden_bit))
	{
		object->object.flags.set(_object_hidden_bit, false);

		if (object_is_connected_to_map(object_index))
		{
			object_connect_lights(object_index, false, true);
		}

		object_update_collision_culling(object_index);
	}
}

inline bool object_is_hidden_internal(object_header_datum const *object_header, object_datum const *object)
{
	match_assert(THIS_FILE, 3579, object_header);
	match_assert(THIS_FILE, 3580, object);

	return TEST_BIT(object_header->flags, _object_header_being_deleted_bit) || TEST_FLAG(object->object.flags, _object_hidden_bit);
}

bool object_is_hidden_non_recursive(long object_index)
{
	object_header_datum const *object_header = object_header_get(object_index);
	object_datum const *object = object_get(object_index);

	return object_is_hidden_internal(object_header, object);
}

bool object_is_hidden(long object_index)
{
	bool hidden = false;

	do
	{
		object_header_datum const *object_header = object_header_get(object_index);
		object_datum const *object = object_header->datum;

		if (object_is_hidden_internal(object_header, object))
		{
			hidden = true;
			break;
		}

		object_index = object->object.parent_object_index;
	} while (object_index != NONE);

	return hidden;
}

bool object_is_connected_to_map(long object_index)
{
	long parent_object_index = object_get_ultimate_parent(object_index);
	object_header_datum const *parent_object_header = object_header_get(parent_object_index);

	return TEST_BIT(parent_object_header->flags, _object_header_connected_to_map_bit);
}

void object_set_shadowless(long object_index, bool shadowless)
{
	object_datum *object = object_get(object_index);

	if (shadowless)
	{
		object->object.flags.set(_object_shadowless_bit, true);
	}
	else
	{
		object_definition const *object_definition = (struct object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 3632, object_definition);

		object->object.flags.set(_object_shadowless_bit, object_definition->object.flags.test(_object_does_not_cast_shadow_bit));
	}
}

real_point3d *object_get_origin(long object_index, real_point3d *origin)
{
	object_datum *object = object_get(object_index);

	if (object->object.parent_object_index == NONE)
	{
		*origin = object->object.relative_position;
	}
	else
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_transform_point(parent_node_matrix, &object->object.relative_position, origin);
	}

	return origin;
}

real_point3d *object_get_center_of_mass(long object_index, real_point3d *center_of_mass)
{
	long ulimate_parent_index = object_get_ultimate_parent(object_index);
	object_datum *ulimate_parent_object = object_get(ulimate_parent_index);
	bool success = false;

	if (ulimate_parent_object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, ulimate_parent_object->object.havok_component_index, c_havok_component);
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (rigid_body_index != NONE)
		{
			havok_component->get_rigid_body_center_of_mass(rigid_body_index, center_of_mass);
			success = true;
		}
	}

	if (!success)
	{
		object_get_origin(object_index, center_of_mass);
		success = true;
	}

	return center_of_mass;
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
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 3711, forward, up);
	}
}

real_matrix4x3 *object_get_world_matrix(long object_index, real_matrix4x3 *matrix)
{
	object_datum *object = object_get(object_index);

	matrix4x3_from_point_and_vectors(matrix, &object->object.relative_position, &object->object.forward, &object->object.up);

	if (object->object.parent_object_index != NONE)
	{
		real_matrix4x3 *parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);

		matrix4x3_multiply(parent_node_matrix, matrix, matrix);
	}

	return matrix;
}

void object_get_velocities(long object_index, real_vector3d *translational_velocity, real_vector3d *angular_velocity)
{
	long ulitmate_parent_index = object_get_ultimate_parent(object_index);
	object_datum *object = object_get(ulitmate_parent_index);
	bool velocities_set = false;

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();

		if (rigid_body_index != NONE)
		{
			bool at_rest = object->object.physics_flags.test(_object_at_rest_bit);

			if (translational_velocity)
			{
				if (at_rest)
				{
					*translational_velocity = *global_zero_vector3d;
				}
				else
				{
					havok_component->get_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
				}
			}

			if (angular_velocity)
			{
				if (at_rest)
				{
					*angular_velocity = *global_zero_vector3d;
				}
				else
				{
					havok_component->get_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
				}
			}

			velocities_set = true;
		}
	}

	if (!velocities_set)
	{
		if (translational_velocity)
		{
			*translational_velocity = object->object.translational_velocity;
		}

		if (angular_velocity)
		{
			*angular_velocity = object->object.angular_velocity;
		}

		velocities_set = true;
	}

	match_assert(THIS_FILE, 3796, velocities_set);
}

location *object_get_location(long object_index, location *location)
{
	*location = object_get(object_get_ultimate_parent(object_index))->object.location;

	return location;
}

void object_start_interpolation(long object_index, real interpolation_time)
{
	object_datum *object = object_get(object_index);
	struct object_definition const *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	if (object_can_interpolate(object_index) && match_assert_return(THIS_FILE, 3819, object_definition)->object.model.index != NONE)
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 3821, object)->object.animation_manager);
		long node_orientation_count;
		long original_node_orientation_count;
		real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 3824, object)->object.node_orientations, sizeof(real_orientation), &node_orientation_count);
		real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 3825, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);

		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			match_assert(THIS_FILE, 3831, node_orientation_count==model->runtime_nodes.count);
			match_assert(THIS_FILE, 3832, original_node_orientation_count==model->runtime_nodes.count);
		}

		animation_manager->start_interpolation(interpolation_time, node_orientation_count, original_node_orientations, node_orientations);
		object_wake(object_index);
	}
}

void object_reset_interpolation(long object_index)
{
	object_datum *object = object_get(object_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 3849, object)->object.animation_manager);

	animation_manager->animation_interpolator()->disable();
	object_wake(object_index);
}

void object_offset_interpolation(long object_index, real_vector3d *offset)
{
	object_datum *object = object_get(object_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 3863, object)->object.animation_manager);

	match_assert(THIS_FILE, 3866, object_can_interpolate(object_index));

	if (animation_manager->animation_interpolator()->enabled())
	{
		long original_node_orientations_count;
		real_orientation *original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 3874, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientations_count);
		real_orientation *root_orientation;

		match_assert(THIS_FILE, 3876, MODEL_ROOT_NODE_INDEX<original_node_orientations_count);

		root_orientation = &original_node_orientations[MODEL_ROOT_NODE_INDEX];
		root_orientation->translation.x = root_orientation->translation.x + offset->i;
		root_orientation->translation.y = root_orientation->translation.y + offset->j;
		root_orientation->translation.z = root_orientation->translation.z + offset->k;

		object_wake(object_index);
	}
}

void object_set_region_permutation_direct(long object_index, string_id region_name, string_id permutation_name)
{
	object_datum *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3898, object_definition);

	if (object_definition->object.model.index != NONE)
	{
		long specified_region_index = model_find_region_by_name(object_definition->object.model.index, region_name);
		long region_count;
		char *region_permutation_indices;
		object_region_information *region_information;
		long old_region_count;
		char old_region_permutation_indices[MAXIMUM_REGIONS_PER_MODEL];

		object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, &region_information);
		old_region_count = region_count;

		match_assert(THIS_FILE, 3913, IN_RANGE(old_region_count, 0, MAXIMUM_REGIONS_PER_MODEL));

		csmemcpy(old_region_permutation_indices, region_permutation_indices, old_region_count);
		havok_notify_object_changing_region_permutation(object_index);

		for (long region_index = 0; region_index < region_count; region_index++)
		{
			if (region_index == specified_region_index || region_name == _string_id_empty_string)
			{
				long permutation_index = model_find_permutation_by_name(object_definition->object.model.index, region_index, permutation_name);

				if (permutation_index != NONE || permutation_name == _string_id_empty_string)
				{
					model_set_region_permutation_direct(object_definition->object.model.index, region_index, permutation_index, region_permutation_indices, region_information);
				}
			}
		}

		object_model_state_changed(object_index, old_region_count, old_region_permutation_indices);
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
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3963, object_definition);

	if (variant_name == _string_id_empty_string)
	{
		variant_name = object_definition->object.default_model_variant;
	}

	return model_find_variant_by_name(object_definition->object.model.index, variant_name);
}

static void object_choose_variant(long object_index, string_id variant_name)
{
	object_datum *object = object_get(object_index);
	long variant_index = object_lookup_variant_index_from_name(object_index, variant_name);

	match_assert(THIS_FILE, 3985, k_maximum_variants_per_model<=CHAR_MAX);
	match_assert(THIS_FILE, 3986, variant_index==NONE || (variant_index>=0 && variant_index<=CHAR_MAX));

	object->object.model_variant_index = (char)variant_index;
}

static void object_choose_initial_permutation(long object_index, long disabled_regions)
{
	object_datum *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 3998, object_definition);
	long region_count;
	char *region_permutation_indices;
	char *region_render_permutation_indices;
	object_region_information *region_information;
	long old_region_count;
	char old_region_permutation_indices[MAXIMUM_REGIONS_PER_MODEL];

	object_get_region_information(object_index, &region_count, &region_permutation_indices, &region_render_permutation_indices, &region_information);
	old_region_count = region_count;

	match_assert(THIS_FILE, 4009, IN_RANGE(old_region_count, 0, MAXIMUM_REGIONS_PER_MODEL));

	csmemcpy(old_region_permutation_indices, region_permutation_indices, old_region_count);

	if (object_definition->object.model.index != NONE)
	{
		model_select_initial_permutation(object_definition->object.model.index, object->object.model_variant_index, region_count, region_permutation_indices, region_information, disabled_regions);
	}
	else
	{
		for (long region_index = 0; region_index < region_count; region_index++)
		{
			region_permutation_indices[region_index] = 0;
			region_information[region_index].variant_permutation_index = NONE;
			region_information[region_index].region_state = 0;
			region_information[region_index].region_state_properties = 0;
		}
	}

	csmemcpy(region_render_permutation_indices, region_permutation_indices, region_count);
	object_model_state_changed(object_index, old_region_count, old_region_permutation_indices);
}

void object_get_region_information(long object_index, long *region_count, char **region_permutation_indices, char **region_render_permutation_indices, object_region_information **region_information)
{
	long const k_storage_per_region = sizeof(object_region_information) + 2 * sizeof(char);
	object_datum *object = object_get(object_index);
	char *char_data;

	match_assert(THIS_FILE, 4059, region_count);

	char_data = (char *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &object->object.region_information, sizeof(char), region_count);
	*region_count = *region_count / k_storage_per_region;

	if (region_permutation_indices)
	{
		*region_permutation_indices = char_data;
	}

	if (region_render_permutation_indices)
	{
		*region_render_permutation_indices = char_data + *region_count;
	}

	if (region_information)
	{
		*region_information = (object_region_information *)(char_data + *region_count * 2);
	}
}

static void object_model_state_changed(long object_index, long old_region_count, char const *old_region_permutation_indices)
{
	effects_object_model_state_changed(object_index);
	havok_notify_object_changed_region_permutation(object_index, old_region_count, old_region_permutation_indices);
}

void object_set_model_state(long object_index, long region_index, long model_state, bool force_new_state)
{
	object_datum *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 4089, object_definition);

	if (object_definition->object.model.index != NONE)
	{
		long region_count;
		char *region_permutation_indices;
		object_region_information *region_information;
		long old_region_count;
		char old_region_permutation_indices[MAXIMUM_REGIONS_PER_MODEL];

		object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, &region_information);

		match_assert(THIS_FILE, 4100, region_index==NONE || (region_index>=0 && region_index<region_count));

		old_region_count = region_count;

		match_assert(THIS_FILE, 4102, IN_RANGE(old_region_count, 0, MAXIMUM_REGIONS_PER_MODEL));

		csmemcpy(old_region_permutation_indices, region_permutation_indices, old_region_count);
		havok_notify_object_changing_region_permutation(object_index);
		model_set_state_or_property_per_region(object_index, object_definition->object.model.index, object->object.model_variant_index, region_index, model_state, force_new_state, NONE, 0, region_count, region_permutation_indices, region_information);
		object_model_state_changed(object_index, old_region_count, old_region_permutation_indices);
		object_wake(object_index);
	}
}

void object_set_model_state_property_per_region(long object_index, long region_index, long property_flag_index, short region_property_flag_value_bit_vector)
{
	object_datum *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 4135, object_definition);

	if (object_definition->object.model.index != NONE)
	{
		long region_count;
		char *region_permutation_indices;
		object_region_information *region_information;
		long old_region_count;
		char old_region_permutation_indices[MAXIMUM_REGIONS_PER_MODEL];

		object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, &region_information);

		match_assert(THIS_FILE, 4148, region_index==NONE || (region_index>=0 && region_index<region_count));

		old_region_count = region_count;

		match_assert(THIS_FILE, 4150, IN_RANGE(old_region_count, 0, MAXIMUM_REGIONS_PER_MODEL));

		csmemcpy(old_region_permutation_indices, region_permutation_indices, old_region_count);
		model_set_state_or_property_per_region(object_index, object_definition->object.model.index, object->object.model_variant_index, region_index, NONE, false, property_flag_index, region_property_flag_value_bit_vector, region_count, region_permutation_indices, region_information);
		object_model_state_changed(object_index, old_region_count, old_region_permutation_indices);
	}
}

void object_set_model_state_property(long object_index, long region_index, long property_flag_index, bool property_flag_value)
{
	object_set_model_state_property_per_region(object_index, region_index, property_flag_index, property_flag_value ? USHRT_MAX : 0);
}

void scripted_object_function_set(long function_index, real value)
{
	if (function_index >= 0 && function_index < NUMBEROF(object_globals->scripted_object_functions))
	{
		object_globals->scripted_object_functions[function_index] = PIN(value, 0.0f, 1.0f);
	}
}

bool object_get_function_value(long object_index, string_id function_name, real *out_function_magnitude)
{
	bool active = false;

	match_assert(THIS_FILE, 4295, out_function_magnitude!=NULL);

	*out_function_magnitude = 0.0f;

	if (object_scripting_get_function_variable(object_index, function_name, out_function_magnitude))
	{
		active = true;
	}
	else if (function_name == _string_id_empty_string || function_name == _string_id_one)
	{
		active = true;
		*out_function_magnitude = 1.0f;
	}
	else if (function_name == _string_id_zero)
	{
		active = false;
		*out_function_magnitude = 0.0f;
	}
	else if (object_index != NONE)
	{
		bool handled = object_type_compute_function_value(object_index, function_name, out_function_magnitude, &active);

		if (!handled)
		{
			object_datum *object = object_get(object_index);
			struct object_definition const *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 4323, object_definition);

			for (long function_index = 0; function_index < object_definition->object.functions.count; function_index++)
			{
				s_object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4328, object_definition)->object.functions, function_index, s_object_function_definition);

				if (function->export_name == function_name)
				{
					active = object_function_get_function_value(object_index, function, out_function_magnitude);
					handled = true;
				}
			}

			if (!handled && object->object.flags.test(_object_created_with_parent_bit) && object->object.parent_object_index != NONE)
			{
				active = object_get_function_value(object->object.parent_object_index, function_name, out_function_magnitude);
				handled = true;
			}
		}

		if (!handled)
		{
			object_datum *object = object_get(object_index);

			status_printf("object %s failed to find function %s", tag_name_strip_path(tag_get_name(object->definition_index)), string_id_get_string_const(function_name));
			active = false;
			*out_function_magnitude = 0.0f;
		}
	}

	return active;
}

static bool object_function_get_function_value(long object_index, s_object_function_definition *function, real *out_function_magnitude)
{
	bool active = false;
	real magnitude = 0.0f;
	bool mapping_controls_activation = !TEST_BIT(function->flags, _object_function_mapping_does_not_control_activation_bit);
	bool function_is_time_based = function->function.get_function_type() == c_function_definition::_function_type_periodic;

	if (object_scripting_get_function_variable(object_index, function->import_name, out_function_magnitude))
	{
		active = true;
	}
	else
	{
		object_type_compute_function_value(object_index, function->import_name, &magnitude, &active);

		if ((active || mapping_controls_activation) && !function_is_time_based)
		{
			if (TEST_BIT(function->flags, _object_function_invert_bit))
			{
				magnitude = 1.0f - magnitude;
			}

			magnitude = function->function.evaluate_and_map_to_output_range(magnitude, 1.0f);

			if (mapping_controls_activation)
			{
				active = magnitude > 0.0f;
			}
		}
		else if (function_is_time_based)
		{
			real time_in_seconds = game_ticks_to_seconds((real)game_time_get());

			if (TEST_BIT(function->flags, _object_function_random_time_offset_bit))
			{
				unsigned long random_seed = object_index;

				advance_random_seed(&random_seed);
				time_in_seconds += (real)(random_seed >> 16) * (1.0f / UNSIGNED_SHORT_MAX);
			}

			magnitude = function->function.evaluate_and_map_to_output_range(time_in_seconds, 1.0f) * magnitude;
		}

		if (function->scale_by != _string_id_empty_string)
		{
			real scale_magnitude;
			bool scale_active = object_get_function_value(object_index, function->scale_by, &scale_magnitude);

			magnitude = magnitude * scale_magnitude;
			active = active && scale_active;
		}

		if (active && function->lower_bound > 0.0f)
		{
			active = magnitude > function->lower_bound;
		}

		if (TEST_BIT(function->flags, _object_function_always_active_bit))
		{
			active = true;
		}

		if (function->turn_off_with_function_name != _string_id_empty_string && active)
		{
			real turn_off_magnitude = 0.0f;
			bool turn_off_active = false;

			object_type_compute_function_value(object_index, function->turn_off_with_function_name, &turn_off_magnitude, &turn_off_active);

			if (!turn_off_active)
			{
				active = false;
			}
		}

		if (!active)
		{
			magnitude = 0.0f;
		}
		else
		{
			magnitude = PIN(magnitude, 0.0f, 1.0f);
		}

		*out_function_magnitude = magnitude;
	}

	return active;
}

bool object_get_base_change_color_by_index(long object_index, long change_color_index, real_rgb_color *color)
{
	object_datum const *object = object_get(object_index);
	real_rgb_color *change_colors;
	long change_color_count;
	long number_of_change_colors;
	bool success = false;

	match_assert(THIS_FILE, 4373, color);
	match_assert(THIS_FILE, 4374, change_color_index>=0 && change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS);

	change_colors = (real_rgb_color *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4376, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

	match_assert(THIS_FILE, 4377, change_color_count%2 == 0);

	number_of_change_colors = change_color_count / 2;

	if (change_color_index >= 0 && change_color_index < number_of_change_colors)
	{
		*color = change_colors[change_color_index];
		success = true;
	}

	return success;
}

bool object_set_base_change_color_by_index(long object_index, long change_color_index, real_rgb_color const *color)
{
	object_datum *object = object_get(object_index);
	real_rgb_color *change_colors;
	long change_color_count;
	long number_of_change_colors;
	bool success = false;

	match_assert(THIS_FILE, 4403, color);
	match_assert(THIS_FILE, 4404, change_color_index>=0 && change_color_index<NUMBER_OF_OBJECT_CHANGE_COLORS);

	change_colors = (real_rgb_color *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4406, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

	match_assert(THIS_FILE, 4407, change_color_count%2 == 0);

	number_of_change_colors = change_color_count / 2;

	if (change_color_index >= 0 && change_color_index < number_of_change_colors)
	{
		change_colors[change_color_index] = *color;
		change_colors[number_of_change_colors + change_color_index] = *color;
		render_object_update_change_colors(object_index, true);
		success = true;
	}

	return success;
}

bool object_get_change_color(long object_index, long change_color_reference, real_rgb_color *color)
{
	object_datum const *object = object_get(object_index);
	real_rgb_color *change_colors;
	long change_color_count;
	long number_of_change_colors;
	bool success = false;

	match_assert(THIS_FILE, 4437, color);

	change_colors = (real_rgb_color *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 4439, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

	match_assert(THIS_FILE, 4440, change_color_count%2 == 0);

	number_of_change_colors = change_color_count / 2;

	if (change_color_reference >= 0 && change_color_reference < number_of_change_colors)
	{
		*color = change_colors[change_color_reference + number_of_change_colors];
		success = true;
	}

	return success;
}

void *object_try_and_get_and_verify_type(long object_index, unsigned long valid_type_flags)
{
	object_header_datum *object_header = (object_header_datum *)datum_try_and_get(object_header_data, object_index);
	object_datum *object = NULL;

	if (object_header && TEST_BIT(valid_type_flags, object_header->type))
	{
		object = object_header->datum;
	}

	return object;
}

void *object_try_and_get_unsafe_and_verify_type(long object_index, unsigned long valid_type_flags)
{
	object_header_datum *object_header = (object_header_datum *)datum_try_and_get_unsafe(object_header_data, object_index);
	object_datum *object = NULL;

	if (object_header && TEST_BIT(valid_type_flags, object_header->type))
	{
		object = object_header->datum;
	}

	return object;
}

#ifdef DEBUG
void *object_get_and_verify_type(long object_index, unsigned long valid_type_flags)
{
	object_datum *object = object_header_get(object_index)->datum;

	match_vassert(THIS_FILE, 4499, TEST_BIT(valid_type_flags, object->object.object_identifier.get_type()),
		csnzprintf(temporary, sizeof(temporary), "got an object type we didn't expect (expected one of 0x%08x but got #%d).", valid_type_flags, object->object.object_identifier.get_type()));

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
	short absolute_index;
	object_header_datum *header;
	object_datum *object = NULL;

	match_vassert(THIS_FILE, 4529, iterator->signature==OBJECT_ITERATOR_SIGNATURE, "uninitialized iterator passed to object_iterator_next()");

	data_verify(object_header_data);

	absolute_index = iterator->absolute_index;
	header = (object_header_datum *)object_header_data->data + absolute_index;

	while (absolute_index < object_header_data->count)
	{
		long index = absolute_index | (header->identifier << 16);

		absolute_index += 1;

		if (header->identifier && (header->flags & iterator->header_mask) == iterator->header_mask && TEST_BIT(iterator->type_mask, header->type))
		{
			iterator->index = index;
			object = header->datum;
			break;
		}

		header++;
	}

	iterator->absolute_index = absolute_index;

	return object;
}

long object_count(long object_type_flags, unsigned char object_header_flags)
{
	long count = 0;
	c_object_iterator<object_datum> iterator;

	iterator.begin(object_type_flags, object_header_flags);

	while (iterator.next())
	{
		count++;
	}

	return count;
}

long object_get_root_object(long object_index)
{
	while (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (!object->object.flags.test(_object_created_with_parent_bit))
		{
			break;
		}

		object_index = object->object.parent_object_index;
	}

	return object_index;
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

void object_get_closest_point_and_normal(long object_index, real_point3d const *input_point, real_point3d *closest_point, real_vector3d *closest_normal)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE
		&& calculate_closest_point_and_normal_on_havok_component(object->object.havok_component_index, input_point, closest_point, closest_normal))
	{
	}
	else
	{
		*closest_point = object->object.bounding_sphere_center;
		*closest_normal = *global_up3d;
	}
}

short objects_in_sphere(unsigned long class_flags, unsigned long type_flags, location const *location, real_point3d const *center, real radius, long *object_indices, short maximum_count)
{
	short cluster_indices[512];
	short cluster_count;
	short object_count = 0;

	match_assert(THIS_FILE, 4656, location);
	match_assert(THIS_FILE, 4657, center);
	match_assert(THIS_FILE, 4658, object_indices);

	if (!type_flags)
	{
		type_flags = _object_mask_all;
	}

	if (!class_flags)
	{
		class_flags = NONE;
	}

	cluster_count = structure_clusters_in_sphere(location->cluster_index, center, radius, NUMBEROF(cluster_indices), cluster_indices, NULL);

	object_marker_begin();

	for (short cluster_index_index = 0; cluster_index_index < cluster_count; cluster_index_index++)
	{
		short cluster_index = cluster_indices[cluster_index_index];

		if (TEST_BIT(class_flags, _object_class_collideable))
		{
			s_object_cluster_payload const *payload = NULL;
			long state;
			long object_index;

			for (object_index = cluster_get_first_collideable_object_and_payload(&state, cluster_index, &payload);
				object_index != NONE;
				object_index = cluster_get_next_collideable_object_and_payload(&state, &payload))
			{
				match_assert(THIS_FILE, 4683, payload!=NULL);

				if (TEST_BIT(type_flags, payload->object_type)
					&& object_mark(object_index)
					&& point_in_sphere(center, &payload->bounding_sphere_center, payload->bounding_sphere_radius + radius))
				{
					if (object_count < maximum_count)
					{
						object_indices[object_count++] = object_index;
					}
					else
					{
						object_marker_end();

						return object_count;
					}
				}
			}
		}

		if (TEST_BIT(class_flags, _object_class_noncollideable))
		{
			s_object_cluster_payload const *payload = NULL;
			long state;
			long object_index;

			for (object_index = cluster_get_first_noncollideable_object_and_payload(&state, cluster_index, &payload);
				object_index != NONE;
				object_index = cluster_get_next_noncollideable_object_and_payload(&state, &payload))
			{
				match_assert(THIS_FILE, 4712, payload!=NULL);

				if (TEST_BIT(type_flags, payload->object_type)
					&& object_mark(object_index)
					&& point_in_sphere(center, &payload->bounding_sphere_center, payload->bounding_sphere_radius + radius))
				{
					if (object_count < maximum_count)
					{
						object_indices[object_count++] = object_index;
					}
					else
					{
						object_marker_end();

						return object_count;
					}
				}
			}
		}
	}

	object_marker_end();

	return object_count;
}

short objects_in_clusters_by_indices(unsigned long class_flags, short cluster_count, short const *cluster_indices, short maximum_object_count, long *object_indices)
{
	short object_count = 0;

	if (!class_flags)
	{
		class_flags = NONE;
	}

	object_marker_begin();

	for (short cluster_index_index = 0; cluster_index_index < cluster_count; cluster_index_index++)
	{
		short cluster_index = cluster_indices[cluster_index_index];

		if (TEST_BIT(class_flags, _object_class_collideable))
		{
			long state;
			long object_index;

			for (object_index = cluster_get_first_collideable_object(&state, cluster_index);
				object_index != NONE;
				object_index = cluster_get_next_collideable_object(&state))
			{
				if (object_mark(object_index))
				{
					if (object_count < maximum_object_count)
					{
						object_indices[object_count++] = object_index;
					}
					else
					{
						object_marker_end();

						return object_count;
					}
				}
			}
		}

		if (TEST_BIT(class_flags, _object_class_noncollideable))
		{
			long state;
			long object_index;

			for (object_index = cluster_get_first_noncollideable_object(&state, cluster_index);
				object_index != NONE;
				object_index = cluster_get_next_noncollideable_object(&state))
			{
				if (object_mark(object_index))
				{
					if (object_count < maximum_object_count)
					{
						object_indices[object_count++] = object_index;
					}
					else
					{
						object_marker_end();

						return object_count;
					}
				}
			}
		}
	}

	object_marker_end();

	return object_count;
}

void object_set_scenario_permutation(long object_index, s_scenario_object_permutation *permutation)
{
}

long object_new_by_name(short name_index, bool displace_previous_object)
{
	scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4820, global_scenario_get())->object_names, name_index, scenario_object_name);
	long previous_object_index = object_name_list_lookup(name_index);
	long object_index = NONE;

	if (displace_previous_object && previous_object_index != NONE)
	{
		object_datum *object = object_get(previous_object_index);
		e_object_type object_type = object_get_type(previous_object_index);

		object_name_list_delete(previous_object_index);
		previous_object_index = NONE;

		object->object.scenario_datum_index = NONE;
		object->object.object_identifier.create_dynamic(object_type);
		object->object.bsp_placement_policy = _object_bsp_placement_policy_always;
	}

	if (previous_object_index == NONE)
	{
		scenario *scenario = global_scenario_get();
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4849, scenario)->object_names, name_index, scenario_object_name);
		match_assert(THIS_FILE, 4851, object_name);

		if (object_name->runtime_scenario_datum_index != NONE)
		{
			long placement_tag_block_element_size;
			tag_block *scenario_datums = scenario_get_object_type_scenario_datums(scenario, (e_object_type)object_name->runtime_object_type, &placement_tag_block_element_size);
			tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, (e_object_type)object_name->runtime_object_type);
			s_scenario_object *scenario_object = (s_scenario_object *)tag_block_get_element_with_size(scenario_datums, object_name->runtime_scenario_datum_index, placement_tag_block_element_size);
			match_assert(THIS_FILE, 4859, scenario_object);

			match_assert(THIS_FILE, 4860, scenario_object->header.name_index == name_index);

			if (displace_previous_object)
			{
				editor_orphan_object((e_object_type)object_name->runtime_object_type, object_name->runtime_scenario_datum_index);
			}

			object_index = object_new_from_scenario((e_object_type)object_name->runtime_object_type, object_name->runtime_scenario_datum_index, scenario_object, scenario_palette, false);
		}
		else
		{
			match_vassert(THIS_FILE, 4871, game_in_editor(), "object_name did not have a valid runtime_scenario_datum_index");
		}
	}
	else
	{
		error(_error_silent, "an object with the name '%s' already exists!", TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 4876, global_scenario_get())->object_names, name_index, scenario_object_name)->name);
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
		g_object_name_list[name_index] = object_index;
	}
}

void object_attach_simulation_entity(long object_index, long simulation_entity_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4907, simulation_entity_index!=NONE);
	match_assert(THIS_FILE, 4908, object->object.simulation_entity_index==NONE);

	object->object.simulation_entity_index = simulation_entity_index;
	object_type_attach_simulation_entity(object_index);
}

void object_rotate_simulation_entity(long object_index, long simulation_entity_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4926, simulation_entity_index!=NONE);
	match_assert(THIS_FILE, 4927, object->object.simulation_entity_index!=NONE);
#ifndef TAG_BUILD
	match_assert(THIS_FILE, 4929, simulation_entity_indices_are_equivalent(simulation_entity_index, object->object.simulation_entity_index));
#endif

	object->object.simulation_entity_index = simulation_entity_index;
}

void object_detach_simulation_entity(long object_index, long simulation_entity_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 4945, simulation_entity_index!=NONE);
	match_assert(THIS_FILE, 4946, object->object.simulation_entity_index==simulation_entity_index);

	object_type_detach_simulation_entity(object_index);
	object->object.simulation_entity_index = NONE;
	object->object.simulation_flags.clear();
}

void objects_detach_from_simulation(void)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (object->object.simulation_entity_index != NONE)
		{
			object_detach_simulation_entity(iterator.get_index(), object->object.simulation_entity_index);
		}
	}
}

void objects_handle_deleted_object(long deleted_object_index)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_type_handle_deleted_object(iterator.get_index(), deleted_object_index);
	}
}

void objects_handle_deleted_player(long deleted_player_index)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_type_handle_deleted_player(iterator.get_index(), deleted_player_index);
	}
}

void object_set_garbage(long object_index, bool garbage, long garbage_timer)
{
	object_datum *object = object_get(object_index);

#ifdef DEBUG
	for (long garbage_object_index = object_globals->first_garbage_object_index; garbage_object_index != NONE; )
	{
		object_datum *garbage_object = object_get(garbage_object_index);

		match_assert(THIS_FILE, 5022, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));

		garbage_object_index = garbage_object->object.next_garbage_object_index;
	}
#endif

	if (garbage)
	{
		if (!object->object.flags.test(_object_garbage_bit) && !object->object.flags.test(_object_cannot_be_garbage_bit))
		{
			object_header_datum *object_header = object_header_get(object_index);

			object->object.next_garbage_object_index = object_globals->first_garbage_object_index;
			object_globals->first_garbage_object_index = object_index;
			object->object.flags.set(_object_garbage_bit, true);

			if (TEST_BIT(object_header->flags, _object_header_active_bit))
			{
				match_assert(THIS_FILE, 5045, object_globals->active_garbage_object_count<k_maximum_objects_per_map);

				object_globals->active_garbage_object_count += 1;
			}
		}

		object->object.recycling_time = _tmpl_MAX<long>(object->object.recycling_time, game_time_get() + garbage_timer);
	}
	else if (object->object.flags.test(_object_garbage_bit))
	{
		object_header_datum *object_header = object_header_get(object_index);
		long *garbage_object_index_reference = &object_globals->first_garbage_object_index;

		while (*garbage_object_index_reference != object_index)
		{
			object_datum *garbage_object = object_get(*garbage_object_index_reference);

			garbage_object_index_reference = &garbage_object->object.next_garbage_object_index;
		}

		*garbage_object_index_reference = object->object.next_garbage_object_index;
		object->object.next_garbage_object_index = NONE;
		object->object.flags.set(_object_garbage_bit, false);

		if (TEST_BIT(object_header->flags, _object_header_active_bit))
		{
			match_assert(THIS_FILE, 5081, object_globals->active_garbage_object_count>0);

			object_globals->active_garbage_object_count -= 1;
		}
	}

#ifdef DEBUG
	for (long garbage_object_index = object_globals->first_garbage_object_index; garbage_object_index != NONE; )
	{
		object_datum *garbage_object = object_get(garbage_object_index);

		match_assert(THIS_FILE, 5096, TEST_FLAG(garbage_object->object.flags, _object_garbage_bit));

		garbage_object_index = garbage_object->object.next_garbage_object_index;
	
	}
#endif
}

void object_set_in_limbo(long object_index, bool in_limbo)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5112, object->object.parent_object_index==NONE);

	if (in_limbo)
	{
		object_deactivate(object_index);

		if (object->object.flags.test(_object_connected_to_map_bit))
		{
			object_disconnect_from_map(object_index);
		}
	}

	object->object.flags.set(_object_in_limbo_bit, in_limbo);

	if (!in_limbo && !object->object.flags.test(_object_connected_to_map_bit) && objects_can_connect_to_map())
	{
		object_reconnect_to_map(object_index, NULL);
	}
}

void object_set_requires_motion(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	if (TEST_BIT(object_header->flags, _object_header_child_bit))
	{
		object_index = object_get_ultimate_parent(object_index);
		object_header = object_header_get(object_index);
	}

	if (TEST_BIT(object_header->flags, _object_header_active_bit))
	{
		object_wake(object_index);
		SET_BIT(object_header->flags, _object_header_requires_motion_bit, true);
	}

	recursive_wake_children_awoken_by_movement(object_index);
}

bool object_visible_to_any_player(long object_index)
{
	bool inside_pvs = false;
	bool visible = false;

	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_header_datum *parent_object_header = object_header_get(parent_object_index);
		object_datum *parent_object = object_get(parent_object_index);

		if (TEST_BIT(parent_object_header->flags, _object_header_active_bit)
			&& parent_object->object.flags.test(_object_connected_to_map_bit)
			&& !parent_object->object.flags.test(_object_outside_of_map_bit))
		{
			unsigned long const *pvs = game_get_cluster_pvs();
			object_cluster_iterator iterator;
			short cluster_index;

			for (cluster_index = object_get_first_cluster(&iterator, parent_object_index);
				cluster_index != NONE;
				cluster_index = object_get_next_cluster(&iterator, parent_object_index))
			{
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 5200, pvs), cluster_index))
				{
					inside_pvs = true;
					break;
				}
			}
		}
	}

	if (inside_pvs)
	{
		object_datum *object = object_get(object_index);
		real radius_squared = SQR(object->object.bounding_sphere_radius);
		real visibility_distance_squared;
		long player_index;

		{
			object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
			match_assert(THIS_FILE, 5220, object_definition);

			if (object_definition->object.model.index != NONE)
			{
				s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

				if (model_definition->level_of_detail.disappear_distance > 0.0f)
				{
					visibility_distance_squared = SQR(k_object_maximum_visibility_distance_multiplier * model_definition->level_of_detail.disappear_distance);
				}
				else
				{
					visibility_distance_squared = SQR(k_object_default_maximum_visibility_distance);
				}
			}
			else
			{
				visibility_distance_squared = 0.0f;
			}
		}

		for (player_index = data_next_index(player_data, NONE); player_index != NONE; player_index = data_next_index(player_data, player_index))
		{
			player_datum *player = player_get(player_index);

			if (player->unit_index != NONE)
			{
				real_point3d player_position;
				real player_distance_squared;

				unit_get_head_position(player->unit_index, &player_position);
				player_distance_squared = distance_squared3d(&player_position, &object->object.bounding_sphere_center);

				{
					long zoom_level = unit_get_zoom_level(player->unit_index);
					real magnification = unit_get_zoom_magnification(player->unit_index, (short)zoom_level);

					if (magnification > 0.0001f)
					{
						player_distance_squared /= magnification * magnification;
					}
				}

				if (player_distance_squared < radius_squared)
				{
					visible = true;
					break;
				}
				else if (player_distance_squared < visibility_distance_squared)
				{
					unit_datum *unit = unit_get(player->unit_index);
					real_vector3d eye_to_point;
					real distance;
					real sloppy_maximum_field_of_view = 0.78539816f;

					vector_from_points3d(&player_position, &object->object.bounding_sphere_center, &eye_to_point);
					distance = normalize3d(&eye_to_point);

					if (dot_product3d(&eye_to_point, &unit->unit.desired_aiming_vector) >
						cosine(arctangent(object->object.bounding_sphere_radius, distance) + sloppy_maximum_field_of_view))
					{
						visible = true;
						break;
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
	object_header_datum *object_header;
	short object_header_index;

	csmemset(information, 0, sizeof(objects_information));

	for (object_header_index = 0, object_header = (object_header_datum *)object_header_data->data;
		object_header_index < object_header_data->count;
		object_header_index++, object_header++)
	{
		if (object_header->identifier)
		{
			information->object_count += 1;

			if (TEST_BIT(object_header->flags, _object_header_active_bit))
			{
				information->active_object_count += 1;
			}
		}
	}

	information->free_object_count = k_maximum_objects_per_map - information->object_count;
	information->active_garbage_count = object_globals->active_garbage_object_count;
	information->used_memory = 1.0f - (real)memory_pool_get_free_size(object_memory_pool) / OBJECT_MEMORY_POOL_SIZE;
	information->contiguous_free_memory = (real)memory_pool_get_contiguous_free_size(object_memory_pool) / OBJECT_MEMORY_POOL_SIZE;
}

bool object_definition_predict(long definition_index, bool predict_low)
{
	bool all_resources_ready = true;

	if (definition_index != NONE)
	{
		if (predict_low)
		{
			all_resources_ready = predicted_resources_precache_low(&match_assert_return(THIS_FILE, 5369, object_definition_get(definition_index))->object.predicted_resources);
		}
		else
		{
			all_resources_ready = predicted_resources_precache_important(&match_assert_return(THIS_FILE, 5374, object_definition_get(definition_index))->object.predicted_resources);
		}
	}

	return all_resources_ready;
}

bool object_definition_predict_all(long definition_index)
{
	return object_definition_predict(definition_index, false);
}

bool object_definition_predict_low(long definition_index)
{
	return object_definition_predict(definition_index, true);
}

void hs_object_definition_predict_low(long definition_index)
{
	if (geometry_cache_debug_options.block_warning)
	{
		console_printf("predict low: %s", tag_get_name(definition_index));
	}

	object_definition_predict_low(definition_index);
}

void hs_object_definition_predict_all(long definition_index)
{
	if (geometry_cache_debug_options.block_warning)
	{
		console_printf("predict all: %s", tag_get_name(definition_index));
	}

	object_definition_predict_all(definition_index);
}

bool object_predict_all(long object_index)
{
	return object_predict(object_index, false);
}

static bool object_predict(long object_index, bool predict_low)
{
	bool all_resources_ready = true;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		if (geometry_cache_debug_options.block_warning)
		{
			console_printf("object predict");
		}

		all_resources_ready &= object_definition_predict(object->definition_index, predict_low);

		for (long child_index = object->object.first_child_object_index; child_index != NONE; )
		{
			object_datum *child = object_get(child_index);

			all_resources_ready &= object_predict(child_index, predict_low);
			child_index = child->object.next_object_index;
		}
	}

	return all_resources_ready;
}

bool object_predict_low(long object_index)
{
	return object_predict(object_index, true);
}

void object_cinematic_lod(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_lod_bit, beautiful);
	}
}

void object_uses_cinematic_lighting(long object_index, bool uses_cinematic_lighting)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_uses_cinematic_lighting_bit, uses_cinematic_lighting);
	}
}

void cinematic_lighting_set_primary_light(real pitch, real yaw, real red, real green, real blue)
{
	real_euler_angles2d direction;

	set_real_euler_angles2d(&direction, k_degrees_to_radians * pitch, k_degrees_to_radians * yaw);
	vector3d_from_euler_angles2d(&object_globals->cinematic_lighting.distant_lights[0].direction, &direction);
	negate_vector3d(&object_globals->cinematic_lighting.distant_lights[0].direction, &object_globals->cinematic_lighting.distant_lights[0].direction);
	set_real_rgb_color(&object_globals->cinematic_lighting.distant_lights[0].color, red, green, blue);

	object_globals->cinematic_lighting.shadow_vector = object_globals->cinematic_lighting.distant_lights[0].direction;
	object_globals->cinematic_lighting.radiosity_accuracy = 0.8f;
	object_globals->cinematic_lighting.shadow_opacity = 0.8f;
	object_globals->cinematic_lighting.cinematic_light_index = NONE;
}

void cinematic_lighting_set_secondary_light(real pitch, real yaw, real red, real green, real blue)
{
	real_euler_angles2d direction;

	set_real_euler_angles2d(&direction, k_degrees_to_radians * pitch, k_degrees_to_radians * yaw);
	vector3d_from_euler_angles2d(&object_globals->cinematic_lighting.distant_lights[1].direction, &direction);
	negate_vector3d(&object_globals->cinematic_lighting.distant_lights[1].direction, &object_globals->cinematic_lighting.distant_lights[1].direction);
	set_real_rgb_color(&object_globals->cinematic_lighting.distant_lights[1].color, red, green, blue);
}

void cinematic_lighting_set_ambient_light(real red, real green, real blue)
{
	set_real_rgb_color(&object_globals->cinematic_lighting.ambient_color, red, green, blue);
}

render_lighting *objects_get_cinematic_lighting(void)
{
	return &object_globals->cinematic_lighting;
}

void object_cinematic_collision(long object_index, bool beautiful)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_collision_bit, beautiful);
		object_update_collision_culling(object_index);
	}
}

void object_cinematic_visibility(long object_index, bool visible)
{
	if (object_index != NONE)
	{
		object_get(object_index)->object.flags.set(_object_cinematic_visibility_bit, visible);
	}
}

void object_set_damage_owner(long object_index, s_damage_owner const *damage_owner)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5582, damage_owner);

	object->object.owner_object_index = damage_owner->damage_owner_object_index;
	object->object.owner_player_index = damage_owner->damage_owner_player_index;
	object->object.owner_team_index = damage_owner->damage_owner_team_index;
}

void object_get_damage_owner(long object_index, s_damage_owner *damage_owner)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5597, damage_owner);

	damage_owner->damage_owner_object_index = object->object.owner_object_index;
	damage_owner->damage_owner_player_index = object->object.owner_player_index;
	damage_owner->damage_owner_team_index = object->object.owner_team_index;
}

bool object_force_inside_bsp(long object_index, real_point3d const *known_good_point, long ignore_object_index)
{
	unsigned long const flags =
		FLAG(_collision_test_structure_bit) |
		FLAG(_collision_test_instanced_geometry_bit) |
		FLAG(_collision_test_front_facing_surfaces_bit) |
		FLAG(_collision_test_try_to_keep_location_valid_bit);
	object_datum *object = object_get(object_index);
	collision_result collision;
	bool success = false;

	match_assert(THIS_FILE, 5618, object->object.parent_object_index==NONE);

	collision_log_begin_user(THIS_FILE, 5620, _collision_user_objects);

	if (collision_test_line(flags, known_good_point, &object->object.relative_position, object_index, ignore_object_index, &collision) ||
		object->object.location.cluster_index == NONE)
	{
		if (collision.location.cluster_index != NONE)
		{
			object_set_position(object_index, &collision.point, NULL, NULL, &collision.location);
			success = true;
		}
	}
	else
	{
		success = true;
	}

	collision_log_end_user(THIS_FILE, 5641);

	return success;
}

static long object_header_new(short size)
{
	long object_index = datum_new(object_header_data);

	if (object_index != NONE)
	{
		object_header_datum *object_header = object_header_get(object_index);

		if (memory_pool_block_allocate(object_memory_pool, (void **)&object_header->datum, size))
		{
			object_header->data_size = size;
			csmemset(object_header->datum, 0, size);
		}
		else
		{
			datum_delete(object_header_data, object_index);
			object_index = NONE;
		}
	}

	return object_index;
}

static void object_header_delete(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);

	object_header->flags = 0;

	if (object_header->datum)
	{
		match_assert(THIS_FILE, 5681, !TEST_FLAG(object_header->datum->object.physics_flags, _object_allocated_havok_component_bit));

		memory_pool_block_free(object_memory_pool, (void **)&object_header->datum);
		object_header->datum = NULL;
	}

	datum_delete(object_header_data, object_index);
}

#ifdef DEBUG
void *object_header_block_get(long object_index, object_header_block_reference const *reference)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5699, reference->offset>0);
	match_assert(THIS_FILE, 5700, reference->size>0);
	match_assert(THIS_FILE, 5701, reference->offset+reference->size<=object_header->data_size);

	return (byte *)object + reference->offset;
}

void *object_header_block_get_with_count(long object_index, object_header_block_reference const *reference, unsigned int element_size, long *element_count)
{
	void *block;

	match_assert(THIS_FILE, 5714, element_count);

	if (reference->offset != NONE)
	{
		block = object_header_block_get(object_index, reference);

		match_assert(THIS_FILE, 5720, reference->size%element_size == 0);

		*element_count = reference->size / element_size;
	}
	else
	{
		block = NULL;
		*element_count = 0;
	}

	return block;
}
#endif

bool object_header_block_allocate(long object_index, short block_reference_offset, short size, short alignment_bits)
{
	object_header_datum *object_header = object_header_get(object_index);
	bool success = false;

	match_assert(THIS_FILE, 5742, size>=0);
	match_assert(THIS_FILE, 5743, object_header->data_size+size<=SHORT_MAX);
	match_assert(THIS_FILE, 5744, alignment_bits>=0 && alignment_bits<8);

	match_assert(THIS_FILE, 5746, block_reference_offset>=0);
	match_assert(THIS_FILE, 5747, block_reference_offset+sizeof(struct object_header_block_reference)<=object_header->data_size);

	if (size == 0)
	{
		object_header_block_reference *block = (object_header_block_reference *)((byte *)object_get(object_index) + block_reference_offset);

		block->offset = NONE;
		block->size = 0;

		success = true;
	}
	else
	{
		long alignment_mask = FLAG(alignment_bits) - 1;
		long padded_size = size + alignment_mask;

		match_assert(THIS_FILE, 5764, padded_size>=size);

		if (memory_pool_block_reallocate(object_memory_pool, (void **)&object_header->datum, object_header->data_size + padded_size))
		{
			short offset = object_header->data_size;

			object_header->data_size += padded_size;

			{
				object_header_block_reference *block = (object_header_block_reference *)((byte *)object_get(object_index) + block_reference_offset);

				block->offset = (short)((offset + alignment_mask) & ~alignment_mask);
				block->size = size;

				match_assert(THIS_FILE, 5780, block->offset>= offset);
				match_assert(THIS_FILE, 5781, (block->offset-offset) + size <= padded_size);
			}

			csmemset((byte *)object_header->datum + offset, 0, padded_size);

			success = true;
		}
	}

	return success;
}

static bool object_update(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	bool awake = false;

	if (TEST_BIT(object_header->flags, _object_header_awake_bit))
	{
		if (TEST_BIT(object_header->flags, _object_header_do_not_update_bit))
		{
			awake = true;
		}
		else
		{
			object_datum *object = object_get(object_index);
			long child_object_index;
			c_object_update_watch object_definition_update_watch_keep_unique(object_index, object->object.object_identifier.get_type(), object->definition_index, _object_profile_section_update);

			object_debug_clear_node_orientation_records(object_index);

			SET_BIT(object_header->flags, _object_header_requires_motion_bit, false);

			if (object->object.physics_flags.test(_object_in_local_physics_bit))
			{
				object_set_requires_motion(object_index);
			}

#ifndef TAG_BUILD
			if (game_is_distributed() && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
			{
				simulation_update_object_interpolation(object_index);
			}
#endif

			if (object_has_animation_manager(object_index))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 5839, object)->object.animation_manager);

				if (animation_manager->valid_graph())
				{
					awake |= animation_manager->update_interpolators();
				}
			}

			awake |= object_type_update(object_index);
			awake |= object_damage_update(object_index);
			awake |= object_compute_change_colors(object_index);

			child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_definition_update_watch_keep_unique.hold();
				awake |= object_update(child_object_index);
				object_definition_update_watch_keep_unique.resume();

				child_object_index = object_get(child_object_index)->object.next_object_index;
			}

			if (object->object.havok_component_index != NONE && object->object.physics_flags.test(_object_connected_to_physics_bit))
			{
				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

				havok_component->pre_simulation_update();
			}
		}

		if (debug_objects_force_awake)
		{
		}
		else if (!awake && !TEST_BIT(object_header->flags, _object_header_requires_motion_bit))
		{
			SET_BIT(object_header->flags, _object_header_awake_bit, false);
		}
	}

	return awake;
}

static void recursive_wake_children_awoken_by_movement(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;
	long child_object_index;

	if (TEST_BIT(_object_mask_unit | _object_mask_creature, object_header->type))
	{
		object_wake(object_index);
	}

	child_object_index = object->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_header_datum *child_header = object_header_get(child_object_index);

		recursive_wake_children_awoken_by_movement(child_object_index);

		child_object_index = child_header->datum->object.next_object_index;
	}
}

static void object_move(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_header->datum;
	long child_object_index;
	bool bounding_sphere_moved;
	c_object_update_watch object_definition_update_watch_keep_unique(object_index, object->object.object_identifier.get_type(), object->definition_index, _object_profile_section_move);

	if (object->object.havok_component_index != NONE)
	{
		profile_enter(object_move_respond_to_physics);
		object_respond_to_physics(object_index);
		profile_exit(object_move_respond_to_physics);
	}

	if (!TEST_BIT(_object_mask_machine, object_header->type))
	{
		profile_enter(object_move_compute_node_matrices);
		object_compute_node_matrices_non_recursive(object_index);
		profile_exit(object_move_compute_node_matrices);
	}
	else if (object->object.havok_component_index != NONE && object->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (havok_component->has_dynamic_rigid_bodies())
		{
			c_static_flags<MAXIMUM_NODES_PER_MODEL> simulation_controlled_nodes_bit_vector;
			long node_matrices_count;

			OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 6089, object)->object.node_matrices, sizeof(real_matrix4x3), &node_matrices_count);
			simulation_controlled_nodes_bit_vector.clear_range(node_matrices_count);
			havok_component->body_slam_object_node_matrices(&simulation_controlled_nodes_bit_vector, 0.0f);
		}
	}

	profile_enter(object_move_type_move);
	object_type_move(object_index);
	profile_exit(object_move_type_move);

	object->object.physics_flags.set(_object_was_in_local_physics_bit, object->object.physics_flags.test(_object_in_local_physics_bit));
	object->object.physics_flags.set(_object_in_local_physics_bit, false);

	profile_enter(object_move_bounding_sphere);
	bounding_sphere_moved = object_compute_bounding_sphere(object_index);
	profile_exit(object_move_bounding_sphere);

	if (TEST_BIT(object_header->flags, _object_header_connected_to_map_bit) && !bounding_sphere_moved)
	{
		profile_enter(object_move_connect_lights);
		object_connect_lights(object_index, true, true);
		profile_exit(object_move_connect_lights);
	}

	child_object_index = object->object.first_child_object_index;

	while (child_object_index != NONE)
	{
		object_definition_update_watch_keep_unique.hold();
		profile_enter(object_move_object_move);
		object_move(child_object_index);
		profile_exit(object_move_object_move);
		object_definition_update_watch_keep_unique.resume();

		child_object_index = object_get(child_object_index)->object.next_object_index;
	}

	profile_enter(object_move_postprocess_matrices);
	object_postprocess_node_matrices(object_index);
	profile_exit(object_move_postprocess_matrices);
}

static void object_respond_to_physics(long object_index)
{
	object_datum *object = object_get(object_index);
	bool object_is_at_rest;

	if (object->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		bool is_active = havok_component->is_active();

		match_assert(THIS_FILE, 5916, object->object.parent_object_index==NONE || TEST_BIT(_object_mask_machine, object_get_type(object_index)));

		if (is_active || object->object.physics_flags.test(_object_at_rest_bit))
		{
			if (is_active)
			{
				havok_component->notify_matrices_clean();
			}

			if (havok_component->get_rigid_body_count() > 0)
			{
				if (!havok_component->is_sentinal() && havok_component->has_dynamic_object_position_controlling_rigid_body())
				{
					real_matrix4x3 m;
					real_point3d *position;
					real_vector3d *forward;
					real_vector3d *up;

					havok_component->calculate_object_transform(&m);

					position = &m.position;
					forward = &m.forward;
					up = &m.up;

					if (havok_component->has_infinite_inertia_tensor())
					{
						forward = NULL;
						up = NULL;
					}
					else
					{
						object_prepare_axis_vectors(object_index, forward, up);
					}

					object_set_position_internal(object_index, position, forward, up, NULL, false, false, false, true);

					if (is_active)
					{
						real_vector3d v;
						real_vector3d w_storage;
						real_vector3d const *w = NULL;

						havok_component->get_rigid_body_linear_velocity(0, &v);

						if (!havok_component->has_infinite_inertia_tensor())
						{
							havok_component->get_rigid_body_angular_velocity(0, &w_storage);
							w = &w_storage;
						}

						object_set_velocities_internal(object_index, &v, w, false);
					}
					else
					{
						object_set_velocities_internal(object_index, global_zero_vector3d, global_zero_vector3d, false);
					}
				}
				else
				{
					object_set_velocities_internal(object_index, global_zero_vector3d, global_zero_vector3d, false);
				}
			}
		}

		object_is_at_rest = !is_active;

		if (!game_is_predicted() && object->object.physics_flags.test(_object_collision_damage_pending_bit))
		{
			profile_enter(object_move_collision_damage);
			havok_collision_damage_update_havok_component_collision_damage(object->object.havok_component_index);
			profile_exit(object_move_collision_damage);

			object->object.physics_flags.set(_object_collision_damage_pending_bit, false);
		}
	}
	else if (object->object.parent_object_index != NONE)
	{
		object_datum *parent_object = object_get(object->object.parent_object_index);

		object_is_at_rest = parent_object->object.physics_flags.test(_object_at_rest_bit);
	}
	else
	{
		object_is_at_rest = true;
	}

	object->object.physics_flags.set(_object_at_rest_bit, object_is_at_rest);
}

bool object_compute_function_value(long object_index, string_id function, real *value, bool *active)
{
	object_datum *object = object_get(object_index);
	bool exists = true;
	real magnitude = 0.0f;
	bool force_active = false;

	switch (function)
	{
	case _string_id_zero:
		magnitude = 0.0f;
		break;
	case _string_id_one:
		magnitude = 1.0f;
		break;
	case _string_id_current_body_damage:
		magnitude = object->object.current_body_damage;
		break;
	case _string_id_current_shield_damage:
		magnitude = object->object.current_shield_damage;
		break;
	case _string_id_body_vitality:
		magnitude = object->object.body_vitality;
		break;
	case _string_id_shield_depleted:
	{
		real maximum_shield_vitality = 1.0f;

		if (game_is_multiplayer()
			&& TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit)
			&& ((unit_datum *)object)->unit.player_index != NONE)
		{
			maximum_shield_vitality = game_engine_get_player_value(((unit_datum *)object)->unit.player_index, _player_value_shield_vitality);
		}

		if (maximum_shield_vitality > 0.0f)
		{
			magnitude = object->object.shield_vitality == 0.0f ? 1.0f : 0.0f;
		}
		else
		{
			magnitude = 0.0f;
		}
		break;
	}
	case _string_id_shield_vitality:
		magnitude = object->object.shield_vitality;
		break;
	case _string_id_random_constant:
	{
		unsigned long random_value = object_index;

		random_value = 1664525 * random_value + 1013904223;
		magnitude = (real)(random_value >> 16) * (1.0f / UNSIGNED_SHORT_MAX);
		break;
	}
	case _string_id_alive:
		magnitude = object->object.damage_flags.test(_object_dead_bit) ? 0.0f : 1.0f;
		break;
	case _string_id_compass:
	{
		real_matrix4x3 const *root_matrix = object_get_node_matrix(object_index, 0);

		if (fabs(root_matrix->forward.k) < 0.995f)
		{
			real angle = arctangent(root_matrix->forward.i, root_matrix->forward.j);

			angle = signed_angular_difference(global_scenario_get()->local_north, angle);
			magnitude = (1.0f / (2.0f * _pi)) * angle + 0.5f;
		}
		else
		{
			magnitude = 1.0f;
		}
		break;
	}
	case _string_id_variant:
	{
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 6416, object_definition);
		s_model_definition *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model_definition->variants.count > 0)
		{
			magnitude = (real)PIN(object->object.model_variant_index + 1, 0, model_definition->variants.count) / (real)model_definition->variants.count;
		}
		break;
	}
	case _string_id_emblem_foreground_index:
	case _string_id_emblem_background_index:
	case _string_id_emblem_toggle_foreground:
	case _string_id_emblem_foreground_map_scale_x:
	case _string_id_emblem_background_map_scale_x:
	case _string_id_emblem_active:
		force_active = object_compute_emblem_function_value(object_index, function, &magnitude);
		break;
	case _string_id_object_overshield_amount:
		magnitude = object->object.shield_vitality - 1.0f;
		break;
	case _string_id_electrical_power:
		magnitude = compute_electrical_power(object_index);
		break;
	case _string_id_all_quiet:
		magnitude = compute_all_quiet();
		break;
	case _string_id_time_hours:
		magnitude = compute_time_hours();
		break;
	case _string_id_time_minutes:
		magnitude = compute_time_minutes();
		break;
	case _string_id_time_seconds:
		magnitude = compute_time_seconds();
		break;
	case _string_id_morse_code:
		magnitude = compute_morse_code();
		break;
	case _string_id_flashlights_allowed:
		magnitude = game_flashlight_magnitude();
		break;
	case _string_id_holiday:
		magnitude = compute_holiday();
		break;
	case _string_id_scripted_object_function_a:
		magnitude = object_globals->scripted_object_functions[0];
		break;
	case _string_id_scripted_object_function_b:
		magnitude = object_globals->scripted_object_functions[1];
		break;
	case _string_id_scripted_object_function_c:
		magnitude = object_globals->scripted_object_functions[2];
		break;
	case _string_id_scripted_object_function_d:
		magnitude = object_globals->scripted_object_functions[3];
		break;
	default:
		exists = false;
	}

	magnitude = PIN(magnitude, 0.0f, 1.0f);
	*value = magnitude;

	if (force_active)
	{
		*active = true;
	}
	else
	{
		*active = magnitude > 0.0f;
	}

	return exists;
}

static bool object_compute_emblem_function_value(long object_index, string_id function, real *value)
{
	real magnitude = 0.0f;
	bool active = false;

	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		scenario *scenario = global_scenario_try_and_get();
		bool emblem_visible = true;

		if (object->object.emblem_info.flags.test(_emblem_info_flag_always_visible))
		{
			emblem_visible = true;
		}
		else if (scenario && scenario->type == _scenario_type_solo)
		{
			emblem_visible = false;
		}
		else if (game_is_multiplayer())
		{
			emblem_visible = true;
		}

		if (emblem_visible)
		{
			switch (function)
			{
			case _string_id_emblem_foreground_index:
				magnitude = (real)object->object.emblem_info.foreground_emblem_index / (real)k_number_of_foreground_emblems;
				break;
			case _string_id_emblem_background_index:
				magnitude = (real)object->object.emblem_info.background_emblem_index / (real)k_number_of_background_emblems;
				break;
			case _string_id_emblem_toggle_foreground:
				magnitude = object->object.emblem_info.flags.test(_emblem_info_flag_alternate_foreground_channel_off) ? 0.0f : 1.0f;
				break;
			case _string_id_emblem_foreground_map_scale_x:
				magnitude = object->object.emblem_info.flags.test(_emblem_info_flag_flip_foreground) ? 1.0f : -1.0f;
				break;
			case _string_id_emblem_background_map_scale_x:
				magnitude = object->object.emblem_info.flags.test(_emblem_info_flag_flip_background) ? 1.0f : -1.0f;
				break;
			case _string_id_emblem_active:
				magnitude = 1.0f;
				break;
			}

			active = true;
		}
	}

	*value = magnitude;

	return active;
}

static real compute_electrical_power(long object_index)
{
	real result = 1.0f;

	return result;
}

static real compute_all_quiet(void)
{
	real result = 1.0f;

	if (object_globals->last_loud_noise_time && game_time_get() > object_globals->last_loud_noise_time)
	{
		real const k_delay = 15.0f;
		real const k_scale = 5.0f;
		real age = game_ticks_to_seconds((real)(game_time_get() - object_globals->last_loud_noise_time));

		/* an original bug: this should be age < k_delay; after the first loud noise the result never gets above 0 again */
		if (result < age)
		{
			result = 0.0f;
		}
		else if (age > k_delay + k_scale)
		{
			result = 1.0f;
		}
		else
		{
			result = (age - k_delay) / k_scale;
		}
	}

	return result;
}

static real compute_time_hours(void)
{
	real result = 1.0f;
	s_date_and_time date_and_time;

	game_time_get_date_and_time(&date_and_time);
	result = (real)(PIN(date_and_time.hour, 1, 24) % 12) / 12.0f;

	return result;
}

static real compute_time_minutes(void)
{
	real result = 1.0f;
	s_date_and_time date_and_time;

	game_time_get_date_and_time(&date_and_time);
	result = (real)PIN(date_and_time.minute, 0, 59) / 60.0f;

	return result;
}

static real compute_time_seconds(void)
{
	real result = 1.0f;
	s_date_and_time date_and_time;

	game_time_get_date_and_time(&date_and_time);
	result = (real)PIN(date_and_time.second, 0, 59) / 60.0f;

	return result;
}

static real compute_holiday(void)
{
	e_game_time_holiday holiday = game_time_get_holiday();
	real result = 0.0f;

	switch (holiday)
	{
	case _game_time_holiday_christmas:
		result = 0.25f;
		break;
	case _game_time_holiday_new_years:
		result = 0.5f;
		break;
	case _game_time_holiday_american_halloween:
		result = 0.75f;
		break;
	case _game_time_holiday_bungie_day:
		result = 1.0f;
		break;
	}

	return result;
}

static real compute_morse_code(void)
{
	real result = 1.0f;

	return result;
}

void object_compute_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);

	object_compute_node_matrices_non_recursive(object_index);
	object_compute_bounding_sphere(object_index);

	for (object_index = object->object.first_child_object_index; object_index != NONE; object_index = object->object.next_object_index)
	{
		object = object_get(object_index);

		if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_machine))
		{
			/* machines compute their own */
		}
		else
		{
			object_compute_node_matrices(object_index);
		}
	}
}

static void object_compute_node_matrices_non_recursive(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 6540, object_definition);
	long node_matrices_count;
	c_static_flags<MAXIMUM_NODES_PER_MODEL> simulation_controlled_nodes_bit_vector;
	real_matrix4x3 *node_matrices = (real_matrix4x3 *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 6544, object)->object.node_matrices, sizeof(real_matrix4x3), &node_matrices_count);
	real_orientation *node_orientations;
	bool matrices_computed = false;
	bool skip_render_only_nodes = true;

	object->object.flags.set(_object_render_only_orientations_needed_bit, false);

	if (TEST_MASK(FLAG(object_definition->object.type), _object_mask_biped)
		&& biped_get(object_index)->biped.relaxation_state == _biped_relaxation_state_finished)
	{
		return;
	}

	simulation_controlled_nodes_bit_vector.clear_range(node_matrices_count);

	static profile_section profile_section_havok_slam = { "compute_node_matrices_havok_slam", NONE, true };
	profile_enter(profile_section_havok_slam);
	if (object->object.havok_component_index != NONE && object->object.physics_flags.test(_object_connected_to_physics_bit))
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		havok_component->body_slam_object_node_matrices(&simulation_controlled_nodes_bit_vector,
			TEST_MASK(FLAG(object_definition->object.type), _object_mask_biped) ? biped_get_physics_model_node_matrix_z_offset(object_index) : 0.0f);
	}
	profile_exit(profile_section_havok_slam);

	if (object_can_interpolate(object_index))
	{
		long node_orientations_count;

		node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 6581, object)->object.node_orientations, sizeof(real_orientation), &node_orientations_count);
		match_assert(THIS_FILE, 6582, node_orientations_count==node_matrices_count);
	}
	else
	{
		node_orientations = g_node_orientations_scratch;
		skip_render_only_nodes = false;
	}

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		match_assert(THIS_FILE, 6595, node_matrices_count==model->runtime_nodes.count || (node_matrices_count==1 && model->runtime_nodes.count==0));

		if (model->render_model.index != NONE)
		{
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
			real_matrix4x3 const *parent_node_matrix = NULL;
			bool parent_mirrored = false;
			bool world_relative = false;

			match_assert(THIS_FILE, 6605, node_matrices_count==render_model->nodes.count || (node_matrices_count==1 && render_model->nodes.count==0));

			if (object->object.parent_object_index != NONE)
			{
				parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
				parent_mirrored = object_get(object->object.parent_object_index)->object.flags.test(_object_mirrored_bit);
			}

			if (!object_node_orientations_frozen(object_index)
				&& (!TEST_MASK(FLAG(object_definition->object.type), _object_mask_biped)
					|| biped_get(object_index)->biped.relaxation_state == _biped_relaxation_state_none))
			{
				model_get_node_orientations(render_model, node_matrices_count, node_orientations);

				if (object_has_animation_manager(object_index))
				{
					c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 6624, object)->object.animation_manager);

					if (animation_manager->valid_graph())
					{
						static c_static_flags<MAXIMUM_NODES_PER_MODEL> deterministic_node_mask;
						c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_mask_to_apply = NULL;

						if (skip_render_only_nodes && !model->render_only_node_flags.is_clear())
						{
							deterministic_node_mask.copy(&model->render_only_node_flags);
							deterministic_node_mask.invert_bits();
							deterministic_node_mask.keep_range(node_matrices_count);
							node_mask_to_apply = &deterministic_node_mask;
						}

						if (debug_objects_ignore_node_masks)
						{
							node_mask_to_apply = NULL;
						}

						{
							c_stop_watch animation_timer;

							internal_object_compute_animated_node_orientations(object_index, render_model, animation_manager, node_mask_to_apply, node_matrices_count, node_orientations);
							object_debug_record_node_orientations_computed(object_index, false, node_matrices_count, node_mask_to_apply, animation_timer.total_elapsed_time_in_seconds() * 1000.0f);
							object->object.flags.set(_object_render_only_orientations_needed_bit, node_mask_to_apply != NULL);
						}

						if (animation_manager->valid_graph() && animation_manager->valid_impulse())
						{
							c_model_animation const *animation = animation_manager->get_current_state_animation();

							world_relative = animation->animation_is_world_relative();
						}
					}
				}
			}

			if (!world_relative)
			{
				match_vassert(THIS_FILE, 6690, valid_real_point3d(&object->object.relative_position), csnzprintf(temporary, sizeof(temporary),
					"%s had a bad position before compute_node_matrices (%f,%f,%f)", tag_get_name(object->definition_index),
					object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z));
				match_vassert(THIS_FILE, 6691, point_in_bounds(&object->object.relative_position, k_maximum_scenario_dimension), csnzprintf(temporary, sizeof(temporary),
					"%s is outside scenario before compute_node_matrices (%f,%f,%f)", tag_get_name(object->definition_index),
					object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z));
				match_vassert(THIS_FILE, 6692, valid_real_vector3d_axes2(&object->object.forward, &object->object.up), csnzprintf(temporary, sizeof(temporary),
					"%s had a bad forward and up before compute_node_matrices (%f,%f,%f)x(%f,%f,%f)", tag_get_name(object->definition_index),
					object->object.forward.i, object->object.forward.j, object->object.forward.k,
					object->object.up.i, object->object.up.j, object->object.up.k));
			}

			if (render_model->nodes.count == 0)
			{
				*node_orientations = *global_identity_orientation;
			}

			static profile_section profile_section_root = { "compute_node_matrices_root", NONE, true };
			profile_enter(profile_section_root);
			if (!simulation_controlled_nodes_bit_vector.test(MODEL_ROOT_NODE_INDEX))
			{
				short root_node_index = MODEL_ROOT_NODE_INDEX;

				if (world_relative)
				{
					matrix4x3_from_orientation(&node_matrices[root_node_index], &node_orientations[root_node_index]);
				}
				else
				{
					real_matrix4x3 origin_matrix;
					real_matrix4x3 node_matrix;
					real_point3d origin_matrix_relative_position = object->object.relative_position;
					real_vector3d origin_matrix_forward = object->object.forward;
					real_vector3d origin_matrix_up = object->object.up;

#ifndef TAG_BUILD
					if (object->object.simulation_entity_index != NONE && object->object.simulation_flags.test(_object_simulation_requires_interpolation_bit))
					{
						real_point3d interpolated_relative_position;
						real_vector3d interpolated_forward;
						real_vector3d interpolated_up;

						if (simulation_get_object_interpolated_position(object_index, &interpolated_relative_position))
						{
							origin_matrix_relative_position = interpolated_relative_position;
						}

						if (simulation_get_object_interpolated_orientation(object_index, &interpolated_forward, &interpolated_up))
						{
							origin_matrix_forward = interpolated_forward;
							origin_matrix_up = interpolated_up;
						}
					}
#endif

					object_compute_origin_matrix(object_index, &origin_matrix_relative_position, &origin_matrix_forward, &origin_matrix_up, object->object.scale,
						object->object.flags.test(_object_mirrored_bit), parent_node_matrix, parent_mirrored, &origin_matrix);
					matrix4x3_from_orientation(&node_matrix, &node_orientations[root_node_index]);
					matrix4x3_multiply(&origin_matrix, &node_matrix, &node_matrices[root_node_index]);
				}

				object_type_preprocess_root_node_matrix(object_index, &node_matrices[root_node_index]);

#ifdef DEBUG
				if (!valid_real_matrix4x3(&node_matrices[root_node_index]))
				{
					error(_error_silent, "object_compute_node_matrices FAILURE on root node of %s", tag_get_name(object->definition_index));
					error(_error_silent, "  object: pos %f %f %f, fwd %f %f %f, up %f %f %f, scale %f",
						object->object.relative_position.x, object->object.relative_position.y, object->object.relative_position.z,
						object->object.forward.i, object->object.forward.j, object->object.forward.k,
						object->object.up.i, object->object.up.j, object->object.up.k,
						object->object.scale);

					if (parent_node_matrix)
					{
						error(_error_silent, "  parent-node matrix fwd  %f %f %f",
							parent_node_matrix->forward.i, parent_node_matrix->forward.j, parent_node_matrix->forward.k);
						error(_error_silent, "                     left %f %f %f",
							parent_node_matrix->left.i, parent_node_matrix->left.j, parent_node_matrix->left.k);
						error(_error_silent, "                     up   %f %f %f",
							parent_node_matrix->up.i, parent_node_matrix->up.j, parent_node_matrix->up.k);
						error(_error_silent, "                     posn %f %f %f",
							parent_node_matrix->position.x, parent_node_matrix->position.y, parent_node_matrix->position.z);
						error(_error_silent, "                     scale (jason's ugly secret) %f", parent_node_matrix->scale);
					}
					else
					{
						error(_error_silent, "  no parent node");
					}

					error(_error_silent, "");
					error(_error_silent, "computed matrix fwd  %f %f %f",
						node_matrices[root_node_index].forward.i, node_matrices[root_node_index].forward.j, node_matrices[root_node_index].forward.k);
					error(_error_silent, "                left %f %f %f",
						node_matrices[root_node_index].left.i, node_matrices[root_node_index].left.j, node_matrices[root_node_index].left.k);
					error(_error_silent, "                up   %f %f %f",
						node_matrices[root_node_index].up.i, node_matrices[root_node_index].up.j, node_matrices[root_node_index].up.k);
					error(_error_silent, "                posn %f %f %f",
						node_matrices[root_node_index].position.x, node_matrices[root_node_index].position.y, node_matrices[root_node_index].position.z);
					error(_error_silent, "                scale %f", node_matrices[root_node_index].scale);

					match_assert_valid_real_matrix4x3_named(THIS_FILE, 6791, &node_matrices[root_node_index], "object_compute_node_matrices root node matrix");
				}
#endif
			}
			profile_exit(profile_section_root);

			static profile_section profile_section_orientations_to_matrices = { "compute_node_matrices_orientations_to_matrices", NONE, true };
			profile_enter(profile_section_orientations_to_matrices);
			if (render_model->nodes.count > 0)
			{
				for (long node_index = 1; node_index < render_model->nodes.count; node_index++)
				{
					render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

					if (!simulation_controlled_nodes_bit_vector.test(node_index))
					{
						matrix4x3_from_orientation(&node_matrices[node_index], &node_orientations[node_index]);
						match_assert(THIS_FILE, 6811, node->parent_node_index>=0 && node->parent_node_index<node_index);
						matrix4x3_multiply(&node_matrices[node->parent_node_index], &node_matrices[node_index], &node_matrices[node_index]);
					}
				}
			}
			profile_exit(profile_section_orientations_to_matrices);

			matrices_computed = true;
		}
	}

	if (!matrices_computed)
	{
		real_matrix4x3 const *parent_node_matrix = NULL;
		bool parent_mirrored = false;

		if (object->object.parent_object_index != NONE)
		{
			parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
			parent_mirrored = object_get(object->object.parent_object_index)->object.flags.test(_object_mirrored_bit);
		}

		object_compute_origin_matrix(object_index, &object->object.relative_position, &object->object.forward, &object->object.up, object->object.scale,
			object->object.flags.test(_object_mirrored_bit), parent_node_matrix, parent_mirrored, node_matrices);
	}
}

real_matrix4x3 const *object_compute_render_time_node_matrices(long object_index, long render_model_index, byte const *region_mesh_indices, real_matrix4x3 const *input_node_matrices)
{
	match_assert(THIS_FILE, 6862, input_node_matrices);
	match_assert(THIS_FILE, 6863, object_index != NONE);
	match_assert(THIS_FILE, 6864, render_model_index != NONE);

	real_matrix4x3 const *result = input_node_matrices;
	static profile_section profile_section_object_compute_render_time_node_matrices = { "object_compute_render_time_node_matrices", NONE, true };
	c_profile_section_scoped profile_scope_object_compute_render_time_node_matrices(&profile_section_object_compute_render_time_node_matrices);

	if (object_can_interpolate(object_index))
	{
		object_header_datum *object_header = object_header_get(object_index);
		object_datum *object = object_header->datum;
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 6877, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			match_assert(THIS_FILE, 6883, render_model_index == model->render_model.index);

			c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 6884, object)->object.animation_manager);
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
			bool render_time_nodes_required = false;
			long node_orientations_count;
			real_matrix4x3 *object_node_matrices = (real_matrix4x3 *)input_node_matrices;
			real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 6890, object)->object.node_orientations, sizeof(real_orientation), &node_orientations_count);

			match_assert(THIS_FILE, 6892, node_orientations_count <= MAXIMUM_NODES_PER_MODEL);
			match_assert(THIS_FILE, 6894, node_orientations_count==model->runtime_nodes.count || (node_orientations_count==1 && model->runtime_nodes.count==0));

			c_static_flags<MAXIMUM_NODES_PER_MODEL> adjusted_node_flags = model->render_only_node_flags;
			real_orientation *adjusted_node_orientations = NULL;
			real_matrix4x3 *adjusted_node_matrices = NULL;
			real_matrix4x3 *post_process_matrices = object_node_matrices;

			if (object->object.flags.test(_object_render_only_orientations_needed_bit))
			{
				if (!object_node_orientations_frozen(object_index)
					&& (!TEST_MASK(FLAG(object_definition->object.type), _object_mask_biped)
						|| biped_get(object_index)->biped.relaxation_state == _biped_relaxation_state_none))
				{
					for (long region_index = 0; !render_time_nodes_required && region_index < render_model->regions.count; region_index++)
					{
						if (region_mesh_indices[region_index] != UNSIGNED_CHAR_MAX)
						{
							long section_index = region_mesh_indices[region_index];

							if (model->sections_requiring_render_only_nodes.test(section_index))
							{
								render_time_nodes_required = true;
							}
						}
					}

					if (debug_objects_force_render_time_node_processing)
					{
						render_time_nodes_required = true;
					}

					if (render_time_nodes_required)
					{
						c_stop_watch animation_timer;

						object->object.flags.set(_object_render_only_orientations_needed_bit, false);
						internal_object_compute_animated_node_orientations(object_index, render_model, animation_manager, &model->render_only_node_flags, node_orientations_count, node_orientations);
						object_debug_record_node_orientations_computed(object_index, true, node_orientations_count, &model->render_only_node_flags, animation_timer.total_elapsed_time_in_seconds() * 1000.0f);

						adjusted_node_matrices = object_node_matrices;
						post_process_matrices = object_node_matrices;
						adjusted_node_orientations = node_orientations;
					}
				}
			}

			if (TEST_MASK(FLAG(object_header->type), _object_mask_unit)
				&& (unit_requires_facial_animation(object_index) || unit_has_active_emotional_state(object_index)))
			{
				match_assert(THIS_FILE, 6961, object_node_matrices != NULL);
				match_assert(THIS_FILE, 6962, node_orientations_count <= MAXIMUM_NODES_PER_MODEL);

				csmemcpy(g_node_orientations_scratch, node_orientations, node_orientations_count * sizeof(real_orientation));
				csmemcpy(g_render_time_node_matrices, object_node_matrices, node_orientations_count * sizeof(real_matrix4x3));

				unit_animation_apply_emotional_state(object_index, animation_manager, render_model, NULL, node_orientations_count, g_node_orientations_scratch, &adjusted_node_flags);
				unit_animation_apply_facial_animation(object_index, animation_manager, render_model, NULL, node_orientations_count, g_node_orientations_scratch, &adjusted_node_flags);

				adjusted_node_matrices = g_render_time_node_matrices;
				post_process_matrices = g_render_time_node_matrices;
				adjusted_node_orientations = g_node_orientations_scratch;
			}

			if (adjusted_node_matrices && adjusted_node_orientations)
			{
				for (long node_index = 1; node_index < node_orientations_count; node_index++)
				{
					if (adjusted_node_flags.test(node_index))
					{
						render_model_node const *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, node_index, render_model_node);

						matrix4x3_from_orientation(&adjusted_node_matrices[node_index], &adjusted_node_orientations[node_index]);
						matrix4x3_multiply(&adjusted_node_matrices[node->parent_node_index], &adjusted_node_matrices[node_index], &adjusted_node_matrices[node_index]);
					}
				}

				result = adjusted_node_matrices;
			}

			if (post_process_matrices)
			{
				match_assert(THIS_FILE, 7003, post_process_matrices == result);

				if (TEST_MASK(FLAG(object_header->type), _object_mask_unit))
				{
					c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_flags = &model->render_only_node_flags;

#ifdef TAG_BUILD
					node_flags = NULL;
#endif

					unit_animation_apply_eye_tracking(object_index, node_flags, node_orientations_count, post_process_matrices);
				}
			}
		}
	}

	return result;
}

void object_apply_function_overlay_node_orientations(long function_object_index, render_model_definition const *render_model, c_animation_manager *animation_manager, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_mask, long node_orientations_count, real_orientation *node_orientations)
{
	static profile_section profile_section_object_apply_function_overlay_node_orientations = { "object_apply_function_overlay_node_orientations", NONE, true };
	c_profile_section_scoped profile_scope_object_apply_function_overlay_node_orientations(&profile_section_object_apply_function_overlay_node_orientations);
	object_overlay_iterator iterator;
	c_animation_channel animation_channel;

	while (animation_manager->find_next_object_overlay(&iterator))
	{
		if (iterator.object_function_reference
			&& animation_manager->setup_animation_channel_from_object_overlay_iterator(&animation_channel, &iterator))
		{
			c_model_animation const *animation = animation_channel.get_animation();
			real function_magnitude;

			object_get_function_value(function_object_index, iterator.object_function_reference, &function_magnitude);

			if (iterator.mode == _object_overlay_mode_frame)
			{
				real frame_time = (real)(animation->get_frame_count() - 1) * function_magnitude;

				animation_channel.set_frame_time(frame_time);
				animation_channel.apply_node_orientations(render_model, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, function_object_index);
			}
			else if (iterator.mode == _object_overlay_mode_scale)
			{
				unsigned long ticks = game_time_get() + function_object_index;
				/* an original bug: the frame rate divides instead of multiplying, so the overlay advances one frame in 30 seconds and looks frozen */
				real frame_time = game_ticks_to_seconds((real)ticks) / k_animation_frames_per_second;

				frame_time = fmod(frame_time, (real)animation->get_frame_count());
				animation_channel.set_frame_time(frame_time);
				animation_channel.apply_weighted_node_orientations(render_model, function_magnitude, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, function_object_index);
			}
		}
	}
}

static void internal_object_compute_animated_node_orientations(long object_index, render_model_definition const *render_model, c_animation_manager *animation_manager, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_mask, long node_orientations_count, real_orientation *node_orientations)
{
	c_profile_section_scoped profile_scope_internal_object_compute_animated_node_orientations(&profile_section_internal_object_compute_animated_node_orientations);

	match_assert(THIS_FILE, 7081, object_index != NONE);
	match_assert(THIS_FILE, 7082, render_model);
	match_assert(THIS_FILE, 7083, animation_manager);
	match_assert(THIS_FILE, 7084, node_orientations);
	match_assert(THIS_FILE, 7085, node_orientations_count>0);

	if (!debug_objects_disable_node_animation)
	{
		if (node_mask != NULL)
		{
			long highest_bit = node_mask->highest_bit_set_in_range(node_orientations_count);

			if (highest_bit >= 0 && highest_bit + 1 < node_orientations_count)
			{
				node_orientations_count = highest_bit + 1;
			}
		}

		if (node_orientations_count != 0)
		{
			if (animation_manager->valid_impulse())
			{
				c_model_animation const *animation = animation_manager->get_current_state_animation();

				match_assert(THIS_FILE, 7112, animation);

				animation_manager->get_node_orientations(render_model, 1.0f, node_mask, node_orientations_count, node_orientations, object_profile_record_animation_timing, object_index);
			}

			object_apply_function_overlay_node_orientations(object_index, render_model, animation_manager, node_mask, node_orientations_count, node_orientations);
			object_type_preprocess_node_orientations(object_index, node_mask, node_orientations_count, node_orientations);

			if (animation_manager->animation_interpolator()->enabled() && !animation_manager->animation_interpolator()->finished())
			{
				long original_node_orientations_count;
				real_orientation *original_node_orientations;
				object_header_datum *object_header = object_header_get(object_index);
				object_datum *object = object_header->datum;

				match_assert(THIS_FILE, 7134, object_can_interpolate(object_index));

				original_node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 7136, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientations_count);

				match_assert(THIS_FILE, 7137, original_node_orientations_count>=node_orientations_count);

				animation_manager->interpolate_node_orientations((short)node_orientations_count, node_mask, original_node_orientations, node_orientations);
			}
		}
	}
}

static void object_compute_origin_matrix(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale, bool mirrored, real_matrix4x3 const *parent_node_matrix, bool parent_mirrored, real_matrix4x3 *out_matrix)
{
	real_matrix4x3 rotation_matrix;
	real_matrix4x3 translation_matrix;

	match_assert(THIS_FILE, 7164, position);
	match_assert(THIS_FILE, 7165, forward);
	match_assert(THIS_FILE, 7166, up);
	match_assert(THIS_FILE, 7167, out_matrix);

	matrix4x3_translation(&translation_matrix, position);
	matrix4x3_rotation_from_vectors(&rotation_matrix, forward, up);

	if (mirrored)
	{
		negate_vector3d(&rotation_matrix.left, &rotation_matrix.left);
	}

	if (scale != 1.0f)
	{
		real_matrix4x3 scale_matrix;

		matrix4x3_scale(&scale_matrix, scale);
		matrix4x3_multiply(&rotation_matrix, &scale_matrix, &rotation_matrix);
	}

	if (parent_node_matrix != NULL)
	{
		real_matrix4x3 modified_parent_node_matrix;

		if (parent_node_matrix->scale != 1.0f || parent_mirrored)
		{
			modified_parent_node_matrix = *parent_node_matrix;

			if (modified_parent_node_matrix.scale != 1.0f)
			{
				translation_matrix.position.x *= modified_parent_node_matrix.scale;
				translation_matrix.position.y *= modified_parent_node_matrix.scale;
				translation_matrix.position.z *= modified_parent_node_matrix.scale;
				modified_parent_node_matrix.scale = 1.0f;
			}

			if (parent_mirrored)
			{
				negate_vector3d(&modified_parent_node_matrix.left, &modified_parent_node_matrix.left);
			}

			parent_node_matrix = &modified_parent_node_matrix;
		}

#ifdef DEBUG
		if (!valid_real_matrix4x3(parent_node_matrix))
		{
			char parentbuf[256];

			csnzprintf(parentbuf, sizeof(parentbuf), "%s as parent node of %s",
				tag_get_name(object_get(object_get(object_index)->object.parent_object_index)->definition_index),
				tag_get_name(object_get(object_index)->definition_index));

			match_assert_valid_real_matrix4x3_named(THIS_FILE, 7223, parent_node_matrix, parentbuf);
		}
#endif

		matrix4x3_multiply(parent_node_matrix, &translation_matrix, out_matrix);
		matrix4x3_multiply(out_matrix, &rotation_matrix, out_matrix);
	}
	else
	{
		matrix4x3_multiply(&translation_matrix, &rotation_matrix, out_matrix);
	}
}

static bool object_compute_bounding_sphere(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7244, object_definition);
	bool attached_to_map = object->object.flags.test(_object_connected_to_map_bit);
	bool bounding_sphere_moved = false;
	real_point3d new_attached_bounding_sphere_center;
	real new_attached_bounds_radius;

	if (object->object.havok_component_index != NONE &&
		TEST_BIT(_object_mask_crate, object->object.object_identifier.get_type()) &&
		object->object.physics_flags.test(_object_connected_to_physics_bit) &&
		(DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component))->calculate_object_bounding_sphere(
			&object->object.bounding_sphere_center, &object->object.bounding_sphere_radius))
	{
		/* Physics has computed the sphere of a crate. */
	}
	else
	{
		matrix4x3_transform_point(object_get_node_matrix(object_index, 0), &object_definition->object.bounding_offset, &object->object.bounding_sphere_center);
		object->object.bounding_sphere_radius = object_definition->object.bounding_radius * object->object.scale;
	}

	if (object_definition->object.dynamic_light_bounding_sphere_radius > 0.0f)
	{
		point_from_line3d(&object->object.bounding_sphere_center, (real_vector3d const *)&object_definition->object.dynamic_light_bounding_sphere_offset, 1.0f, &object->object.dynamic_light_bounding_sphere_center);
		object->object.dynamic_light_bounding_sphere_radius = object_definition->object.dynamic_light_bounding_sphere_radius * object->object.scale;
	}
	else
	{
		object->object.dynamic_light_bounding_sphere_center = object->object.bounding_sphere_center;
		object->object.dynamic_light_bounding_sphere_radius = object->object.bounding_sphere_radius;
	}

	if (TEST_FLAG(object_definition->object.flags, _object_attach_to_clusters_using_dynamic_light_sphere_bit))
	{
		new_attached_bounding_sphere_center = object->object.dynamic_light_bounding_sphere_center;
		new_attached_bounds_radius = object->object.dynamic_light_bounding_sphere_radius;
	}
	else
	{
		new_attached_bounding_sphere_center = object->object.bounding_sphere_center;
		new_attached_bounds_radius = object->object.bounding_sphere_radius;
	}

	if (!attached_to_map ||
		distance_squared3d(&object->object.attached_bounds_center, &new_attached_bounding_sphere_center) > k_object_bounding_sphere_motion_distance * k_object_bounding_sphere_motion_distance ||
		object->object.attached_bounds_radius != new_attached_bounds_radius)
	{
		if (attached_to_map)
		{
			object_disconnect_from_map(object_index);
		}

		object->object.attached_bounds_center = new_attached_bounding_sphere_center;
		object->object.attached_bounds_radius = new_attached_bounds_radius;

		if (attached_to_map)
		{
			object_reconnect_to_map(object_index, NULL);
		}

		bounding_sphere_moved = true;
	}

	return bounding_sphere_moved;
}

static void object_postprocess_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7323, object_definition);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition const *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model_definition->render_model.index != NONE && model_definition->animation_graph.index != NONE)
		{
			long node_matrices_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_matrices_count);

			object_type_postprocess_node_matrices(object_index, node_matrices_count, node_matrices);
		}
	}
}

void object_set_initial_change_colors(long object_index, unsigned long change_color_override_mask, real_rgb_color const *change_color_overrides)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	real_rgb_color *change_colors;
	long change_color_count;
	long number_of_change_colors;
	long change_color_index;

	match_assert(THIS_FILE, 7354, VALID_BITS(change_color_override_mask, NUMBER_OF_OBJECT_CHANGE_COLORS));
	match_assert(THIS_FILE, 7355, change_color_overrides || change_color_override_mask==0);

	change_colors = (real_rgb_color *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 7357, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

	match_assert(THIS_FILE, 7358, change_color_count%2 == 0);

	number_of_change_colors = change_color_count / 2;

	for (change_color_index = 0; change_color_index < number_of_change_colors; change_color_index++)
	{
		object_change_color_definition const *change_color = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7363, object_definition)->object.change_colors, change_color_index, object_change_color_definition);

		if (TEST_BIT(change_color_override_mask, change_color_index))
		{
			change_colors[change_color_index] = change_color_overrides[change_color_index];
		}
		else
		{
			change_colors[change_color_index] = *global_real_rgb_white;

			if (change_color->initial_permutations.count > 0)
			{
				long last_allowable_permutation_index = NONE;
				unsigned long allowable_permutation_mask = 0;
				string_id variant_name = _string_id_empty_string;
				real weight_sum = 0.0f;
				long initial_permutation_index;

				/* The same object always gets the same colors. */
				real random_value = object->object.relative_position.x * 315.89313f +
					object->object.relative_position.y * 587.12946f +
					object->object.relative_position.z * 744.12415f +
					(real)change_color_index * 431.12894f;
				real random_value2 = (real)change_color_index * 0.71211f + object->object.relative_position.y;

				random_value = fmod(fabs(random_value), 1.0f);
				random_value2 = fmod(fabs(random_value2), 1.0f);

				if (object->object.model_variant_index != NONE && object_definition->object.model.index != NONE)
				{
					s_model_definition const *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
					s_model_variant const *model_variant = TAG_BLOCK_GET_ELEMENT(&model_definition->variants, object->object.model_variant_index, s_model_variant);

					variant_name = model_variant->name;
				}

				for (initial_permutation_index = 0; initial_permutation_index < change_color->initial_permutations.count; initial_permutation_index++)
				{
					object_change_color_initial_permutation const *initial_permutation = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7407, change_color)->initial_permutations, initial_permutation_index, object_change_color_initial_permutation);

					if (initial_permutation->variant_name == _string_id_empty_string || initial_permutation->variant_name == variant_name)
					{
						SET_BIT(allowable_permutation_mask, initial_permutation_index, true);
						last_allowable_permutation_index = initial_permutation_index;
						weight_sum += initial_permutation->weight;
					}
				}

				if (allowable_permutation_mask != 0 && weight_sum > 0.0f)
				{
					real cumulative_weight = 0.0f;
					bool found_permutation = false;

					random_value *= weight_sum;

					for (initial_permutation_index = 0; initial_permutation_index < change_color->initial_permutations.count; initial_permutation_index++)
					{
						object_change_color_initial_permutation const *initial_permutation = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7428, change_color)->initial_permutations, initial_permutation_index, object_change_color_initial_permutation);

						if (TEST_BIT(allowable_permutation_mask, initial_permutation_index))
						{
							cumulative_weight += initial_permutation->weight;

							if (initial_permutation_index == last_allowable_permutation_index || cumulative_weight >= random_value)
							{
								rgb_colors_interpolate(&change_colors[change_color_index], FLAG(_rgb_colors_interpolate_in_hsv_space_bit), &initial_permutation->color_lower_bound, &initial_permutation->color_upper_bound, random_value2);
								found_permutation = true;
								break;
							}
						}
					}

					match_assert(THIS_FILE, 7445, found_permutation);
				}
			}
		}

		change_colors[change_color_index].red = PIN(change_colors[change_color_index].red, 0.0f, 1.0f);
		change_colors[change_color_index].green = PIN(change_colors[change_color_index].green, 0.0f, 1.0f);
		change_colors[change_color_index].blue = PIN(change_colors[change_color_index].blue, 0.0f, 1.0f);

		change_colors[number_of_change_colors + change_color_index] = change_colors[change_color_index];
	}

	render_object_update_change_colors(object_index, true);
}

static void object_add_to_list(long *first_object_reference, long object_index)
{
#ifdef DEBUG
	long test_object_index = *first_object_reference;

	while (test_object_index != NONE)
	{
		object_datum *test_object = object_get(test_object_index);

		match_assert(THIS_FILE, 7479, test_object_index!=object_index);

		test_object_index = test_object->object.next_object_index;
	}
#endif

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

		match_assert(THIS_FILE, 7512, *first_object_reference!=NONE);
	}
}

static void object_create_attachments(long object_index)
{
	if (object_get_type(object_index) != _object_type_projectile)
	{
		widgets_new(object_index);
	}
	else
	{
		object_datum *object = object_get(object_index);

		object->object.first_widget_index = NONE;
	}

	attachments_new(object_index);
}

static void object_delete_attachments(long object_index)
{
	widgets_delete(object_index);
	attachments_delete(object_index);
}

real attachment_get_primary_scale(long object_index, long attachment_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7552, object_definition);
	object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7554, object_definition)->object.attachments, attachment_index, object_attachment_definition);
	real scale = 1.0f;

	match_assert(THIS_FILE, 7557, attachment);

	if (attachment->primary_scale_function_reference != _string_id_empty_string)
	{
		object_get_function_value(object_index, attachment->primary_scale_function_reference, &scale);
	}

	if (object_definition->object.flags.test(_object_scales_attachments_bit))
	{
		scale *= object->object.scale;
	}

	return scale;
}

real attachment_get_secondary_scale(long object_index, long attachment_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7582, object_definition);
	object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7584, object_definition)->object.attachments, attachment_index, object_attachment_definition);
	real scale = 1.0f;

	match_assert(THIS_FILE, 7587, attachment);

	if (attachment->secondary_scale_function_reference != _string_id_empty_string)
	{
		object_get_function_value(object_index, attachment->secondary_scale_function_reference, &scale);
	}

	if (object_definition->object.flags.test(_object_scales_attachments_bit))
	{
		scale *= object->object.scale;
	}

	return scale;
}

void object_create_children(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.model_variant_index != NONE)
	{
		object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 7613, object_definition);
		s_model_definition const *model_definition = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		s_model_variant const *variant = TAG_BLOCK_GET_ELEMENT(&model_definition->variants, object->object.model_variant_index, s_model_variant);
		match_assert(THIS_FILE, 7617, variant);
		long variant_object_index;

		for (variant_object_index = 0; variant_object_index < variant->objects.count; variant_object_index++)
		{
			s_model_variant_object const *variant_object = TAG_BLOCK_GET_ELEMENT(&variant->objects, variant_object_index, s_model_variant_object);

			if (variant_object->child_object.index != NONE)
			{
				object_placement_data placement_data;
				s_damage_owner damage_owner;
				long child_object_index;

				object_get_damage_owner(object_index, &damage_owner);
				object_placement_data_new(&placement_data, variant_object->child_object.index, object_index, &damage_owner);
				object_get_origin(object_index, &placement_data.position);

				child_object_index = object_new(&placement_data);

				if (child_object_index != NONE)
				{
					object_datum *child_object = object_get(child_object_index);

					object_attach_to_marker(object_index, variant_object->parent_marker_name, child_object_index, variant_object->child_marker_name);
					child_object->object.flags.set(_object_created_with_parent_bit, true);
				}
			}
		}
	}
}

real object_get_function_value_simple(long object_index, string_id function_name)
{
	real magnitude;
	bool active = object_get_function_value(object_index, function_name, &magnitude);

	if (!active)
	{
		magnitude = 0.0f;
	}

	return magnitude;
}

static bool object_compute_change_colors(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7673, object_definition);
	bool awake = false;

	if (TEST_BIT(object_definition->object.runtime_flags, _object_runtime_scaled_change_colors_bit))
	{
		real_rgb_color *change_colors;
		long change_color_count;

		change_colors = (real_rgb_color *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 7683, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

		match_assert(THIS_FILE, 7684, change_color_count%2 == 0);

		long number_of_change_colors = change_color_count / 2;

		match_assert(THIS_FILE, 7686, object_definition->object.change_colors.count==number_of_change_colors);

		for (long change_color_index = 0; change_color_index < number_of_change_colors; change_color_index++)
		{
			object_change_color_definition const *change_color = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7690, object_definition)->object.change_colors, change_color_index, object_change_color_definition);
			real_rgb_color *object_change_color = &change_colors[number_of_change_colors + change_color_index];

			*object_change_color = change_colors[change_color_index];

			for (long function_index = 0; function_index < change_color->functions.count; function_index++)
			{
				object_change_color_function const *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7699, change_color)->functions, function_index, object_change_color_function);

				if (function->scaled_by != _string_id_empty_string)
				{
					real scale = object_get_function_value_simple(object_index, function->scaled_by);

					rgb_colors_interpolate(object_change_color, function->scale_flags, &function->color_lower_bound, &function->color_upper_bound, scale);
				}
			}

			for (long function_index = 0; function_index < change_color->functions.count; function_index++)
			{
				object_change_color_function const *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7713, change_color)->functions, function_index, object_change_color_function);

				if (function->darken_by != _string_id_empty_string)
				{
					real scale = object_get_function_value_simple(object_index, function->darken_by);

					object_change_color->red *= scale;
					object_change_color->green *= scale;
					object_change_color->blue *= scale;
				}
			}

			object_change_color->red = PIN(object_change_color->red, 0.0f, 1.0f);
			object_change_color->green = PIN(object_change_color->green, 0.0f, 1.0f);
			object_change_color->blue = PIN(object_change_color->blue, 0.0f, 1.0f);

			awake = true;
		}
	}

	return awake;
}

bool object_is_or_contains_player(long object_index)
{
	object_datum *object = object_get(object_index);
	bool player = false;

	player = player_index_from_unit_index(object_index) != NONE;

	if (!player)
	{
		long child_object_index = object->object.first_child_object_index;

		while (child_object_index != NONE)
		{
			object_datum *child_object = object_get(child_object_index);

			if (object_is_or_contains_player(child_object_index))
			{
				player = true;
				break;
			}

			child_object_index = child_object->object.next_object_index;
		}
	}

	if (!player)
	{
		long parent_object_index = object->object.parent_object_index;

		while (parent_object_index != NONE)
		{
			object_datum *parent_object = object_get(parent_object_index);

			if (player_index_from_unit_index(parent_object_index) != NONE)
			{
				player = true;
				break;
			}

			parent_object_index = parent_object->object.parent_object_index;
		}
	}

	if (!player && TEST_BIT(_object_mask_item, object->object.object_identifier.get_type()))
	{
		item_datum *item = (item_datum *)object;

		if (item->item.flags.test(_item_belongs_to_player_bit))
		{
			player = true;
		}
	}

	return player;
}

void object_marker_begin(void)
{
	match_assert(THIS_FILE, 7800, !object_marker_globals.object_marker_initialized);

	object_marker_globals.marker_magic_number++;
	object_marker_globals.object_marker_initialized = true;
}

void object_marker_reopen(void)
{
	match_assert(THIS_FILE, 7811, !object_marker_globals.object_marker_initialized);

	object_marker_globals.object_marker_initialized = true;
}

void object_marker_end(void)
{
	match_assert(THIS_FILE, 7820, object_marker_globals.object_marker_initialized);

	object_marker_globals.object_marker_initialized = false;
}

bool object_unmarked(long object_index)
{
	long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

	match_assert(THIS_FILE, 7831, object_marker_globals.object_marker_initialized);
	match_assert(THIS_FILE, 7832, object_absolute_index>=0 && object_absolute_index<NUMBEROF(object_marker_globals.object_magic_numbers));

	return object_marker_globals.object_magic_numbers[object_absolute_index] != object_marker_globals.marker_magic_number;
}

bool object_mark(long object_index)
{
	long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
	bool marked = false;

	match_assert(THIS_FILE, 7843, object_marker_globals.object_marker_initialized);
	match_assert(THIS_FILE, 7844, object_absolute_index>=0 && object_absolute_index<NUMBEROF(object_marker_globals.object_magic_numbers));

	if (object_marker_globals.object_magic_numbers[object_absolute_index] != object_marker_globals.marker_magic_number)
	{
		object_marker_globals.object_magic_numbers[object_absolute_index] = object_marker_globals.marker_magic_number;
		marked = true;
	}

	return marked;
}

void object_render_debug(long object_index)
{
	bool render_this_object = true;
	e_object_type object_type = object_get_type(object_index);

	if (TEST_BIT(FLAG(_object_type_sound_scenery), object_type))
	{
		render_this_object = debug_objects_sound_spheres;
	}

	if (render_this_object)
	{
		object_render_debug_internal(object_index);
	}
}

static void object_render_debug_internal(long object_index)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 7862, object_definition);
	s_model_definition *model_definition = object_definition->object.model.index != NONE ? model_definition_get(object_definition->object.model.index) : NULL;
	char debug_object_text[1024];

	debug_object_text[0] = '\0';

	if (debug_objects_indices)
	{
		csnzappendf(debug_object_text, sizeof(debug_object_text), "%i (%#x)|n", object_index, object_index);
	}

	if (debug_objects_garbage)
	{
		if (TEST_FLAG(object->object.flags, _object_cannot_be_garbage_bit))
		{
			csnzappendf(debug_object_text, sizeof(debug_object_text), "never-garbage|n");
		}
		else if (TEST_FLAG(object->object.flags, _object_garbage_bit))
		{
			if (game_time_get() < object->object.recycling_time)
			{
				csnzappendf(debug_object_text, sizeof(debug_object_text), "garbage in %d|n", object->object.recycling_time - game_time_get());
			}
			else
			{
				csnzappendf(debug_object_text, sizeof(debug_object_text), "garbage|n");
			}
		}
	}

	if (debug_objects_names)
	{
		if (debug_objects_full_names)
		{
			csnzappendf(debug_object_text, sizeof(debug_object_text), "%s|n", tag_get_name(object->definition_index));
		}
		else
		{
			csnzappendf(debug_object_text, sizeof(debug_object_text), "%s|n", tag_name_strip_path(tag_get_name(object->definition_index)));
		}

		if (object->object.name_index != NONE)
		{
			scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7906, global_scenario_get())->object_names, object->object.name_index, scenario_object_name);

			csnzappendf(debug_object_text, sizeof(debug_object_text), "%s|n", object_name->name);
		}
	}

	if (debug_objects_active_nodes && object_has_animation_manager(object_index))
	{
		long ultimate_parent_object_index = object_get_ultimate_parent(object_index);
		object_header_datum *ultimate_parent_header = object_header_get(ultimate_parent_object_index);

		if (TEST_BIT(ultimate_parent_header->flags, _object_header_requires_motion_bit))
		{
			long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
			real_argb_color const *color;
			char active_node_text[1024];

			match_assert(THIS_FILE, 7922, object_absolute_index>=0 && object_absolute_index<k_maximum_objects_per_map);

			color = global_real_argb_white;

			if (object_node_orientations_frozen(object_index))
			{
				color = global_real_argb_blue;
			}
			else if (g_object_render_debug_data[object_absolute_index].calls_to_compute_render_only_nodes > 1)
			{
				color = global_real_argb_violet;
			}
			else if (g_object_render_debug_data[object_absolute_index].calls_to_compute_simulation_nodes > 1)
			{
				color = global_real_argb_red;
			}
			else if (g_object_render_debug_data[object_absolute_index].calls_to_compute_render_only_nodes > 0)
			{
				color = global_real_argb_yellow;
			}

			csnzprintf(active_node_text, sizeof(active_node_text), "%d: %d/%.3f %d/%.3f",
				g_object_render_debug_data[object_absolute_index].total_nodes_solved,
				g_object_render_debug_data[object_absolute_index].calls_to_compute_simulation_nodes,
				g_object_render_debug_data[object_absolute_index].time_to_compute_simulation_nodes,
				g_object_render_debug_data[object_absolute_index].calls_to_compute_render_only_nodes,
				g_object_render_debug_data[object_absolute_index].time_to_compute_render_only_nodes);

			if (debug_objects_animation_times)
			{
				long animation_record_count = 0;
				s_object_instance_animation_record const *animation_records = object_profile_get_object_animation_timing(object_index, &animation_record_count);

				if (animation_record_count > 0 && animation_records != NULL)
				{
					for (long animation_record_index = 0; animation_record_index < animation_record_count; animation_record_index++)
					{
						s_object_instance_animation_record const *animation_record = &animation_records[animation_record_index];

						csnzappendf(active_node_text, sizeof(active_node_text), "|n%s: %d/%d %d/%.3f",
							string_id_get_string_const(animation_record->animation_name),
							animation_record->compression_type,
							animation_record->data_size,
							animation_record->node_count,
							animation_record->weight);
					}
				}
			}

			real_point3d *draw_point = &object_get_node_matrix(object_index, 0)->position;
			render_debug_string_at_point(draw_point, active_node_text, color);
		}
	}

	if (debug_objects_functions)
	{
		for (long function_index = 0; function_index < object_definition->object.functions.count; function_index++)
		{
			s_object_function_definition *function = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7994, object_definition)->object.functions, function_index, s_object_function_definition);
			bool active;
			real magnitude;

			active = object_get_function_value(object_index, function->import_name, &magnitude);
			csnzappendf(debug_object_text, sizeof(debug_object_text), "%s: %s %.2f->",
				string_id_get_string_const(function->import_name),
				active ? "ON" : "OFF",
				magnitude);

			active = object_function_get_function_value(object_index, function, &magnitude);
			csnzappendf(debug_object_text, sizeof(debug_object_text), "%s: %s %.2f\r",
				string_id_get_string_const(function->export_name),
				active ? "ON" : "OFF",
				magnitude);
		}
	}

	if (debug_objects_position_velocity)
	{
		real_matrix4x3 matrix;
		real_vector3d velocity;

		object_get_world_matrix(object_index, &matrix);
		object_get_velocities(object_index, &velocity, NULL);

		render_debug_matrix(true, &matrix, object->object.bounding_sphere_radius);
		render_debug_vector(true, &matrix.position, &velocity, 1.0f, global_real_argb_yellow);
	}

	if (debug_objects_origin)
	{
		real_point3d origin;
		real radius_lower = 0.1f;
		real radius_delta = 0.4f;
		real seconds = game_ticks_to_seconds((real)game_time_get());
		real cosine_argument = (seconds * k_2pi) / 3.0f;
		real pulse = cos(cosine_argument);
		real radius = (pulse + 1.0f) * radius_delta * 0.5f + radius_lower;

		object_get_origin(object_index, &origin);
		render_debug_sphere(true, &origin, radius, global_real_argb_purple);
	}

	if (debug_objects_root_node)
	{
		render_debug_matrix(true, object_get_node_matrix(object_index, 0), object->object.bounding_sphere_radius);
	}

	if (debug_objects_bounding_spheres)
	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_header_datum *parent_object_header = object_header_get(parent_object_index);
		object_datum *parent_object = object_get(parent_object_index);
		real_argb_color const *color;

		if (TEST_BIT(parent_object_header->flags, _object_header_active_bit))
		{
			if (TEST_BIT(parent_object_header->flags, _object_header_requires_motion_bit))
			{
				if (TEST_BIT(object_header->flags, _object_header_awake_bit))
				{
					color = global_real_argb_red;
				}
				else
				{
					color = global_real_argb_orange;
				}
			}
			else
			{
				if (TEST_BIT(object_header->flags, _object_header_awake_bit))
				{
					color = global_real_argb_yellow;
				}
				else
				{
					color = global_real_argb_blue;
				}
			}
		}
		else
		{
			if (TEST_FLAG(parent_object->object.flags, _object_outside_of_map_bit))
			{
				color = global_real_argb_lightblue;
			}
			else
			{
				color = global_real_argb_grey;
			}
		}

		render_debug_sphere(
			true,
			&object->object.bounding_sphere_center,
			object->object.bounding_sphere_radius > 0.0f ? object->object.bounding_sphere_radius : 0.25f,
			color);
		render_debug_point(true, &object->object.attached_bounds_center, 0.1f, color);

		if (object->object.attached_bounds_radius != object->object.bounding_sphere_radius)
		{
			render_debug_sphere(true, &object->object.attached_bounds_center, object->object.attached_bounds_radius, color);
		}
	}

	if (debug_objects_dynamic_render_bounding_spheres && object_definition->object.dynamic_light_bounding_sphere_radius > 0.0f)
	{
		real_point3d center;

		point_from_line3d(&object->object.bounding_sphere_center, (real_vector3d *)&object_definition->object.dynamic_light_bounding_sphere_offset, 1.0f, &center);
		render_debug_sphere(true, &center, object_definition->object.dynamic_light_bounding_sphere_radius * object->object.scale, global_real_argb_black);
	}

	if (debug_objects_model_targets && model_definition != NULL)
	{
		for (long target_index = 0; target_index < model_definition->targets.count; target_index++)
		{
			s_model_target *target = TAG_BLOCK_GET_ELEMENT(&model_definition->targets, target_index, s_model_target);
			object_marker target_markers[2];
			long marker_count = object_get_markers_by_string_id(object_index, target->marker_name, target_markers, NUMBEROF(target_markers));

			if (marker_count == 1)
			{
				render_debug_vector(true, &target_markers[0].matrix.position, &target_markers[0].matrix.forward, target->size, global_real_argb_darkgreen);

				if (target->cone_angle > _pi - _real_epsilon)
				{
					render_debug_sphere(true, &target_markers[0].matrix.position, target->size, global_real_argb_darkgreen);
				}
				else
				{
					render_debug_cone_outline(
						true,
						&target_markers[0].matrix.position,
						&target_markers[0].matrix.forward,
						target->size,
						target->cone_angle,
						global_real_argb_darkgreen);
				}
			}
			else if (marker_count == 2)
			{
				real_vector3d height;

				vector_from_points3d(&target_markers[0].matrix.position, &target_markers[1].matrix.position, &height);
				render_debug_pill(true, &target_markers[0].matrix.position, &height, target->size, global_real_argb_darkgreen);
			}
		}
	}

	if (debug_objects_collision_models)
	{
		collision_model_instance instance;

		if (collision_model_instance_new(&instance, object_index))
		{
			render_debug_collision_model(&instance);
		}
	}

	if (debug_objects_early_movers && TEST_FLAG(object_definition->object.flags, _object_early_mover_bit))
	{
		real_point3d *draw_point = &object_get_node_matrix(object_index, 0)->position;

		if (TEST_FLAG(object_definition->object.flags, _object_early_mover_localized_physics_bit))
		{
			render_debug_string_at_point(draw_point, "early mover + localized physics", global_real_argb_darkgreen);
		}
		else
		{
			render_debug_string_at_point(draw_point, "early mover", global_real_argb_darkgreen);
		}
	}

	if (debug_objects_profile_times)
	{
		real cpu_times_msec[k_object_profile_sections_count];

		if (object_profile_query_object_instance_cpu_times(object_index, cpu_times_msec))
		{
			char draw_buffer[256];
			real_point3d draw_point;

			point_from_line3d(&object->object.bounding_sphere_center, global_up3d, object->object.bounding_sphere_radius + 0.1f, &draw_point);

			if (cpu_times_msec[_object_profile_section_move] > 0.0f)
			{
				render_debug_string_at_point(&draw_point, csnzprintf(draw_buffer, sizeof(draw_buffer), "%.3f/%.3fms", cpu_times_msec[_object_profile_section_update], cpu_times_msec[_object_profile_section_move]), global_real_argb_orange);
			}
			else if (cpu_times_msec[_object_profile_section_update] > 0.0f)
			{
				render_debug_string_at_point(&draw_point, csnzprintf(draw_buffer, sizeof(draw_buffer), "%.3fms", cpu_times_msec[_object_profile_section_update]), global_real_argb_yellow);
			}
		}
	}

	{
		s_physics_model_instance instance;

		if (object->object.havok_component_index != NONE)
		{
			c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

			havok_component->render_debug(
				debug_objects_physics_models,
				debug_objects_contact_points,
				debug_objects_constraints,
				debug_objects_vehicle_physics,
				debug_objects_mass);
		}
		else if (physics_model_instance_new(&instance, object_index) && debug_objects_physics_models)
		{
			render_debug_physics_model(&instance, global_real_argb_black);
		}
	}

#ifndef TAG_BUILD
	if (debug_objects_pathfinding)
	{
		sector_debug_object_pathfinding(object_index);
	}
#endif

	if (debug_object_text[0] != '\0')
	{
		render_debug_string_at_point(&object_get_node_matrix(object_index, 0)->position, debug_object_text, global_real_argb_green);
	}

	if (debug_objects_node_bounds && object_has_animation_manager(object_index))
	{
		c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 8226, object)->object.animation_manager);

		if (animation_manager->valid_graph())
		{
			long node_count;
			real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);
			c_model_animation_graph const *graph = animation_manager->get_graph();

			for (long node_index = 0; node_index < node_count; node_index++)
			{
				s_additional_node_data const *node_data = graph->get_additional_node_data(node_index);

				if (node_data != NULL)
				{
					real_rectangle3d bounds;

					set_real_rectangle3d(&bounds, node_data->min_corner.x, node_data->max_corner.x, node_data->min_corner.y, node_data->max_corner.y, node_data->min_corner.z, node_data->max_corner.z);
					render_debug_box_oriented(true, &bounds, &node_matrices[node_index], global_real_argb_green);
				}
			}
		}
	}
}

static void attachments_new(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = object_definition_get(object->definition_index);
	match_assert(THIS_FILE, 8287, object_definition);

	match_assert(THIS_FILE, 8290, !TEST_FLAG(object->object.flags, _object_has_attached_lights_bit));
	match_assert(THIS_FILE, 8291, !TEST_FLAG(object->object.flags, _object_has_attached_looping_sounds_bit));

	if (object_definition->object.attachments.count > 0)
	{
		s_object_attachment *attachments;
		long attachment_count;

		attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 8298, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

		for (long attachment_index = 0; attachment_index < object_definition->object.attachments.count; attachment_index++)
		{
			object_attachment_definition *attachment_definition = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 8302, object_definition)->object.attachments, attachment_index, object_attachment_definition);
			s_object_attachment *attachment = &attachments[attachment_index];
			short type = NONE;
			long index = NONE;

			if (attachment_definition->type.index != NONE)
			{
				switch (attachment_definition->type.group_tag)
				{
				case LIGHT_DEFINITION_TAG:
					type = _object_attachment_type_light;
					break;
				case CONTRAIL_DEFINITION_TAG:
					type = _object_attachment_type_contrail;
					break;
				case EFFECT_DEFINITION_TAG:
					type = _object_attachment_type_effect;
					break;
				case LOOPING_SOUND_DEFINITION_TAG:
					type = _object_attachment_type_looping_sound;
					break;
				case LIGHT_VOLUME_DEFINITION_TAG:
				case LENS_FLARE_DEFINITION_TAG:
				case LIQUID_DEFINITION_TAG:
					type = _object_attachment_type_render_simple;
					break;
				}
			}

			switch (type)
			{
			case _object_attachment_type_light:
				index = light_new_attached(
					attachment_definition->type.index,
					object_index,
					(short)attachment_index,
					attachment_definition->primary_scale_function_reference,
					attachment_definition->change_color_reference);
				if (index != NONE)
				{
					object->object.flags.set(_object_has_attached_lights_bit, true);
				}
				break;
			case _object_attachment_type_looping_sound:
				index = game_looping_sound_attachment_new(
					object_index,
					attachment_definition->type.index,
					attachment_index,
					attachment_definition->primary_scale_function_reference);
				if (index != NONE)
				{
					object->object.flags.set(_object_has_attached_looping_sounds_bit, true);
				}
				break;
			case _object_attachment_type_effect:
				index = effect_new_looping(
					attachment_definition->type.index,
					object_index,
					attachment_definition->primary_scale_function_reference,
					attachment_definition->secondary_scale_function_reference,
					attachment_definition->change_color_reference);
				break;
			case _object_attachment_type_contrail:
				index = contrail_new(attachment_definition->type.index, object_index, (short)attachment_index);
				break;
			}

			match_assert(THIS_FILE, 8347, attachment);
			match_assert(THIS_FILE, 8348, attachment->attachment_type==NONE);
			match_assert(THIS_FILE, 8349, attachment->attachment_index==NONE);

			attachment->attachment_type = (char)type;
			attachment->attachment_index = index;
		}
	}
}

static void attachments_delete(long object_index)
{
	object_datum *object = object_get(object_index);
	s_object_attachment *attachments;
	long attachment_count;
	long attachment_index;

	attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 8366, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

	for (attachment_index = 0; attachment_index < attachment_count; attachment_index++)
	{
		if (attachments[attachment_index].attachment_type != NONE && attachments[attachment_index].attachment_index != NONE)
		{
			switch (attachments[attachment_index].attachment_type)
			{
			case _object_attachment_type_light:
				light_delete(attachments[attachment_index].attachment_index);
				break;
			case _object_attachment_type_looping_sound:
				game_looping_sound_delete(attachment_index, attachments[attachment_index].attachment_index);
				break;
			case _object_attachment_type_effect:
				effect_delete(attachments[attachment_index].attachment_index);
				break;
			case _object_attachment_type_contrail:
				object_compute_node_matrices_non_recursive(object_index);
				contrail_owner_collision(attachments[attachment_index].attachment_index, true, 0.0f);
				break;
			}
		}

		attachments[attachment_index].attachment_type = NONE;
		attachments[attachment_index].attachment_index = NONE;
	}

	object->object.flags.set(_object_has_attached_lights_bit, false);
	object->object.flags.set(_object_has_attached_looping_sounds_bit, false);
}

static void object_connect_lights(long object_index, bool disconnect, bool reconnect)
{
	object_connect_lights_recursive(object_index, disconnect, reconnect, false, false);
}

static void object_connect_lights_recursive(long object_index, bool disconnect, bool reconnect, bool connect_siblings, bool child_of_unhidden_parent)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum const *object = object_header->datum;
	bool disconnect_this_object = disconnect;
	bool reconnect_this_object = reconnect;
	bool this_object_hidden;
	bool skip_object = false;

	if (child_of_unhidden_parent)
	{
		this_object_hidden = object_is_hidden_internal(object_header, object);
	}
	else
	{
		this_object_hidden = object_is_hidden(object_index);
	}

	if (this_object_hidden)
	{
#ifdef DEBUG
		/* Visit the hidden objects anyway, to check that their lights are disconnected. */
		disconnect_this_object = false;
		reconnect_this_object = false;
#else
		skip_object = true;
#endif
	}

	if (!skip_object)
	{
		if (TEST_FLAG(object->object.flags, _object_has_attached_lights_bit))
		{
			s_object_attachment *attachments;
			long attachment_count;

			attachments = (s_object_attachment *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 8465, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

			for (long attachment_index = 0; attachment_index < attachment_count; attachment_index++)
			{
				if (attachments[attachment_index].attachment_type == _object_attachment_type_light && attachments[attachment_index].attachment_index != NONE)
				{
					if (this_object_hidden)
					{
						match_assert(THIS_FILE, 8474, !disconnect_this_object);
						match_assert(THIS_FILE, 8475, !reconnect_this_object);
						match_assert(THIS_FILE, 8476, !light_is_connected_to_map(attachments[attachment_index].attachment_index));
					}
					else
					{
						if (disconnect_this_object)
						{
							light_disconnect_from_map(attachments[attachment_index].attachment_index);
						}

						if (reconnect_this_object)
						{
							light_reconnect_to_map(attachments[attachment_index].attachment_index);
						}
					}
				}
			}
		}

		if (TEST_FLAG(object->object.flags, _object_has_unattached_lights_bit))
		{
			long light_count = lights_unattached_connect_to_object(object_index, disconnect_this_object, reconnect_this_object);

			match_assert(THIS_FILE, 8502, light_count>0);
		}

		if (object->object.first_child_object_index != NONE)
		{
			object_connect_lights_recursive(object->object.first_child_object_index, disconnect_this_object, reconnect_this_object, true, !this_object_hidden);
		}

		if (connect_siblings && object->object.next_object_index != NONE)
		{
			object_connect_lights_recursive(object->object.next_object_index, disconnect, reconnect, connect_siblings, child_of_unhidden_parent);
		}
	}
}

void object_erase_nondeterministic_state(object_header_datum *object_header)
{
	object_datum *object;

	match_assert(THIS_FILE, 8526, object_header);
	match_assert(THIS_FILE, 8527, object_header->datum);

	object = object_header->datum;
	object->object.magic_number = NONE;
	object->object.cached_render_state_index = NONE;
}

static void objects_dump_initialize_for_new_map(void)
{
	csmemset(&object_dump_globals, 0, sizeof(object_dump_globals));

	if (game_options_get()->dump_object_log)
	{
		long maximum_datum_size;
		long headers_storage_size;
		long storage_size;
		long header_index;

		objects_dump_open();

		maximum_datum_size = object_types_get_maximum_datum_size();
		headers_storage_size = k_maximum_objects_per_map * sizeof(object_header_datum);
		storage_size = k_maximum_objects_per_map * maximum_datum_size;

		object_dump_globals.cached_object_headers = (object_header_datum *)match_malloc(THIS_FILE, 8556, headers_storage_size);
		object_dump_globals.cached_object_datum_storage = (byte *)match_malloc(THIS_FILE, 8557, storage_size);

		match_malloc_assert(THIS_FILE, 8559, object_dump_globals.cached_object_headers && object_dump_globals.cached_object_datum_storage);

		csmemset(object_dump_globals.cached_object_headers, 0, headers_storage_size);
		csmemset(object_dump_globals.cached_object_datum_storage, 0, storage_size);

		for (header_index = 0; header_index < k_maximum_objects_per_map; header_index++)
		{
			object_datum *object = (object_datum *)&object_dump_globals.cached_object_datum_storage[header_index * maximum_datum_size];

			object_dump_globals.cached_object_headers[header_index].datum = object;
		}
	}
}

static void objects_dump_dispose_from_old_map(void)
{
	objects_dump_close();

	if (object_dump_globals.cached_object_headers)
	{
		match_free(THIS_FILE, 8584, object_dump_globals.cached_object_headers);
		object_dump_globals.cached_object_headers = NULL;
	}

	if (object_dump_globals.cached_object_datum_storage)
	{
		match_free(THIS_FILE, 8589, object_dump_globals.cached_object_datum_storage);
		object_dump_globals.cached_object_datum_storage = NULL;
	}
}

static void objects_dump_open(void)
{
	char filename[512];

	if (object_dump_globals.file)
	{
		fclose(object_dump_globals.file);
		object_dump_globals.file = NULL;
		object_dump_globals.file_index++;
	}
	else
	{
		char date_string[256];
		long machine_number = 0;
		long player_index = player_index_from_user_index(players_first_active_user());

		if (player_index != NONE)
		{
			player_datum *player = player_get(player_index);

			machine_number = player->machine_index;
		}

		system_get_date_and_time(date_string, sizeof(date_string), true);
		csnzprintf(object_dump_globals.name, sizeof(object_dump_globals.name), "%S_%s_m%d", tag_name_strip_path(game_options_get()->scenario_path), date_string, machine_number);
		object_dump_globals.file_index = 0;
	}

	csnzprintf(filename, sizeof(filename), OBJECT_DUMP_DIRECTORY "%s_%d.dump", object_dump_globals.name, object_dump_globals.file_index);
	if (fopen_s(&object_dump_globals.file, filename, "wb"))
	{
		object_dump_globals.file = NULL;
	}
	object_dump_globals.file_size = 0;

	if (object_dump_globals.file)
	{
		if (object_dump_globals.file_index == 0)
		{
			console_printf("OBJECT DUMP: logging to %s", filename);
		}
	}
	else
	{
		error(_error_silent, "### ERROR can't open object-dump file '%s'", filename);
	}
}

static void objects_dump_close(void)
{
	if (object_dump_globals.file)
	{
		console_printf("OBJECT DUMP: logging stopped");
		fclose(object_dump_globals.file);
		object_dump_globals.file = NULL;
	}
}

static void objects_dump_update(void)
{
	if (object_dump_globals.file)
	{
		long object_count;
		c_data_iterator<object_header_datum> iterator;

		object_dump_globals.changed_object_count = 0;
		object_count = 0;

		iterator.begin(object_header_data);
		while (iterator.next())
		{
			object_header_datum temporary_object_header;
			byte temporary_object_datum[4096];
			long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(iterator.get_index());
			object_header_datum *object_header;
			object_header_datum *cached_object_header;
			short current_datum_size;
			short cached_datum_size;

			match_assert(THIS_FILE, 8697, object_absolute_index>=0 && object_absolute_index<k_maximum_objects_per_map);

			cached_object_header = &object_dump_globals.cached_object_headers[object_absolute_index];
			object_header = iterator.get_datum();

			match_assert(THIS_FILE, 8700, cached_object_header->datum);

			current_datum_size = object_type_get_datum_size((e_object_type)object_header->type);
			cached_datum_size = object_type_get_datum_size((e_object_type)cached_object_header->type);

			match_assert(THIS_FILE, 8705, current_datum_size<=object_types_get_maximum_datum_size());

			temporary_object_header = *object_header;
			temporary_object_header.datum = (object_datum *)temporary_object_datum;

			match_assert(THIS_FILE, 8710, sizeof(temporary_object_datum)>=current_datum_size);

			csmemcpy(temporary_object_header.datum, object_header->datum, current_datum_size);
			object_header = &temporary_object_header;
			object_erase_nondeterministic_state(object_header);

			if (current_datum_size != cached_datum_size || csmemcmp(object_header->datum, cached_object_header->datum, current_datum_size) != 0)
			{
				if (debug_object_dump_log)
				{
					long difference_byte_start_index = NONE;
					long difference_byte_end_index = NONE;
					long difference_byte_count = 0;

					if (current_datum_size == cached_datum_size)
					{
						for (long byte_index = 0; byte_index < current_datum_size; byte_index++)
						{
							if (((byte *)object_header->datum)[byte_index] != ((byte *)cached_object_header->datum)[byte_index])
							{
								if (difference_byte_start_index == NONE)
								{
									difference_byte_start_index = byte_index;
								}

								difference_byte_end_index = byte_index + 1;
								difference_byte_count++;
							}
						}

						match_assert(THIS_FILE, 8747, difference_byte_start_index!=NONE);

						error(_error_silent, "%d: %-10s 0x%08x changed (%d/%d bytes at offset %d)",
							game_time_get(),
							object_type_get_name((e_object_type)object_header->type),
							iterator.get_index(),
							difference_byte_count,
							difference_byte_end_index - difference_byte_start_index,
							difference_byte_start_index);
					}
					else
					{
						error(_error_silent, "%d: %-10s 0x%08x changed (size %d -> %d)",
							game_time_get(),
							object_type_get_name((e_object_type)object_header->type),
							iterator.get_index(),
							cached_datum_size,
							current_datum_size);
					}
				}

				cached_datum_size = current_datum_size;
				cached_object_header->type = object_header->type;
				csmemcpy(cached_object_header->datum, object_header->datum, cached_datum_size);

				match_assert(THIS_FILE, 8767, object_dump_globals.changed_object_count<NUMBEROF(object_dump_globals.changed_object_indices));

				object_dump_globals.changed_object_indices[object_dump_globals.changed_object_count] = (short)object_absolute_index;
				object_dump_globals.changed_object_count++;
			}

			object_count++;
		}

		{
			s_object_dump_header header;

			header.time = game_time_get();
			header.changed_object_count = object_dump_globals.changed_object_count;
			header.random_seed = get_random_seed();
			fwrite(&header, sizeof(header), 1, object_dump_globals.file);
			object_dump_globals.file_size += sizeof(header);

			for (short changed_object_index = 0; changed_object_index < object_dump_globals.changed_object_count; changed_object_index++)
			{
				short absolute_index = object_dump_globals.changed_object_indices[changed_object_index];
				object_header_datum *cached_object_header;
				short datum_size;
				s_object_header header;

				match_assert(THIS_FILE, 8797, absolute_index>=0 && absolute_index<k_maximum_objects_per_map);

				cached_object_header = &object_dump_globals.cached_object_headers[absolute_index];
				datum_size = object_type_get_datum_size((e_object_type)cached_object_header->type);

				header.absolute_index = object_dump_globals.changed_object_indices[changed_object_index];
				header.datum_size = datum_size;
				fwrite(&header, sizeof(header), 1, object_dump_globals.file);
				object_dump_globals.file_size += sizeof(header);

				fwrite(cached_object_header->datum, datum_size, 1, object_dump_globals.file);
				object_dump_globals.file_size += datum_size;
			}
		}

		if (object_dump_globals.file_size >= MAXIMUM_OBJECT_DUMP_FILE_SIZE)
		{
			objects_dump_open();
		}
	}
}

static void object_name_list_allocate(void)
{
	g_object_name_list = (long *)game_state_malloc("object name list", NULL, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
	match_malloc_assert(THIS_FILE, 8916, g_object_name_list);
}

static void object_name_list_free(void)
{
}

static void object_name_list_clear(void)
{
	csmemset(g_object_name_list, NONE, MAXIMUM_OBJECT_NAMES_PER_SCENARIO * sizeof(long));
}

static void object_name_list_delete(long object_index)
{
	object_datum *object = object_get(object_index);

	if (object->object.name_index != NONE)
	{
		scenario *scenario = global_scenario_get();

		object->object.name_index = NONE;

		for (short name_index = 0; name_index < scenario->object_names.count; name_index++)
		{
			if (g_object_name_list[name_index] == object_index)
			{
				g_object_name_list[name_index] = NONE;
			}
		}
	}
}

static long object_name_list_lookup(short name_index)
{
	if (name_index >= 0 && name_index < MAXIMUM_OBJECT_NAMES_PER_SCENARIO)
	{
		return g_object_name_list[name_index];
	}
	else
	{
		return NONE;
	}
}

long object_new_from_scenario(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool force_physically_simulated_objects_at_rest)
{
	return object_new_from_scenario_internal(object_type, scenario_datum_index, scenario_object, palette, true, force_physically_simulated_objects_at_rest);
}

static long object_new_from_scenario_internal(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool test_simulation_object_placement, bool force_physically_simulated_objects_at_rest)
{
	long object_index = NONE;

#ifdef TAG_BUILD
	c_object_identifier identifier = scenario_object->object.object_identifier;

	if (identifier.get_type() != object_type)
	{
		return NONE;
	}

	if (identifier.get_source() != _object_source_editor && identifier.get_source() != _object_source_structure_object)
	{
		return NONE;
	}
#else
	{
		c_object_identifier identifier = scenario_object->object.object_identifier;

		match_assert(THIS_FILE, 9009, identifier.get_type()==object_type);
		match_assert(THIS_FILE, 9010, identifier.get_source()==_object_source_editor || identifier.get_source()==_object_source_structure_object);
	}
#endif

	if (scenario_object->header.palette_entry_index != NONE &&
		(scenario_object->header.name_index == NONE || object_name_list_lookup(scenario_object->header.name_index) == NONE))
	{
		object_placement_data placement_data;

		if (object_placement_data_new_from_scenario_object(object_type, scenario_datum_index, scenario_object, palette, force_physically_simulated_objects_at_rest, &placement_data) &&
#ifdef TAG_BUILD
			(!test_simulation_object_placement || placement_data.definition_index != NONE))
#else
			(!test_simulation_object_placement || simulation_query_object_placement(&placement_data)))
#endif
		{
			object_index = object_new(&placement_data);

			if (object_index != NONE)
			{
				object_type_place(object_index, scenario_object);

				if (scenario_object->header.name_index != NONE)
				{
					object_name_list_new(object_index, scenario_object->header.name_index);
				}

				simulation_action_object_create(object_index);
			}
		}

		editor_register_new_object(object_type, scenario_datum_index, object_index);
	}

	return object_index;
}

static void object_name_list_new(long object_index, short name_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 8943, name_index>=0 && name_index<MAXIMUM_OBJECT_NAMES_PER_SCENARIO);

	if (g_object_name_list[name_index] == NONE)
	{
		g_object_name_list[name_index] = object_index;
		object->object.name_index = name_index;
	}
	else
	{
		error(_error_silent, "an object with the name '%s' already exists!", TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 8951, global_scenario_get())->object_names, name_index, scenario_object_name)->name);
	}
}

long object_new_from_scenario_bypass_simulation_object_placement_test(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette)
{
	match_assert(THIS_FILE, 9078, game_is_predicted());

	return object_new_from_scenario_internal(object_type, scenario_datum_index, scenario_object, palette, false, false);
}

void objects_memory_compact(void)
{
	objects_garbage_collection();
	memory_pool_compact(object_memory_pool);
}

static void objects_garbage_find(long mode, byte *working_memory, long working_memory_size)
{
	object_garbage_storage *storage = (object_garbage_storage *)working_memory;
	long object_index;

	match_assert(THIS_FILE, 9160, working_memory_size>=sizeof(struct object_garbage_storage));

	storage->garbage_object_count = 0;
	object_index = object_globals->first_garbage_object_index;

	while (object_index != NONE && storage->garbage_object_count < NUMBEROF(storage->garbage_object_indices))
	{
		object_datum *object = object_get(object_index);

#ifndef TAG_BUILD
		if (simulation_query_object_is_predicted(object_index))
		{
			/* only the host may delete it */
		}
		else
#endif
		if (object->object.parent_object_index != NONE)
		{
			/* it goes with its parent */
		}
		else
		{
			storage->garbage_object_indices[storage->garbage_object_count] = object_index;
			storage->garbage_object_count++;
		}

		object_index = object->object.next_garbage_object_index;
	}
}

static long objects_garbage_release(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size)
{
	object_garbage_storage *storage = (object_garbage_storage *)working_memory;
	long released_count = 0;

	match_assert(THIS_FILE, 9205, working_memory_size>=sizeof(struct object_garbage_storage));
	match_assert(THIS_FILE, 9207, storage->garbage_object_count>=0 && storage->garbage_object_count<=NUMBEROF(storage->garbage_object_indices));

	if (storage->garbage_object_count > 0)
	{
		long object_index;
		object_header_datum *object_header;
		object_datum *object;
		bool release;

		storage->garbage_object_count--;
		object_index = storage->garbage_object_indices[storage->garbage_object_count];
		object_header = object_header_get(object_index);
		object = object_get(object_index);
		release = true;

		match_assert(THIS_FILE, 9217, out_description);
		csnzprintf(out_description, description_size, "%s", object_describe(object_index));

		if (game_time_get() < object->object.recycling_time)
		{
			release = false;
		}

		if (mode == _garbage_collect_active_objects && !TEST_BIT(object_header->flags, _object_header_active_bit))
		{
			release = false;
		}

		if (mode == _garbage_collect_everything_unsafe)
		{
			/* even when somebody sees it */
		}
		else if (object_visible_to_any_player(object_index))
		{
			release = false;
		}

		if (release)
		{
			if (TEST_MASK(FLAG(object->object.object_identifier.get_type()), _object_mask_unit) && !TEST_FLAG(object->object.damage_flags, _object_dead_bit))
			{
				error(_error_silent, "WARNING: garbage collecting a living unit (%s)", object_describe(object_index));
			}

			object_set_garbage(object_index, false, NONE);
			object_delete_immediately(object_index);
			released_count++;
		}
	}

	match_assert(THIS_FILE, 9269, out_more_to_release);
	*out_more_to_release = storage->garbage_object_count > 0;

	return released_count;
}

static long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size)
{
	memory_pool_compact(object_memory_pool);
	csstrnzcpy(out_description, "<compact>", description_size);

	return 0;
}

#ifdef DEBUG
static void objects_garbage_verify(void)
{
	c_data_iterator<object_header_datum> object_header_iterator;
	long active_garbage_object_count = 0;

	object_header_iterator.begin(object_header_data);
	while (object_header_iterator.next())
	{
		object_header_datum *object_header = object_header_iterator.get_datum();

		if (TEST_BIT(object_header->flags, _object_header_active_bit))
		{
			object_datum *object = object_get(object_header_iterator.get_index());

			active_garbage_object_count += TEST_FLAG(object->object.flags, _object_garbage_bit);
		}
	}

	match_assert(THIS_FILE, 9314, active_garbage_object_count==object_globals->active_garbage_object_count);
}
#endif

bool garbage_collection_can_run(void)
{
	return !object_globals->garbage_collection_cannot_run;
}

void objects_garbage_collection(void)
{
	long mode = NONE;

	match_assert(THIS_FILE, 9330, !object_globals->garbage_collection_cannot_run);

	if (object_globals->force_garbage_collection)
	{
		/* _garbage_collect_everything_unsafe or _garbage_collect_everything */
		mode = !object_globals->garbage_collection_unsafe;
	}
	else if (memory_pool_get_contiguous_free_size(object_memory_pool) <= GARBAGE_LIMIT_FREE_MEMORY_TRIGGER
		|| k_maximum_objects_per_map - object_header_data->actual_count <= GARBAGE_LIMIT_FREE_OBJECTS_TRIGGER)
	{
		mode = _garbage_collect_for_space;
	}
	else if (object_globals->active_garbage_object_count >= GARBAGE_LIMIT_ACTIVE_GARBAGE_TRIGGER)
	{
		mode = _garbage_collect_active_objects;
	}

	if (mode != NONE)
	{
		char statusbuf[1024];
		byte release_proc_working_memory[10240];
		object_memory_release_function const *release_function;
		bool release_function_initialized;
		bool should_continue = true;
		bool garbage_collection_critical = false;
		long total_released_count = 0;
		char debugbuf[4096];
		bool trigger_printed = false;

		if (debug_object_garbage_collection)
		{
			csnzprintf(debugbuf, sizeof(debugbuf), ": #%d objects (#%d active garbage) using %d bytes (%d contiguous free)",
				object_header_data->actual_count,
				object_globals->active_garbage_object_count,
				OBJECT_MEMORY_POOL_SIZE - memory_pool_get_free_size(object_memory_pool),
				memory_pool_get_contiguous_free_size(object_memory_pool));
		}

		objects_garbage_verify();

		release_function = object_memory_release_functions;
		release_function_initialized = false;
		match_assert(THIS_FILE, 9379, release_function->function!=NULL);

		while (should_continue && release_function->function != NULL)
		{
			should_continue = objects_garbage_should_collect(mode, &garbage_collection_critical, statusbuf, sizeof(statusbuf));

			if (should_continue)
			{
				bool next_function;

				if (debug_object_garbage_collection && !trigger_printed)
				{
					csnzappendf(debugbuf, sizeof(debugbuf), "(mode-%d trigger %s) ", mode, statusbuf);
					trigger_printed = true;
				}

				if (!TEST_BIT(release_function->mode_flags, mode))
				{
					next_function = true;
				}
				else if (release_function->critical_only && !garbage_collection_critical)
				{
					next_function = true;
				}
				else
				{
					char descriptionbuf[512];
					bool more_to_release;
					long released_count;

					if (!release_function_initialized)
					{
						if (release_function->initialize_function != NULL)
						{
							release_function->initialize_function(mode, release_proc_working_memory, sizeof(release_proc_working_memory));
						}

						release_function_initialized = true;
					}

					more_to_release = false;
					released_count = release_function->function(mode, release_proc_working_memory, sizeof(release_proc_working_memory), &more_to_release, descriptionbuf, sizeof(descriptionbuf));
					total_released_count += released_count;

					if (debug_object_garbage_collection && released_count > 0)
					{
						csnzappendf(debugbuf, sizeof(debugbuf), "%s(%d) ", descriptionbuf, released_count);
					}

					next_function = !more_to_release;
				}

				if (next_function)
				{
					release_function++;
					release_function_initialized = false;
				}
			}
		}

		if (debug_object_garbage_collection && total_released_count > 0)
		{
			csnzappendf(debugbuf, sizeof(debugbuf), "(final %s) ", statusbuf);
		}

		{
			bool print_enable = false;

			if (debug_object_garbage_collection && (should_continue || total_released_count > 0))
			{
				print_enable = true;
			}
			else if (garbage_collection_critical)
			{
				print_enable = game_time_get() >= object_globals->last_garbage_warn_time + game_seconds_integer_to_ticks(GARBAGE_WARNING_SECONDS);
			}

			if (print_enable)
			{
				error(_error_category_objects, _error_silent, "GARBAGE %s: %s",
					garbage_collection_critical ? "CRITICAL" : (should_continue ? "WARNING" : "COLLECTED"),
					debug_object_garbage_collection ? debugbuf : statusbuf);

				object_globals->last_garbage_warn_time = game_time_get();
			}
		}

		objects_garbage_verify();
	}

	object_globals->force_garbage_collection = false;
	object_globals->garbage_collection_unsafe = false;
}

static bool objects_garbage_should_collect(long mode, bool *out_garbage_critical, char *out_description, long description_size)
{
	bool should_collect = false;
	bool is_critical = false;

	switch (mode)
	{
	case _garbage_collect_everything_unsafe:
	case _garbage_collect_everything:
		should_collect = true;
		csnzprintf(out_description, description_size, "forced%s", mode == _garbage_collect_everything_unsafe ? "-unsafe" : "");
		break;

	case _garbage_collect_active_objects:
		should_collect = object_globals->active_garbage_object_count > GARBAGE_LIMIT_ACTIVE_GARBAGE_TARGET;
		csnzprintf(out_description, description_size, "%d active garbage", object_globals->active_garbage_object_count);
		break;

	case _garbage_collect_for_space:
		{
			long free_memory = memory_pool_get_contiguous_free_size(object_memory_pool);
			long free_objects = object_header_data->maximum_count - object_header_data->count;

			should_collect = free_memory < GARBAGE_LIMIT_FREE_MEMORY_TARGET || free_objects < GARBAGE_LIMIT_FREE_OBJECTS_TARGET;
			is_critical = free_memory < GARBAGE_LIMIT_FREE_MEMORY_CRITICAL || free_objects < GARBAGE_LIMIT_FREE_OBJECTS_CRITICAL;

			if ((real)free_objects / GARBAGE_LIMIT_FREE_OBJECTS_TARGET < (real)free_memory / GARBAGE_LIMIT_FREE_MEMORY_TARGET)
			{
				/* prints the memory, not the slots */
				csnzprintf(out_description, description_size, "%d slots free", free_memory);
			}
			else
			{
				csnzprintf(out_description, description_size, "%4.2f%% memory free", (free_memory * 100.0f) / OBJECT_MEMORY_POOL_SIZE);
			}
		}
		break;

	default:
		match_unreachable(THIS_FILE, 9143);
		break;
	}

	match_assert(THIS_FILE, 9146, out_garbage_critical);
	*out_garbage_critical = is_critical;

	return should_collect;
}

static bool object_find_initial_location(long object_index, location *location)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 9508, object->object.parent_object_index==NONE);

	scenario_location_from_point(location, &object->object.attached_bounds_center);

	if (location->cluster_index == NONE)
	{
		collision_bsp_test_sphere_result collision;

		collision_bsp_test_sphere(global_collision_bsp_get(), 0, NULL, &object->object.attached_bounds_center, object->object.attached_bounds_radius, &collision);

		if (collision.leaf_count != 0)
		{
			scenario_location_from_leaf(location, collision.leaf_indices[0]);
		}
		else
		{
			scenario_location_from_point(location, &object->object.relative_position);
		}
	}

	return location->cluster_index != NONE;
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
			if (visible_cluster_flags[long_cluster_index] != 0)
			{
				short first_cluster_index = (short)(long_cluster_index << LONG_BITS_BITS);
				short last_cluster_index = (short)_tmpl_CEILING<long>(first_cluster_index + LONG_BITS, global_structure_bsp_get()->clusters.count);
				short visible_cluster_index;

				for (visible_cluster_index = first_cluster_index; visible_cluster_index < last_cluster_index; visible_cluster_index++)
				{
					if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 9596, visible_cluster_flags), visible_cluster_index))
					{
						long state;
						long object_index;

						for (object_index = cluster_get_first_collideable_object(&state, visible_cluster_index);
							object_index != NONE;
							object_index = cluster_get_next_collideable_object(&state))
						{
							if (object_mark(object_index))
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
	static long x_object_dump_count = 0;
	dump_datum dumps[k_maximum_objects_per_map];
	dump_datum dumps_by_type[NUMBER_OF_OBJECT_TYPES];
	short dump_count = 0;
	short overflowed_count = 0;

	csmemset(dumps, 0, sizeof(dumps));
	csmemset(dumps_by_type, 0, sizeof(dumps_by_type));

	for (e_object_type object_type = _object_type_biped; object_type < NUMBER_OF_OBJECT_TYPES; ++object_type)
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
				if (dump_count < k_maximum_objects_per_map)
				{
					dump_index = dump_count++;
					dumps[dump_index].object_type = (e_object_type)NONE;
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

				match_assert(THIS_FILE, 9788, (header->type >= 0) && (header->type < NUMBER_OF_OBJECT_TYPES));
				object_add_to_dump(iterator.get_index(), &dumps_by_type[header->type]);
			}
		}
	}

	qsort(dumps, dump_count, sizeof(dump_datum), sort_dumps);
	qsort(dumps_by_type, NUMBER_OF_OBJECT_TYPES, sizeof(dump_datum), sort_dumps);

	{
		char filename[256];
		FILE *stream;
#ifdef TAG_BUILD
		char debug_file_path[260];
#endif

#ifdef TAG_BUILD
		/* two original bugs: the directory is a wide string, and the file is written when it could not be opened */
		sprintf_s(debug_file_path, NUMBEROF(debug_file_path), "%s\\%s", architect_personal_directory(), "%s_object_memory%d.txt");
		csnzprintf(filename, sizeof(filename), debug_file_path, tag_name_strip_path(tag_get_name(global_scenario_index)), x_object_dump_count++);
#else
		csnzprintf(filename, sizeof(filename), "%s_object_memory%d.txt", tag_name_strip_path(tag_get_name(global_scenario_index)), x_object_dump_count++);
#endif

		if (fopen_s(&stream, filename, "a+b"))
		{
			objects_information information;

			objects_information_get(&information);

			fprintf(stream, "#%d objects (#%d active) using %3.2f%% of available memory\n\n",
				information.object_count,
				information.active_object_count,
				100.0f * information.used_memory);

			fprintf(stream, "OBJECTS BY TYPE\n");
			fprintf(stream, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");

			for (short type_index = 0; type_index < NUMBER_OF_OBJECT_TYPES; type_index++)
			{
				object_dump_write(stream, &dumps_by_type[type_index]);
			}

			fprintf(stream, "\n");
			fprintf(stream, "OBJECTS BY DEFINITION\n");
			fprintf(stream, "number (active) [garbage/   dead/outside/at-rest] maxsize totsize\n");

			for (short dump_index = 0; dump_index < dump_count; dump_index++)
			{
				object_dump_write(stream, &dumps[dump_index]);
			}

			fprintf(stream, "\n");

			if (overflowed_count > 0)
			{
				fprintf(stream, "WARNING: overflowed k_maximum_objects_per_map (%d), this dump does not include %d objects that would not fit!\n", k_maximum_objects_per_map, overflowed_count);
			}

			fprintf(stream, "\n");
			fclose(stream);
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

	if (TEST_BIT(header->flags, _object_header_active_bit))
	{
		dump->active_count += 1;
	}

	if (object->object.flags.test(_object_garbage_bit))
	{
		dump->garbage_count += 1;
	}

	if (object->object.damage_flags.test(_object_dead_bit))
	{
		dump->dead_count += 1;
	}

	if (object->object.physics_flags.test(_object_at_rest_bit))
	{
		dump->at_rest_count += 1;
	}

	{
		long parent_object_index = object_get_ultimate_parent(object_index);
		object_datum *parent_object = object_get(parent_object_index);

		if (parent_object->object.flags.test(_object_outside_of_map_bit) || parent_object->object.location.cluster_index == NONE)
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

char const *object_get_description(long object_index, char *buffer, long buffer_size)
{
	object_datum *object = object_get(object_index);
	e_object_type object_type = object->object.object_identifier.get_type();
	char ai_buffer[256];
	char name_buffer[256];

	csstrnzcpy(ai_buffer, "", sizeof(ai_buffer));
	csstrnzcpy(name_buffer, "", sizeof(name_buffer));

	if (TEST_BIT(_object_mask_unit, object_type))
	{
		unit_datum *unit = (unit_datum *)object;
		long actor_index = unit->unit.actor_index;

		if (actor_index != NONE)
		{
#ifndef TAG_BUILD
			ai_describe_actor(actor_index, object_index, true, ai_buffer, sizeof(ai_buffer));
#endif
			csstrnzcat(ai_buffer, " ", sizeof(ai_buffer));
		}
	}

	if (object->object.name_index != NONE)
	{
		scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9897, global_scenario_get())->object_names, object->object.name_index, scenario_object_name);

		csstrnzcpy(name_buffer, name->name, sizeof(name_buffer));
		csstrnzcat(name_buffer, " ", sizeof(name_buffer));
	}

	csnzprintf(buffer, buffer_size, "%s %s%s%s",
		object_type_get_name(object_type),
		ai_buffer,
		name_buffer,
		tag_name_strip_path(tag_get_name(object->definition_index)));

	return buffer;
}

char const *object_describe(long object_index)
{
	static char description[256];

	return object_get_description(object_index, description, sizeof(description));
}

bool object_has_animation_manager(long object_index)
{
	object_datum *object = object_get(object_index);

	return object->object.animation_manager.offset != NONE;
}

bool object_can_interpolate(long object_index)
{
	object_datum *object = object_get(object_index);

	return object->object.node_orientations.offset != NONE;
}

void object_animation_callback(long user_param, real frame, s_animation_key_event const *key_event)
{
	long object_index;
	object_datum *object;

	match_assert(THIS_FILE, 9947, key_event);
	match_assert(THIS_FILE, 9948, user_param!= NONE);

	object_index = user_param;
	object = object_get(object_index);

	if (key_event->type == _animation_event_sound_trigger && key_event->sound_or_effect_index != NONE)
	{
		long player_index = NONE;

		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			player_index = player_index_from_unit_index(object_index);
		}

		if (TEST_BIT(key_event->flags, _key_event_allow_on_player_bit) || player_index == NONE || allow_all_sounds_on_player)
		{
			object_marker marker;

			if (key_event->marker_name == NONE
				|| key_event->marker_name == _string_id_unused
				|| object_get_markers_by_string_id(object_index, key_event->marker_name, &marker, 1) == 0)
			{
				marker.node_index = 0;
				marker.node_matrix.position = *global_origin3d;
				marker.node_matrix.forward = *global_forward3d;
			}

			object_impulse_sound_new(object_index, key_event->sound_or_effect_index, marker.node_index, &marker.node_matrix.position, &marker.node_matrix.forward, 1.0f);
		}
	}
	else if (key_event->type == _animation_event_effect_trigger && key_event->sound_or_effect_index != NONE)
	{
		effect_new_from_object(key_event->sound_or_effect_index, NULL, object_index, 0.0f, 0.0f, NULL, NULL);
	}
	else if (object_get_type(object_index) == _object_type_biped)
	{
		biped_handle_footfall_events(object_index, frame, key_event);
	}
}

#ifdef TAG_BUILD
/* After the tags of an object changed: false if the blocks in its header no longer have the right sizes. */
static bool object_update_for_new_tags(long object_index)
{
	bool success = true;
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 10146, object_definition);
	s_model_definition const *model_definition = NULL;
	long animation_graph_index = NONE;

	if (object_definition->object.model.index != NONE)
	{
		model_definition = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);
		animation_graph_index = model_get_animation_graph_index(object_definition->object.model.index);
	}

	if (success)
	{
		long original_node_orientation_count;
		long node_orientation_count;
		long node_matrix_count;
		long node_count = 0;

		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10168, object)->object.original_node_orientations, sizeof(real_orientation), &original_node_orientation_count);
		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10169, object)->object.node_orientations, sizeof(real_orientation), &node_orientation_count);
		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10170, object)->object.node_matrices, sizeof(real_matrix4x3), &node_matrix_count);

		match_assert(THIS_FILE, 10172, original_node_orientation_count==0 || original_node_orientation_count==node_matrix_count);
		match_assert(THIS_FILE, 10173, node_orientation_count==0 || node_orientation_count==node_matrix_count);

		if (model_definition != NULL)
		{
			node_count = model_definition->runtime_nodes.count;
		}

		if (node_matrix_count != node_count)
		{
			success = false;
		}
	}

	if (success)
	{
		long region_count;
		long model_region_count = 1;

		object_get_region_information(object_index, &region_count, NULL, NULL, NULL);

		if (model_definition != NULL)
		{
			model_region_count = model_definition->runtime_regions.count;
		}

		if (region_count != model_region_count)
		{
			success = false;
		}
	}

	if (success)
	{
		long attachment_count;

		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10210, object)->object.attachments, sizeof(s_object_attachment), &attachment_count);

		if (attachment_count != object_definition->object.attachments.count)
		{
			success = false;
		}
	}

	if (success)
	{
		long damage_section_count;
		long model_damage_section_count = 0;

		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10224, object)->object.damage_sections, sizeof(object_damage_section), &damage_section_count);

		if (model_definition != NULL && model_definition->damage_info.count > 0)
		{
			s_model_damage_info const *damage_info = TAG_BLOCK_GET_ELEMENT(&model_definition->damage_info, 0, s_model_damage_info);

			model_damage_section_count = damage_info->damage_sections.count;
		}

		if (damage_section_count != model_damage_section_count)
		{
			success = false;
		}
	}

	if (success)
	{
		long change_color_count;

		OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10246, object)->object.change_colors, sizeof(real_rgb_color), &change_color_count);

		if (change_color_count != 2 * object_definition->object.change_colors.count)
		{
			success = false;
		}
	}

	if (success)
	{
		if (animation_graph_index != NONE)
		{
			if (object_has_animation_manager(object_index))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 10262, object)->object.animation_manager);

				if (!animation_manager->reset_graph(animation_graph_index, object_definition->object.model.index, true))
				{
					success = false;
				}
			}
			else
			{
				success = false;
			}
		}
		else if (object_has_animation_manager(object_index))
		{
			success = false;
		}
	}

	if (success)
	{
		object_delete_attachments(object_index);
		object_create_attachments(object_index);
		object_compute_bounding_sphere(object_index);
		object_update_collision_culling(object_index);
	}

	return success;
}

/* Deletes the object and makes it again, with the player and the weapons it had. */
static void object_recreate(long object_index)
{
	scenario *scenario = global_scenario_get();
	object_datum *object = object_get(object_index);
	long scenario_datum_index = NONE;
	s_scenario_object *scenario_object = object->object.object_identifier.find_scenario_object(&scenario_datum_index);
	long player_index = NONE;

	if (object_is_or_contains_player(object_index))
	{
		if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
		{
			player_index = player_index_from_unit_index(object_index);

			if (player_index == NONE)
			{
				unit_passenger_iterator iterator;

				unit_passenger_iterator_new(object_index, &iterator);
				while (unit_passenger_iterator_next(&iterator) != NULL)
				{
					unit_action_submit(iterator.passenger_unit_index, _unit_action_vehicle_exit_immediate);
				}
			}
		}
		else
		{
			long child_object_index = object->object.first_child_object_index;

			while (child_object_index != NONE)
			{
				object_datum *child_object = object_get(child_object_index);
				long next_object_index = child_object->object.next_object_index;

				object_detach(child_object_index);
				child_object_index = next_object_index;
			}
		}
	}

	if (scenario_object != NULL && player_index == NONE)
	{
		e_object_type object_type = object->object.object_identifier.get_type();
		tag_block *scenario_palette = scenario_get_object_type_scenario_palette(scenario, object_type);

		object_delete_immediately(object_index);
		object = NULL;
		object_new_from_scenario(object_type, scenario_datum_index, scenario_object, scenario_palette, false);
	}
	else
	{
		long definition_index = object->definition_index;
		long original_unit_weapon_definition_indices[k_unit_weapon_set_count];
		real_point3d previous_position;
		real_vector3d previous_forward;
		real_vector3d previous_up;
		long new_object_index;

		csmemset(original_unit_weapon_definition_indices, NONE, sizeof(original_unit_weapon_definition_indices));

		if (player_index != NONE)
		{
			for (long weapon_index = 0; weapon_index < k_unit_weapon_set_count; weapon_index++)
			{
				long weapon_object_index = unit_inventory_get_weapon(object_index, unit_get(object_index)->unit.current_weapon_set.weapon_indices[weapon_index]);

				if (weapon_object_index != NONE)
				{
					original_unit_weapon_definition_indices[weapon_index] = object_get(weapon_object_index)->definition_index;
				}
			}
		}

		object_get_origin(object_index, &previous_position);
		object_get_orientation(object_index, &previous_forward, &previous_up);
		object_delete_immediately(object_index);
		object = NULL;
		object_index = NONE;

		object_placement_data placement_data;

		object_placement_data_new(&placement_data, definition_index, NONE, NULL);
		placement_data.position = previous_position;
		placement_data.forward = previous_forward;
		placement_data.up = previous_up;
		new_object_index = object_new(&placement_data);

		if (player_index != NONE && new_object_index != NONE)
		{
			player_set_unit_index(player_index, new_object_index);
			unit_delete_all_weapons(new_object_index);

			for (long weapon_index = 0; weapon_index < k_unit_weapon_set_count; weapon_index++)
			{
				if (original_unit_weapon_definition_indices[weapon_index] != NONE)
				{
					object_placement_data weapon_placement;

					object_placement_data_new(&weapon_placement, original_unit_weapon_definition_indices[weapon_index], new_object_index, NULL);

					long weapon_object_index = object_new(&weapon_placement);

					if (weapon_object_index != NONE)
					{
						unit_add_weapon_to_inventory(new_object_index, weapon_object_index,
							weapon_index == 0 ? _unit_add_weapon_as_primary_weapon : _unit_add_weapon_as_secondary_weapon);
					}
				}
			}
		}
	}
}
#endif

void objects_handle_tag_changes(void)
{
#ifdef TAG_BUILD
	long changed_object_count = 0;
	c_static_array<long, k_maximum_objects_per_map> object_indices;
	long recreated_object_count = 0;
	long updated_object_count = 0;
	c_object_iterator<object_datum> iterator;

	iterator.begin(NONE, 0);
	while (iterator.next())
	{
		long object_index = iterator.get_index();
		object_datum *object = iterator.get_datum();
		object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (tag_is_orphan(object->definition_index) || tag_is_orphan(object_definition->object.model.index))
		{
			object_indices[changed_object_count++] = object_index;
		}
		else
		{
			if (object_has_animation_manager(object_index))
			{
				c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 10337, object)->object.animation_manager);

				if (animation_manager->graph_is_orphan())
				{
					if (!animation_manager->update_animation_channels_on_graph_change())
					{
						object_indices[changed_object_count++] = object_index;
					}
					else
					{
						updated_object_count++;

						if (TEST_BIT(_object_mask_unit, object->object.object_identifier.get_type()))
						{
							unit_animation_handle_graph_change(object_index);
						}
					}
				}
			}
		}
	}

	for (long index = 0; index < changed_object_count; index++)
	{
		long object_index = object_indices[index];

		object_datum *object = object_try_and_get(object_index);

		if (object != NULL && !object_update_for_new_tags(object_index))
		{
			object_recreate(object_index);
			recreated_object_count++;
		}
	}

	if (updated_object_count > 0)
	{
		console_printf("%d objects updated to handle new animations", updated_object_count);
	}

	if (recreated_object_count > 0)
	{
		console_printf("%d objects were recreated", recreated_object_count);
	}
#endif
}

long c_object_identifier::find_object_index() const
{
	long result = NONE;

	if (get_source() != _object_source_none)
	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(FLAG(get_type()), 0);

		while (iterator.next())
		{
			c_object_identifier const *loop_identifier = &iterator.get_datum()->object.object_identifier;

			if (is_equal(loop_identifier))
			{
				result = iterator.get_index();
			}
		}
	}

	return result;
}

bool c_object_identifier::is_equal(c_object_identifier const *other) const
{
	bool equal = true;

	equal &= m_source == other->m_source;
	equal &= m_type == other->m_type;
	equal &= m_unique_id == other->m_unique_id;

	if (equal && m_source == _object_source_structure_object)
	{
		equal &= m_origin_bsp_index == other->m_origin_bsp_index;
	}

	return equal;
}

void object_override_set_shader(long object_index, long shader_index)
{
	long override_index = object_override_create(object_index);

	if (override_index != NONE)
	{
		s_object_override *override = object_override_get(override_index);

		override->shader_index = shader_index;
	}
}

static s_object_override *object_override_get(long override_index)
{
	match_assert(THIS_FILE, 10442, override_index>=0 && override_index<k_maximum_object_override_count);

	return &object_override_globals.overrides[override_index];
}

static long object_override_create(long object_index)
{
	object_datum *object = object_get(object_index);
	long override_index = object_override_find(object_index);

	if (override_index == NONE)
	{
		match_assert(THIS_FILE, 10488, !TEST_FLAG(object->object.flags, _object_has_override_bit));

		for (long test_override_index = 0; test_override_index < k_maximum_object_override_count; test_override_index++)
		{
			s_object_override *override = object_override_get(test_override_index);

			if (!override->valid)
			{
				override->valid = true;
				override->object_index = object_index;
				override->shader_index = NONE;
				override_index = test_override_index;
				break;
			}
		}

		if (override_index != NONE)
		{
			object->object.flags.set(_object_has_override_bit, true);
		}
	}

	if (override_index == NONE)
	{
		s_object_override *override = object_override_get(0);
		object_datum *oldest_object;

		match_assert(THIS_FILE, 10520, override->valid);
		match_assert(THIS_FILE, 10521, override->object_index!=NONE);

		oldest_object = (object_datum *)object_try_and_get_and_verify_type(override->object_index, _object_mask_all);

		if (oldest_object != NULL)
		{
			oldest_object->object.flags.set(_object_has_override_bit, false);
		}

		memmove_guarded(
			&object_override_globals.overrides[0],
			&object_override_globals.overrides[1],
			(k_maximum_object_override_count - 1) * sizeof(s_object_override),
			object_override_globals.overrides,
			sizeof(object_override_globals.overrides));

		{
			s_object_override *override = object_override_get(k_maximum_object_override_count - 1);

			override->valid = true;
			override->object_index = object_index;
			override->shader_index = NONE;
		}

		override_index = k_maximum_object_override_count - 1;
		object->object.flags.set(_object_has_override_bit, true);
	}

	match_assert(THIS_FILE, 10548, TEST_FLAG(object->object.flags, _object_has_override_bit)==(override_index!=NONE));

	return override_index;
}

static long object_override_find(long object_index)
{
	object_datum *object = object_get(object_index);
	long override_index = NONE;

	if (object->object.flags.test(_object_has_override_bit))
	{
		for (long test_override_index = 0; test_override_index < k_maximum_object_override_count; test_override_index++)
		{
			s_object_override *override = object_override_get(test_override_index);

			if (override->valid && override->object_index == object_index)
			{
				override_index = test_override_index;
				break;
			}
		}
	}

	match_assert(THIS_FILE, 10473, TEST_FLAG(object->object.flags, _object_has_override_bit)==(override_index!=NONE));

	return override_index;
}

long object_override_get_shader(long object_index)
{
	long override_index = object_override_find(object_index);
	long shader_index = NONE;

	if (override_index != NONE)
	{
		s_object_override *override = object_override_get(override_index);

		shader_index = override->shader_index;
	}

	return shader_index;
}

void object_set_body_vitality(long object_index, real vitality, short stun_ticks)
{
	object_datum *object = object_get(object_index);

	object->object.body_vitality = vitality;
	object->object.body_stun_ticks = stun_ticks;
}

void object_set_shield_stun(long object_index, long stun_ticks)
{
	object_datum *object = object_get(object_index);

	object->object.shield_stun_ticks = (short)PIN(stun_ticks, 0, SHORT_MAX - 1);
}

void object_set_infinite_shield_stun(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.shield_stun_ticks = SHORT_MAX;
}

void object_set_shield_vitality(long object_index, real vitality, short stun_ticks)
{
	object_datum *object = object_get(object_index);

	object->object.shield_vitality = vitality;
	object_set_shield_stun(object_index, stun_ticks);
}

void object_set_region_state(long object_index, long object_region_count, byte const *object_region_state)
{
	long region_index = 0;
	long region_count = 0;

	match_assert(THIS_FILE, 10635, object_index != NONE);

	object_get_region_information(object_index, &region_count, NULL, NULL, NULL);

	match_assert(THIS_FILE, 10639, region_count == object_region_count);

	for (region_index = 0; region_index < region_count; region_index++)
	{
		object_set_model_state(object_index, region_index, object_region_state[region_index], false);
	}
}

void object_resurrect(long object_index)
{
	object_datum *object = object_get(object_index);

	object->object.damage_flags.set(_object_dead_bit, false);
	object_update_collision_culling(object_index);
	object_set_garbage(object_index, false, NONE);
	object_damage_handle_resurrection(object_index);
}

long object_list_children_by_definition(long parent_object_index, long object_definition_index)
{
	long object_list_index = NONE;

	if (parent_object_index != NONE)
	{
		object_list_index = object_list_new();

		if (object_list_index != NONE)
		{
			object_datum *object = object_get(parent_object_index);

			if (object->object.first_child_object_index != NONE)
			{
				resursive_add_child_objects_to_list(object->object.first_child_object_index, object_definition_index, object_list_index);
			}
		}
	}

	return object_list_index;
}

static void resursive_add_child_objects_to_list(long object_index, long object_definition_index, long object_list_index)
{
	object_datum *object;

	match_assert(THIS_FILE, 10670, object_index!=NONE);
	match_assert(THIS_FILE, 10671, object_list_index!=NONE);

	object = object_get(object_index);

	if (object->definition_index == object_definition_index || object_definition_index == NONE)
	{
		object_list_add(object_list_index, object_index);
	}

	if (object->object.next_object_index != NONE)
	{
		resursive_add_child_objects_to_list(object->object.next_object_index, object_definition_index, object_list_index);
	}

	if (object->object.first_child_object_index != NONE)
	{
		resursive_add_child_objects_to_list(object->object.first_child_object_index, object_definition_index, object_list_index);
	}
}

bool object_node_orientations_frozen(long object_index)
{
	object_datum *object;

	match_assert(THIS_FILE, 10724, object_index!=NONE);

	object = object_get(object_index);

	return object->object.flags.test(_object_orientations_frozen_bit);
}

void object_freeze_node_orientations(long object_index, bool freeze)
{
	if (object_index != NONE && object_can_interpolate(object_index))
	{
		object_datum *object = object_get(object_index);

		if (!freeze && object->object.flags.test(_object_orientations_frozen_bit))
		{
			object_reverse_compute_node_orientations_from_matrices(object_index, NULL);
		}

		object->object.flags.set(_object_orientations_frozen_bit, freeze);
	}
}

bool object_is_prt_and_lightmapped(long object_index, long *render_model_index, long *collision_model_index)
{
	bool is_prt_and_lightmapped = false;
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 10759, object_definition);

	if (object_definition->object.model.index != NONE)
	{
		s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

		if (model->render_model.index != NONE && model->collision_model.index != NONE)
		{
			render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);

			is_prt_and_lightmapped = render_model->prt_info.count > 0 && render_model->section_render_leaves.count > 0;
			*render_model_index = model->render_model.index;
			*collision_model_index = model->collision_model.index;
		}
	}

	return is_prt_and_lightmapped;
}

void object_reverse_compute_node_orientations_from_matrices(long object_index, unsigned long *nodes_bit_vector)
{
	if (object_can_interpolate(object_index))
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 10788, object_definition);

		if (object_definition->object.model.index != NONE)
		{
			s_model_definition *model = (s_model_definition *)tag_get(MODEL_DEFINITION_TAG, object_definition->object.model.index);

			if (model->render_model.index != NONE)
			{
				render_model_definition *render_model = (render_model_definition *)tag_get(RENDER_MODEL_DEFINITION_TAG, model->render_model.index);
				real_matrix4x3 *parent_node_matrix = NULL;
				real_matrix4x3 inv_origin_matrix;
				bool parent_mirrored = false;
				bool object_space = false;
				long node_matrices_count;
				real_matrix4x3 *node_matrices = (real_matrix4x3 *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10806, object)->object.node_matrices, sizeof(real_matrix4x3), &node_matrices_count);
				long node_orientations_count;
				real_orientation *node_orientations = (real_orientation *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 10810, object)->object.node_orientations, sizeof(real_orientation), &node_orientations_count);
				real_matrix4x3 origin_matrix;
				real_matrix4x3 inv_parent_matrix;
				real_matrix4x3 child_matrix;

				match_assert(THIS_FILE, 10811, node_orientations_count==node_matrices_count);
				match_assert(THIS_FILE, 10815, node_matrices_count==model->runtime_nodes.count || (node_matrices_count==1 && model->runtime_nodes.count==0));
				match_assert(THIS_FILE, 10818, node_matrices_count==render_model->nodes.count || (node_matrices_count==1 && render_model->nodes.count==0));

				if (object->object.parent_object_index != NONE)
				{
					parent_node_matrix = object_get_node_matrix(object->object.parent_object_index, object->object.parent_node_index);
					parent_mirrored = object_get(object->object.parent_object_index)->object.flags.test(_object_mirrored_bit);
				}

				if (object_space)
				{
					inv_origin_matrix = *global_identity4x3;
				}
				else
				{
					object_compute_origin_matrix(
						object_index,
						&object->object.relative_position,
						&object->object.forward,
						&object->object.up,
						object->object.scale,
						object->object.flags.test(_object_mirrored_bit),
						parent_node_matrix,
						parent_mirrored,
						&origin_matrix);
					matrix4x3_inverse(&origin_matrix, &inv_origin_matrix);
				}

				for (long node_index = 0; node_index < node_orientations_count; node_index++)
				{
					if (nodes_bit_vector == NULL || BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 10856, nodes_bit_vector), node_index))
					{
						s_model_node *node = TAG_BLOCK_GET_ELEMENT(&model->runtime_nodes, node_index, s_model_node);
						long parent_node_index = node->parent_node_index;

						if (parent_node_index != NONE)
						{
							match_assert(THIS_FILE, 10863, parent_node_index<node_matrices_count);

							matrix4x3_inverse(&node_matrices[parent_node_index], &inv_parent_matrix);
							matrix4x3_multiply(&inv_parent_matrix, &node_matrices[node_index], &child_matrix);
							matrix4x3_to_orientation(&child_matrix, &node_orientations[node_index]);
						}
						else if (!object_space)
						{
							matrix4x3_multiply(&inv_origin_matrix, &node_matrices[node_index], &child_matrix);
							matrix4x3_to_orientation(&child_matrix, &node_orientations[node_index]);
						}
						else
						{
							matrix4x3_to_orientation(&node_matrices[node_index], &node_orientations[node_index]);
						}
					}
				}
			}
		}
	}
}

void object_make_noise(long object_index, e_sound_type effect_type, e_ai_sound_volume volume)
{
	/* nothing is left of it in the tools */
#ifndef TAG_BUILD
	if (object_index != NONE)
	{
		object_header_datum *object_header = object_header_get(object_index);

		if (TEST_BIT(_object_mask_unit, object_header->type))
		{
			ai_handle_unit_effect(object_index, effect_type, volume);
		}
	}

	if (volume == _ai_sound_volume_loud)
	{
		object_globals->last_loud_noise_time = game_time_get();
	}
#endif
}

static void object_debug_record_node_orientations_computed(long object_index, bool render_only_nodes, long node_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_flags, real elapsed_time)
{
	if (object_index != NONE)
	{
		long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

		match_assert(THIS_FILE, 10972, object_absolute_index>=0 && object_absolute_index<k_maximum_objects_per_map);

		if (render_only_nodes)
		{
			g_object_render_debug_data[object_absolute_index].calls_to_compute_render_only_nodes++;
			g_object_render_debug_data[object_absolute_index].time_to_compute_render_only_nodes += elapsed_time;
		}
		else
		{
			g_object_render_debug_data[object_absolute_index].calls_to_compute_simulation_nodes++;
			g_object_render_debug_data[object_absolute_index].time_to_compute_simulation_nodes += elapsed_time;
		}

		if (node_flags != NULL)
		{
			g_object_render_debug_data[object_absolute_index].total_nodes_solved += node_flags->count_bits_set();
		}
		else
		{
			g_object_render_debug_data[object_absolute_index].total_nodes_solved += node_count;
		}
	}
}

static void object_debug_clear_node_orientation_records(long object_index)
{
	if (object_index != NONE)
	{
		long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

		match_assert(THIS_FILE, 11004, object_absolute_index>=0 && object_absolute_index<k_maximum_objects_per_map);

		csmemset(&g_object_render_debug_data[object_absolute_index], 0, sizeof(g_object_render_debug_data[object_absolute_index]));
	}
}

void game_state_after_load_objects_setup_structure_bsp_fake_lightprobes(long flags)
{
	objects_setup_structure_bsp_fake_lightprobes();
}

static void objects_setup_structure_bsp_fake_lightprobes(void)
{
	c_object_iterator<object_datum> iterator;
#ifdef TAG_BUILD
	long total_fake_lightprobe_count = 0;

	iterator.begin(_object_mask_all, 0);
	while (iterator.next())
	{
		long object_index = iterator.get_index();
		object_datum *object = object_get(object_index);
		object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 11036, object_definition);

		if (object_definition->object.flags.test(_object_use_fake_lightprobe_bit))
		{
			total_fake_lightprobe_count++;
		}
	}

	structure_bsp *bsp = global_structure_bsp_get();
	match_assert(THIS_FILE, 11045, total_fake_lightprobe_count<k_maximum_fake_lightprobes_per_structure_bsp);
	tag_block_resize(&bsp->object_fake_lightprobes, total_fake_lightprobe_count);

	long fake_lightprobe_index = 0;
	iterator.begin(_object_mask_all, 0);
	geometry_cache_block_for_one_frame(_geometry_block_type_all);
	texture_cache_block_for_one_frame(_texture_cache_block_type_all);
	while (iterator.next())
	{
		long object_index = iterator.get_index();
		object_datum *object = object_get(object_index);
		object_definition const *object_definition = (::object_definition const *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
		match_assert(THIS_FILE, 11061, object_definition);

		if (object_definition->object.flags.test(_object_use_fake_lightprobe_bit) && game_mode_get() != _game_mode_tool)
		{
			s_object_fake_lightprobe *fake_lightprobe = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 11066, bsp)->object_fake_lightprobes, fake_lightprobe_index, s_object_fake_lightprobe);

			object->object.structure_bsp_fake_lightprobe_block_index = (short)fake_lightprobe_index++;
			fake_lightprobe->object_identifier = object->object.object_identifier;
			object_lights_setup_fake_lightprobe(object_index, fake_lightprobe);
		}
		else
		{
			object->object.structure_bsp_fake_lightprobe_block_index = NONE;
		}
	}
#endif

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		long object_index = iterator.get_index();

		object_find_structure_bsp_fake_lightprobe_index(object_index);
	}
}

static void object_find_structure_bsp_fake_lightprobe_index(long object_index)
{
	bool found = false;
	structure_bsp *bsp = global_structure_bsp_get();
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 11094, object_definition);

	if (object_definition->object.flags.test(_object_use_fake_lightprobe_bit))
	{
		for (long fake_lightprobe_index = 0; fake_lightprobe_index < bsp->object_fake_lightprobes.count; fake_lightprobe_index++)
		{
			s_object_fake_lightprobe *fake_lightprobe = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 11100, bsp)->object_fake_lightprobes, fake_lightprobe_index, s_object_fake_lightprobe);

			if (fake_lightprobe->object_identifier.is_equal(&object->object.object_identifier))
			{
				object->object.structure_bsp_fake_lightprobe_block_index = (short)fake_lightprobe_index;
				found = true;
				break;
			}
		}

		if (!found)
		{
			error(_error_silent, "Object %s @(%.2f, %.2f, %.2f) couldn't get a fake lightprobe",
				tag_get_name(object->definition_index),
				object->object.relative_position.x,
				object->object.relative_position.y,
				object->object.relative_position.z);

			object->object.structure_bsp_fake_lightprobe_block_index = NONE;
		}
	}
	else
	{
		object->object.structure_bsp_fake_lightprobe_block_index = NONE;
	}
}

void object_set_custom_animations_prevent_lipsync_head_movement(bool setting)
{
	object_globals->custom_animations_prevent_lipsync_head_movement = setting;
}

void object_set_custom_animations_hold_on_last_frame(bool setting)
{
	object_globals->custom_animations_hold_on_last_frame = setting;
}

bool object_custom_animations_prevent_lipsync_head_movement(void)
{
	return object_globals->custom_animations_prevent_lipsync_head_movement;
}

bool object_custom_animations_hold_on_last_frame(void)
{
	return object_globals->custom_animations_hold_on_last_frame;
}

void objects_enable_warthog_chaingun_light(bool enable)
{
	object_globals->warthog_chaingun_light_disabled = !enable;
}

bool objects_is_warthog_chaingun_light_enabled(void)
{
	return !object_globals->warthog_chaingun_light_disabled;
}
