#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\objects\\objects.cpp"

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

bool object_find_initial_location(long object_index, location *location);
void object_debug_record_node_orientations_computed(long object_index, bool render_only_nodes, long node_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_flags, real elapsed_time);
void objects_garbage_find(long mode, byte *working_memory, long working_memory_size);
long objects_garbage_release(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size);
#ifdef DEBUG
void objects_garbage_verify(void);
#else
#define objects_garbage_verify() ((void)0)
#endif
void object_disconnect_from_map(long object_index);
void object_reconnect_to_map(long object_index, location const *location);
void object_render_debug_internal(long object_index);
#ifdef DEBUG
void cluster_verify_object_payload(long object_index, s_object_cluster_payload const *payload);
#else
#define cluster_verify_object_payload(object_index, payload) ((void)0)
#endif
long object_get_marker_object(long object_index);
void object_prepare_axis_vectors(long object_index, real_vector3d *forward, real_vector3d *up);
void object_detach_internal(long child_object_index);
static bool object_set_position_internal(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool update_node_matrices, bool update_havok_component, bool is_editor_update, bool ignore_map_attachment);
static void object_remove_from_list(long *first_object_reference, long object_index);
static void object_connect_lights(long object_index, bool disconnect, bool reconnect);
void object_choose_variant(long object_index, string_id variant_name);
bool object_function_get_function_value(long object_index, s_object_function_definition *function, real *out_function_magnitude);
static long object_name_list_lookup(short name_index);
void object_name_list_delete(long object_index);
void object_connect_lights_recursive(long object_index, bool disconnect, bool reconnect, bool connect_siblings, bool child_of_unhidden_parent);
void object_compute_node_matrices_non_recursive(long object_index);
long object_new_from_scenario_internal(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool test_simulation_object_placement, bool force_physically_simulated_objects_at_rest);
bool object_predict(long object_index, bool predict_low);
void recursive_wake_children_awoken_by_movement(long object_index);
void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only);
bool object_compute_bounding_sphere(long object_index);
void object_postprocess_node_matrices(long object_index);
bool object_should_be_active(long object_index, unsigned long const *cluster_activation);
static void object_set_position_direct(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, location const *location, bool is_editor_update);
void object_pre_delete_recursive(long object_index, bool top_level_of_deletion);
void object_delete_recursive(long object_index, bool top_level_of_deletion);
bool objects_garbage_should_collect(long mode, bool *out_garbage_critical, char *out_description, long description_size);
long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices);
s_object_override *object_override_get(long override_index);
long object_override_create(long object_index);
long object_override_find(long object_index);
int __cdecl sort_dumps(void const *vd1, void const *vd2);
void object_add_to_dump(long object_index, dump_datum *dump);
void object_dump_write(FILE *stream, dump_datum *dump);
void resursive_add_child_objects_to_list(long object_index, long object_definition_index, long object_list_index);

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
				match_assert(THIS_FILE, 811, object_header->cluster_index!=NONE);

				if (!should_be_active)
				{
					object_datum *object = object_get(object_index);

					if (simulation_query_object_is_predicted(object_index))
					{
						/* the server decides */
					}
					else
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

bool object_should_be_active(long object_index, unsigned long const *cluster_activation)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);
	bool active = false;

	match_assert(THIS_FILE, 768, cluster_activation);
	match_assert(THIS_FILE, 769, !TEST_BIT(object_header->flags, _object_header_child_bit));
	match_assert(THIS_FILE, 770, TEST_BIT(object_header->flags, _object_header_connected_to_map_bit));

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
		match_assert(THIS_FILE, 783, object_header->cluster_index>=0 && object_header->cluster_index<global_structure_bsp_get()->clusters.count);
		active = BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 784, cluster_activation), object_header->cluster_index);
	}

	return active;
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
				match_assert(THIS_FILE, 1143, object_globals->active_garbage_object_count<k_maximum_objects_per_map);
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
			match_assert(THIS_FILE, 1173, object_globals->active_garbage_object_count>0);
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

