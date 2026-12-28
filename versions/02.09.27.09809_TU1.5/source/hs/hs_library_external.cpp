/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/geometry_cache.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "cache/predicted_resources.h"
#include "cache/texture_cache.h"
#include "bitmaps/bitmap_group.h"
#include "camera/observer.h"
#include "effects/effects.h"
#include "game/game.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_library_external.h"
#include "hs/hs_runtime.h"
#include "hs/object_lists.h"
#include "input/controllers.h"
#include "interface/terminal.h"
#include "interface/user_interface_automation.h"
#include "interface/user_interface_controller.h"
#include "main/console.h"
#include "main/levels.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/object_placement.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "shaders/shader_definitions.h"
#include "structures/structure_bsp_definitions.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: script flags belong to the loaded scenario. */
#include "cache/cache_file_tag_blocks.h"
#endif
#include "units/unit_action_system.h"
#include "units/units.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\hs\\hs_library_external.cpp"

/* ---------- macros */

/* The asserts of this file use it on c_flags. */
#undef TEST_FLAG
#define TEST_FLAG(flags, bit) ((flags).test(bit))

/* ---------- types */

struct s_automation_mode_name
{
	e_user_interface_automation_mode mode;
	char const *name;
};

/* ---------- prototypes */

bool hs_trigger_volume_test_objects(short trigger_volume_index, long object_list_index, bool and);
static void hs_object_iterate_names_containing(char const *name_string, void (*iterator)(short));
static void hs_object_orient(long object_index, short flag_index, bool set_position, bool set_facing);
void hs_objects_predict(long object_list_index, bool low_detail);

/* ---------- code */

bool hs_not(bool value)
{
	return !value;
}

real hs_pin(real value, real min, real max)
{
	return PIN(value, min, max);
}

void hs_print(char const *string)
{
#ifdef OPENH2_NATIVE
	/* port: pass script text to the terminal as a literal string. */
	if (string)
		terminal_printf(global_real_argb_green, "%s", string);
#else
	terminal_printf(global_real_argb_green, string);
#endif
}

long hs_players(void)
{
	long object_list_index = object_list_new();
	long player_index;

	for (player_index = data_next_index(player_data, NONE);
		player_index != NONE;
		player_index = data_next_index(player_data, player_index))
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE)
		{
			object_list_add(object_list_index, player->unit_index);
		}
	}

	return object_list_index;
}

void hs_teleport_players_not_in_trigger_volume(short trigger_volume_index, short flag_index)
{
	long player_index;

	for (player_index = data_next_index(player_data, NONE);
		player_index != NONE;
		player_index = data_next_index(player_data, player_index))
	{
		player_datum *player = player_get(player_index);

		if (player->unit_index != NONE && !scenario_trigger_volume_test_object(trigger_volume_index, player->unit_index))
		{
			hs_object_teleport(player->unit_index, flag_index);
		}
	}
}

bool hs_trigger_volume_test_objects_all(short trigger_volume_index, long object_list_index)
{
	return hs_trigger_volume_test_objects(trigger_volume_index, object_list_index, true);
}

bool hs_trigger_volume_test_objects_any(short trigger_volume_index, long object_list_index)
{
	return hs_trigger_volume_test_objects(trigger_volume_index, object_list_index, false);
}

bool hs_trigger_volume_test_objects(short trigger_volume_index, long object_list_index, bool and)
{
	long reference_index;
	long object_index;
	bool test = and;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		if (scenario_trigger_volume_test_object(trigger_volume_index, object_index))
		{
			if (!and)
			{
				test = true;
				break;
			}
		}
		else if (and)
		{
			test = false;
			break;
		}
	}

#ifdef DEBUG
	BIT_VECTOR_SET_FLAG(hs_debug_data.activated_trigger_volumes, trigger_volume_index, test);
#endif

	return test;
}

