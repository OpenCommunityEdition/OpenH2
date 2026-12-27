#include "mcc/vista.h"
#include "cseries/cseries.h"
#include "physics/havok.h"
#include "havok_listeners.h"
#include "physics/havok_entity_iterator.h"
#include "havok_entity_layout.h"
#include "physics/havok_shapes.h"
#include "physics/havok_debug.h"
#include "physics/havok_collision_damage.h"
#include "physics/havok_component.h"
#include "physics_model_layout.h"
#include "physics/impacts.h"
#include "cache/cache_files.h"
#include "objects/object_definitions.h"
#include "models/model_definitions.h"
#include "saved_games/game_state.h"
#include "saved_games/game_state_procs.h"
#include "main/console.h"
#include "units/bipeds.h"
#include "physics/havok_memory.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "interface/terminal.h"
#include "objects/scenery_definitions.h"
#include "objects/objects.h"
#include "objects/scenery.h"
#include "tag_files/tag_group_tags.h"
#include "visibility/visibility_collection.h"

extern "C" __declspec(dllimport) unsigned int __cdecl _control87(unsigned int new_value, unsigned int mask);
extern "C" __declspec(dllimport) unsigned int __cdecl _clearfp(void);
enum { _MCW_EM = 0x8001F };

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\physics\\havok.cpp"

struct s_havok_globals
{
	hkRigidBody *environment_body;
	hkRigidBody *environment_body_s3d;
	long gamestate_disconnection_level;
	long rigid_bodies_connected_to_world_count;
	long last_time_object_rigid_bodies_added_to_world;
	bool rigid_bodies_active;
	bool environment_active;
	bool disable_rebuilding_environment_mopp;
	bool garbage_collection_locked;
};

struct s_havok_gamestate
{
	long havok_components_allocated;
};

extern s_havok_gamestate *g_havok_game_state;
void havok_simulation_island_cleanup_resources();
extern c_static_array<s_status_line, 2> g_physics_debug_status_lines;

// Provisional name for the MCC accessor that resolves a header's object pool handle.
object_datum *object_header_get_datum(object_header_datum *object_header);
__declspec(noinline) void havok_object_new(long object_index);
void havok_object_new_internal(long object_index);
extern s_havok_globals g_havok_globals;
extern hkWorld *g_havok_world;
extern s_havok_constants g_havok_constants;

void havok_object_delete_internal(long object_index);
void havok_activate_object_neighbors(long object_index);

bool havok_must_rebuild_environtment_when_tag_of_this_group_changes(unsigned long group_tag)
{
	bool must_rebuild = false;

	switch (group_tag)
	{
	case COLLISION_MODEL_DEFINITION_TAG:
	case MODEL_DEFINITION_TAG:
	case PHYSICS_MODEL_DEFINITION_TAG:
	case SCENERY_DEFINITION_TAG:
		must_rebuild = true;
		break;
	}

	return must_rebuild;
}

void havok_display_stats_printf(bool error_output, real_argb_color const *color, char const *format, ...)
{
	char buffer[258];
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(buffer, 255, format, arglist);
	va_end(arglist);

	if (error_output)
	{
		error(_error_silent, "%s", buffer);
	}
	else
	{
		terminal_printf(NULL, "%s", buffer);
	}
}

bool havok_can_modify_state()
{
	return is_havok_update_memory_initialized() || visibility_collection_is_available();
}

bool havok_collision_damage_is_disabled()
{
	bool disabled = false;

	if (g_havok_globals.last_time_object_rigid_bodies_added_to_world != NONE)
	{
		long game_time = game_time_get();
		long const k_collision_damge_disabled_after_adding_rigid_bodies_time = 3;

		disabled = IN_RANGE(g_havok_globals.last_time_object_rigid_bodies_added_to_world, game_time - k_collision_damge_disabled_after_adding_rigid_bodies_time, game_time);
	}

	return disabled;
}

void havok_object_new_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	if (object->object.havok_component_index == NONE)
	{
		havok_object_new(object_index);
	}

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1261, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_new_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