void object_wake(long object_index);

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

	match_assert(THIS_FILE, 1375, object_get(object_index)->object.parent_object_index==NONE);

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

void object_compute_origin_matrix(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale, bool mirrored, real_matrix4x3 const *parent_node_matrix, bool parent_mirrored, real_matrix4x3 *out_matrix);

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

		match_assert_valid_real_point3d(THIS_FILE, 1259, &desired_position);
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 1260, &desired_forward, &desired_up);

		{
			real_matrix4x3 matrix;

			matrix4x3_from_point_and_vectors(&matrix, &desired_position, &desired_forward, &desired_up);
			match_assert_valid_real_matrix4x3_named(THIS_FILE, 1270, &matrix, "object_set_position with an invalid position");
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
			match_assert_valid_real_matrix4x3_named(THIS_FILE, 1299, &matrix, "object_set_position with an invalid position");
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
		match_assert(THIS_FILE, 1329, up);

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
	match_assert(THIS_FILE, 1474, object_get(object_index)->object.parent_object_index==NONE);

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
			match_assert(THIS_FILE, 1508, original_node_orientations);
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

void object_set_velocities_internal(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool desired_velocities_only)
{
	object_datum *object = object_get(object_index);
	unsigned long simulation_updated_flags = 0;

	if (translational_velocity != NULL)
	{
		object->object.translational_velocity = *translational_velocity;
		SET_BIT(simulation_updated_flags, _simulation_object_update_translational_velocity_bit, true);
	}

	if (angular_velocity != NULL)
	{
		object->object.angular_velocity = *angular_velocity;
		SET_BIT(simulation_updated_flags, _simulation_object_update_angular_velocity_bit, true);
	}

	if (desired_velocities_only)
	{
	}
	else if (simulation_updated_flags != 0)
	{
		simulation_action_object_update(object_index, simulation_updated_flags);
	}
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

void object_placement_data_set_location(object_placement_data *data, location *location)
{
	match_assert(THIS_FILE, 1705, data!=NULL);
	match_assert(THIS_FILE, 1706, location!=NULL);

	data->location = *location;
	data->location_valid = true;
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

void object_delete(long object_index);

void object_delete_immediately(long object_index)
{
	object_pre_delete_recursive(object_index, true);
	object_delete_recursive(object_index, true);
}

void object_pre_delete_recursive(long object_index, bool top_level_of_deletion)
{
	object_datum *object = object_get(object_index);

	object_delete(object_index);
	match_assert(THIS_FILE, 2363, !TEST_FLAG(object->object.flags, _object_garbage_bit));
	object_deleted_procs_call(object_index);

	for (long child_object_index = object->object.first_child_object_index; child_object_index != NONE;)
	{
		object_datum *child_object = object_get(child_object_index);
		long next_child_object_index = child_object->object.next_object_index;

		if (simulation_query_object_is_predicted(child_object_index))
		{
			object_stop_having_parent(child_object_index);
		}
		else
		{
			object_pre_delete_recursive(child_object_index, false);
		}

		child_object_index = next_child_object_index;
	}
}

bool objects_can_connect_to_map(void)
{
	return object_globals && object_globals->connected_to_structure_bsp;
}

void object_reconnect_to_physics(long object_index);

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

long cluster_get_first_collideable_object_and_payload(long *reference_index, long cluster_reference, s_object_cluster_payload const **payload)
{
	long first_object_index = cluster_partition_get_first_datum_and_payload(&collideable_object_cluster_partition, reference_index, cluster_reference, sizeof(s_object_cluster_payload), (void const **)payload);

	cluster_verify_object_payload(first_object_index, *payload);

	return first_object_index;
}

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

	match_assert(THIS_FILE, 2939, iterator->cluster_partition==&collideable_object_cluster_partition || iterator->cluster_partition==&noncollideable_object_cluster_partition);

	cluster_index = cluster_partition_get_next_cluster(iterator->cluster_partition, &iterator->reference_index);

	return cluster_index;
}

void object_update_collision_culling(long object_index);

real_matrix4x3 *object_get_node_matrix(long object_index, short node_index)
{
	long node_count;
	real_matrix4x3 *node_matrices = object_get_node_matrices(object_index, &node_count);

	match_assert(THIS_FILE, 2974, node_index>=0 && node_index<node_count);

	return &node_matrices[node_index];
}

real_matrix4x3 *object_get_node_matrices(long object_index, long *out_node_count)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 2984, out_node_count);

	return (real_matrix4x3 *)OBJECT_HEADER_BLOCK_GET_WITH_COUNT(object_index, object, &match_assert_return(THIS_FILE, 2985, object)->object.node_matrices, sizeof(real_matrix4x3), out_node_count);
}