bool hs_unit_can_see_object(long unit_index, long object_index, real degrees)
{
	bool visible = false;

	if (object_index != NONE)
	{
		real_point3d target_point;
#ifdef OPENH2_NATIVE
		/* port: both the viewer and its target must still exist. */
		if (!unit_try_and_get(unit_index) || !object_try_and_get(object_index))
			return false;
#endif

		if (unit_try_and_get(object_index))
		{
			unit_get_head_position(object_index, &target_point);
		}
		else
		{
			target_point = object_get(object_index)->object.bounding_sphere_center;
		}

		visible = unit_can_see_point(unit_index, &target_point, degrees * k_degrees_to_radians);
	}

	return visible;
}

bool hs_objects_can_see_object(long object_list_index, long object_index, real degrees)
{
	long reference_index;
	long unit_index;
	bool visible = false;

	for (unit_index = object_list_get_first(object_list_index, &reference_index);
		unit_index != NONE;
		unit_index = object_list_get_next(object_list_index, &reference_index))
	{
		if (unit_try_and_get(unit_index) && hs_unit_can_see_object(unit_index, object_index, degrees))
		{
			visible = true;
			break;
		}
	}

	return visible;
}

#ifdef OPENH2_NATIVE
/* port: check both the script index and the owning map before resolving a flag. */
static bool hs_cutscene_flag_valid(short index)
{
	scenario const *definition = global_scenario_get();
	return definition && VALID_INDEX(index, definition->cutscene_flags.count) &&
		cache_file_tag_block_valid<scenario_cutscene_flag>(definition->cutscene_flags);
}
#endif

bool hs_unit_can_see_flag(long unit_index, short flag_index, real degrees)
{
	bool visible = false;

#ifdef OPENH2_NATIVE
	/* port: preserve the existing result for an unavailable flag. */
	if (hs_cutscene_flag_valid(flag_index) && unit_try_and_get(unit_index))
#else
	if (flag_index >= 0 && flag_index < global_scenario_get()->cutscene_flags.count)
#endif
	{
		visible = unit_can_see_point(
			unit_index,
			&TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag)->position,
			degrees * k_degrees_to_radians);
	}

	return visible;
}

bool hs_objects_can_see_flag(long object_list_index, short flag_index, real degrees)
{
	long reference_index;
	long unit_index;
	bool visible = false;

	for (unit_index = object_list_get_first(object_list_index, &reference_index);
		unit_index != NONE;
		unit_index = object_list_get_next(object_list_index, &reference_index))
	{
		if (unit_try_and_get(unit_index) && hs_unit_can_see_flag(unit_index, flag_index, degrees))
		{
			visible = true;
			break;
		}
	}

	return visible;
}

real hs_objects_distance_to_object(long object_list_index, long target_object_index)
{
	real minimum_distance = k_real_max;

	if (target_object_index != NONE)
	{
		long reference_index;
		long object_index;
		real_point3d target_object_origin;

		object_get_origin(target_object_index, &target_object_origin);

		for (object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			real_point3d object_origin;
			real distance;

			object_get_origin(object_index, &object_origin);
			distance = distance3d(&target_object_origin, &object_origin);
			minimum_distance = MIN(minimum_distance, distance);
		}
	}

	if (minimum_distance == k_real_max)
	{
		minimum_distance = -1.0f;
	}

	return minimum_distance;
}

real hs_objects_distance_to_flag(long object_list_index, short flag_index)
{
	real minimum_distance = k_real_max;

#ifdef OPENH2_NATIVE
	/* port: preserve the existing result for an unavailable flag. */
	if (hs_cutscene_flag_valid(flag_index))
#else
	if (flag_index >= 0 && flag_index < global_scenario_get()->cutscene_flags.count)
#endif
	{
		real_point3d const *flag_position = &TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag)->position;
		long reference_index;
		long object_index;

		for (object_index = object_list_get_first(object_list_index, &reference_index);
			object_index != NONE;
			object_index = object_list_get_next(object_list_index, &reference_index))
		{
			real_point3d object_origin;
			real distance;

			object_get_origin(object_index, &object_origin);
			distance = distance3d(flag_position, &object_origin);
			minimum_distance = MIN(minimum_distance, distance);
		}
	}

	if (minimum_distance == k_real_max)
	{
		minimum_distance = -1.0f;
	}

	return minimum_distance;
}

