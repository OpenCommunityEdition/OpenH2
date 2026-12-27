/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "effects/effects.h"
#include "game/player_control.h"
#include "game/players.h"
#include "hs/hs.h"
#include "hs/hs_library_external.h"
#include "hs/hs_runtime.h"
#include "hs/object_lists.h"
#include "interface/terminal.h"
#include "main/console.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "models/models.h"
#include "models/render_models.h"
#include "objects/damage.h"
#include "objects/object_definitions.h"
#include "objects/objects.h"
#include "scenario/scenario.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "units/unit_action_system.h"
#include "units/units.h"

#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\hs\\hs_library_external.cpp"

/* ---------- prototypes */

bool hs_trigger_volume_test_objects(short trigger_volume_index, long object_list_index, bool and);
static void hs_object_iterate_names_containing(char const *name_string, void (*iterator)(short));
static void hs_object_orient(long object_index, short flag_index, bool position, bool facing);
static real *hs_sound_get_gain_reference(char const *tag_name);

/* ---------- code */

bool hs_not(bool value)
{
	return !value;
}

void hs_print(char const *string)
{
	terminal_printf(global_real_argb_green, string);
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

		if (unit_try_and_get(object_index))
		{
			unit_get_head_position(object_index, &target_point);
		}
		else
		{
			target_point = object_get(object_index)->object.bounding_sphere_center;
		}

		visible = unit_can_see_point(unit_index, &target_point, degrees * (_pi / 180.0f));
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

bool hs_unit_can_see_flag(long unit_index, short flag_index, real degrees)
{
	bool visible = false;

	if (flag_index >= 0 && flag_index < global_scenario_get()->cutscene_flags.count)
	{
		visible = unit_can_see_point(
			unit_index,
			&TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag)->position,
			degrees * (_pi / 180.0f));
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
	real minimum_distance = REAL_MAX;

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

	if (minimum_distance == REAL_MAX)
	{
		minimum_distance = -1.0f;
	}

	return minimum_distance;
}

real hs_objects_distance_to_flag(long object_list_index, short flag_index)
{
	real minimum_distance = REAL_MAX;

	if (flag_index >= 0 && flag_index < global_scenario_get()->cutscene_flags.count)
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

	if (minimum_distance == REAL_MAX)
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
	{
		c_data_iterator<player_datum> iterator;

		iterator.begin(player_data);

		while (iterator.next())
		{
			player_datum *player = iterator.get_datum();

			if (player->unit_index != NONE && object_get_ultimate_parent(player->unit_index) != player->unit_index)
			{
				unit_action_submit(player->unit_index, _unit_action_vehicle_exit_immediate);
			}
		}
	}

	{
		c_object_iterator<object_datum> iterator;

		iterator.begin(_object_mask_all, 0);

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

void hs_object_create_containing(char const *name_string)
{
	hs_object_iterate_names_containing(name_string, hs_object_create);
}

static void hs_object_iterate_names_containing(char const *name_string, void (*iterator)(short))
{
	short object_name_index;
	scenario *scenario = global_scenario_get();

	match_assert(THIS_FILE, 410, iterator);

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

static void hs_object_orient(long object_index, short flag_index, bool position, bool facing)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
		unit_datum *unit = NULL;
		player_datum *player = NULL;
		real_vector3d forward;
		real_vector3d relative_forward;

		match_assert_valid_real_point3d(THIS_FILE, 471, &flag->position);

		if (position && object->object.parent_object_index != NONE)
		{
			if (unit_try_and_get(object_index))
			{
				unit_action_submit(object_index, _unit_action_vehicle_exit_immediate);
			}
			else
			{
				object_detach(object_index);
			}
		}

		vector3d_from_euler_angles2d(&forward, &flag->facing);
		match_assert_valid_real_normal3d(THIS_FILE, 495, &forward);
		object_reset(object_index);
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

			if (facing)
			{
				unit->unit.desired_facing_vector = forward;
				unit->unit.desired_aiming_vector = forward;
				unit->unit.desired_looking_vector = forward;
			}

			if (player_index != NONE)
			{
				player = player_get(player_index);

				if (position)
				{
					player_teleport(player_index, NONE, &flag->position);
				}

				if (facing && player->user_index != NONE)
				{
					player_control_set_facing(player->user_index, &relative_forward);
				}
			}
		}

		object_set_position(
			object_index,
			(position && !player) ? &flag->position : NULL,
			(facing && !player) ? &forward : NULL,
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

void hs_object_set_shield(long object_index, real shield)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);

		shield = PIN(shield, 0.0f, 1.0f);
		object->object.shield_vitality = shield * object->object.maximum_shield_vitality;
	}
}

void hs_object_set_permutation(long object_index, char const *region_name, char const *permutation_name)
{
	if (object_index != NONE)
	{
		object_set_region_permutation_direct(object_index, string_id_exists(region_name), string_id_exists(permutation_name));
	}
}

void hs_object_set_region_state(long object_index, char const *region_name, short model_state)
{
	if (object_index != NONE)
	{
		object_datum *object = object_get(object_index);
		object_definition *object_definition = (struct object_definition *)tag_get(OBJECT_DEFINITION_TAG, object->definition_index);

		if (object_definition->object.model.index != NONE)
		{
			long region_index = model_find_region_by_name(object_definition->object.model.index, string_id_exists(region_name));

			object_set_model_state(object_index, region_index, model_state);
		}
	}
}

void hs_objects_predict(long object_list_index)
{
	long reference_index;
	long object_index;

	for (object_index = object_list_get_first(object_list_index, &reference_index);
		object_index != NONE;
		object_index = object_list_get_next(object_list_index, &reference_index))
	{
		object_predict(object_index);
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
	scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
	real_vector3d direction;

	vector3d_from_euler_angles2d(&direction, &flag->facing);
	effect_new_unattached_from_markers(definition_index, NONE, global_zero_vector3d, 1, NULL, &flag->position, &direction, 1.0f, 1.0f, NULL, NULL, true);
}

void hs_effect_new_from_object_marker(long definition_index, long object_index, char const *marker_name)
{
	if (definition_index != NONE && object_index != NONE)
	{
		object_marker marker;

		if (object_get_markers_by_name(object_index, marker_name, &marker, 1))
		{
			string_id marker_id = string_id_exists(marker_name);

			effect_new_attached_from_markers(
				definition_index,
				NONE,
				object_index,
				marker.node_index,
				1,
				&marker_id,
				&marker.matrix.position,
				&marker.matrix.forward,
				1.0f,
				1.0f,
				NULL,
				NULL);
		}
	}
}

void hs_damage_new(long definition_index, short flag_index)
{
	scenario_cutscene_flag *flag = TAG_BLOCK_GET_ELEMENT(&global_scenario_get()->cutscene_flags, flag_index, scenario_cutscene_flag);
	damage_data damage;

	damage_data_new(&damage, definition_index);
	damage.epicenter = flag->position;
	damage.origin = damage.epicenter;
	scenario_location_from_point(&damage.location, &flag->position);
	area_of_effect_cause_damage(&damage, NONE);
}

void hs_damage_object(long definition_index, long object_index)
{
	if (object_index != NONE)
	{
		damage_data damage;

		damage_data_new(&damage, definition_index);
		object_get_origin(object_index, &damage.origin);
		damage.epicenter = damage.origin;
		scenario_location_from_point(&damage.location, &damage.origin);
		object_cause_damage_simple(&damage, object_index);
	}
}

real hs_sound_get_gain(char const *tag_name)
{
	real *gain_reference = hs_sound_get_gain_reference(tag_name);

	return gain_reference ? *gain_reference : 0.0f;
}

static real *hs_sound_get_gain_reference(char const *tag_name)
{
	long tag_index = tag_loaded(SOUND_DEFINITION_TAG, tag_name);

	if (tag_index != NONE)
	{
		return &sound_definition_get(tag_index)->gain;
	}

	tag_index = tag_loaded(LOOPING_SOUND_DEFINITION_TAG, tag_name);

	if (tag_index != NONE)
	{
		looping_sound_definition *looping_sound = looping_sound_definition_get(tag_index);

		if (looping_sound->tracks.count > 0)
		{
			return &TAG_BLOCK_GET_ELEMENT(&looping_sound->tracks, 0, looping_sound_track)->gain;
		}
	}

	console_printf("the sound '%s' does not exist", tag_name);

	return NULL;
}

void hs_sound_set_gain(char const *tag_name, real gain)
{
	real *gain_reference = hs_sound_get_gain_reference(tag_name);

	if (gain_reference)
	{
		*gain_reference = gain;
	}
}