void havok_object_delete_recursive(long ultimate_parent_object_index, long object_index)
{
	object_datum *object = object_get(object_index);
	long child_object_index = object->object.first_child_object_index;

	havok_object_delete_internal(object_index);

	while (child_object_index != NONE)
	{
		object_datum *child_object = object_get(child_object_index);
		if (child_object_index == ultimate_parent_object_index)
		{
			match_vassert(THIS_FILE, 1374, false, csnzprintf(temporary, sizeof(temporary), "object %s is in a circular loop with itself", object_describe(object_index)));
			break;
		}

		havok_object_delete_recursive(ultimate_parent_object_index, child_object_index);
		child_object_index = child_object->object.next_object_index;
	}
}

bool havok_garbage_collection_locked()
{
	return g_havok_globals.garbage_collection_locked;
}

__declspec(noinline) void havok_garbage_collection_lock(bool lock)
{
	match_assert(THIS_FILE, 3504, g_havok_globals.garbage_collection_locked!=lock);
	g_havok_globals.garbage_collection_locked = lock;
}

bool havok_rigid_bodies_are_active()
{
	match_assert(THIS_FILE, 3514, !g_havok_globals.rigid_bodies_active || g_havok_world!=NULL);
	return g_havok_globals.rigid_bodies_active;
}

s_havok_constants const *get_havok_constants()
{
	return &g_havok_constants;
}

void havok_reset_allocated_state()
{
	havok_dispose_all_allocated_state();
	havok_initialize_all_allocated_state();
}

void havok_dispose_all_allocated_state()
{
	havok_dispose_from_old_structure_bsp();
}

void havok_initialize_all_allocated_state()
{
	match_assert(THIS_FILE, 3940, g_havok_globals.disable_rebuilding_environment_mopp==false);

	g_havok_globals.disable_rebuilding_environment_mopp = true;
	havok_initialize_for_new_structure_bsp();
	g_havok_globals.disable_rebuilding_environment_mopp = false;
}

void havok_notify_object_changing_region_permutation(long object_index)
{
	if (object_get_type(object_index) == _object_type_scenery)
	{
		scenery_datum *scenery = scenery_get(object_index);

		if (scenery->object.scenario_datum_index != NONE && !TEST_BIT(scenery->scenery.flags, _scenery_detached_from_physics_bit))
		{
			havok_activate_object_neighbors(object_index);
		}
	}
}

void havok_dispose()
{
	match_assert(THIS_FILE, 320, havok_can_modify_state());

	havok_shapes_dispose();
	havok_memory_update_dispose();
	havok_memory_dispose_global_allocations();
	havok_components_dispose_global_allocations();
	impacts_dispose_global_allocations();

	match_assert(THIS_FILE, 334, g_havok_game_state!=NULL);
}

void havok_initialize_for_new_map()
{
	match_assert(THIS_FILE, 342, havok_can_modify_state());

	havok_shapes_initialize_for_new_map();
}

void havok_dispose_from_old_map()
{
	match_assert(THIS_FILE, 371, havok_can_modify_state());

	havok_shapes_dispose_from_old_map();
}