void hs_object_create(short object_name_index)
{
	if (object_name_index != NONE)
	{
		object_new_by_name(object_name_index, false);
	}
}

void hs_object_create_clone(short object_name_index)
{
	if (object_name_index != NONE)
	{
		object_new_by_name(object_name_index, true);
	}
}

void hs_object_create_anew(short object_name_index)
{
	if (object_name_index != NONE)
	{
		long old_object_index = object_index_from_name_index(object_name_index);

		if (old_object_index != NONE)
		{
			hs_object_destroy(old_object_index);
		}

		hs_object_create(object_name_index);
	}
}

void hs_object_destroy(long object_index)
{
	if (object_index != NONE)
	{
		if (!object_is_or_contains_player(object_index))
		{
			object_delete(object_index);
		}
		else
		{
			error(_error_silent, "### ERROR a script tried to delete the player (or the horse he rode in on, or his six-shooter)");
		}
	}
}

void hs_object_destroy_by_name(short object_name_index)
{
	if (object_name_index != NONE)
	{
		long object_index = object_index_from_name_index(object_name_index);

		if (object_index != NONE)
		{
			hs_object_destroy(object_index);
		}
	}
}

void hs_object_destroy_all(void)
{
	hs_object_destroy_all_type_mask(_object_mask_all);
}

void hs_object_destroy_all_type_mask(long mask)
{
	if (TEST_BIT(mask, _object_type_vehicle))
	{
		c_data_iterator<player_datum> player_iterator;

		player_iterator.begin(player_data);

		while (player_iterator.next())
		{
			player_datum *player = player_iterator.get_datum();

			if (player->unit_index != NONE && object_get_ultimate_parent(player->unit_index) != player->unit_index)
			{
				unit_action_submit(player->unit_index, _unit_action_vehicle_exit_immediate);
			}
		}
	}

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(mask, 0);

		while (iterator.next())
		{
			object_datum *object = iterator.get_datum();

			if (object->object.parent_object_index == NONE && !object_is_or_contains_player(iterator.get_index()))
			{
				object_delete(iterator.get_index());
			}
		}
	}
}

void hs_object_hide(long object_index, bool hide)
{
	if (object_index != NONE)
	{
		object_set_hidden(object_index, hide);
	}
}

void hs_object_set_shadowless(long object_index, bool shadowless)
{
	if (object_index != NONE)
	{
		object_set_shadowless(object_index, shadowless);
	}
}

void hs_object_create_containing(char const *name_string)
{
	hs_object_iterate_names_containing(name_string, hs_object_create);
}

static void hs_object_iterate_names_containing(char const *name_string, void (*iterator)(short))
{
	short object_name_index;
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 462, iterator);

	for (object_name_index = 0; object_name_index < scenario->object_names.count; object_name_index++)
	{
		scenario_object_name *object_name = TAG_BLOCK_GET_ELEMENT(&scenario->object_names, object_name_index, scenario_object_name);

		if (strstr(object_name->name, name_string))
		{
			iterator(object_name_index);
		}
	}
}

void hs_object_create_clone_containing(char const *name_string)
{
	hs_object_iterate_names_containing(name_string, hs_object_create_clone);
}

void hs_object_create_anew_containing(char const *name_string)
{
	hs_object_iterate_names_containing(name_string, hs_object_create_anew);
}

void hs_object_destroy_containing(char const *name_string)
{
	hs_object_iterate_names_containing(name_string, hs_object_destroy_by_name);
}

void hs_object_teleport(long object_index, short flag_index)
{
	hs_object_orient(object_index, flag_index, true, true);
}

