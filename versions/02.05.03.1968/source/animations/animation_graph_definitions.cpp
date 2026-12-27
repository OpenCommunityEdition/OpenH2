/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_graph_definitions.h"
#include "animations/animation_navigator.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/model_animation_definitions.h"
#include "models/model_animations.h"
#include "models/models.h"
#include "models/render_model_definitions.h"
#include "models/render_models.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "tag_files/tag_import_definitions.h"
#endif

#include <limits.h>
#include <math.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\animations\\animation_graph_definitions.cpp"

/* ---------- macros */

#define ANIMATION2_FIND_NAME(reference, list, block, type, name, begin_index) \
	(reference).internal_use_the_macros_instead_of_this_function_to_find_name(list, true, block, sizeof(type), 0, name, begin_index)

#define TAG_BLOCK_GET_FIRST_ELEMENT(block, type) \
	((unsigned long)(block)->count == 0 ? NULL : TAG_BLOCK_GET_ELEMENT(block, 0, type))

#define animation_get_default_data(animation) ((animation)->default_data.address)

#define TEST_NODE_FLAG(flags, node_index) (BIT_VECTOR_TEST_FLAG(flags, node_index))

/* ---------- tag definitions */

#ifdef TAG_BUILD

TAG_FLAGS(animation2_blend_flags, NUMBER_OF_IMPULSE_BLEND_FLAGS)
{
	"_impulse_blend_referenced_once_flag"
};

/* commas are missing in the next two lists, so that names are joined */
TAG_ENUM(animation2_impulse_child_type_enum, 4)
{
	"_impulse_child_invalid_type"
	"_impulse_child_animation_type",
	"_impulse_child_aim_type",
	"_impulse_child_blend_type"
	"_impulse_child_suspension_type",
	NULL
};

TAG_ENUM(animation2_impulse_animation_type_enum, 4)
{
	"_impulse_animation_invalid_type"
	"_impulse_animation_weaponless_type  (index)",
	"_impulse_animation_weapontype_type  (list index)",
	"_impulse_animation_weaponclass_type (list index)",
	NULL
};

TAG_FLAGS(animation2_impulse_flags, NUMBER_OF_IMPULSE_FLAGS)
{
	"_impulse_function_extension_flag",
	"_impulse_modeless_flag",
	"_impulse_parallel_impulse_flag",
	"_impulse_interuptable_flag",
	"_impulse_overlay_scale_flag"
};

TAG_FLAGS(animation2_transition_flags, NUMBER_OF_TRANSITION_FLAGS)
{
	"_transition_mode_same_as_source_flag",
	"_transition_is_interpolation_flag"
};

TAG_FLAGS(animation2_state_flags, 0)
{
	"state_forwarding_loop_test_bit"
};

TAG_FLAGS(animation2_rig_flags, NUMBER_OF_RIG_FLAGS)
{
	"weapon class list is range",
	"weapon type list is range",
	"mode list is range",
	"force no compression"
};

TAG_BLOCK(animation2_weapon_type_block, LONG_MAX, sizeof(c_animation2_weapon_type_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_string_id, "class_name" },
	{ _field_string_id, "m_default_mode_name" },
	FIELD_TERMINATOR
};