void havok_object_new(long object_index)
{
	match_assert(THIS_FILE, 1168, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_internal(object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_new_recursive(long object_index)
{
	match_assert(THIS_FILE, 1232, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	havok_memory_garbage_collect();
	havok_object_new_recursive(object_index, object_index);
	havok_simulation_island_cleanup_resources();
	havok_memory_garbage_collect();
}

void havok_object_rebuild(long object_index)
{
	havok_object_rebuild(object_index, 0);
}

void havok_object_rebuild(long object_index, long flags)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1287, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		bool was_connected_to_world = havok_component->is_connected_to_world();

		match_vassert(THIS_FILE, 1294, object->object.physics_flags.test(_object_connected_to_physics_bit) || (!object->object.physics_flags.test(_object_connected_to_physics_bit)&& !was_connected_to_world), "TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit) || (!TEST_FLAG(object->object.physics_flags, _object_connected_to_physics_bit)&& !was_connected_to_world)");

		if (was_connected_to_world)
		{
			havok_component->disconnect_from_havok_world();
		}

		havok_component->clear_rigid_bodies();
		havok_component->m_flags = flags;
		havok_component_construct_rigid_bodies(object->object.havok_component_index);

		if (was_connected_to_world)
		{
			havok_component->connect_to_havok_world();
		}
	}
}

void havok_object_delete(long object_index)
{
	match_assert(THIS_FILE, 1317, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_internal(object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

void havok_object_delete_internal(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1343, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());

	if (object->object.havok_component_index != NONE)
	{
		match_vassert(THIS_FILE, 1347, object->object.physics_flags.test(_object_allocated_havok_component_bit), "TEST_FLAG(object->object.physics_flags, _object_allocated_havok_component_bit)");
		havok_component_delete(object->object.havok_component_index);
		object->object.havok_component_index = NONE;
	}

	havok_notify_havok_component_deleted(object_index);
}

void havok_object_delete_recursive(long object_index)
{
	match_assert(THIS_FILE, 1391, !g_havok_globals.rigid_bodies_active || is_havok_update_memory_initialized());
	match_assert(THIS_FILE, 1392, havok_can_modify_state());

	object_datum *object = object_get(object_index);
	bool was_connected_to_physics = object->object.physics_flags.test(_object_connected_to_physics_bit);

	if (was_connected_to_physics)
	{
		havok_memory_garbage_collect();
	}

	havok_object_delete_recursive(object_index, object_index);

	if (was_connected_to_physics)
	{
		havok_simulation_island_cleanup_resources();
		havok_memory_garbage_collect();
	}
}

void havok_object_new_internal(long object_index)
{
	object_header_datum *object_header = DATUM_GET(object_header_data, object_index, object_header_datum);

	if (TEST_MASK(FLAG(object_header->type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature) && !TEST_BIT(object_header->flags, _object_header_being_deleted_bit))
	{
		object_header_datum *ultimate_parent_object_header = DATUM_GET(object_header_data, object_get_ultimate_parent(object_index), object_header_datum);

		object_header_get_datum(object_header)->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, false);

		if (ultimate_parent_object_header->cluster_index != NONE)
		{
			object_datum *object = object_header_get_datum(object_header);

			if (g_havok_globals.rigid_bodies_active)
			{
				match_assert(THIS_FILE, 1202, object->object.havok_component_index==NONE);

				object->object.havok_component_index = havok_component_new(object_index);
				havok_component_construct_rigid_bodies(object->object.havok_component_index);

				c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
				if (object->object.physics_flags.test(_object_connected_to_physics_bit))
				{
					havok_component->connect_to_havok_world();
				}

				object_header_get_datum(object_header)->object.physics_flags.set(_object_has_havok_shape_phantoms_bit, havok_component->has_phantom_shape_in_at_least_one_rigid_body() || havok_component->using_rigid_body_no_phantom_power_version());
			}

			havok_notify_havok_component_created(object_index);
		}
	}
}

void havok_object_activate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1418, havok_can_modify_state());

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (!havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

void havok_object_deactivate(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1438, havok_can_modify_state());

	if (TEST_MASK(FLAG(object_get_type(object_index)), _object_mask_biped))
	{
		biped_notify_deactivated(object_index);
	}

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);
		if (havok_component->was_constructed_active())
		{
			havok_object_rebuild(object_index);
		}
	}
}

bool havok_can_allocate_space_for_instance_of_object_definition(long object_definition_index)
{
	object_definition *definition = (object_definition *)tag_get(OBJECT_DEFINITION_TAG, object_definition_index);
	match_assert(THIS_FILE, 1462, definition);
	bool has_space = true;

	match_assert(THIS_FILE, 1465, havok_can_modify_state());

	if (TEST_MASK(FLAG(definition->object.type), _object_mask_unit | _object_mask_machine | _object_mask_crate | _object_mask_creature))
	{
		if (!g_havok_globals.rigid_bodies_active)
		{
			has_space = g_havok_game_state->havok_components_allocated < c_havok_component::k_maximum_havok_component_count;
		}
		else
		{
			match_assert(THIS_FILE, 1475, g_havok_component_data->maximum_count==c_havok_component::k_maximum_havok_component_count);
			match_assert(THIS_FILE, 1476, g_havok_game_state->havok_components_allocated==g_havok_component_data->actual_count);
			has_space = g_havok_component_data->actual_count < g_havok_component_data->maximum_count;
		}
	}

	return has_space;
}

void havok_notify_havok_component_created(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1491, havok_can_modify_state());

	if (!object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1495, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, true);
		g_havok_game_state->havok_components_allocated++;
		match_assert(THIS_FILE, 1500, IN_RANGE(g_havok_game_state->havok_components_allocated, 1, c_havok_component::k_maximum_havok_component_count));
	}
}