static void hs_object_orient(long object_index, short flag_index, bool set_position, bool set_facing)
{
	if (object_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: validate the destination before detaching the object. */
		if (!hs_cutscene_flag_valid(flag_index) || !object_try_and_get(object_index))
			return;
#endif
		object_datum *object = object_get(object_index);
		scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
		unit_datum *unit = NULL;
		real_vector3d forward;
		real_vector3d up_vector;
		real_vector3d relative_forward;

		match_assert_valid_real_point3d(THIS_FILE, 523, &flag->position);

		if (set_position)
		{
			if (object->object.parent_object_index != NONE)
			{
				object_stop_having_parent(object_index);
			}
			else if (object->object.flags.test(_object_in_limbo_bit))
			{
				object_set_in_limbo(object_index, false);
			}

			match_assert(THIS_FILE, 543, object->object.parent_object_index==NONE);
			match_assert(THIS_FILE, 544, !TEST_FLAG(object->object.flags, _object_in_limbo_bit));
		}

		vector3d_from_euler_angles2d(&forward, &flag->facing);
		generate_up_vector3d(&forward, &up_vector);
		object_reset(object_index);
		object_placement_reset_from_teleport(object_index);
		unit = unit_try_and_get(object_index);

		if (unit)
		{
			long player_index = player_index_from_unit_index(object_index);

			if (unit->object.parent_object_index != NONE)
			{
				real_matrix4x3 inverted_matrix;

				matrix4x3_inverse(object_get_node_matrix(unit->object.parent_object_index, unit->object.parent_node_index), &inverted_matrix);
				matrix4x3_transform_normal(&inverted_matrix, &forward, &relative_forward);
			}
			else
			{
				relative_forward = forward;
			}

			if (set_facing)
			{
				unit->unit.desired_facing_vector = forward;
				unit->unit.desired_aiming_vector = forward;
				unit->unit.desired_looking_vector = forward;
			}

			if (player_index != NONE)
			{
				if (set_position)
				{
					player_teleport(player_index, NONE, &flag->position);
					set_position = false;
				}

				if (set_facing)
				{
					player_datum *player = player_get(player_index);

					if (player->user_index != NONE)
					{
						player_control_set_facing(player->user_index, &relative_forward);
					}
				}
			}
		}

		object_set_position(
			object_index,
			set_position ? &flag->position : NULL,
			set_facing ? &forward : NULL,
			set_facing ? &up_vector : NULL,
			NULL);
	}
}

void hs_object_set_facing(long object_index, short flag_index)
{
	hs_object_orient(object_index, flag_index, false, true);
}

long hs_object_list_get_element(long object_list_index, short element_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		element_index > 0 && object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index), element_index--)
	{
	}

	return object_index;
}

void hs_object_set_shield_stun_infinite(long object_index)
{
	if (object_index != NONE)
	{
		object_set_infinite_shield_stun(object_index);
	}
}

void hs_object_set_shield_stun(long object_index, real seconds)
{
	if (object_index != NONE)
	{
		object_set_shield_stun(object_index, game_seconds_to_ticks_round(seconds));
	}
}

void hs_object_set_shield(long object_index, real shield)
{
	if (object_index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: a script may resume after the target has been removed. */
		object_datum *object = object_try_and_get(object_index);
		if (!object)
			return;
#else
		object_datum *object = object_get(object_index);
#endif

		shield = PIN(shield, 0.0f, 1.0f);
		object->object.shield_vitality = shield * object->object.maximum_shield_vitality;
	}
}

void hs_object_set_permutation(long object_index, string_id region_name_id, string_id permutation_name_id)
{
	if (object_index != NONE)
	{
		object_set_region_permutation_direct(object_index, region_name_id, permutation_name_id);
	}
}

void hs_object_set_region_state(long object_index, string_id region_name_id, short model_state)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		struct object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			long region_index = model_find_region_by_name(object_definition->object.model.index, region_name_id);

			object_set_model_state(object_index, region_index, model_state, true);
		}
	}
}

void hs_objects_predict(long object_list_index, bool low_detail)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		if (low_detail)
		{
			object_predict_low(object_index);
		}
		else
		{
			object_predict_all(object_index);
		}
	}
}

void hs_objects_predict_old(long object_list_index)
{
	hs_objects_predict_high(object_list_index);
}

void hs_objects_predict_high(long object_list_index)
{
	hs_objects_predict(object_list_index, false);
}