string_id object_get_attachment_marker_name(long object_index, short attachment_index)
{
	string_id result = _string_id_invalid;
	object_datum const *object = object_get(object_index);
	struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

	if (attachment_index >= 0 && attachment_index < match_assert_return(THIS_FILE, 2996, object_definition)->object.attachments.count)
	{
		object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 2906, object_definition)->object.attachments, attachment_index, object_attachment_definition const);

		result = attachment->marker_name;
	}

	return result;
}

long object_get_marker_object(long object_index)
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

void object_prepare_axis_vectors(long object_index, real_vector3d *forward, real_vector3d *up)
{
	real_vector3d temp_right;

	match_assert(THIS_FILE, 3200, forward);
	match_assert(THIS_FILE, 3201, up);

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

	match_assert(THIS_FILE, 3238, object);
	match_assert(THIS_FILE, 3239, child_marker);
	match_assert(THIS_FILE, 3240, destination_matrix);
	match_assert_valid_real_matrix4x3(THIS_FILE, 3242, destination_matrix);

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

__declspec(noinline) void object_detach_internal(long child_object_index)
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

	match_assert(THIS_FILE, 3473, child_object->object.parent_object_index==NONE);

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

		match_assert(THIS_FILE, 3503, object->object.parent_object_index==NONE);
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

	if (TEST_MASK(FLAG(object_type), _object_mask_item))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_item_update_at_rest_bit));
	}
	else if (TEST_MASK(FLAG(object_type), _object_mask_projectile))
	{
		simulation_action_object_update(object_index, FLAG(_simulation_projectile_update_at_rest_bit));
	}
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
				match_assert(THIS_FILE, 3635, hidden || !hidden_in_inventory);
			}
			else
			{
				match_assert(THIS_FILE, 3639, hidden==hidden_in_inventory);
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

__declspec(noinline) inline bool object_is_hidden_internal(object_header_datum const *object_header, object_datum const *object)
{
	match_assert(THIS_FILE, 3693, object_header);
	match_assert(THIS_FILE, 3694, object);

	return TEST_BIT(object_header->flags, _object_header_being_deleted_bit) || TEST_FLAG(object->object.flags, _object_hidden_bit);
}

bool object_is_hidden_non_recursive(long object_index)
{
	object_header_datum const *object_header = object_header_get(object_index);
	object_datum const *object = object_get(object_index);

	return object_is_hidden_internal(object_header, object);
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
		match_assert(THIS_FILE, 3746, object_definition);

		object->object.flags.set(_object_shadowless_bit, object_definition->object.flags.test(_object_does_not_cast_shadow_bit));
	}
}

__declspec(noinline) real_point3d *object_get_origin(long object_index, real_point3d *origin)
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
		match_assert_valid_real_vector3d_axes2(THIS_FILE, 3937, forward, up);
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

location *object_get_location(long object_index, location *location)
{
	*location = object_get(object_get_ultimate_parent(object_index))->object.location;

	return location;
}

void object_start_interpolation(long object_index, real interpolation_time);