void havok_notify_havok_component_deleted(long object_index)
{
	object_datum *object = object_get(object_index);

	match_assert(THIS_FILE, 1511, havok_can_modify_state());

	if (object->object.physics_flags.test(_object_allocated_havok_component_bit))
	{
		match_assert(THIS_FILE, 1515, g_havok_game_state!=NULL);
		object->object.physics_flags.set(_object_allocated_havok_component_bit, false);
		g_havok_game_state->havok_components_allocated--;
		match_assert(THIS_FILE, 1520, IN_RANGE(g_havok_game_state->havok_components_allocated, 0, c_havok_component::k_maximum_havok_component_count-1));
	}
}

void havok_object_set_position(long object_index, bool rotation_only, bool is_editor_update)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (!havok_component->has_infinite_inertia_tensor() || !rotation_only)
		{
			bool const unmovable = havok_component->is_sentinal() || havok_component->is_keyframed();

			match_assert(THIS_FILE, 2757, havok_component->get_object_index()==object_index);

			if (!unmovable || (is_editor_update && !havok_component->is_sentinal()))
			{
				havok_component->align_rigid_bodies_to_object_tranform(object->object.havok_component_index);
			}
		}
	}
}

void havok_object_set_velocities(long object_index, real_vector3d const *translational_velocity, real_vector3d const *angular_velocity, bool force_active)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (force_active || havok_component->is_active())
		{
			e_object_type object_type = object_get_type(object_index);
			long const object_mask_object_with_dangles = _object_mask_vehicle;

			if (TEST_MASK(FLAG(object_type), object_mask_object_with_dangles))
			{
				long rigid_body_index = havok_component->get_object_postion_controlling_rigid_body_index();
				if (rigid_body_index != NONE && !havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
				{
					if (translational_velocity != NULL)
					{
						havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
					}

					if (angular_velocity != NULL)
					{
						havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
					}
				}
			}
			else
			{
				for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
				{
					if (!havok_component->get_rigid_body_is_fixed(rigid_body_index) && !havok_component->get_rigid_body_is_keyframed(rigid_body_index))
					{
						if (translational_velocity != NULL)
						{
							havok_component->set_rigid_body_linear_velocity(rigid_body_index, translational_velocity);
						}

						if (angular_velocity != NULL)
						{
							havok_component->set_rigid_body_angular_velocity(rigid_body_index, angular_velocity);
						}
					}
				}
			}

			if (force_active && havok_component->is_connected_to_world())
			{
				havok_component->force_activate();
			}
		}
	}
}

void havok_initialize()
{
	match_assert(THIS_FILE, 290, g_havok_game_state==NULL);
	match_assert(THIS_FILE, 291, havok_can_modify_state());

	g_havok_game_state = (s_havok_gamestate *)game_state_malloc("havok gamestate", NULL, sizeof(s_havok_gamestate));
	g_havok_game_state->havok_components_allocated = 0;

	status_lines_initialize(g_physics_debug_status_lines.get_elements(), &g_havok_constants.havok_render_shape_properties, g_physics_debug_status_lines.get_count());

	havok_shapes_initialize();
	impacts_initialize_global_allocations();
	havok_components_initialize_global_allocations();
	havok_memory_initialize_global_allocations();
	havok_memory_update_initialize();
}

void havok_notify_mopp_object_deleted(long object_index, long mopp_object_index)
{
	if (c_environment_surface_shape::get_environement_surface_shape_singleton())
	{
		havok_activate_object_neighbors(object_index);
	}

	c_environment_surface_shape::notify_mopp_object_deleted(object_index, mopp_object_index);
}

void havok_notify_mopp_object_created(long object_index, long mopp_object_index)
{
	match_assert(THIS_FILE, 3361, c_environment_surface_shape::get_object_array_index(mopp_object_index)==NONE);
	c_environment_surface_shape::notify_mopp_object_created(object_index, mopp_object_index);
}