void hs_objects_predict_low(long object_list_index)
{
	hs_objects_predict(object_list_index, true);
}

void hs_position_predict(real x, real y, real z)
{
	structure_bsp *structure = global_structure_bsp_get();
	real_point3d position;
	location location;

	set_real_point3d(&position, x, y, z);
	scenario_location_from_point(&location, &position);

	if (location.cluster_index >= 0 && location.cluster_index < structure->clusters.count)
	{
		structure_cluster *cluster = TAG_BLOCK_GET_ELEMENT(&structure->clusters, location.cluster_index, structure_cluster);

		if (geometry_cache_debug_options.block_warning)
		{
			console_printf("predict %.2f, %.2f, %.2f", x, y, z);
		}

		predicted_resources_precache_low(&cluster->predicted_resources);
	}
	else
	{
		error(_error_silent, "### ERROR a script tried precache an invalid cluster (%d) position (%.2f, %.2f, %.2f)", location.cluster_index, x, y, z);
	}
}

void hs_shader_predict(long shader_index)
{
	if (shader_index != NONE)
	{
		s_shader_definition *shader = (s_shader_definition *)tag_get(SHADER_DEFINITION_TAG, shader_index);

		predicted_resources_precache_all(&shader->predicted_resources);
	}
}

void hs_bitmap_predict(long bitmap_group_index)
{
	if (bitmap_group_index != NONE)
	{
		bitmap_group *group = bitmap_group_get(bitmap_group_index);
		long bitmap_index;

		for (bitmap_index = 0; bitmap_index < group->bitmaps.count; bitmap_index++)
		{
			bitmap_data *bitmap = TAG_BLOCK_GET_ELEMENT(&group->bitmaps, bitmap_index, bitmap_data);

			texture_cache_bitmap_precache(bitmap, 0.0f);
		}
	}
}

void hs_objects_delete_by_definition(long definition_index)
{
	c_object_iterator<object_datum> iterator;

	iterator.begin(_object_mask_all, 0);

	while (iterator.next())
	{
		object_datum *object = iterator.get_datum();

		if (object->definition_index == definition_index)
		{
			object_delete(iterator.get_index());
		}
	}

	objects_memory_compact();
}

void hs_effect_new(long definition_index, short flag_index)
{
#ifdef OPENH2_NATIVE
	/* port: ignore a request without a valid location. */
	if (!hs_cutscene_flag_valid(flag_index))
		return;
#endif
	scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
	real_vector3d direction;

	vector3d_from_euler_angles2d(&direction, &flag->facing);
	effect_new_from_point_vector(definition_index, &flag->position, &direction, global_up3d, _match_all_markers, _effect_deterministic);
}

void hs_effect_new_from_object_marker(long definition_index, long object_index, string_id marker_id)
{
	if (definition_index != NONE && object_index != NONE)
	{
		object_marker marker;

		if (object_get_markers_by_string_id(object_index, marker_id, &marker, 1))
		{
			effect_new_attached_from_marker_name(definition_index, NULL, object_index, NONE, marker_id, 1.0f, 1.0f, NULL, NULL);
		}
#ifdef DEBUG
		else
		{
			object_datum *object = object_get(object_index);
			tag_block *object_names = &global_scenario_get()->object_names;
			scenario_object_name *object_name = PIN(object->object.name_index, 0, object_names->count - 1) == object->object.name_index ?
				TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->object_names, object->object.name_index, scenario_object_name) : NULL;

			error(
				_error_silent,
				"### ERROR object %s(%s) does not have marker '%s'",
				tag_name_strip_path(tag_get_name(object->definition_index)),
				object_name ? object_name->name : "",
				string_id_get_string_const(marker_id));
		}
#endif
	}
}

void hs_damage_new(long definition_index, short flag_index)
{
#ifdef OPENH2_NATIVE
	/* port: ignore a request without a valid location. */
	if (!hs_cutscene_flag_valid(flag_index))
		return;
#endif
	if (!game_is_predicted())
	{
		scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
		s_damage_data damage;

		damage_data_new(&damage, definition_index);
		damage.epicenter = flag->position;
		damage.origin = damage.epicenter;
		scenario_location_from_point(&damage.location, &flag->position);
		area_of_effect_cause_damage(&damage, NONE);
	}
}