void object_reset_interpolation(long object_index)
{
	object_datum *object = object_get(object_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(object_index, object, &match_assert_return(THIS_FILE, 4075, object)->object.animation_manager);

	animation_manager->animation_interpolator()->disable();
	object_wake(object_index);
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
	match_assert(THIS_FILE, 4189, object_definition);

	if (variant_name == _string_id_empty_string)
	{
		variant_name = object_definition->object.default_model_variant;
	}

	return model_find_variant_by_name(object_definition->object.model.index, variant_name);
}

void object_choose_variant(long object_index, string_id variant_name)
{
	object_datum *object = object_get(object_index);
	long variant_index = object_lookup_variant_index_from_name(object_index, variant_name);

	match_assert(THIS_FILE, 3985, k_maximum_variants_per_model<=CHAR_MAX);
	match_assert(THIS_FILE, 4212, variant_index==NONE || (variant_index>=0 && variant_index<=CHAR_MAX));

	object->object.model_variant_index = (char)variant_index;
}

void object_get_region_information(long object_index, long *region_count, char **region_permutation_indices, char **region_render_permutation_indices, object_region_information **region_information)
{
	long const k_storage_per_region = sizeof(object_region_information) + 2 * sizeof(char);
	object_datum *object = object_get(object_index);
	char *char_data;

	match_assert(THIS_FILE, 4285, region_count);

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

void object_set_model_state(long object_index, long region_index, long model_state, bool force_new_state);

void object_set_model_state_property_per_region(long object_index, long region_index, long property_flag_index, short region_property_flag_value_bit_vector);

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

bool object_get_function_value(long object_index, string_id function_name, real *out_function_magnitude);

bool object_function_get_function_value(long object_index, s_object_function_definition *function, real *out_function_magnitude)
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

void object_iterator_begin(s_object_iterator *iterator, unsigned long type_mask, unsigned char header_mask)
{
	data_verify(object_header_data);

	iterator->signature = OBJECT_ITERATOR_SIGNATURE;
	iterator->type_mask = type_mask ? type_mask : _object_mask_all;
	iterator->header_mask = header_mask;
	iterator->absolute_index = 0;
	iterator->index = NONE;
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

long object_get_ultimate_parent(long object_index);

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

	match_assert(THIS_FILE, 4903, location);
	match_assert(THIS_FILE, 4904, center);
	match_assert(THIS_FILE, 4905, object_indices);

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
				match_assert(THIS_FILE, 4930, payload!=NULL);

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
				match_assert(THIS_FILE, 4959, payload!=NULL);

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

void object_set_garbage(long object_index, bool garbage, long garbage_timer);

void object_set_in_limbo(long object_index, bool in_limbo)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5374, object->object.parent_object_index==NONE);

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
				if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 5462, pvs), cluster_index))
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
			match_assert(THIS_FILE, 5482, object_definition);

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

bool object_definition_predict(long definition_index, bool predict_low)
{
	bool all_resources_ready = true;

	if (definition_index != NONE)
	{
		if (predict_low)
		{
			all_resources_ready = predicted_resources_precache_low(&match_assert_return(THIS_FILE, 5631, object_definition_get(definition_index))->object.predicted_resources);
		}
		else
		{
			all_resources_ready = predicted_resources_precache_important(&match_assert_return(THIS_FILE, 5636, object_definition_get(definition_index))->object.predicted_resources);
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

void hs_object_definition_predict_all(long definition_index)
{
	if (geometry_cache_debug_options.block_warning)
	{
		console_printf("predict all: %s", tag_get_name(definition_index));
	}

	object_definition_predict_all(definition_index);
}

bool object_predict(long object_index, bool predict_low)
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

	match_assert(THIS_FILE, 5844, damage_owner);

	object->object.owner_object_index = damage_owner->damage_owner_object_index;
	object->object.owner_player_index = damage_owner->damage_owner_player_index;
	object->object.owner_team_index = damage_owner->damage_owner_team_index;
}

#ifdef DEBUG
void *object_header_block_get(long object_index, object_header_block_reference const *reference)
{
	object_header_datum *object_header = object_header_get(object_index);
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5961, reference->offset>0);
	match_assert(THIS_FILE, 5962, reference->size>0);
	match_assert(THIS_FILE, 5963, reference->offset+reference->size<=object_header->data_size);

	return (byte *)object + reference->offset;
}

#endif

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

bool object_compute_bounding_sphere(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7631, object_definition);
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

void object_postprocess_node_matrices(long object_index)
{
	object_datum *object = object_get(object_index);
	object_definition const *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7710, object_definition);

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

		match_assert(THIS_FILE, 7932, *first_object_reference!=NONE);
	}
}