void havok_notify_object_changed_region_permutation(long object_index, long old_region_count, char const *old_region_permutation_indices)
{
	object_datum *object = object_get(object_index);

	if (object->object.havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, object->object.havok_component_index, c_havok_component);

		if (havok_component->is_physics_model_havok_component())
		{
			bool rebuild = false;
			struct object_definition *object_definition = object_definition_get(object->definition_index);
			s_model_definition *model = model_definition_get(object_definition->object.model.index);
			long region_count;
			char *region_permutation_indices;

			object_get_region_information(object_index, &region_count, &region_permutation_indices, NULL, NULL);

			/* an original bug: compares the count with itself instead of with old_region_count, so it never fires */
			match_assert(THIS_FILE, 3405, region_count==region_count);
			match_assert(THIS_FILE, 3406, IN_RANGE(region_count, 0, MAXIMUM_REGIONS_PER_MODEL));
			match_assert(THIS_FILE, 3407, model->runtime_regions.count==region_count);

			for (long region_index = 0; region_index < model->runtime_regions.count; region_index++)
			{
				s_model_region *region = TAG_BLOCK_GET_ELEMENT(&model->runtime_regions, region_index, s_model_region);

				if (old_region_permutation_indices[region_index] == region_permutation_indices[region_index])
				{
					/* nothing changed here */
				}
				else if (old_region_permutation_indices[region_index] == NONE || region_permutation_indices[region_index] == NONE)
				{
					long permuation_index = old_region_permutation_indices[region_index] != NONE ? old_region_permutation_indices[region_index] : region_permutation_indices[region_index];
					s_model_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, permuation_index, s_model_permutation);

					if (permutation->physics_permutation_index != NONE)
					{
						rebuild = true;
						break;
					}
				}
				else
				{
					s_model_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, old_region_permutation_indices[region_index], s_model_permutation);
					s_model_permutation *new_permutation = TAG_BLOCK_GET_ELEMENT(&region->permutations, region_permutation_indices[region_index], s_model_permutation);

					if (old_permutation->physics_permutation_index != new_permutation->physics_permutation_index)
					{
						rebuild = true;
						break;
					}
				}
			}

			if (rebuild)
			{
				havok_object_rebuild(object_index);
			}
		}
	}
}

enum e_havok_simulation_island_flags
{
	_havok_simulation_island_object_activated_bit = 0,
	_havok_simulation_island_object_deactivated_bit,
	k_havok_simulation_island_flags_count
};

void havok_component_notify_havok_object_activated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_activated_bit, true);
		}
	}
}

void havok_component_notify_havok_object_deactivated(long havok_component_index)
{
	if (havok_component_index != NONE)
	{
		c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);
		for (long rigid_body_index = 0; rigid_body_index < havok_component->get_rigid_body_count(); rigid_body_index++)
		{
			havok_component->set_rigid_body_simulation_island_flag(rigid_body_index, _havok_simulation_island_object_deactivated_bit, true);
		}
	}
}

// Provisional names for the shared game-state guard and the determinism
// debug callback, which validates a payload, a size and a description.
extern bool g_havok_skip_game_state_procs;
void determinism_debug_record_payload(long channel, void const *payload, long size, char const *description);

void havok_dispose_object_rigid_bodies();
void havok_initialize_object_rigid_bodies();
void havok_remove_environment_rigid_bodies_from_world();
void havok_add_environment_rigid_bodies_to_world();
void havok_dispose_environment_rigid_bodies();
void havok_initialize_environment_rigid_bodies();

void havok_save_to_game_state(long game_state_proc_flags)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	match_assert(THIS_FILE, 1101, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
	determinism_debug_record_payload(2, &game_state_proc_flags, sizeof(game_state_proc_flags), "havok_save_to_game_state");

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		havok_dispose_object_rigid_bodies();
		impacts_flush();
		g_havok_globals.rigid_bodies_active = false;
	}

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		havok_remove_environment_rigid_bodies_from_world();
		havok_dispose_environment_rigid_bodies();
		g_havok_globals.environment_active = false;
	}

	g_havok_globals.gamestate_disconnection_level++;
}

void havok_load_from_game_state(long game_state_proc_flags)
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	g_havok_globals.gamestate_disconnection_level--;
	determinism_debug_record_payload(2, &game_state_proc_flags, sizeof(game_state_proc_flags), "havok_load_from_game_state");

	if (TEST_BIT(game_state_proc_flags, _flush_physics_environment_bit))
	{
		g_havok_globals.environment_active = true;
		havok_initialize_environment_rigid_bodies();
		havok_add_environment_rigid_bodies_to_world();
	}

	if (!TEST_BIT(game_state_proc_flags, _dont_rebuild_havok_bit))
	{
		g_havok_globals.rigid_bodies_active = true;
		havok_initialize_object_rigid_bodies();
	}

	match_assert(THIS_FILE, 1160, g_havok_globals.rigid_bodies_active && g_havok_globals.environment_active);
}