void hs_damage_object_list(long definition_index, long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		hs_damage_object(definition_index, object_index);
	}
}

void hs_damage_object(long definition_index, long object_index)
{
	if (!game_is_predicted() && object_index != NONE)
	{
		s_damage_data damage;

		damage_data_new(&damage, definition_index);
		object_get_origin(object_index, &damage.origin);
		damage.epicenter = damage.origin;
		scenario_location_from_point(&damage.location, &damage.origin);
		object_cause_damage_simple(&damage, object_index);
	}
}

void hs_damage_players(long definition_index)
{
	if (!game_is_predicted())
	{
		long user_index;

		for (user_index = players_first_active_user(); user_index != NONE; user_index = players_next_active_user(user_index))
		{
			long unit_index = players_user_is_active(user_index) ? player_get(player_index_from_user_index(user_index))->unit_index : NONE;

			if (unit_index != NONE)
			{
				s_damage_data damage;

				damage_data_new(&damage, definition_index);
				object_get_origin(unit_index, &damage.origin);
				damage.epicenter = damage.origin;
				scenario_location_from_point(&damage.location, &damage.origin);
				object_cause_damage_simple(&damage, unit_index);
			}
		}
	}
}

void hs_map_info(void)
{
	if (global_scenario_index != NONE)
	{
		short structure_bsp_index = global_structure_bsp_index_get();

		console_printf("map: '%s'", tag_get_name(global_scenario_index));

		if (structure_bsp_index != NONE)
		{
			scenario_structure_bsp_reference *structure_bsp_reference = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->structure_bsp_references, structure_bsp_index, scenario_structure_bsp_reference);

			console_printf("bsp: #%d ('%s')", structure_bsp_index, tag_get_name(structure_bsp_reference->structure_bsp.index));
		}
		else
		{
			console_printf("no bsp loaded");
		}
	}
	else
	{
		console_printf("no map loaded");
	}
}

void hs_user_interface_set_automation_mode(char const *mode_string)
{
	bool found = false;
	s_automation_mode_name modes[] =
	{
		{ _automation_mode_none, "none" },
		{ _automation_mode_campaign_single_player, "campaign_single_player" },
		{ _automation_mode_splitscreen_multiplayer, "splitscreen_multiplayer" },
		{ _automation_mode_system_link_auto, "system_link_auto" },
		{ _automation_mode_system_link_auto_host, "system_link_auto_host" },
		{ _automation_mode_system_link_auto_join, "system_link_auto_join" },
		{ _automation_mode_system_link_manual, "system_link_manual" },
		{ _automation_mode_xbox_live_auto, "xbox_live_auto" },
		{ _automation_mode_xbox_live_auto_host, "xbox_live_auto_host" },
		{ _automation_mode_xbox_live_auto_join, "xbox_live_auto_join" },
		{ _automation_mode_xbox_live_manual, "xbox_live_manual" },
		{ _automation_mode_matchmaking, "matchmaking" }
	};

	for (long mode_index = 0; !found && mode_index < NUMBEROF(modes); mode_index++)
	{
		s_automation_mode_name *mode = &modes[mode_index];

		if (!strcmp(mode->name, mode_string))
		{
			user_interface_set_automation_mode(mode->mode);
			console_printf("mode %s set", mode->name);
			found = true;
		}
	}

	if (!found)
	{
		console_printf("unknown automation mode, valid modes:");

		for (long mode_index = 0; mode_index < NUMBEROF(modes); mode_index++)
		{
			s_automation_mode_name *mode = &modes[mode_index];

			console_printf("  %s", mode->name);
		}
	}
}

long hs_user_interface_controller_get_last_level_played(short controller)
{
	e_map_id map_id = user_interface_controller_get_last_campaign_level((e_controller_index)controller);

	return map_id;
}