real attachment_get_primary_scale(long object_index, long attachment_index)
{
	object_datum *object = object_get(object_index);
	object_definition *object_definition = (::object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);
	match_assert(THIS_FILE, 7972, object_definition);
	object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 7974, object_definition)->object.attachments, attachment_index, object_attachment_definition);
	real scale = 1.0f;

	match_assert(THIS_FILE, 7977, attachment);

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
	match_assert(THIS_FILE, 8002, object_definition);
	object_attachment_definition const *attachment = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 8004, object_definition)->object.attachments, attachment_index, object_attachment_definition);
	real scale = 1.0f;

	match_assert(THIS_FILE, 8007, attachment);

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
	match_assert(THIS_FILE, 8220, !object_marker_globals.object_marker_initialized);

	object_marker_globals.marker_magic_number++;
	object_marker_globals.object_marker_initialized = true;
}

void object_marker_reopen(void)
{
	match_assert(THIS_FILE, 8231, !object_marker_globals.object_marker_initialized);

	object_marker_globals.object_marker_initialized = true;
}

void object_marker_end(void)
{
	match_assert(THIS_FILE, 8240, object_marker_globals.object_marker_initialized);

	object_marker_globals.object_marker_initialized = false;
}

bool object_unmarked(long object_index)
{
	long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

	match_assert(THIS_FILE, 8251, object_marker_globals.object_marker_initialized);
	match_assert(THIS_FILE, 8252, object_absolute_index>=0 && object_absolute_index<NUMBEROF(object_marker_globals.object_magic_numbers));

	return object_marker_globals.object_magic_numbers[object_absolute_index] != object_marker_globals.marker_magic_number;
}

bool object_mark(long object_index)
{
	long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);
	bool marked = false;

	match_assert(THIS_FILE, 8263, object_marker_globals.object_marker_initialized);
	match_assert(THIS_FILE, 8264, object_absolute_index>=0 && object_absolute_index<NUMBEROF(object_marker_globals.object_magic_numbers));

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

static void object_connect_lights(long object_index, bool disconnect, bool reconnect)
{
	object_connect_lights_recursive(object_index, disconnect, reconnect, false, false);
}

void object_name_list_delete(long object_index)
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

long object_new_from_scenario_bypass_simulation_object_placement_test(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette)
{
	match_assert(THIS_FILE, 9502, game_is_predicted());

	return object_new_from_scenario_internal(object_type, scenario_datum_index, scenario_object, palette, false, false);
}

void objects_memory_compact(void)
{
	objects_garbage_collection();
	memory_pool_compact(object_memory_pool);
}

long objects_garbage_release(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size)
{
	object_garbage_storage *storage = (object_garbage_storage *)working_memory;
	long released_count = 0;

	match_assert(THIS_FILE, 9629, working_memory_size>=sizeof(struct object_garbage_storage));
	match_assert(THIS_FILE, 9631, storage->garbage_object_count>=0 && storage->garbage_object_count<=NUMBEROF(storage->garbage_object_indices));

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

		match_assert(THIS_FILE, 9641, out_description);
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

	match_assert(THIS_FILE, 9693, out_more_to_release);
	*out_more_to_release = storage->garbage_object_count > 0;

	return released_count;
}

long objects_garbage_compact(long mode, byte *working_memory, long working_memory_size, bool *out_more_to_release, char *out_description, long description_size)
{
	memory_pool_compact(object_memory_pool);
	csstrnzcpy(out_description, "<compact>", description_size);

	return 0;
}