TAG_STRUCT(animation2_ik_point_struct, 'a2ik', "", sizeof(s_animation2_ik_point_definition))
{
	{ _field_string_id, "marker_name" },
	{ _field_string_id, "attached_to_marker_name" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_ik_point_block, LONG_MAX, sizeof(s_animation2_ik_point_definition), NULL, NULL, NULL)
{
	{ _field_struct, "", &animation2_ik_point_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_weapon_class_block, LONG_MAX, sizeof(c_animation2_weapon_class_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_struct, "attachment point", &animation2_ik_point_struct },
	{ _field_block, "ik points", &animation2_ik_point_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_rename_block, LONG_MAX, sizeof(s_animation2_rename_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "new_filename" },
	{ _field_string_id, "old_filename" },
	FIELD_TERMINATOR
};

TAG_BLOCK(indexing_list_element_block, LONG_MAX, sizeof(long), NULL, NULL, NULL)
{
	{ _field_long_integer, "value" },
	FIELD_TERMINATOR
};

TAG_STRUCT(indexing_list_struct, 'a2il', "", sizeof(c_indexing_list_definition))
{
	{ _field_block, "elements", &indexing_list_element_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(indexing_list_block, LONG_MAX, sizeof(c_indexing_list_definition), NULL, NULL, NULL)
{
	{ _field_struct, "", &indexing_list_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_blend_screen_block, LONG_MAX, sizeof(animation_aiming_screen_bounds), NULL, NULL, NULL)
{
	{ _field_struct, "", &animation_aiming_screen_struct },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_blend_weight_block, LONG_MAX, sizeof(c_animation2_blend_weight_definition), NULL, NULL, NULL)
{
	{ _field_long_integer, "blend value" },
	{ _field_real, "blend weight0" },
	{ _field_real, "blend weight1" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_suspension_animation_block, LONG_MAX, sizeof(c_animation2_suspension_definition), NULL, NULL, NULL)
{
	{ _field_short_integer, "mass point index" },
	{ _field_short_block_index, "animation^", &animation_block },
	{ _field_real, "full extension ground_depth" },
	{ _field_real, "full compression ground_depth" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_impulse_block, LONG_MAX, sizeof(c_animation2_impulse_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_word_flags, "flags", &animation2_impulse_flags },
	{ _field_char_integer, "type_child", &animation2_impulse_child_type_enum },
	{ _field_char_integer, "type_animation", &animation2_impulse_animation_type_enum },
	{ _field_real, "interpolation" },
	{ _field_struct, "child/animation list", &indexing_list_struct },
	{ _field_long_integer, "abstract index or list (blend\\aim)" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_transition_block, LONG_MAX, sizeof(c_animation2_transition_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "destination_state_name" },
	{ _field_string_id, "destination_mode_name" },
	{ _field_real, "default_interpolation" },
	{ _field_long_flags, "flags", &animation2_transition_flags },
	{ _field_long_integer, "impulse default index" },
	{ _field_long_integer, "impulse list index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_state_block, LONG_MAX, sizeof(c_animation2_state_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_long_flags, "flags", &animation2_state_flags },
	{ _field_long_integer, "transition_hub_index" },
	{ _field_long_integer, "transition_list_index" },
	{ _field_long_integer, "impulse default index" },
	{ _field_long_integer, "impulse list index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_mode_block, LONG_MAX, sizeof(c_animation2_mode_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name" },
	{ _field_struct, "weapon_type_list", &indexing_list_struct },
	{ _field_struct, "weapon_class_list", &indexing_list_struct },
	{ _field_struct, "states_list", &indexing_list_struct },
	{ _field_struct, "parallel_impulse_list", &indexing_list_struct },
	{ _field_struct, "fulltime parallel_impulse_list", &indexing_list_struct },
	{ _field_string_id, "parent name" },
	FIELD_PAD(4),
	{ _field_string_id, "default_weapon_type_name" },
	{ _field_real, "default_interpolation" },
	{ _field_block, "ik_points", &animation2_ik_point_block },
	{ _field_long_integer, "x-axis acceleration impulse index" },
	{ _field_long_integer, "y-axis acceleration impulse index" },
	{ _field_long_integer, "z-axis acceleration impulse index" },
	{ _field_long_integer, "talking impulse index" },
	FIELD_TERMINATOR
};

TAG_BLOCK(animation2_rig_block, LONG_MAX, sizeof(c_animation2_rig_definition), NULL, NULL, NULL)
{
	{ _field_long_flags, "flags", &animation2_rig_flags },
	{ _field_string_id, "default_mode_name" },
	{ _field_real, "default_interpolation" },
	{ _field_block, "sound_references", &animation_graph_sound_reference_block },
	{ _field_long_integer, "m_rig_parent_index" },
	{ _field_struct, "mode_list*", &indexing_list_struct },
	{ _field_struct, "weapon_type_list*", &indexing_list_struct },
	{ _field_struct, "weapon_class_list*", &indexing_list_struct },
	{ _field_struct, "parallel_impulse_list*", &indexing_list_struct },
	{ _field_struct, "fulltime parallel_impulse_list*", &indexing_list_struct },
	{ _field_struct, "inherited_nodes_list*", &indexing_list_struct },
	{ _field_struct, "mirroring_nodes_list*", &indexing_list_struct },
	{ _field_block, "nodes*", &animation_graph_node_block },
	{ _field_long_integer, "nodes checksum*" },
	{ _field_block, "animations*", &animation_block },
	{ _field_block, "animation_rename_list", &animation2_rename_block },
	FIELD_TERMINATOR
};

static TAG_REFERENCE_DEFINITION(animation2_graph_parent_graph_reference, ANIMATION2_GRAPH_DEFINITION_TAG);

TAG_GROUP(animation2_graph, ANIMATION2_GRAPH_DEFINITION_TAG, 4, sizeof(c_animation2_graph_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, NULL)
{
	FIELD_PAD(16),
	{ _field_tag_reference, "parent graph", &animation2_graph_parent_graph_reference },
	FIELD_PAD(4),
	FIELD_PAD(4),
	{ _field_string_id, "default_state_name" },
	{ _field_block, "indexing_lists", &indexing_list_block },
	{ _field_block, "rigs", &animation2_rig_block },
	{ _field_block, "modes", &animation2_mode_block },
	{ _field_block, "states", &animation2_state_block },
	{ _field_block, "transitions", &animation2_transition_block },
	{ _field_block, "impulses", &animation2_impulse_block },
	{ _field_block, "blend_screens", &animation2_blend_screen_block },
	{ _field_block, "blend_weights", &animation2_blend_weight_block },
	{ _field_block, "weapon_types", &animation2_weapon_type_block },
	{ _field_block, "weapon_classes", &animation2_weapon_class_block },
	{ _field_block, "import_info*", &global_tag_import_info_block },
	{ _field_block, "suspension_data", &animation2_suspension_animation_block },
	FIELD_TERMINATOR
};

#endif

/* ---------- code */

#ifdef TAG_BUILD

bool c_animation2_graph_definition::impulse_add_impulse(long impulse_index, string_id name, char type_animation)
{
	bool result = false;

	if (impulse_find_impulse(impulse_index, name) == NONE)
	{
		c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

		match_assert(THIS_FILE, 177, impulse->m_type_child == _impulse_child_blend_type);

		long *element = impulse->m_child_list.add_element();

		*element = add_unlinked_impulse(name, _impulse_child_blend_type, type_animation);
		result = true;
	}

	return result;
}

#endif

c_indexing_reference c_animation2_graph_definition::mode_find_weapon_type(long mode_index, string_id name) const
{
	c_indexing_reference reference;

	if (mode_index != NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);

		ANIMATION2_FIND_NAME(reference, &mode->m_weapon_type_list, &m_weapon_types, c_animation2_weapon_type_definition, name, 0);
	}

	return reference;
}

c_indexing_reference c_animation2_graph_definition::mode_find_weapon_class(long mode_index, string_id name) const
{
	c_indexing_reference reference;

	if (mode_index != NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);

		ANIMATION2_FIND_NAME(reference, &mode->m_weapon_class_list, &m_weapon_classes, c_animation2_weapon_class_definition, name, 0);
	}

	return reference;
}

long c_animation2_graph_definition::rig_find_weapon_class(long rig_index, string_id name) const
{
	long result = NONE;

	if (rig_index != NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &rig->m_weapon_class_list, &m_weapon_classes, c_animation2_weapon_class_definition, name, 0);
		result = reference.get_value();
	}

	return result;
}

long c_animation2_graph_definition::rig_find_weapon_type(long rig_index, string_id name) const
{
	long result = NONE;

	if (rig_index != NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &rig->m_weapon_type_list, &m_weapon_types, c_animation2_weapon_type_definition, name, 0);
		return reference.get_value();
	}

	return result;
}

long c_animation2_graph_definition::rig_find_mode(long rig_index, string_id name) const
{
	long result = NONE;

	if (rig_index != NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &rig->m_mode_list, &m_modes, c_animation2_mode_definition, name, 0);
		result = reference.get_value();
	}

	return result;
}

#ifdef TAG_BUILD

bool c_animation2_graph_definition::mode_add_weapon_class(long rig_index, long mode_index, string_id name)
{
	bool result = false;

	if (mode_find_weapon_class(mode_index, name).get_value() == NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		long weapon_class_index = rig_find_weapon_class(rig_index, name);

		if (weapon_class_index == NONE)
		{
			c_animation2_rig_definition *rig = get_rig(rig_index);

			weapon_class_index = tag_block_add_element(&m_weapon_classes);
			match_assert(THIS_FILE, 261, weapon_class_index != NONE);
			*rig->m_weapon_class_list.add_element() = weapon_class_index;

			c_animation2_weapon_class_definition *weapon_class = get_weapon_class(weapon_class_index);

			weapon_class->m_name = name;
		}

		*mode->m_weapon_class_list.add_element() = weapon_class_index;
		result = true;
	}

	return result;
}

bool c_animation2_graph_definition::mode_add_weapon_type(long rig_index, long mode_index, string_id name, string_id weapon_class_name)
{
	bool result = false;

	if (mode_find_weapon_type(mode_index, name).get_value() == NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		long weapon_type_index = rig_find_weapon_type(rig_index, name);

		if (weapon_type_index == NONE)
		{
			c_animation2_rig_definition *rig = get_rig(rig_index);

			weapon_type_index = tag_block_add_element(&m_weapon_types);
			match_assert(THIS_FILE, 298, weapon_type_index != NONE);
			*rig->m_weapon_type_list.add_element() = weapon_type_index;

			c_animation2_weapon_type_definition *weapon_type = get_weapon_type(weapon_type_index);

			weapon_type->m_name = name;
			weapon_type->m_weapon_class_name = weapon_class_name;
		}

		*mode->m_weapon_type_list.add_element() = weapon_type_index;
		result = true;
	}

	return result;
}

bool c_animation2_graph_definition::rig_add_mode(long rig_index, string_id name)
{
	bool result = false;

	if (rig_find_mode(rig_index, name) == NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		long mode_index = tag_block_add_element(&m_modes);
		c_animation2_mode_definition *mode = get_mode(mode_index);

		/* the original has an assertion here that is always true, so its text is not in the executable: this one is a guess */
		match_assert(THIS_FILE, 310, NUMBEROF(mode->m_acceleration_impulse_indices) == k_total_acceleration_impulses);
		mode->clear();
		mode->m_name = name;
		*rig->m_mode_list.add_element() = mode_index;
		result = true;
	}

	return result;
}

#endif

long c_animation2_graph_definition::state_find_impulse(long state_index, string_id impulse_name) const
{
	match_assert(THIS_FILE, 0x140, (impulse_name != _string_id_invalid) && (impulse_name != _string_id_empty_string));

	long result = NONE;

	if (state_index != NONE)
	{
		c_animation2_state_definition *state = get_state(state_index);

		match_assert(THIS_FILE, 0x146, state);

		if (impulse_name == _string_id_default)
		{
			result = state->m_default_impulse_index;
		}
		else
		{
			c_indexing_reference reference;

			ANIMATION2_FIND_NAME(reference, get_indexing_list(state->m_impulse_list_index), &m_impulses, c_animation2_impulse_definition, impulse_name, 0);
			result = reference.get_value();
		}
	}

	return result;
}

#ifdef TAG_BUILD

bool c_animation2_graph_definition::state_add_impulse(long state_index, string_id name, char type_child, char type_animation)
{
	bool result = false;

	if (state_find_impulse(state_index, name) == NONE)
	{
		c_animation2_state_definition *state = get_state(state_index);
		long impulse_index = add_unlinked_impulse(name, type_child, type_animation);

		match_assert(THIS_FILE, 366, impulse_index != NONE);

		if (name == _string_id_default)
		{
			state->m_default_impulse_index = impulse_index;
			result = true;
		}
		else
		{
			if (state->m_impulse_list_index == NONE)
			{
				state->m_impulse_list_index = tag_block_add_element(&m_indexing_lists);
			}

			c_indexing_list_definition *impulse_list = get_indexing_list(state->m_impulse_list_index);

			*impulse_list->add_element() = impulse_index;
			result = true;
		}
	}

	return result;
}

long c_animation2_graph_definition::add_unlinked_impulse(string_id name, char type_child, char type_animation)
{
	long result = tag_block_add_element(&m_impulses);
	c_animation2_impulse_definition *impulse = get_impulse(result);

	impulse->clear();
	impulse->m_name = name;
	impulse->m_type_child = type_child;
	impulse->m_type_animation = type_animation;

	return result;
}

long c_animation2_graph_definition::add_blend_screen(animation_aiming_screen_bounds const *aim_data)
{
	if (aim_data->negative_pitch_frame_count || aim_data->positive_pitch_frame_count)
	{
		match_warn(THIS_FILE, 405, (aim_data->negative_pitch_delta >= 0.0f ) && (aim_data->negative_pitch_delta <= k_2pi));
		match_warn(THIS_FILE, 406, (aim_data->positive_pitch_delta >= 0.0f ) && (aim_data->positive_pitch_delta <= k_2pi));
	}

	if (aim_data->negative_yaw_frame_count || aim_data->positive_yaw_frame_count)
	{
		match_warn(THIS_FILE, 410, (aim_data->negative_yaw_delta >= 0.0f ) && (aim_data->negative_yaw_delta <= k_2pi));
		match_warn(THIS_FILE, 411, (aim_data->positive_yaw_delta >= 0.0f ) && (aim_data->positive_yaw_delta <= k_2pi));
	}

	long result = tag_block_add_element(&m_blend_screens);

	match_assert(THIS_FILE, 415, result != NONE);
	*get_blend_screen(result) = *aim_data;

	return result;
}

long c_animation2_graph_definition::add_suspension_data(animation_graph_vehicle_suspension_animation const *const data)
{
	long result = tag_block_add_element(&m_suspensions);

	match_assert(THIS_FILE, 432, result != NONE);

	c_animation2_suspension_definition *suspension = get_suspension_data(result);

	suspension->m_mass_point_index = data->mass_point_index;
	suspension->m_animation_index = data->animation_index;
	suspension->m_full_extension_ground_depth = data->full_extension_ground_depth;
	suspension->m_full_compression_ground_depth = data->full_compression_ground_depth;

	return result;
}

long c_animation2_graph_definition::copy_legacy_animation(long mode_index, char type_animation, long offset, string_id name, short old_animation_type, short old_animation_index, bool fulltime)
{
	long impulse_index = NONE;

	match_assert(THIS_FILE, 454, old_animation_index != NONE);

	c_animation2_rig_definition *rig = get_rig(0);

	if (old_animation_type == _animation_base && mode_index != NONE)
	{
		long state_index = mode_find_state(mode_index, name);

		if (state_find_impulse(state_index, _string_id_default) == NONE)
		{
			mode_add_state(mode_index, name);
			state_index = mode_find_state(mode_index, name);
			match_assert(THIS_FILE, 470, state_index != NONE);
			state_add_impulse(state_index, _string_id_default, _impulse_child_animation_type, type_animation);
		}

		impulse_index = state_find_impulse(state_index, _string_id_default);
		match_assert(THIS_FILE, 476, impulse_index != NONE);
	}
	else if (mode_index != NONE)
	{
		impulse_index = mode_find_parallel_impulse(mode_index, name);

		if (impulse_index == NONE)
		{
			c_animation2_mode_definition *mode = get_mode(mode_index);
			long *element = mode->m_parallel_impulse_list.add_element();

			*element = add_unlinked_impulse(name, _impulse_child_animation_type, type_animation);
			impulse_index = *element;

			if (fulltime)
			{
				*mode->m_fulltime_parallel_impulse_list.add_element() = impulse_index;
			}

			c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

			SET_FLAG(impulse->m_flags, _impulse_parallel_impulse_bit, true);

			if (name == _string_id_acc_front_back)
			{
				mode->m_acceleration_impulse_indices[_accel_impulse_front_back] = impulse_index;
			}
			else if (name == _string_id_acc_left_right)
			{
				mode->m_acceleration_impulse_indices[_accel_impulse_left_right] = impulse_index;
			}
			else if (name == _string_id_acc_up_down)
			{
				mode->m_acceleration_impulse_indices[_accel_impulse_up_down] = impulse_index;
			}
			else if (name == _string_id_talk)
			{
				mode->m_mouth_aperature_impulse_index = impulse_index;
			}

		}
	}
	else
	{
		impulse_index = rig_find_parallel_impulse(0, name);

		if (impulse_index == NONE)
		{
			long *element = rig->m_parallel_impulse_list.add_element();

			*element = add_unlinked_impulse(name, _impulse_child_animation_type, type_animation);
			impulse_index = *element;

			if (fulltime)
			{
				*rig->m_fulltime_parallel_impulse_list.add_element() = impulse_index;
			}

			c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

			SET_FLAG(impulse->m_flags, _impulse_modeless_bit, true);
			SET_FLAG(impulse->m_flags, _impulse_parallel_impulse_bit, true);
		}
	}

	if (offset == NONE)
	{
		offset = 0;
	}

	get_impulse(impulse_index)->set_animation_index(old_animation_index, offset);

	return impulse_index;
}

void c_animation2_graph_definition::copy_legacy_animation_list(long mode_index, char type_animation, long offset, animation_graph const *old_graph, animation_list const *const list, tag_block const *const animations, bool fulltime)
{
	match_assert(THIS_FILE, 569, list);
	match_assert(THIS_FILE, 570, animations);

	for (long index = 0; index < list->count && index < animations->count; index++)
	{
		string_id name = string_id_new(animation_list_get_string(list, (short)index));

		if (index >= 0 && index < animations->count)
		{
			short animation_index = ((animation_graph_animation_index *)animations->address)[index].animation_index;

			if (animation_index != NONE)
			{
				animation const *animation = animation_graph_get_animation(old_graph, animation_index);

				copy_legacy_animation(mode_index, type_animation, offset, name, animation->type, animation_index, fulltime);
			}
		}
	}
}

void c_animation2_graph_definition::copy_legacy_suspension_data(long impulse_index, animation_graph_vehicle_suspension_animation *data, long offset)
{
	match_assert(THIS_FILE, 592, data);

	c_animation2_rig_definition *rig = get_rig(0);

	match_assert(THIS_FILE, 595, rig);

	c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

	match_assert(THIS_FILE, 597, impulse);
	match_assert(THIS_FILE, 598, impulse->m_type_animation != _impulse_animation_invalid_type);
	match_assert(THIS_FILE, 599, impulse->m_type_animation != _impulse_animation_weapontype_type);

	long suspension_index = add_suspension_data(data);

	impulse->m_type_child = _impulse_child_suspension_type;

	if (impulse->m_type_animation == _impulse_animation_weaponless_type)
	{
		impulse->m_extension_index = suspension_index;
	}
	else
	{
		if (impulse->m_extension_index == NONE)
		{
			impulse->m_extension_index = tag_block_add_element(&m_indexing_lists);
		}

		c_indexing_list_definition *list = get_indexing_list(impulse->m_extension_index);

		if (list->m_elements.count <= offset)
		{
			list->resize(offset + 1);
		}

		*list->get_element(offset) = suspension_index;
	}
}

void c_animation2_graph_definition::copy_legacy_aiming_screen(long impulse_index, animation_aiming_screen_bounds const *aim_data, long offset)
{
	match_assert(THIS_FILE, 637, aim_data);

	c_animation2_rig_definition *rig = get_rig(0);

	match_assert(THIS_FILE, 640, rig);

	c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

	match_assert(THIS_FILE, 642, impulse);
	match_assert(THIS_FILE, 643, impulse->m_type_animation != _impulse_animation_invalid_type);
	match_assert(THIS_FILE, 644, impulse->m_type_animation != _impulse_animation_weapontype_type);

	long blend_screen_index = add_blend_screen(aim_data);

	impulse->m_type_child = _impulse_child_aim_type;

	if (impulse->m_type_animation == _impulse_animation_weaponless_type)
	{
		impulse->m_blend_screen_index = blend_screen_index;
	}
	else
	{
		if (impulse->m_blend_screen_index == NONE)
		{
			impulse->m_blend_screen_index = tag_block_add_element(&m_indexing_lists);
		}

		c_indexing_list_definition *list = get_indexing_list(impulse->m_blend_screen_index);

		if (list->m_elements.count <= offset)
		{
			list->resize(offset + 1);
		}

		*list->get_element(offset) = blend_screen_index;
	}
}

void c_animation2_graph_definition::copy_legacy_weaponclass_ik(c_indexing_reference weapon_class_reference, animation_graph_weapon_class *old_weapon_class)
{
	c_animation2_weapon_class_definition *weapon_class = get_weapon_class(weapon_class_reference.get_value());

	if (weapon_class->m_ik_points.count < old_weapon_class->ik_points.count)
	{
		tag_block_resize(&weapon_class->m_ik_points, old_weapon_class->ik_points.count);

		for (long index = 0; index < old_weapon_class->ik_points.count; index++)
		{
			animation_graph_ik_point const *old_ik_point = TAG_BLOCK_GET_ELEMENT(&old_weapon_class->ik_points, index, animation_graph_ik_point);
			s_animation2_ik_point_definition *ik_point = weapon_class->get_ik_point(index);

			ik_point->marker = old_ik_point->marker_name.m_id;
			ik_point->attach_to_marker = old_ik_point->attach_to_marker_name.m_id;
		}
	}
}

void c_animation2_graph_definition::copy_legacy_seat_ik(long mode_index, animation_graph_unit_seat *old_mode)
{
	c_animation2_mode_definition *mode = get_mode(mode_index);

	if (mode->m_ik_points.count < old_mode->ik_points.count)
	{
		tag_block_resize(&mode->m_ik_points, old_mode->ik_points.count);

		for (long index = 0; index < old_mode->ik_points.count; index++)
		{
			animation_graph_ik_point const *old_ik_point = TAG_BLOCK_GET_ELEMENT(&old_mode->ik_points, index, animation_graph_ik_point);
			s_animation2_ik_point_definition *ik_point = mode->get_ik_point(index);

			ik_point->marker = old_ik_point->marker_name.m_id;
			ik_point->attach_to_marker = old_ik_point->attach_to_marker_name.m_id;
		}
	}
}

/* The nodes, sounds and animations of the old graph. */
void c_animation2_rig_definition::copy_legacy_animation_graph(animation_graph const *old_graph)
{
	duplicate_recursive_tag_block_elements(&old_graph->animations, &m_animations);
	duplicate_recursive_tag_block_elements(&old_graph->sound_references, &m_sound_references);
	duplicate_recursive_tag_block_elements(&old_graph->nodes, &m_nodes);
	m_node_list_checksum = old_graph->node_list_checksum;

	byte const *remap_table = (byte const *)old_graph->inherited_animation_graph_nodes_remap_table.address;

	m_inherited_nodes_list.resize(old_graph->inherited_animation_graph_nodes_remap_table.size);

	for (long node_index = 0; node_index < m_inherited_nodes_list.m_elements.count; node_index++)
	{
		*m_inherited_nodes_list.get_element(node_index) = remap_table[node_index];
	}
}

void c_animation2_graph_definition::copy_legacy_animation_graph(animation_graph *animation_graph)
{
	match_assert(THIS_FILE, 760, animation_graph);

	SET_FLAG(animation_graph->flags, _animation_graph_uses_animation2_bit, true);
	clear();
	m_graph_index = animation_graph->animation2_graph_index;
	m_default_rig_index = tag_block_add_element(&m_rigs);

	c_animation2_rig_definition *rig = get_rig(m_default_rig_index);

	match_assert(THIS_FILE, 774, rig);
	rig->clear();
	rig->copy_legacy_animation_graph(animation_graph);
	rig->m_default_mode_name = _string_id_default;
	rig_add_mode(m_default_rig_index, _string_id_default);

	long default_mode_index = rig_find_mode(m_default_rig_index, rig->m_default_mode_name);

	if (animation_graph->device_animations.count > 0 && animation_graph->unit_seats.count == 0)
	{
		animation_graph_device_animations *old_mode = TAG_BLOCK_GET_FIRST_ELEMENT(&animation_graph->device_animations, animation_graph_device_animations);

		match_assert(THIS_FILE, 789, old_mode);
		copy_legacy_animation_list(default_mode_index, _impulse_animation_weaponless_type, 0, animation_graph, &device_animation_list, &old_mode->animations, true);
		tag_block_resize(&old_mode->animations, 0);
	}

	if (animation_graph->weapon_animations.count > 0 && animation_graph->unit_seats.count == 0)
	{
		animation_graph_weapon_animations *old_mode = TAG_BLOCK_GET_FIRST_ELEMENT(&animation_graph->weapon_animations, animation_graph_weapon_animations);

		match_assert(THIS_FILE, 800, old_mode);
		copy_legacy_animation_list(default_mode_index, _impulse_animation_weaponless_type, 0, animation_graph, &weapon_animation_list, &old_mode->animations, true);
		tag_block_resize(&old_mode->animations, 0);
	}

	if (animation_graph->first_person_weapon_animations.count > 0)
	{
		animation_graph_first_person_weapon_animations *old_mode = TAG_BLOCK_GET_FIRST_ELEMENT(&animation_graph->first_person_weapon_animations, animation_graph_first_person_weapon_animations);

		match_assert(THIS_FILE, 811, old_mode);
		copy_legacy_animation_list(default_mode_index, _impulse_animation_weaponless_type, 0, animation_graph, &first_person_weapon_animation_list, &old_mode->animations, false);
		tag_block_resize(&old_mode->animations, 0);
	}

	if (0 < animation_graph->object_overlays.count)
	{
		for (long overlay_index = 0; overlay_index < animation_graph->object_overlays.count; overlay_index++)
		{
			animation_graph_object_overlay *overlay = TAG_BLOCK_GET_ELEMENT(&animation_graph->object_overlays, overlay_index, animation_graph_object_overlay);

			match_assert(THIS_FILE, 828, overlay);

			if (overlay->animation_index != NONE && overlay->function_index != 1)
			{
				animation const *animation = animation_graph_get_animation(animation_graph, overlay->animation_index);

				rig_add_parallel_impulse(m_default_rig_index, animation->name.m_id, _impulse_child_animation_type, _impulse_animation_weaponless_type, true);

				c_animation2_impulse_definition *impulse = get_impulse(*rig->m_fulltime_parallel_impulse_list.get_element(overlay_index));

				SET_FLAG(impulse->m_flags, _impulse_function_extension_bit, true);
				impulse->m_object_function_index = overlay->function_index;
			}
		}

		tag_block_resize(&animation_graph->object_overlays, 0);
	}

	if (animation_graph->vehicle_animations.count > 0)
	{
		animation_graph_vehicle_animations *old_vehicle = TAG_BLOCK_GET_FIRST_ELEMENT(&animation_graph->vehicle_animations, animation_graph_vehicle_animations);

		rig_add_mode(m_default_rig_index, _string_id_stand);

		long stand_mode_index = rig_find_mode(m_default_rig_index, _string_id_stand);

		match_assert(THIS_FILE, 852, stand_mode_index != NONE);
		rig->m_default_mode_name = _string_id_stand;
		copy_legacy_animation_list(stand_mode_index, _impulse_animation_weaponless_type, 0, animation_graph, &vehicle_animation_list, &old_vehicle->animations, true);

		for (long suspension_index = 0; suspension_index < old_vehicle->suspension_animations.count; suspension_index++)
		{
			animation_graph_vehicle_suspension_animation *suspension = TAG_BLOCK_GET_ELEMENT(&old_vehicle->suspension_animations, suspension_index, animation_graph_vehicle_suspension_animation);
			animation const *animation = animation_graph_get_animation(animation_graph, suspension->animation_index);
			long impulse_index = copy_legacy_animation(stand_mode_index, _impulse_animation_weaponless_type, 0, animation->name.m_id, animation->type, suspension->animation_index, true);

			if (impulse_index != NONE)
			{
				copy_legacy_suspension_data(impulse_index, suspension, 0);
			}
		}

		long steering_impulse_index = mode_find_parallel_impulse(stand_mode_index, _string_id_steering);

		if (steering_impulse_index != NONE)
		{
			copy_legacy_aiming_screen(steering_impulse_index, &old_vehicle->steering_screen_bounds, 0);
		}

		tag_block_resize(&animation_graph->vehicle_animations, 0);
	}

	if (animation_graph->unit_damage_animations.count > 0)
	{
		for (long damage_type = 0; damage_type < damage_type_strings.count; damage_type++)
		{
			long damage_type_impulse_index = NONE;
			string_id damage_type_name = string_id_new(damage_type_strings.strings[damage_type]);

			for (long damage_direction = 0; damage_direction < damage_direction_strings.count; damage_direction++)
			{
				long damage_direction_impulse_index = NONE;
				string_id damage_direction_name = string_id_new(damage_direction_strings.strings[damage_direction]);

				for (long damage_part = 0; damage_part < damage_part_strings.count; damage_part++)
				{
					string_id damage_part_name = string_id_new(damage_part_strings.strings[damage_part]);
					long damage_animation_index = build_damage_animation_index((short)damage_type, (short)damage_direction, (short)damage_part);

					if (damage_animation_index < animation_graph->unit_damage_animations.count && damage_animation_index >= 0)
					{
						short animation_index = ((animation_graph_animation_index *)animation_graph->unit_damage_animations.address)[damage_animation_index].animation_index;

						if (animation_index != NONE)
						{
							animation const *animation = animation_graph_get_animation(animation_graph, animation_index);

							if (damage_type_impulse_index == NONE)
							{
								if (animation->type == _animation_overlay)
								{
									rig_add_parallel_impulse(m_default_rig_index, damage_type_name, _impulse_child_blend_type, _impulse_animation_invalid_type, false);
									damage_type_impulse_index = rig_find_parallel_impulse(m_default_rig_index, damage_type_name);
									match_assert(THIS_FILE, 924, damage_type_impulse_index != NONE);

									c_animation2_impulse_definition *impulse = get_impulse(damage_type_impulse_index);

									SET_FLAG(impulse->m_flags, _impulse_modeless_bit, true);
									SET_FLAG(impulse->m_flags, _impulse_parallel_impulse_bit, true);
								}
								else
								{
									rig_add_mode(m_default_rig_index, _string_id_stand);

									long stand_mode_index = rig_find_mode(m_default_rig_index, _string_id_stand);

									match_assert(THIS_FILE, 938, stand_mode_index != NONE);

									if (damage_type_name == _string_id_h_ping)
									{
										mode_add_state(stand_mode_index, _string_id_h_ping);

										long state_index = mode_find_state(stand_mode_index, _string_id_h_ping);

										match_assert(THIS_FILE, 944, state_index != NONE);
										state_add_impulse(state_index, _string_id_default, _impulse_child_blend_type, _impulse_animation_invalid_type);
										damage_type_impulse_index = state_find_impulse(state_index, _string_id_default);
										match_assert(THIS_FILE, 948, damage_type_impulse_index != NONE);
									}
									else
									{
										mode_add_state(stand_mode_index, _string_id_landing_dead);

										long state_index = mode_find_state(stand_mode_index, _string_id_landing_dead);

										match_assert(THIS_FILE, 954, state_index != NONE);
										state_add_impulse(state_index, damage_type_name, _impulse_child_blend_type, _impulse_animation_invalid_type);
										damage_type_impulse_index = state_find_impulse(state_index, damage_type_name);
										match_assert(THIS_FILE, 958, damage_type_impulse_index != NONE);
									}
								}
							}

							if (damage_direction_impulse_index == NONE)
							{
								impulse_add_impulse(damage_type_impulse_index, damage_direction_name, _impulse_animation_invalid_type);
								damage_direction_impulse_index = impulse_find_impulse(damage_type_impulse_index, damage_direction_name);
								match_assert(THIS_FILE, 967, damage_direction_impulse_index != NONE);

								c_animation2_impulse_definition *impulse = get_impulse(damage_direction_impulse_index);

								SET_FLAG(impulse->m_flags, _impulse_modeless_bit, true);
							}

							impulse_add_impulse(damage_direction_impulse_index, damage_part_name, _impulse_animation_weaponless_type);

							long damage_part_impulse_index = impulse_find_impulse(damage_direction_impulse_index, damage_part_name);
							c_animation2_impulse_definition *impulse = get_impulse(damage_part_impulse_index);

							SET_FLAG(impulse->m_flags, _impulse_modeless_bit, true);
							impulse->set_animation_index(animation_index, 0);
						}
					}
				}
			}
		}
	}

	if (animation_graph->unit_seats.count > 0)
	{
		rig->m_default_mode_name = _string_id_stand;
		m_default_state_name = _string_id_idle;

		for (long seat_index = 0; seat_index < animation_graph->unit_seats.count; seat_index++)
		{
			animation_graph_unit_seat *old_mode = TAG_BLOCK_GET_ELEMENT(&animation_graph->unit_seats, seat_index, animation_graph_unit_seat);

			match_assert(THIS_FILE, 1003, old_mode);
			match_assert(THIS_FILE, 1004, old_mode->label.m_id != _string_id_empty_string);
			rig_add_mode(m_default_rig_index, old_mode->label.m_id);

			long mode_index = rig_find_mode(m_default_rig_index, old_mode->label.m_id);
			c_animation2_mode_definition *mode = get_mode(mode_index);

			copy_legacy_seat_ik(mode_index, old_mode);
			copy_legacy_animation_list(mode_index, _impulse_animation_weaponless_type, 0, animation_graph, &unit_seat_animation_list, &old_mode->animations, false);

			long look_impulse_index = mode_find_parallel_impulse(mode_index, _string_id_look);

			if (look_impulse_index != NONE)
			{
				copy_legacy_aiming_screen(look_impulse_index, &old_mode->looking_screen_bounds, 0);
			}

			if (old_mode->weapon_classes.count == 0)
			{
				mode_add_weapon_class(m_default_rig_index, mode_index, old_mode->label.m_id);
				mode_add_weapon_type(m_default_rig_index, mode_index, old_mode->label.m_id, old_mode->label.m_id);
			}

			for (long weapon_class_index = 0; weapon_class_index < old_mode->weapon_classes.count; weapon_class_index++)
			{
				c_indexing_reference weapon_class_reference;
				animation_graph_weapon_class *old_weapon_class = TAG_BLOCK_GET_ELEMENT(&old_mode->weapon_classes, weapon_class_index, animation_graph_weapon_class);

				match_assert(THIS_FILE, 1033, old_weapon_class);
				mode_add_weapon_class(m_default_rig_index, mode_index, old_weapon_class->label.m_id);
				weapon_class_reference = mode_find_weapon_class(mode_index, old_weapon_class->label.m_id);
				match_assert(THIS_FILE, 1037, weapon_class_reference.get_value() != NONE);
				copy_legacy_weaponclass_ik(weapon_class_reference, old_weapon_class);

				c_animation2_weapon_class_definition *weapon_class = get_weapon_class(weapon_class_reference.get_value());

				copy_legacy_animation_list(mode_index, _impulse_animation_weaponclass_type, weapon_class_reference.get_offset(), animation_graph, &weapon_class_animation_list, &old_weapon_class->animations, false);

				long aim_still_impulse_index = mode_find_parallel_impulse(mode_index, _string_id_aim_still);

				if (aim_still_impulse_index != NONE)
				{
					copy_legacy_aiming_screen(aim_still_impulse_index, &old_weapon_class->aiming_screen_bounds, weapon_class_reference.get_offset());
				}

				long aim_move_impulse_index = mode_find_parallel_impulse(mode_index, _string_id_aim_move);

				if (aim_move_impulse_index != NONE)
				{
					copy_legacy_aiming_screen(aim_move_impulse_index, &old_weapon_class->aiming_screen_bounds, weapon_class_reference.get_offset());
				}

				if (old_weapon_class->hand_marker_name.m_id != _string_id_empty_string && old_weapon_class->hand_marker_name.m_id != _string_id_invalid)
				{
					weapon_class->m_grip_marker_name = old_weapon_class->grip_marker_name.m_id;
					weapon_class->m_hand_marker_name = old_weapon_class->hand_marker_name.m_id;
				}

				if (old_weapon_class->weapon_types.count == 0)
				{
					mode_add_weapon_type(m_default_rig_index, mode_index, old_weapon_class->label.m_id, old_weapon_class->label.m_id);
				}

				for (long weapon_type_index = 0; weapon_type_index < old_weapon_class->weapon_types.count; weapon_type_index++)
				{
					c_indexing_reference weapon_type_reference;
					animation_graph_weapon_type *old_weapon_type = TAG_BLOCK_GET_ELEMENT(&old_weapon_class->weapon_types, weapon_type_index, animation_graph_weapon_type);

					match_assert(THIS_FILE, 1079, old_weapon_type);

					string_id weapon_type_name = old_weapon_type->label.m_id != _string_id_empty_string ?
						old_weapon_type->label.m_id :
						old_weapon_class->label.m_id;

					mode->m_default_weapon_type_name = weapon_type_name;
					mode_add_weapon_type(m_default_rig_index, mode_index, weapon_type_name, old_weapon_class->label.m_id);
					weapon_type_reference = mode_find_weapon_type(mode_index, weapon_type_name);
					copy_legacy_animation_list(mode_index, _impulse_animation_weapontype_type, weapon_type_reference.get_offset(), animation_graph, &weapon_type_animation_list, &old_weapon_type->animations, false);
				}
			}

			long *list_element = mode->m_weapon_type_list.get_element(0);

			match_assert(THIS_FILE, 1092, list_element != NULL);
			mode->m_default_weapon_type_name = get_weapon_type(*list_element)->m_name;
		}
	}

	tag_block_resize(&animation_graph->object_overlays, 0);
	tag_block_resize(&animation_graph->unit_seats, 0);
	tag_block_resize(&animation_graph->weapon_animations, 0);
	tag_block_resize(&animation_graph->vehicle_animations, 0);
	tag_block_resize(&animation_graph->device_animations, 0);
	tag_block_resize(&animation_graph->unit_damage_animations, 0);
	tag_block_resize(&animation_graph->first_person_weapon_animations, 0);
	tag_block_resize(&animation_graph->sound_references, 0);
	tag_block_resize(&animation_graph->animations, 0);
}

void c_indexing_list_definition::resize(long element_count)
{
	long index = m_elements.count;

	tag_block_resize(&m_elements, element_count);

	for (; index < m_elements.count; index++)
	{
		*get_element(index) = NONE;
	}
}

void c_animation2_rig_definition::clear()
{
	m_flags = 0;
	m_rig_parent_index = NONE;
	m_default_mode_name = _string_id_invalid;
}

void c_animation2_graph_definition::clear()
{
	m_default_state_name = _string_id_invalid;
}

void c_animation2_weapon_type_definition::clear()
{
	m_name = _string_id_invalid;
	m_weapon_class_name = _string_id_invalid;
}

void c_animation2_weapon_class_definition::clear()
{
	m_name = _string_id_invalid;
	m_grip_marker_name = _string_id_invalid;
	m_hand_marker_name = _string_id_invalid;
}

#endif

long c_animation2_graph_definition::state_find_transition(long state_index, string_id mode_name, string_id state_name) const
{
	long result = NONE;

	if (state_index != NONE)
	{
		c_animation2_state_definition *state = get_state(state_index);
		c_animation2_transition_definition *transition;

		if (state_name == m_default_state_name && state->m_transition_hub_index != NONE)
		{
			transition = get_transition(state->m_transition_hub_index);

			if (transition->m_mode_name == mode_name)
			{
				result = state->m_transition_hub_index;
			}
		}

		if (result == NONE && state->m_transition_list_index != NONE)
		{
			c_indexing_reference reference;
			long begin_index;

			for (begin_index = 0; begin_index != NONE; begin_index = reference.get_offset())
			{
				ANIMATION2_FIND_NAME(reference, get_indexing_list(state->m_transition_list_index), &m_transitions, c_animation2_transition_definition, state_name, 0);

				if (reference.get_value() != NONE)
				{
					transition = get_transition(reference.get_value());

					if (transition->m_mode_name == mode_name)
					{
						result = reference.get_value();
						break;
					}
				}
			}
		}
	}

	return result;
}

#ifdef TAG_BUILD

bool c_animation2_graph_definition::state_add_transition(long mode_index, long state_index, string_id mode_name, string_id state_name)
{
	bool result = false;

	if (state_find_transition(state_index, mode_name, state_name) == NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		c_animation2_state_definition *state = get_state(state_index);
		long transition_index = tag_block_add_element(&m_transitions);
		c_animation2_transition_definition *transition = get_transition(transition_index);

		transition->clear();
		transition->m_mode_name = mode_name;
		transition->m_state_name = state_name;

		if (mode_name == mode->m_name)
		{
			match_assert(THIS_FILE, 1243, state_name != state->m_name);

			if (state_name == m_default_state_name)
			{
				state->m_transition_hub_index = transition_index;
				result = true;
			}
		}

		if (!result)
		{
			*get_indexing_list(state->m_transition_list_index)->add_element() = transition_index;
			result = true;
		}
	}

	return result;
}

void c_animation2_state_definition::clear()
{
	m_flags = 0;
	m_name = _string_id_invalid;
	m_transition_hub_index = NONE;
	m_transition_list_index = NONE;
	m_default_impulse_index = NONE;
	m_impulse_list_index = NONE;
}

#endif

long c_animation2_graph_definition::mode_find_state(long mode_index, string_id name) const
{
	long result = NONE;

	if (mode_index != NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &mode->m_state_list, &m_states, c_animation2_state_definition, name, 0);
		result = reference.get_value();
	}

	return result;
}

long c_animation2_graph_definition::rig_find_parallel_impulse(long rig_index, string_id impulse_name) const
{
	long result = NONE;

	if (rig_index != NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &rig->m_parallel_impulse_list, &m_impulses, c_animation2_impulse_definition, impulse_name, 0);
		result = reference.get_value();
	}

	return result;
}

long c_animation2_graph_definition::mode_find_parallel_impulse(long mode_index, string_id impulse_name) const
{
	long result = NONE;

	if (mode_index != NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &mode->m_parallel_impulse_list, &m_impulses, c_animation2_impulse_definition, impulse_name, 0);
		result = reference.get_value();
	}

	return result;
}

#ifdef TAG_BUILD

bool c_animation2_graph_definition::mode_add_state(long mode_index, string_id name)
{
	bool result = false;

	if (mode_find_state(mode_index, name) == NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		long state_index = tag_block_add_element(&m_states);

		match_assert(THIS_FILE, 1372, state_index != NONE);

		c_animation2_state_definition *state = get_state(state_index);

		match_assert(THIS_FILE, 1374, state);
		state->clear();
		state->m_name = name;
		*mode->m_state_list.add_element() = state_index;
		result = true;
	}

	return result;
}

void c_animation2_mode_definition::clear()
{
	m_parent_name = _string_id_invalid;
	m_name = _string_id_invalid;
	m_default_weapon_type_name = _string_id_invalid;
	csmemset(m_acceleration_impulse_indices, NONE, sizeof(m_acceleration_impulse_indices));
	m_mouth_aperature_impulse_index = NONE;
}

#endif

long c_animation2_mode_definition::acceleration_impulse_index(long index) const
{
	match_assert(THIS_FILE, 0x57b, index >= 0);
	match_assert(THIS_FILE, 0x57c, index < k_total_acceleration_impulses);

	return m_acceleration_impulse_indices[index];
}

long c_animation2_graph_definition::transition_find_impulse(long transition_index, string_id name) const
{
	match_assert(THIS_FILE, 0x585, (name != _string_id_invalid) && (name != _string_id_empty_string));

	long result = NONE;

	if (transition_index != NONE)
	{
		c_animation2_transition_definition *transition = get_transition(transition_index);

		match_assert(THIS_FILE, 0x58b, transition);

		if (name == _string_id_default)
		{
			result = transition->m_default_impulse_index;
		}
		else
		{
			c_indexing_reference reference;

			ANIMATION2_FIND_NAME(reference, get_indexing_list(transition->m_impulse_list_index), &m_impulses, c_animation2_impulse_definition, name, 0);
			result = reference.get_value();
		}
	}

	return result;
}

#ifdef TAG_BUILD

void c_animation2_transition_definition::clear()
{
	m_mode_name = _string_id_invalid;
	m_state_name = _string_id_invalid;
	m_flags = 0;
	m_default_impulse_index = NONE;
	m_impulse_list_index = NONE;
}

bool c_animation2_graph_definition::rig_add_parallel_impulse(long rig_index, string_id name, char animation_type_child, char animation_type_enum, bool fulltime)
{
	match_assert(THIS_FILE, 1472, (animation_type_enum != _impulse_animation_weaponclass_type) && (animation_type_enum != _impulse_animation_weapontype_type));

	bool result = false;

	if (rig_find_parallel_impulse(rig_index, name) == NONE)
	{
		c_animation2_rig_definition *rig = get_rig(rig_index);
		long *element = rig->m_parallel_impulse_list.add_element();

		*element = add_unlinked_impulse(name, animation_type_child, animation_type_enum);

		if (fulltime)
		{
			*rig->m_fulltime_parallel_impulse_list.add_element() = *element;
		}

		result = true;
	}

	return result;
}

bool c_animation2_graph_definition::mode_add_parallel_impulse(long mode_index, string_id name, char animation_type_child, char animation_type_enum)
{
	bool result = false;

	if (mode_find_parallel_impulse(mode_index, name) == NONE)
	{
		c_animation2_mode_definition *mode = get_mode(mode_index);
		/* the original has an assertion here that is always true, so its text is not in the executable: this one is a guess */
		match_assert(THIS_FILE, 1493, NUMBEROF(mode->m_acceleration_impulse_indices) == k_total_acceleration_impulses);
		long *element = mode->m_parallel_impulse_list.add_element();

		*element = add_unlinked_impulse(name, animation_type_child, animation_type_enum);
	}

	/* the original never reports that it added something */
	return result;
}

bool c_animation2_graph_definition::transition_add_impulse(long transition_index, string_id name, char type_child, char type_animation)
{
	bool result = false;

	if (transition_find_impulse(transition_index, name) == NONE)
	{
		c_animation2_transition_definition *transition = get_transition(transition_index);
		long impulse_index = add_unlinked_impulse(name, type_child, type_animation);

		match_assert(THIS_FILE, 1512, impulse_index != NONE);

		if (name == _string_id_default)
		{
			transition->m_default_impulse_index = impulse_index;
			result = true;
		}
		else
		{
			if (transition->m_impulse_list_index == NONE)
			{
				transition->m_impulse_list_index = tag_block_add_element(&m_indexing_lists);
			}

			c_indexing_list_definition *impulse_list = get_indexing_list(transition->m_impulse_list_index);

			*impulse_list->add_element() = impulse_index;
			result = true;
		}
	}

	return result;
}

#endif

long c_animation2_impulse_definition::get_animation_index(c_animation2_weapon_navigator const *weapon) const
{
	match_assert(THIS_FILE, 0x614, !((m_type_child == _impulse_child_invalid_type) && (m_type_child == _impulse_child_blend_type)));

	long *child_index;

	if (weapon)
	{
		child_index = get_pointer_to_child_index(weapon->m_weapon_class.get_offset(), weapon->m_weapon_type.get_offset());
	}
	else
	{
		child_index = get_pointer_to_child_index(0, 0);
	}

	return child_index == NULL ? NONE : *child_index;
}

#ifdef TAG_BUILD

void c_animation2_impulse_definition::set_animation_index(long animation_index, long offset)
{
	match_assert(THIS_FILE, 1578, m_type_child != _impulse_child_invalid_type);

	if (m_child_list.m_elements.count <= offset)
	{
		m_child_list.resize(offset + 1);
	}

	long *child_index = get_pointer_to_child_index(offset, offset);

	if (child_index)
	{
		*child_index = animation_index;
	}
}

#endif

long c_animation2_impulse_definition::get_animation_index_by_offsets(long weapon_class_offset, long weapon_type_offset) const
{
	match_assert(THIS_FILE, 0x641, m_type_child != _impulse_child_invalid_type);
	match_assert(THIS_FILE, 0x642, m_type_child != _impulse_child_blend_type);

	long *child_index = get_pointer_to_child_index(weapon_class_offset, weapon_type_offset);

	return child_index == NULL ? 0 : *child_index;
}

long *c_animation2_impulse_definition::get_pointer_to_child_index(long weapon_class_offset, long weapon_type_offset) const
{
	match_assert(THIS_FILE, 0x64c, m_type_child != _impulse_child_invalid_type);

	long *result = NULL;
	long offset;

	switch (m_type_animation)
	{
	case _impulse_animation_invalid_type:
		match_assert(THIS_FILE, 0x653, m_type_child == _impulse_child_blend_type);
		match_assert(THIS_FILE, 0x654, weapon_class_offset == weapon_type_offset);
		offset = weapon_class_offset;
		break;
	case _impulse_animation_weaponless_type:
		offset = 0;
		break;
	case _impulse_animation_weaponclass_type:
		offset = weapon_class_offset;
		break;
	case _impulse_animation_weapontype_type:
		offset = weapon_type_offset;
		break;
	default:
		error(_error_immediate, "impulse has invalid animation type");
		break;
	}

	if (offset >= 0 && offset < m_child_list.m_elements.count)
	{
		result = m_child_list.get_element(offset);
	}

	return result;
}

long c_animation2_graph_definition::impulse_find_impulse(long impulse_index, string_id blend_name) const
{
	match_assert(THIS_FILE, 0x671, (blend_name != _string_id_invalid) || (blend_name != _string_id_empty_string));

	long result = NONE;

	if (impulse_index != NONE)
	{
		c_animation2_impulse_definition *impulse = get_impulse(impulse_index);
		c_indexing_reference reference;

		ANIMATION2_FIND_NAME(reference, &impulse->m_child_list, &m_impulses, c_animation2_impulse_definition, blend_name, 0);
		result = reference.get_value();
	}

	return result;
}

long c_animation2_graph_definition::impulse_get_blend_screen(long impulse_index, c_animation2_weapon_navigator const *const weapon) const
{
	long result = NONE;
	c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

	if (impulse)
	{
		if (impulse->m_type_animation == _impulse_animation_weaponless_type)
		{
			result = impulse->m_blend_screen_index;
		}
		else if (impulse->m_blend_screen_index != NONE && weapon && weapon->m_weapon_class.get_offset() != NONE)
		{
			c_indexing_list_definition *list = get_indexing_list(impulse->m_blend_screen_index);

			result = *list->get_element(weapon->m_weapon_class.get_offset());
		}
	}

	return result;
}

long c_animation2_graph_definition::impulse_get_animation(long impulse_index, c_animation2_weapon_navigator const *weapon) const
{
	long result = NONE;
	c_animation2_impulse_definition *impulse = get_impulse(impulse_index);

	if (impulse)
	{
		result = impulse->get_animation_index(weapon);
	}

	return result;
}

void c_animation2_rig_definition::node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up)
{
	real_matrix4x3 root_matrix;

	matrix4x3_from_point_and_vectors(&root_matrix, origin, forward, up);

	if (m_nodes.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 1;

		node_stack[0] = 0;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			animation_graph_node const *node = get_node(node_index);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? &root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 0x6cd, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 0x6d3, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

bool c_animation2_rig_definition::build_model_mapping_table(long model_index, long *mapping_table)
{
	render_model_definition const *model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_index);
	bool success = true;
	long model_node_index;

	for (model_node_index = 0; model_node_index < model->nodes.count; model_node_index++)
	{
		render_model_node const *model_node = TAG_BLOCK_GET_ELEMENT(&model->nodes, model_node_index, render_model_node const);
		long matching_animation_graph_node_index = NONE;

		for (long animation_graph_node_index = 0; animation_graph_node_index < m_nodes.count; animation_graph_node_index++)
		{
			animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

			if (model_node->name.m_id == animation_graph_node->name.m_id)
			{
				matching_animation_graph_node_index = animation_graph_node_index;
				break;
			}
		}

		mapping_table[model_node_index] = matching_animation_graph_node_index;

		if (matching_animation_graph_node_index == NONE)
		{
			static bool warn_about_missing_nodes = true;

			if (warn_about_missing_nodes)
			{
				error(_error_silent, "### WARNING first-person model %s node %s couldn't find a matching node in animation rig and will animate incorrectly!",
					tag_get_name(model_index), model_node->name.get_string());
				warn_about_missing_nodes = false;
			}
		}
	}

	return success;
}

long c_animation2_rig_definition::find_animation(string_id name)
{
	long result = NONE;
	long animation_index;

	for (animation_index = 0; animation_index < m_animations.count; animation_index++)
	{
		animation const *animation = get_animation(animation_index);

		if (name == animation->name.m_id)
		{
			result = animation_index;
			break;
		}
	}

	return result;
}

#ifdef TAG_BUILD

void c_animation2_impulse_definition::clear()
{
	m_name = _string_id_invalid;
	m_flags = 0;
	m_type_animation = NONE;
	m_type_child = NONE;
	m_interpolation_duration = 0.0f;
	m_extension_index = NONE;
}

void c_animation2_blend_weight_definition::clear()
{
	m_blend_value = NONE;
	m_blend_weight0 = 0.0f;
	m_blend_weight1 = 0.0f;
}

void c_animation2_suspension_definition::clear()
{
	m_mass_point_index = 0;
	m_animation_index = NONE;
	m_full_extension_ground_depth = 0.0f;
	m_full_compression_ground_depth = 0.0f;
}

long c_animation2_graph_definition::add_indexing_list()
{
	return tag_block_add_element(&m_indexing_lists);
}

#endif

void c_animation2_rig_definition::animation_get_blend_screen_node_orientations(long animation_index, real yaw, real pitch, animation_aiming_screen_bounds const *blend_screen, real_orientation *node_orientations) const
{
	real direction_width = blend_screen->positive_yaw_frame_count + blend_screen->negative_yaw_frame_count + 1;
	real elevation_width = blend_screen->positive_pitch_frame_count + blend_screen->negative_pitch_frame_count + 1;

	if (false)
	{
		animation const *animation = get_animation(animation_index);
		long expected_frame_count = direction_width * elevation_width;

		match_assert(THIS_FILE, 0x75f, animation->frame_count==expected_frame_count);
	}

	real delta = yaw < 0.0f ? blend_screen->negative_yaw_delta : blend_screen->positive_yaw_delta;
	real real_direction_index = delta < k_real_epsilon ? 0.0f : yaw / delta;

	if (real_direction_index > blend_screen->positive_yaw_frame_count)
	{
		real_direction_index = blend_screen->positive_yaw_frame_count;
	}

	if (real_direction_index < -blend_screen->negative_yaw_frame_count)
	{
		real_direction_index = -blend_screen->negative_yaw_frame_count;
	}

	real_direction_index += blend_screen->negative_yaw_frame_count;

	delta = pitch < 0.0f ? blend_screen->negative_pitch_delta : blend_screen->positive_pitch_delta;
	real real_elevation_index = delta < k_real_epsilon ? 0.0f : pitch / delta;

	if (real_elevation_index > blend_screen->positive_pitch_frame_count)
	{
		real_elevation_index = blend_screen->positive_pitch_frame_count;
	}

	if (real_elevation_index < -blend_screen->negative_pitch_frame_count)
	{
		real_elevation_index = -blend_screen->negative_pitch_frame_count;
	}

	real_elevation_index += blend_screen->negative_pitch_frame_count;

	match_assert(THIS_FILE, 0x77e, (real_direction_index >= 0.0f) && (real_direction_index <= direction_width-1));
	match_assert(THIS_FILE, 0x77f, (real_elevation_index >= 0.0f) && (real_elevation_index <= elevation_width-1));

	{
		real lower_elevation = floor(real_elevation_index);
		real upper_elevation = real_elevation_index < elevation_width - 1.0f ? lower_elevation + 1.0f : lower_elevation;
		real lower_frame_index = lower_elevation * direction_width + real_direction_index;
		real upper_frame_index = upper_elevation * direction_width + real_direction_index;
		real interpolation_fraction = upper_elevation - real_elevation_index;
		animation const *animation = get_animation(animation_index);

		lower_frame_index = PIN(lower_frame_index, 0.0f, animation->frame_count - 1.0f);
		upper_frame_index = PIN(upper_frame_index, 0.0f, animation->frame_count - 1.0f);

		if (lower_frame_index != upper_frame_index)
		{
			animation_get_node_orientations(animation_index, lower_frame_index, interpolation_fraction, NULL, node_orientations);
			animation_get_node_orientations(animation_index, upper_frame_index, 1.0f - interpolation_fraction, NULL, node_orientations);

			struct animation const *animation = get_animation(animation_index);
			long node_index;

			for (node_index = 0; node_index < animation->node_count; node_index++)
			{
				approximate_quaternion_normalize(&node_orientations[node_index].rotation);
			}
		}
		else
		{
			animation_get_node_orientations(animation_index, lower_frame_index, 1.0f, NULL, node_orientations);
		}
	}
}

void c_animation2_rig_definition::animation_get_node_orientations(long animation_index, real frame_time, real scale, render_model_definition const *const render_model, real_orientation *node_orientations) const
{
	if (animation_index != NONE &&
		(!render_model || m_node_list_checksum == render_model->node_list_checksum || !m_node_list_checksum || !render_model->node_list_checksum))
	{
		animation const *animation = get_animation(animation_index);
		bool compressed = animation_is_compressed(animation);
		real interpolation_fraction = fmodf(frame_time, 1.0f);
		byte *default_data = (byte *)animation_get_default_data(animation);
		long frame_time_floor = real_to_long_floor(frame_time);
		byte *data_floor = (byte *)animation_get_frame_data(animation, (short)frame_time_floor);
		long frame_time_ceiling = frame_time_floor < animation->frame_count - 1 ? real_to_long_ceiling(frame_time) : 0;
		byte *data_ceiling = (byte *)animation_get_frame_data(animation, (short)frame_time_ceiling);
		long adjusted_rotation_node_index = 0;
		long adjusted_translation_node_index = 0;
		long adjusted_scale_node_index = 0;
		long animation_node_index;
		long target_node_index;
		unsigned long nodes_with_rotation_flags;
		unsigned long nodes_with_translation_flags;
		unsigned long nodes_with_scale_flags;

		for (animation_node_index = 0; animation_node_index < animation->node_count; animation_node_index++)
		{
			nodes_with_rotation_flags = TEST_NODE_FLAG(animation->nodes_with_rotation_flags, animation_node_index);
			nodes_with_translation_flags = TEST_NODE_FLAG(animation->nodes_with_translation_flags, animation_node_index);
			nodes_with_scale_flags = TEST_NODE_FLAG(animation->nodes_with_scale_flags, animation_node_index);
			target_node_index = animation_node_index;

			if (target_node_index == MAXIMUM_NODES_PER_MODEL)
			{
				if (!compressed)
				{
					if (nodes_with_rotation_flags)
					{
						data_floor += sizeof(compressed_quaternion_8byte);
						data_ceiling += sizeof(compressed_quaternion_8byte);
					}
					else if (animation->type == _animation_base)
					{
						default_data += sizeof(compressed_quaternion_8byte);
					}

					if (nodes_with_translation_flags)
					{
						data_floor += sizeof(real_point3d);
						data_ceiling += sizeof(real_point3d);
					}
					else if (animation->type == _animation_base)
					{
						default_data += sizeof(real_point3d);
					}

					if (nodes_with_scale_flags)
					{
						data_floor += sizeof(real);
						data_ceiling += sizeof(real);
					}
					else if (animation->type == _animation_base)
					{
						default_data += sizeof(real);
					}
				}
				else
				{
					if (nodes_with_rotation_flags)
					{
						adjusted_rotation_node_index++;
					}

					if (nodes_with_translation_flags)
					{
						adjusted_translation_node_index++;
					}

					if (nodes_with_scale_flags)
					{
						adjusted_scale_node_index++;
					}
				}

				continue;
			}

			real_orientation *orientation = &node_orientations[target_node_index];

			if (nodes_with_rotation_flags)
			{
				real_quaternion rotation;

				if (compressed)
				{
					animation_get_keyframe_rotation(animation, frame_time, (short)adjusted_rotation_node_index++, (short)animation_node_index, &rotation);
				}
				else
				{
					real_quaternion rotation_floor;
					real_quaternion rotation_ceiling;

					quaternion_decompress_8byte((compressed_quaternion_8byte *)data_floor, &rotation_floor);
					data_floor += sizeof(compressed_quaternion_8byte);
					quaternion_decompress_8byte((compressed_quaternion_8byte *)data_ceiling, &rotation_ceiling);
					data_ceiling += sizeof(compressed_quaternion_8byte);
					quaternions_interpolate(&rotation_floor, &rotation_ceiling, interpolation_fraction, &rotation);
				}

				if (animation->type == _animation_overlay)
				{
					quaternions_interpolate(global_identity_quaternion, &rotation, scale, &rotation);
					quaternions_multiply(&orientation->rotation, &rotation, &orientation->rotation);
				}
				else
				{
					orientation->rotation = rotation;
				}
			}
			else if (animation->type == _animation_base)
			{
				if (compressed)
				{
					approximate_quaternion_decompress_6byte_renormalized((compressed_quaternion_6byte *)((compressed_quaternion_8byte *)(data_floor + ((animation_compression_table_of_contents *)data_floor)->rotation_first_frame_data_offset) + (animation_node_index - adjusted_rotation_node_index)), &orientation->rotation);
				}
				else
				{
					quaternion_decompress_8byte((compressed_quaternion_8byte *)default_data, &orientation->rotation);
					default_data += sizeof(compressed_quaternion_8byte);
				}
			}

			if (nodes_with_translation_flags)
			{
				real_point3d translation;

				if (compressed)
				{
					animation_get_keyframe_translation(render_model, (short)target_node_index, animation, frame_time, (short)adjusted_translation_node_index++, (short)animation_node_index, &translation);
				}
				else
				{
					real_point3d translation_floor = *(real_point3d *)data_floor;
					data_floor += sizeof(real_point3d);
					real_point3d translation_ceiling = *(real_point3d *)data_ceiling;
					data_ceiling += sizeof(real_point3d);

					translation.x = (1.0f - interpolation_fraction) * translation_floor.x + translation_ceiling.x * interpolation_fraction;
					translation.y = (1.0f - interpolation_fraction) * translation_floor.y + translation_ceiling.y * interpolation_fraction;
					translation.z = (1.0f - interpolation_fraction) * translation_floor.z + translation_ceiling.z * interpolation_fraction;
				}

				if (animation->type == _animation_overlay)
				{
					orientation->translation.x += scale * translation.x;
					orientation->translation.y += scale * translation.y;
					orientation->translation.z += scale * translation.z;
				}
				else
				{
					orientation->translation = translation;
				}
			}
			else if (animation->type == _animation_base)
			{
				if (compressed)
				{
					if (render_model && animation->type != _animation_overlay)
					{
						render_model_node *node = TAG_BLOCK_GET_ELEMENT(&render_model->nodes, target_node_index, render_model_node);

						orientation->translation = node->default_translation;
					}
				}
				else
				{
					orientation->translation = *(real_point3d *)default_data;
					default_data += sizeof(real_point3d);
				}
			}

			if (nodes_with_scale_flags)
			{
				real node_scale;

				if (compressed)
				{
					animation_get_keyframe_scale(animation, frame_time, (short)adjusted_scale_node_index++, (short)animation_node_index, &node_scale);
				}
				else
				{
					real scale_floor = *(real *)data_floor;
					data_floor += sizeof(real);
					real scale_ceiling = *(real *)data_ceiling;
					data_ceiling += sizeof(real);

					node_scale = (1.0f - interpolation_fraction) * scale_floor + scale_ceiling * interpolation_fraction;
				}

				if (animation->type == _animation_overlay)
				{
					/* an original bug: the scale of the node is used where the scale of the animation was meant */
					real unscaled = 1.0f - node_scale;

					orientation->scale *= node_scale * node_scale + unscaled;
				}
				else
				{
					orientation->scale = node_scale;
				}
			}
			else if (animation->type == _animation_base)
			{
				if (compressed)
				{
					orientation->scale = 1.0f;
				}
				else
				{
					orientation->scale = *(real *)default_data;
					default_data += sizeof(real);
				}
			}
		}

		match_assert(THIS_FILE, 0x8d3, compressed || (byte *)data_floor-(byte *)animation_get_frame_data(animation, ((long)frame_time))==animation->frame_size);

		if (animation->type == _animation_base)
		{
			match_assert(THIS_FILE, 0x8d6, compressed || (byte *)default_data-(byte *)animation_get_default_data(animation)==animation->default_data.size);
		}
	}
	else if (render_model)
	{
		model_get_node_orientations(render_model, node_orientations);
	}
}

void c_animation2_rig_definition::animation_get_root_matrix(long animation_index, real frame_time, render_model_definition const *render_model, real_matrix4x3 *matrix) const
{
	real_orientation frame_orientations[MAXIMUM_NODES_PER_MODEL];

	animation_get_node_orientations(animation_index, frame_time, 1.0f, render_model, frame_orientations);
	matrix4x3_from_point_and_quaternion(matrix, &frame_orientations[0].translation, &frame_orientations[0].rotation);
}

void c_animation2_rig_definition::animation_get_root_velocity(long animation_index, real frame_time, render_model_definition const *render_model, real_vector3d *velocity) const
{
	real_orientation frame0_orientations[MAXIMUM_NODES_PER_MODEL];
	real_orientation frame1_orientations[MAXIMUM_NODES_PER_MODEL];

	if (frame_time == 0.0f)
	{
		frame_time += 1.0f;
	}

	animation_get_node_orientations(animation_index, frame_time, 1.0f, render_model, frame1_orientations);
	animation_get_node_orientations(animation_index, frame_time - 1.0f, 1.0f, render_model, frame0_orientations);
	vector_from_points3d(&frame0_orientations[0].translation, &frame1_orientations[0].translation, velocity);
}

long c_animation2_rig_definition::animation_choose_random_permutation(long animation_index, bool affects_game_state)
{
	long result = animation_index;

	if (animation_index != NONE)
	{
		animation const *animation = get_animation(animation_index);

		if (animation->runtime_parent_animation_index != NONE)
		{
			real random_value = affects_game_state ?
				_real_random(get_global_random_seed_address(), THIS_FILE, 0x913) :
				_real_random(get_global_local_random_seed_address(), THIS_FILE, 0x913);
			long permutation_index = animation->runtime_parent_animation_index;

			while (permutation_index != NONE)
			{
				animation = get_animation(permutation_index);

				if (random_value <= animation->runtime_normalized_weight)
				{
					break;
				}

				permutation_index = animation->next_animation_index;
			}

			result = permutation_index;
		}
	}

	return result;
}