void havok_prepare_fpu_for_update()
{
	_control87(_MCW_EM, _MCW_EM);
}

void havok_restore_fpu_from_update()
{
	_clearfp();
	real_math_reset_precision();
}

// MCC uses two callback pointers for the physics system lifecycle.
extern void (*g_havok_base_system_initialize)();
extern void (*g_havok_base_system_quit)();

bool game_in_editor();
void havok_verify_tag_data_reference_counts();
void havok_initialize_havok_world();
void havok_dispose_havok_world();
void havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();

void havok_initialize_for_new_structure_bsp()
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	match_assert(THIS_FILE, 408, havok_can_modify_state());
	match_assert(THIS_FILE, 412, g_havok_world==NULL);

	havok_memory_initialize();
	g_havok_base_system_initialize();
	impacts_initialize();
	havok_components_initialize();

	match_assert(THIS_FILE, 424, g_havok_globals.environment_body == NULL);
	match_assert(THIS_FILE, 425, g_havok_globals.environment_body_s3d == NULL);
	g_havok_globals.gamestate_disconnection_level = 0;

	c_entity_listener::intialize_for_new_map();
	c_world_entity_listener::intialize_for_new_map();
	impacts_initialize_for_new_map();
	havok_components_initialize_for_new_map();
	havok_collision_damage_initialize_for_new_map();
	havok_debug_initialize_for_new_map();

	if (game_in_editor())
	{
		havok_shapes_initialize_for_new_map();
	}

	havok_verify_tag_data_reference_counts();

	match_assert(THIS_FILE, 454, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	match_assert(THIS_FILE, 455, g_havok_globals.rigid_bodies_active==false);
	g_havok_globals.rigid_bodies_active = true;

	havok_initialize_environment_rigid_bodies();
	havok_initialize_havok_world();
	havok_set_active_memory_allocator(_memory_allocator_type_runtime);

	if (!is_havok_update_memory_initialized())
	{
		havok_memory_update_initialize();
	}

	havok_add_environment_rigid_bodies_to_world();
	havok_initialize_object_rigid_bodies();
	impacts_initialize_for_new_structure_bsp();
}

void havok_dispose_from_old_structure_bsp()
{
	if (g_havok_skip_game_state_procs)
	{
		return;
	}

	bool garbage_collection_was_locked = havok_garbage_collection_locked();

	match_assert(THIS_FILE, 489, havok_can_modify_state());

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(true);
	}

	impacts_dispose_from_old_structure_bsp();
	havok_dispose_object_rigid_bodies();
	havok_set_active_memory_allocator(_memory_allocator_type_startup);
	havok_remove_environment_rigid_bodies_from_world();
	havok_dispose_havok_world();
	havok_dispose_environment_rigid_bodies();

	match_assert(THIS_FILE, 507, g_havok_globals.rigid_bodies_active==true);
	match_assert(THIS_FILE, 508, g_havok_globals.rigid_bodies_connected_to_world_count==0);
	g_havok_globals.rigid_bodies_active = false;

	havok_verify_tag_data_reference_counts();
	havok_debug_dispose_from_old_map();
	havok_collision_damage_dispose_from_old_map();
	havok_components_dispose_from_old_map();
	impacts_dispose_from_old_map();

	match_assert(THIS_FILE, 528, g_havok_globals.environment_body == NULL);
	match_assert(THIS_FILE, 529, g_havok_globals.environment_body_s3d == NULL);
	g_havok_globals.gamestate_disconnection_level = NONE;

	c_world_entity_listener::dispose_from_old_map();
	c_entity_listener::dispose_from_old_map();
	havok_verify_tag_data_reference_counts();
	havok_components_dispose();
	impacts_dispose();
	g_havok_base_system_quit();
	havok_memory_dispose();

	match_assert(THIS_FILE, 551, g_havok_world==NULL);

	if (!garbage_collection_was_locked)
	{
		havok_garbage_collection_lock(false);
	}

	havok_simulation_island_cleanup_resources_dispose_from_old_structure_bsp();
}

bool is_havok_environment_rigid_body(hkRigidBody const *rigid_body)
{
	match_assert(THIS_FILE, 3457, g_havok_globals.environment_active==true);
	match_assert(THIS_FILE, 3458, g_havok_globals.environment_body!=NULL);

	return g_havok_globals.environment_body == rigid_body;
}