#ifdef DEBUG
void objects_garbage_verify(void)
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

	match_assert(THIS_FILE, 9738, active_garbage_object_count==object_globals->active_garbage_object_count);
}
#endif

bool garbage_collection_can_run(void)
{
	return !object_globals->garbage_collection_cannot_run;
}

void objects_garbage_collection(void)
{
	long mode = NONE;

	match_assert(THIS_FILE, 9754, !object_globals->garbage_collection_cannot_run);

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

bool objects_garbage_should_collect(long mode, bool *out_garbage_critical, char *out_description, long description_size)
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
		match_unreachable(THIS_FILE, 9567);
		break;
	}

	match_assert(THIS_FILE, 9570, out_garbage_critical);
	*out_garbage_critical = is_critical;

	return should_collect;
}

bool object_find_initial_location(long object_index, location *location)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 9932, object->object.parent_object_index==NONE);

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
					if (BIT_VECTOR_TEST_FLAG(match_assert_return(THIS_FILE, 10020, visible_cluster_flags), visible_cluster_index))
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

long recursive_object_adder(long object_index, bool (*add_object_function)(long, void *), void *custom_data, long object_count, long maximum_count, long *object_indices)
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

int __cdecl sort_dumps(void const *vd1, void const *vd2)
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

void object_add_to_dump(long object_index, dump_datum *dump)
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

void object_dump_write(FILE *stream, dump_datum *dump)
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
			ai_describe_actor(actor_index, object_index, true, ai_buffer, sizeof(ai_buffer));
			csstrnzcat(ai_buffer, " ", sizeof(ai_buffer));
		}
	}

	if (object->object.name_index != NONE)
	{
		scenario_object_name *name = TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 10326, global_scenario_get())->object_names, object->object.name_index, scenario_object_name);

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

s_object_override *object_override_get(long override_index)
{
	match_assert(THIS_FILE, 10871, override_index>=0 && override_index<k_maximum_object_override_count);

	return &object_override_globals.overrides[override_index];
}

__declspec(noinline) long object_override_find(long object_index)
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

	match_assert(THIS_FILE, 10902, TEST_FLAG(object->object.flags, _object_has_override_bit)==(override_index!=NONE));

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

void object_set_region_state(long object_index, long object_region_count, byte const *object_region_state)
{
	long region_index = 0;
	long region_count = 0;

	match_assert(THIS_FILE, 11064, object_index != NONE);

	object_get_region_information(object_index, &region_count, NULL, NULL, NULL);

	match_assert(THIS_FILE, 11068, region_count == object_region_count);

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

void resursive_add_child_objects_to_list(long object_index, long object_definition_index, long object_list_index)
{
	object_datum *object;

	match_assert(THIS_FILE, 11099, object_index!=NONE);
	match_assert(THIS_FILE, 11100, object_list_index!=NONE);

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

	match_assert(THIS_FILE, 11153, object_index!=NONE);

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
	match_assert(THIS_FILE, 11188, object_definition);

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

void object_reverse_compute_node_orientations_from_matrices(long object_index, unsigned long *nodes_bit_vector);

void object_make_noise(long object_index, e_sound_type effect_type, e_ai_sound_volume volume)
{
	/* nothing is left of it in the tools */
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
}

void object_debug_record_node_orientations_computed(long object_index, bool render_only_nodes, long node_count, c_static_flags<MAXIMUM_NODES_PER_MODEL> const *node_flags, real elapsed_time)
{
	if (object_index != NONE)
	{
		long object_absolute_index = DATUM_INDEX_TO_ABSOLUTE_INDEX(object_index);

		match_assert(THIS_FILE, 11401, object_absolute_index>=0 && object_absolute_index<k_maximum_objects_per_map);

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

long object_get_ultimate_parent(long object_index);
void object_name_list_free(void);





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

	match_assert(THIS_FILE, 5880, object->object.parent_object_index==NONE);

	collision_log_begin_user(THIS_FILE, 5882, _collision_user_objects);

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

	collision_log_end_user(THIS_FILE, 5903);

	return success;
}

long object_new(object_placement_data *data);
void object_reconnect_to_map(long object_index, location const *location);
void object_disconnect_from_map(long object_index);
long object_get_ultimate_parent(long object_index);
void object_name_list_free(void);
void object_name_list_new(long object_index, short name_index);


void objects_dispose(void)
{
	widgets_dispose();
	object_types_dispose();
	lights_dispose();

	if (object_memory_non_gamestate)
	{
		memory_pool_dispose(object_memory_pool);
		data_dispose(object_header_data, THIS_FILE, 599);
	}

	object_header_data = NULL;
	object_memory_pool = NULL;

	object_name_list_free();

	cluster_partition_delete(&collideable_object_cluster_partition);
	cluster_partition_delete(&noncollideable_object_cluster_partition);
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

void object_attach_simulation_entity(long object_index, long gamestate_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5188, gamestate_index !=NONE);
	match_assert(THIS_FILE, 5189, object->object.gamestate_index ==NONE);

	object->object.gamestate_index = gamestate_index;
	object_type_attach_simulation_entity(object_index);
}

void object_detach_simulation_entity(long object_index, long gamestate_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 5207, gamestate_index !=NONE);
	match_assert(THIS_FILE, 5208, object->object.gamestate_index == gamestate_index);

	object_type_detach_simulation_entity(object_index);
	object->object.gamestate_index = NONE;
	object->object.simulation_flags.clear();
}

void object_compute_origin_matrix(long object_index, real_point3d const *position, real_vector3d const *forward, real_vector3d const *up, real scale, bool mirrored, real_matrix4x3 const *parent_node_matrix, bool parent_mirrored, real_matrix4x3 *out_matrix)
{
	real_matrix4x3 rotation_matrix;
	real_matrix4x3 translation_matrix;

	match_assert(THIS_FILE, 7551, position);
	match_assert(THIS_FILE, 7552, forward);
	match_assert(THIS_FILE, 7553, up);
	match_assert(THIS_FILE, 7554, out_matrix);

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

			match_assert_valid_real_matrix4x3_named(THIS_FILE, 7610, parent_node_matrix, parentbuf);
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

long object_new_from_scenario_internal(e_object_type object_type, long scenario_datum_index, s_scenario_object *scenario_object, tag_block *palette, bool test_simulation_object_placement, bool force_physically_simulated_objects_at_rest)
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

		match_assert(THIS_FILE, 9433, identifier.get_type()==object_type);
		match_assert(THIS_FILE, 9434, identifier.get_source()==_object_source_editor || identifier.get_source()==_object_source_structure_object);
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

void object_name_list_new(long object_index, short name_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 9367, name_index>=0 && name_index<MAXIMUM_OBJECT_NAMES_PER_SCENARIO);

	if (g_object_name_list[name_index] == NONE)
	{
		g_object_name_list[name_index] = object_index;
		object->object.name_index = name_index;
	}
	else
	{
		error(_error_silent, "object_name_list_new: an object with the name '%s' already exists!", TAG_BLOCK_GET_ELEMENT(&match_assert_return(THIS_FILE, 9375, global_scenario_get())->object_names, name_index, scenario_object_name)->name);
	}
}

void object_name_list_free(void)
{
}

void *object_header_block_get_with_count(long object_index, object_header_block_reference const *reference, unsigned int element_size, long *element_count)
{
	void *block;

	match_assert(THIS_FILE, 5714, element_count);

	if (reference->offset != NONE)
	{
		block = object_header_block_get(object_index, reference);

		match_assert(THIS_FILE, 5982, reference->size%element_size == 0);

		*element_count = reference->size / element_size;
	}
	else
	{
		block = NULL;
		*element_count = 0;
	}

	return block;
}

void cluster_build_object_payload(long object_index, s_object_cluster_payload *payload);
void object_reconnect_to_map(long object_index, location const *location)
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