class hkMonitorCaptureStreamUtility
{
public:
	void captureFrame();
};

class hkMonitorStream
{
public:
	static void resize(long size);
	static void reset();
};

class hkBvTreeAgent
{
public:
	static void setUseAabbCaching(bool enable);
};

// In MCC the monitor pointer precedes the two environment body pointers.
extern hkMonitorCaptureStreamUtility *g_havok_monitor_capture_stream_utility;
void profile_enter(wchar_t const *name);
void profile_exit(void);
void havok_update_jumping_beans();
void havok_dump_world_record_frame();
void havok_cleanup_large_simulation_islands();
void DEBUG_validate_havok_components();
void verify_mopp_objects_list();

static void havok_entity_post_update(hkEntity *entity)
{
	long havok_component_index = havok_entity_get_havok_component_index(entity);
	c_havok_component *havok_component = DATUM_GET(g_havok_component_data, havok_component_index, c_havok_component);

	if (havok_component->is_connected_to_world())
	{
		object_set_requires_motion(havok_component->get_object_index());
	}
}

void havok_update()
{
	profile_enter(L"havok");

	if (g_havok_world)
	{
		real time_step = game_tick_length();

		match_assert(THIS_FILE, 1941, havok_can_modify_state());

		if (get_havok_constants()->havok_jumping_beans)
		{
			havok_update_jumping_beans();
		}

		havok_dump_world_record_frame();
		hkBvTreeAgent::setUseAabbCaching(false);

		c_entity_listener::get_global_entity_listener()->activate_deactivated_entity_queue();
		match_assert(THIS_FILE, 1957, c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty());

		if (g_havok_monitor_capture_stream_utility)
		{
			hkMonitorStream::resize(2000000);
			hkMonitorStream::reset();
		}

		{
			hkStepInfo simulation_step_info;
			simulation_step_info.m_deltaTime = time_step;
			simulation_step_info.m_invDeltaTime = 1.0f / time_step;

			havok_memory_garbage_collect();
			havok_prepare_fpu_for_update();
			g_havok_world->simulate(simulation_step_info);
			havok_restore_fpu_from_update();
		}
		havok_simulation_island_cleanup_resources();
		havok_cleanup_large_simulation_islands();
		havok_memory_garbage_collect();
		havok_debug_update();
		DEBUG_validate_havok_components();
		verify_mopp_objects_list();

		if (g_havok_monitor_capture_stream_utility)
		{
			g_havok_monitor_capture_stream_utility->captureFrame();
		}

		c_entity_listener::get_global_entity_listener()->deactivate_deactivated_entity_queue();

		{
			c_havok_entity_iterator iterator(g_havok_world, c_havok_entity_iterator::_iteration_type_active_entities);
			iterator.begin();
			while (iterator.next())
			{
				havok_entity_post_update(iterator.get_entity());
			}
			iterator.end();

			while (!c_entity_listener::get_global_entity_listener()->is_deactivated_entity_queue_empty())
			{
				hkEntity *entity = c_entity_listener::get_global_entity_listener()->dequeue_deactivated_entity();
				if (!entity->isActive().value)
				{
					havok_entity_post_update(entity);
				}
			}

			c_entity_listener::get_global_entity_listener()->clear_deactivated_entity_queue();
		}
	}

	profile_exit();
}

enum { k_maximum_rigid_bodies_connected_to_world_count = 850 };

static void havok_make_space_for_connected_rigid_bodies(long havok_component_to_ignore_index)
{
	long const k_safe_rigid_bodies_connected_to_world_count = k_maximum_rigid_bodies_connected_to_world_count - 4;
	bool active_islands = false;
	long havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
	long iterations = 0;

	if (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
	{
		error(_error_silent, "you have exceeded the maximum number of havok objects connected to the world %d, cleaning some up", k_safe_rigid_bodies_connected_to_world_count);

		while (g_havok_globals.rigid_bodies_connected_to_world_count > k_safe_rigid_bodies_connected_to_world_count)
		{
			if (!havok_cull_objects((e_havok_reclaim_memory_level)havok_reclaim_memory_level, active_islands, false, true, havok_component_to_ignore_index))
			{
				if (havok_reclaim_memory_level < _havok_reclaim_memory_level_units)
				{
					havok_reclaim_memory_level++;
				}
				else if (!active_islands)
				{
					active_islands = true;
					havok_reclaim_memory_level = _havok_reclaim_memory_level_garbage;
				}
				else
				{
					match_vassert(THIS_FILE, 3200, false, "we've tried all available options to lower the number of connected rigid bodies without any luck");
				}
			}

			iterations++;
			match_vassert(THIS_FILE, 3207, iterations < 200, "sanity check");
		}
	}
}

__declspec(noinline) void havok_world_add_entity(hkEntity *entity, bool add_inactive)
{
	match_assert(THIS_FILE, 1530, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1531, havok_can_modify_state());

	if (g_havok_globals.rigid_bodies_connected_to_world_count >= k_maximum_rigid_bodies_connected_to_world_count)
	{
		havok_make_space_for_connected_rigid_bodies(havok_entity_get_havok_component_index(entity));
	}

	g_havok_globals.rigid_bodies_connected_to_world_count++;
	g_havok_world->addEntity(entity);

	if (add_inactive)
	{
		match_vassert(THIS_FILE, 1543, entity->simulation_island != NULL, "entity->getSimulationIsland()!=NULL");
		if (entity->simulation_island->entity_count == 1)
		{
			entity->forceDeactivate();
		}
	}

	havok_simulation_island_cleanup_resources();
}

__declspec(noinline) void havok_world_remove_entity(hkEntity *entity)
{
	match_assert(THIS_FILE, 1559, g_havok_world!=NULL && entity!=NULL);
	match_assert(THIS_FILE, 1560, havok_can_modify_state());

	g_havok_globals.rigid_bodies_connected_to_world_count--;
	g_havok_world->removeEntity(entity);
	c_havok_entity_iterator::notify_entity_activation_change();
	havok_simulation_island_cleanup_resources();
}

void havok_world_add_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1579, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1580, havok_can_modify_state());

	g_havok_world->addPhantom(phantom);
}

void havok_world_remove_phantom(hkPhantom *phantom)
{
	match_assert(THIS_FILE, 1590, g_havok_world!=NULL && phantom!=NULL);
	match_assert(THIS_FILE, 1591, havok_can_modify_state());

	g_havok_world->removePhantom(phantom);
}

void havok_world_add_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1601, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1602, havok_can_modify_state());

	g_havok_world->addConstraint(constraint);
}

void havok_world_remove_constraint(hkConstraint *constraint)
{
	match_assert(THIS_FILE, 1612, g_havok_world!=NULL && constraint!=NULL);
	match_assert(THIS_FILE, 1613, havok_can_modify_state());

	g_havok_world->removeConstraint(constraint);
}

__declspec(noinline) void havok_add_environment_rigid_bodies_to_world()
{
	match_assert(THIS_FILE, 677, g_havok_globals.environment_body!=NULL);

	havok_world_add_entity(g_havok_globals.environment_body, false);
	g_havok_globals.environment_body->addCollisionListener(c_world_entity_listener::get_global_entity_listener());

	if (g_havok_globals.environment_body_s3d)
	{
		havok_world_add_entity(g_havok_globals.environment_body_s3d, false);
		g_havok_globals.environment_body_s3d->addCollisionListener(c_world_entity_listener::get_global_entity_listener());
	}
}

__declspec(noinline) void havok_remove_environment_rigid_bodies_from_world()
{
	match_assert(THIS_FILE, 663, g_havok_globals.environment_body!=NULL);

	g_havok_globals.environment_body->removeCollisionListener(c_world_entity_listener::get_global_entity_listener());
	havok_world_remove_entity(g_havok_globals.environment_body);

	if (g_havok_globals.environment_body_s3d)
	{
		g_havok_globals.environment_body_s3d->removeCollisionListener(c_world_entity_listener::get_global_entity_listener());
		havok_world_remove_entity(g_havok_globals.environment_body_s3d);
	}
}

void havok_notify_static_geometry_deleted()
{
	hkBvTreeAgent::setUseAabbCaching(false);
}

// The MCC shape follows the primitive directly in the tag.
s_physics_model_primitive const *hkShape_get_primitive(hkShape const *shape)
{
	s_physics_model_primitive const *primitive = reinterpret_cast<s_physics_model_primitive const *>(shape) - 1;
	match_assert(PHYSICS_MODEL_DEFINITIONS_H, 836, (dword)address_from_pointer(primitive+1)==(dword)address_from_pointer(shape));
	return primitive;
}
