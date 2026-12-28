/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_id.h"
#include "animations/animation_search_path_iterator.h"
#include "animations/codecs/quantized_data_types.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#ifdef OPENH2_NATIVE
/* port: check the loaded block layout before exposing animation data. */
#include "animations/codecs/animation_codecs.h"
#include "cache/cache_file_tag_blocks.h"
#include "units/vehicles.h"
#include <stdexcept>
#endif
#include "cseries/cseries_errors.h"
#include "cseries/profile.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "models/render_model_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\animations\\animation_definitions.cpp"

/* ---------- prototypes */

static void set_left_arm_node_flags_recursive(c_model_animation_graph *graph, long node_index);

/* ---------- globals */

string_id damage_type_string_id_list[NUMBER_OF_ANIMATION_DAMAGE_TYPES] =
{
	_string_id_s_ping,
	_string_id_h_ping,
	_string_id_s_kill,
	_string_id_h_kill
};

static profile_section profile_section_find_named_block_entry_with_size = { "find_named_block_entry_with_size", NONE, true };
static profile_section profile_section_precache_animation = { "precache_animation", NONE, true };
static profile_section profile_section_get_animation_data = { "get_animation_data", NONE, true };

/* ---------- code */

void c_model_animation_graph::get_xaxis_offsets(c_animation_id animation_id, real *key_frame_offset_reference, real *last_frame_offset_reference) const
{
	real current_offset = 0.0f;
	real key_frame_offset = 0.0f;
	c_model_animation const *animation = get_animation(animation_id);
	c_animation_data animation_data;

	get_animation_data(animation_id, &animation_data);

	if (animation_data.contains_movement_data())
	{
		real const *frame_info = (real const *)animation_data.get_movement_data();
		short primary_keyframe_index = animation->get_primary_key_frame_index();

		/* This only steps over one real in every frame, however many the frame has. */
		for (short frame_index = 0; frame_index < animation->frame_count; frame_index++)
		{
			switch (animation->frame_info_type)
			{
			case _animation_frame_info_xy_translation:
				current_offset += *frame_info;
				frame_info++;
				break;
			case _animation_frame_info_xy_translation_yaw_rotation:
				current_offset += *frame_info;
				frame_info++;
				break;
			case _animation_frame_info_xyz_translation_yaw_rotation:
				current_offset += *frame_info;
				frame_info++;
				break;
			}

			if (frame_index == primary_keyframe_index)
			{
				key_frame_offset = current_offset;
			}
		}
	}

	if (last_frame_offset_reference)
	{
		*last_frame_offset_reference = current_offset;
	}

	if (key_frame_offset_reference)
	{
		*key_frame_offset_reference = key_frame_offset;
	}
}

string_id c_model_animation::get_string_id() const
{
	return name;
}

char const *c_model_animation::get_name() const
{
	return string_id_get_string_const(name);
}

long c_model_animation::get_total_keyframe_events() const
{
	return frame_events.count;
}

s_frame_event const *c_model_animation::get_keyframe_event(long index) const
{
	match_assert(THIS_FILE, 3021, index>=0 && index<frame_events.count);

	s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, index, s_frame_event);

	return event;
}

long c_model_animation::get_total_sound_events() const
{
	return sound_events.count;
}

s_sound_event const *c_model_animation::get_sound_event(long index) const
{
	match_assert(THIS_FILE, 3033, index>=0 && index<sound_events.count);

	s_sound_event const *event = TAG_BLOCK_GET_ELEMENT(&sound_events, index, s_sound_event);

	return event;
}

long c_model_animation::get_total_effect_events() const
{
	return effect_events.count;
}

s_effect_event const *c_model_animation::get_effect_event(long index) const
{
	match_assert(THIS_FILE, 3045, index>=0 && index<effect_events.count);

	s_effect_event const *event = TAG_BLOCK_GET_ELEMENT(&effect_events, index, s_effect_event);

	return event;
}

short c_model_animation::find_first_key_of_type(long type) const
{
	for (long i = 0; i < frame_events.count; i++)
	{
		s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, i, s_frame_event);

		if (event->event_type == type)
		{
			return event->frame_index;
		}
	}

	return NONE;
}

short c_model_animation::find_next_key_of_type(long type, long previous_frame) const
{
	for (long i = 0; i < frame_events.count; i++)
	{
		s_frame_event const *event = TAG_BLOCK_GET_ELEMENT(&frame_events, i, s_frame_event);

		if (event->event_type == type && event->frame_index > previous_frame)
		{
			return event->frame_index;
		}
	}

	return NONE;
}

short c_model_animation::find_first_sound_event(long *sound_reference_index) const
{
	if (sound_events.count > 0)
	{
		s_sound_event const *event = TAG_BLOCK_GET_ELEMENT(&sound_events, 0, s_sound_event);

		if (sound_reference_index)
		{
			*sound_reference_index = event->sound_index;
		}

		return event->frame_index;
	}

	return 0;
}

short c_model_animation::get_primary_key_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_primary_key_frame_bit);
}

short c_model_animation::get_secondary_key_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_secondary_key_frame_bit);
}

short c_model_animation::get_left_foot_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_left_foot_bit);
}

short c_model_animation::get_right_foot_frame_index() const
{
	return find_first_key_of_type(_animation_frame_event_right_foot_bit);
}

short c_model_animation::get_sound_frame_index() const
{
	return find_first_sound_event(NULL);
}

short c_model_animation::get_loop_frame_index() const
{
	return private_loop_frame_index;
}

short c_model_animation::get_frame_count() const
{
	return frame_count;
}

real c_model_animation::get_max_frame_time() const
{
	return frame_count - _real_epsilon;
}

real c_model_animation::get_frame_time_from_fractional_time(real fractional_time) const
{
	real time_limit = (frame_count - 1) + _real_epsilon;
	real frame_time = PIN(fractional_time * time_limit, 0.0f, time_limit);

	return frame_time;
}

short c_model_animation::get_animation_type() const
{
	return animation_type;
}

short c_model_animation::get_frame_info_type() const
{
	return frame_info_type;
}

short c_model_animation::get_node_count() const
{
	return node_count;
}

unsigned long c_model_animation::get_node_checksum() const
{
	return node_list_checksum;
}

short c_model_animation::get_sound_reference_index() const
{
	long result = NONE;

	find_first_sound_event(&result);

	return (short)result;
}

bool c_model_animation::same_variation_family(c_model_animation const *animation) const
{
	return runtime_parent_animation_index != NONE && runtime_parent_animation_index == animation->runtime_parent_animation_index;
}

bool c_model_animation::animation_is_world_relative() const
{
	return TEST_BIT(internal_flags, _animation_world_relative_bit);
}

char c_model_animation::get_static_node_flags_data_size() const
{
	return (char)data_sizes.get_static_node_flags_data_size();
}

char c_model_animation::get_animated_node_flags_data_size() const
{
	return (char)data_sizes.get_animated_node_flags_data_size();
}

short c_model_animation::get_movement_data_size() const
{
	return (short)data_sizes.get_movement_data_size();
}

short c_model_animation::get_pill_offset_data_size() const
{
	return (short)data_sizes.get_pill_offset_data_size();
}

short c_model_animation::get_default_data_size() const
{
	return (short)data_sizes.get_default_data_size();
}

long c_model_animation::get_uncompressed_data_size() const
{
	return data_sizes.get_uncompressed_data_size();
}

long c_model_animation::get_compressed_data_size() const
{
	return data_sizes.get_compressed_data_size();
}

bool c_model_animation::member_of_variation_family() const
{
	return runtime_parent_animation_index != NONE || next_animation_index != NONE;
}

c_model_animation_graph const *c_model_animation_graph::get(long index)
{
	c_model_animation_graph const *graph = (c_model_animation_graph const *)tag_get(MODEL_ANIMATION_GRAPH_TAG, index);

	match_assert(THIS_FILE, 3399, graph->test_inheritance_list());

	return graph;
}

c_model_animation_graph *c_model_animation_graph::get_writable(long index)
{
	c_model_animation_graph *graph = (c_model_animation_graph *)tag_get(MODEL_ANIMATION_GRAPH_TAG, index);

	return graph;
}

c_model_animation const *c_model_animation_graph::get_local_animation(long index) const
{
	c_model_animation const *result = NULL;

	if (index != NONE)
	{
#ifdef OPENH2_NATIVE
		/* port: resolve local and inherited animations within the loaded map. */
		if (index < 0 || index >= resources.animations.count ||
			!cache_file_tag_block_valid<c_model_animation>(resources.animations))
			throw std::runtime_error("Invalid local animation");
#endif
		match_assert(THIS_FILE, 3415, index >= 0);
		match_assert(THIS_FILE, 3416, index < resources.animations.count);

		result = TAG_BLOCK_GET_ELEMENT(&resources.animations, index, c_model_animation);
	}

	return result;
}

c_model_animation *c_model_animation_graph::get_local_writable_animation(long index)
{
	c_model_animation *result = NULL;

	if (index != NONE)
	{
		match_assert(THIS_FILE, 3430, index >= 0);
		match_assert(THIS_FILE, 3431, index < resources.animations.count);

		result = TAG_BLOCK_GET_ELEMENT(&resources.animations, index, c_model_animation);
	}

	return result;
}

c_model_animation const *c_model_animation_graph::get_animation(c_animation_id animation_id) const
{
	c_model_animation const *result = NULL;

	if (animation_id.valid())
	{
		if (animation_id.subgraph() == NONE)
		{
			result = get_local_animation(animation_id.index());
		}
		else
		{
			c_model_animation_graph const *graph = get_inherited_graph(animation_id.subgraph());

			result = graph->get_local_animation(animation_id.index());
		}
	}

	if (result)
	{
		precache_animation(animation_id);
	}

	return result;
}

c_model_animation const *c_model_animation_graph::get_animation_interface(c_animation_id animation_id) const
{
	return get_animation(animation_id);
}

animation_aiming_screen_bounds const *c_model_animation_graph::get_local_blend_screen_bounds(long index) const
{
	match_assert(THIS_FILE, 3472, index>=0 && index<resources.blend_screens.count);

	s_animation_blend_screen const *blend_screen = TAG_BLOCK_GET_ELEMENT(&resources.blend_screens, index, s_animation_blend_screen);

	return &blend_screen->bounds;
}

animation_aiming_screen_bounds const *c_model_animation_graph::get_blend_screen_bounds(c_animation_id animation_id) const
{
	animation_aiming_screen_bounds const *result = NULL;
	c_model_animation const *animation = NULL;
	c_model_animation_graph const *graph = this;

	if (animation_id.valid())
	{
		precache_animation(animation_id);

		if (animation_id.subgraph() != NONE)
		{
			graph = get_inherited_graph(animation_id.subgraph());
		}

		animation = graph->get_local_animation(animation_id.index());

		if (animation->blend_screen_index != NONE)
		{
			result = graph->get_local_blend_screen_bounds(animation->blend_screen_index);
		}
	}

	return result;
}

c_model_animation_graph const *c_model_animation_graph::get_parent_graph() const
{
	c_model_animation_graph const *graph = NULL;

	match_assert(THIS_FILE, 3506, test_inheritance_list());

	if (resources.parent_tag_reference.index != NONE)
	{
		graph = get(resources.parent_tag_reference.index);
	}

	return graph;
}

#ifdef OPENH2_NATIVE
/* port: both matrix builders walk a single tree rooted at node zero. */
bool animation_graph_nodes_valid(c_model_animation_graph const *graph, long size)
{
	if (!graph || (unsigned long)graph % alignof(c_model_animation_graph) || size < (long)sizeof(*graph))
		return false;

	tag_block const &nodes = graph->resources.node_list;
	if (!nodes.count)
		return true;
	unsigned long offset = (unsigned long)nodes.address - (unsigned long)graph;
	if (nodes.count < 0 || nodes.count > MAXIMUM_NODES_PER_MODEL || !nodes.address ||
		offset < sizeof(*graph) || offset % alignof(animation_graph_node) || offset >= (unsigned long)size ||
		(unsigned long)nodes.count > (size - offset) / sizeof(animation_graph_node))
		return false;

	animation_graph_node const *root = graph->get_node(0);
	if (root->parent_node_index != NONE || root->next_sibling_node_index != NONE)
		return false;

	bool visited[MAXIMUM_NODES_PER_MODEL] = {};
	short node_stack[MAXIMUM_NODES_PER_MODEL];
	node_stack[0] = 0;
	visited[0] = true;
	long write_index = 1;
	for (long read_index = 0; read_index < write_index; read_index++)
	{
		short parent = node_stack[read_index];
		short child = graph->get_node(parent)->first_child_node_index;
		while (child != NONE)
		{
			if (child < 0 || child >= nodes.count || visited[child] || write_index >= nodes.count)
				return false;
			animation_graph_node const *node = graph->get_node(child);
			if (node->parent_node_index != parent)
				return false;
			node_stack[write_index++] = child;
			visited[child] = true;
			child = node->next_sibling_node_index;
		}
	}
	return write_index == nodes.count;
}
#endif

animation_graph_node *c_model_animation_graph::get_node(long index) const
{
	return TAG_BLOCK_GET_ELEMENT(&resources.node_list, index, animation_graph_node);
}

c_model_animation_graph const *c_model_animation_graph::get_inherited_graph(long index) const
{
	match_assert(THIS_FILE, 3523, index>=0 && index<runtime_data.inheritence_block.count);
	match_assert(THIS_FILE, 3524, test_inheritance_list());

	c_model_animation_graph const *graph = NULL;

	if (index < runtime_data.inheritence_block.count)
	{
		s_animation_inheritence const *inheritence_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, index, s_animation_inheritence);

		if (inheritence_data->inherited_tag_reference.index != NONE)
		{
			graph = get(inheritence_data->inherited_tag_reference.index);
		}
	}

	match_assert(THIS_FILE, 3536, graph!=NULL);

	return graph;
}

s_animation_inheritence const *c_model_animation_graph::get_node_remap_data_for_animation(long graph_index, c_animation_id animation_id) const
{
	s_animation_inheritence const *inheritence_data = NULL;

	if (animation_id.valid() && animation_id.subgraph() >= 0 && animation_id.subgraph() < runtime_data.inheritence_block.count)
	{
		precache_animation(animation_id);

		s_animation_inheritence const *this_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, animation_id.subgraph(), s_animation_inheritence);

		match_assert(THIS_FILE, 3553, this_data->inherited_tag_reference.index!=NONE);

		if (this_data->inherited_tag_reference.index != NONE
			&& this_data->node_remap_flags.count > 0
			&& this_data->node_remap.count > 0
			&& this_data->node_remap_flags.address
			&& this_data->node_remap.address)
		{
			inheritence_data = this_data;
		}
		else
		{
			match_assert(THIS_FILE, 3566, graph_index!=NONE);

			if (this_data->inherited_tag_reference.index != NONE)
			{
				c_model_animation const *animation = get_animation(animation_id);

				error(_error_category_animation, _error_silent, "### WARNING Animation Graph [%s]: Inheritance data for %s in subgraph #%i (%s) is bad.",
					tag_get_name(graph_index),
					string_id_get_string_const(animation->name),
					animation_id.subgraph(),
					tag_get_name(this_data->inherited_tag_reference.index));
			}
			else
			{
				error(_error_category_animation, _error_silent, "### WARNING Animation Graph [%s]: Inheritance data is unusable for subgraph #%i.",
					tag_get_name(graph_index),
					animation_id.subgraph());
			}
		}
	}

	return inheritence_data;
}

short c_model_animation_graph::get_node_count() const
{
	return (short)resources.node_list.count;
}

short c_model_animation_graph::get_animation_count() const
{
	return (short)resources.animations.count;
}

c_weapon_class const *c_animation_mode::find_class(string_id class_name) const
{
	c_weapon_class const *result = (c_weapon_class const *)find_named_block_entry_with_size(&weapon_class, class_name, sizeof(c_weapon_class));

	return result;
}

c_weapon_type const *c_weapon_class::find_type(string_id type_name) const
{
	c_weapon_type const *result = (c_weapon_type const *)find_named_block_entry_with_size(&types, type_name, sizeof(c_weapon_type));

	return result;
}

c_animation_id c_weapon_type::find_action(string_id name) const
{
	c_animation_id result;
	s_animation_entry const *entry = (s_animation_entry const *)find_named_block_entry_with_size(&actions, name, sizeof(s_animation_entry));

	if (entry)
	{
		result = entry->animation;
	}

	return result;
}

c_animation_id c_weapon_type::find_overlay(string_id name) const
{
	c_animation_id result;
	s_animation_entry const *entry = (s_animation_entry const *)find_named_block_entry_with_size(&overlays, name, sizeof(s_animation_entry));

	if (entry)
	{
		result = entry->animation;
	}

	return result;
}

c_animation_id c_weapon_type::find_damage_animation(string_id name, long direction_index, long region_index) const
{
	c_animation_id result;
	s_animation_damage_actions const *damage_action = (s_animation_damage_actions const *)find_named_block_entry_with_size(&damage_animations, name, sizeof(s_animation_damage_actions));

	if (damage_action)
	{
		s_animation_damage_direction const *direction = TAG_BLOCK_GET_ELEMENT(&damage_action->direction, direction_index, s_animation_damage_direction);
		c_animation_id const *entry = TAG_BLOCK_GET_ELEMENT(&direction->region, region_index, c_animation_id);

		result = *entry;
	}

	return result;
}

c_animation_id c_weapon_type::find_transition(string_id src_action, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const
{
	c_animation_id result;

	for (long source_index = 0; source_index < transitions.count; source_index++)
	{
		s_animation_transition_source const *transition_set = TAG_BLOCK_GET_ELEMENT(&transitions, source_index, s_animation_transition_source);

		if (transition_set->state.name == src_action
			&& transition_set->state.index_a == src_index_a
			&& transition_set->state.index_b == src_index_b)
		{
			for (long dest_index = 0; dest_index < transition_set->destinations.count; dest_index++)
			{
				s_animation_transition_destination const *destination = TAG_BLOCK_GET_ELEMENT(&transition_set->destinations, dest_index, s_animation_transition_destination);

				if (destination->mode_name == dest_mode
					&& destination->state.name == dest_action
					&& destination->state.index_a == dest_index_a
					&& destination->state.index_b == dest_index_b
					&& destination->state.transition_type == transition_type)
				{
					result = destination->animation;

					return result;
				}
			}
		}
	}

	return result;
}

c_animation_mode const *c_model_animation_graph::find_mode(string_id name) const
{
	c_animation_mode const *result = (c_animation_mode const *)find_named_block_entry_with_size(&contents.modes, name, sizeof(c_animation_mode));

	return result;
}

c_vehicle_suspension const *c_model_animation_graph::find_suspension(string_id name) const
{
	c_vehicle_suspension const *result = (c_vehicle_suspension const *)find_named_block_entry_with_size(&contents.suspensions, name, sizeof(c_vehicle_suspension));

	return result;
}

s_object_overlay const *c_model_animation_graph::find_object_overlay(string_id name) const
{
	s_object_overlay const *result = (s_object_overlay const *)find_named_block_entry_with_size(&contents.object_overlays, name, sizeof(s_object_overlay));

	return result;
}

c_weapon_class const *c_model_animation_graph::find_weapon_class(string_id mode_name, string_id class_name) const
{
	c_weapon_class const *result = NULL;
	c_animation_mode const *mode = find_mode(mode_name);

	if (mode)
	{
		result = mode->find_class(class_name);
	}

	return result;
}

c_weapon_type const *c_model_animation_graph::find_weapon_type(string_id mode_name, string_id class_name, string_id type_name) const
{
	c_weapon_type const *result = NULL;
	c_weapon_class const *weapon_class = find_weapon_class(mode_name, class_name);

	if (weapon_class)
	{
		result = weapon_class->find_type(type_name);
	}

	return result;
}

string_id c_model_animation_graph::find_weapon_class_name(string_id weapon_name) const
{
	string_id weapon_class_name = _string_id_invalid;
	s_weapon_class_listing const *entry = (s_weapon_class_listing const *)find_named_block_entry_with_size(&runtime_data.weapon_block, weapon_name, sizeof(s_weapon_class_listing));

	if (entry)
	{
		weapon_class_name = entry->weapon_class;
	}

	return weapon_class_name;
}

c_animation_id c_model_animation_graph::find_state_animation_in_mode(string_id mode_name, string_id state_name, string_id *weapon_class_name, string_id *weapon_type_name) const
{
	c_animation_id animation_id;
	c_animation_mode const *mode = find_mode(mode_name);

	if (mode)
	{
		for (long class_index = 0; class_index < mode->weapon_class.count; class_index++)
		{
			c_weapon_class const *weapon_class = TAG_BLOCK_GET_ELEMENT(&mode->weapon_class, class_index, c_weapon_class);

			for (long type_index = 0; type_index < weapon_class->types.count; type_index++)
			{
				c_weapon_type const *weapon_type = TAG_BLOCK_GET_ELEMENT(&weapon_class->types, type_index, c_weapon_type);

				animation_id = weapon_type->find_action(state_name);

				if (animation_id.valid())
				{
					if (weapon_class_name)
					{
						*weapon_class_name = weapon_class->name;
					}

					if (weapon_type_name)
					{
						*weapon_type_name = weapon_type->name;
					}

					return animation_id;
				}
			}
		}
	}

	animation_id.clear();

	return animation_id;
}

c_animation_id c_model_animation_graph::find_action(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_action(action_name);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(mode_name, weapon_class_name, weapon_name, true, false);
			precache_animations_in_precache_lists(search_mode_name, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_overlay(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id overlay_name, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_overlay(overlay_name);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(mode_name, weapon_class_name, weapon_name, true, false);
			precache_animations_in_precache_lists(search_mode_name, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_damage_animation(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id damage_name, long direction, long region, string_id *actual_mode_name, string_id *actual_weapon_class_name, string_id *actual_weapon_type_name) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_damage_animation(damage_name, direction, region);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (actual_mode_name)
		{
			*actual_mode_name = search_mode_name;
		}

		if (actual_weapon_class_name)
		{
			*actual_weapon_class_name = search_weapon_class_name;
		}

		if (actual_weapon_type_name)
		{
			*actual_weapon_type_name = search_weapon_type_name;
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
		}
	}

	return animation_id;
}

c_animation_id c_model_animation_graph::find_transition(string_id mode_name, string_id weapon_class_name, string_id weapon_name, string_id action_name, char src_index_a, char src_index_b, string_id dest_mode, string_id dest_action, char dest_index_a, char dest_index_b, char transition_type) const
{
	c_animation_id animation_id;

	if (weapon_class_name != NONE)
	{
		string_id search_mode_name = _string_id_invalid;
		string_id search_weapon_class_name = _string_id_invalid;
		string_id search_weapon_type_name = _string_id_invalid;
		c_animation_search_path_iterator iterator;

		iterator.begin(this, mode_name, weapon_class_name, weapon_name);

		c_weapon_type const *weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);

		while (!animation_id.valid() && weapon_type)
		{
			animation_id = weapon_type->find_transition(action_name, src_index_a, src_index_b, dest_mode, dest_action, dest_index_a, dest_index_b, transition_type);

			if (!animation_id.valid())
			{
				weapon_type = iterator.get_next_weapon_type(&search_mode_name, &search_weapon_class_name, &search_weapon_type_name);
			}
		}

		if (animation_id.valid())
		{
			precache_animation(animation_id);
			precache_animations_in_precache_lists(dest_mode, search_weapon_class_name, search_weapon_type_name, true, false);
		}
	}

	return animation_id;
}

bool c_model_animation_graph::find_next_object_overlay(object_overlay_iterator *iterator) const
{
	short next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4005, next_index>=0);

	if (next_index < contents.object_overlays.count)
	{
		iterator->index = next_index;

		s_object_overlay const *overlay = TAG_BLOCK_GET_ELEMENT(&contents.object_overlays, iterator->index, s_object_overlay);

		iterator->object_function_reference = overlay->object_function_reference;
		iterator->mode = overlay->mode;
		iterator->animation_id = overlay->animation;

		if (iterator->animation_id.valid())
		{
			precache_animation(iterator->animation_id);
		}

		return true;
	}

	return false;
}

bool c_model_animation_graph::find_next_vehicle_suspension(suspension_animation_iterator *iterator) const
{
	short next_index = iterator->index + 1;

#ifdef OPENH2_NATIVE
	/* port: the vehicle stores one measurement per suspension animation. */
	if (next_index < 0 || contents.suspensions.count > MAXIMUM_NUMBER_OF_SUSPENSION_ANIMATIONS ||
		!cache_file_tag_block_valid<c_vehicle_suspension>(contents.suspensions))
		throw std::runtime_error("Invalid vehicle suspension animations");
#endif
	match_assert(THIS_FILE, 4033, next_index>=0);

	if (next_index < contents.suspensions.count)
	{
		iterator->index = next_index;

		c_vehicle_suspension const *suspension = TAG_BLOCK_GET_ELEMENT(&contents.suspensions, iterator->index, c_vehicle_suspension);

		iterator->animation_id = suspension->animation;
		iterator->compression_distance = suspension->compression_distance;
		iterator->extension_distance = suspension->extension_distance;
		iterator->marker_name = suspension->marker_name;
		iterator->offset = suspension->offset;
		iterator->suspension_index = next_index;
		iterator->region_name = suspension->region_name;
		iterator->destroyed_compression_distance = suspension->destroyed_compression_distance;
		iterator->destroyed_extension_distance = suspension->destroyed_extension_distance;
		iterator->destroyed_offset = suspension->destroyed_offset;

		if (iterator->animation_id.valid())
		{
			precache_animation(iterator->animation_id);
		}

		return true;
	}

	return false;
}

bool c_model_animation_graph::find_next_mode_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 4066, iterator);

	long next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4069, next_index>=0);

	bool finished = false;

	while (!finished)
	{
		c_animation_mode const *mode = NULL;

		while (iterator->pass < ik_point_iterator::k_total_mode_search_passes && !mode)
		{
			switch (iterator->pass)
			{
			case ik_point_iterator::_source_mode:
				mode = find_mode(iterator->mode_name);
				break;
			case ik_point_iterator::_universal_mode:
				mode = find_mode(_string_id_any);
				break;
			}

			if (!mode)
			{
				iterator->pass++;
				next_index = 0;
			}
		}

		if (mode)
		{
			if (next_index < mode->ik_points.count)
			{
				s_animation_ik_point const *ik_point = TAG_BLOCK_GET_ELEMENT(&mode->ik_points, next_index, s_animation_ik_point);

				iterator->marker_name = ik_point->marker;
				iterator->attach_to_marker_name = ik_point->parent;
				iterator->index = (short)next_index;

				return true;
			}

			/* an original bug: next_index is not set back to 0, so the next pass skips as many points as this one had */
			iterator->pass++;
		}
		else
		{
			finished = true;
		}
	}

	return false;
}

bool c_model_animation_graph::find_next_weapon_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 4122, iterator);

	long next_index = iterator->index + 1;

	match_assert(THIS_FILE, 4125, next_index>=0);

	bool finished = false;

	while (!finished)
	{
		c_weapon_class const *weapon_class = NULL;

		while (iterator->pass < ik_point_iterator::k_total_weapon_search_passes && !weapon_class)
		{
			switch (iterator->pass)
			{
			case ik_point_iterator::_source_mode_and_weapon:
				weapon_class = find_weapon_class(iterator->mode_name, iterator->weapon_class_name);
				break;
			case ik_point_iterator::_source_mode_universal_weapon:
				weapon_class = find_weapon_class(iterator->mode_name, _string_id_any);
				break;
			case ik_point_iterator::_universal_mode_source_weapon:
				weapon_class = find_weapon_class(_string_id_any, iterator->weapon_class_name);
				break;
			case ik_point_iterator::_universal_mode_universal_weapon:
				weapon_class = find_weapon_class(_string_id_any, _string_id_any);
				break;
			}

			if (!weapon_class)
			{
				iterator->pass++;
				next_index = 0;
			}
		}

		if (weapon_class)
		{
			if (next_index < weapon_class->ik_points.count)
			{
				s_animation_ik_point const *ik_point = TAG_BLOCK_GET_ELEMENT(&weapon_class->ik_points, next_index, s_animation_ik_point);

				iterator->marker_name = ik_point->marker;
				iterator->attach_to_marker_name = ik_point->parent;
				iterator->index = (short)next_index;

				return true;
			}

			/* an original bug: next_index is not set back to 0, so the next pass skips as many points as this one had */
			iterator->pass++;
		}
		else
		{
			finished = true;
		}
	}

	return false;
}

c_animation_id c_model_animation_graph::find_animation(string_id name) const
{
	c_animation_id animation_id;
	c_model_animation_graph const *graph = this;
	long subgraph = NONE;

	while (graph && !animation_id.valid())
	{
		for (long i = 0; i < graph->resources.animations.count; i++)
		{
			c_model_animation const *animation = graph->get_local_animation(i);

			if (animation->name == name)
			{
				animation_id.set_subgraph((short)subgraph);
				animation_id.set_index((short)i);
				break;
			}
		}

		if (!animation_id.valid())
		{
			subgraph++;

			if (subgraph < runtime_data.inheritence_block.count)
			{
				graph = get_inherited_graph(subgraph);
			}
			else
			{
				graph = NULL;
			}
		}
	}

	if (animation_id.valid())
	{
		precache_animation(animation_id);
	}

	return animation_id;
}

void c_model_animation_graph::node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_point3d const *origin, real_vector3d const *forward, real_vector3d const *up) const
{
	real_matrix4x3 root_matrix;

	matrix4x3_from_point_and_vectors(&root_matrix, origin, forward, up);

	node_matrices_from_orientations(node_matrices, node_orientations, &root_matrix);
}

void c_model_animation_graph::node_matrices_from_orientations(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix) const
{
	if (resources.node_list.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 1;

		node_stack[0] = 0;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			animation_graph_node const *node = get_node(node_index);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);
			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 4268, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 4274, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

/* The child node is mirrored and attached to the alternate parent. */
void c_model_animation_graph::node_matrices_from_orientations_with_reparenting(real_matrix4x3 *node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix, short child_node_index, short alternate_parent_node_index) const
{
	match_assert(THIS_FILE, 4297, child_node_index != NONE);
	match_assert(THIS_FILE, 4298, alternate_parent_node_index != NONE);
	match_assert(THIS_FILE, 4299, alternate_parent_node_index < child_node_index);

	if (resources.node_list.count > 0)
	{
		long node_stack[MAXIMUM_NODES_PER_MODEL];
		long read_index = 0;
		long write_index = 1;

		node_stack[0] = 0;

		while (read_index != write_index)
		{
			long node_index = node_stack[read_index++];
			animation_graph_node const *node = get_node(node_index);
			real_matrix4x3 const *parent_matrix = node_index == 0 ? root_matrix : &node_matrices[node->parent_node_index];
			real_matrix4x3 orientation_matrix;

			matrix4x3_from_orientation(&orientation_matrix, &node_orientations[node_index]);

			if (child_node_index == node_index)
			{
				real_point3d child_pos;
				real_vector3d child_forward;
				real_vector3d child_up;

				parent_matrix = &node_matrices[alternate_parent_node_index];

				matrix4x3_to_point_and_vectors(&orientation_matrix, &child_pos, &child_forward, &child_up);
				child_pos.y = -child_pos.y;
				child_forward.j = -child_forward.j;
				child_up.j = -child_up.j;
				matrix4x3_from_point_and_vectors(&orientation_matrix, &child_pos, &child_forward, &child_up);
			}

			matrix4x3_multiply(parent_matrix, &orientation_matrix, &node_matrices[node_index]);

			if (node->next_sibling_node_index != NONE)
			{
				match_assert(THIS_FILE, 4342, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->next_sibling_node_index;
			}

			if (node->first_child_node_index != NONE)
			{
				match_assert(THIS_FILE, 4348, write_index<MAXIMUM_NODES_PER_MODEL);
				node_stack[write_index++] = node->first_child_node_index;
			}
		}
	}
}

long c_model_animation_graph::find_node(string_id name) const
{
	for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
	{
		struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

		if (animation_graph_node->name == name)
		{
			return animation_graph_node_index;
		}
	}

	return NONE;
}

long c_model_animation_graph::find_node_with_flags(unsigned long flags) const
{
	for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
	{
		struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

		if ((animation_graph_node->model_flags & flags) == flags)
		{
			return animation_graph_node_index;
		}
	}

	return NONE;
}

bool c_model_animation_graph::build_model_mapping_table(long model_index, long *model_node_count, long *model_node_indices_to_animation_node_indices) const
{
	render_model_definition const *model = (render_model_definition const *)tag_get(RENDER_MODEL_DEFINITION_TAG, model_index);
	bool success = true;
	long model_node_index;

	match_assert(THIS_FILE, 4396, model_node_count);
	match_assert(THIS_FILE, 4397, model_node_indices_to_animation_node_indices);

	*model_node_count = model->nodes.count;

	for (model_node_index = 0; model_node_index < model->nodes.count; model_node_index++)
	{
		render_model_node const *model_node = TAG_BLOCK_GET_ELEMENT(&model->nodes, model_node_index, render_model_node const);
		long matching_animation_graph_node_index = NONE;

		for (long animation_graph_node_index = 0; animation_graph_node_index < resources.node_list.count; animation_graph_node_index++)
		{
			struct animation_graph_node const *animation_graph_node = get_node(animation_graph_node_index);

			if (*(string_id const *)&model_node->name == animation_graph_node->name)
			{
				matching_animation_graph_node_index = animation_graph_node_index;
				break;
			}
		}

		model_node_indices_to_animation_node_indices[model_node_index] = matching_animation_graph_node_index;

		if (matching_animation_graph_node_index == NONE)
		{
			error(_error_category_animation, _error_silent, "### WARNING first-person model %s node %s couldn't find a matching node in animation rig and will animate incorrectly!",
				tag_name_strip_path(tag_get_name(model_index)), model_node->name.get_string());
			success = false;
		}
	}

	return success;
}

animation_graph_sound_reference const *c_model_animation_graph::get_sound_reference(long index) const
{
	return index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&resources.sound_references, index, animation_graph_sound_reference const);
}

animation_graph_effect_reference const *c_model_animation_graph::get_effect_reference(long index) const
{
	return index == NONE ? NULL : TAG_BLOCK_GET_ELEMENT(&resources.effect_references, index, animation_graph_effect_reference const);
}

void *find_named_block_entry_with_size(tag_block const *block, string_id label, long size)
{
	long total_count = block->count;
	void *result = NULL;
	c_profile_section_scoped profile_scope_find_named_block_entry_with_size(&profile_section_find_named_block_entry_with_size);
	long range_start = 0;
	long range_end = total_count - 1;
	bool finished = false;

	while (result == NULL && !finished && range_end >= range_start)
	{
		finished = range_start == range_end;

		long test_entry = (range_start + range_end) >> 1;
		string_id *element_label = (string_id *)tag_block_get_element_with_size(block, test_entry, size);

		if (*element_label == label)
		{
			result = element_label;
		}
		else if (*element_label > label)
		{
			range_end = test_entry - 1;
		}
		else if (*element_label < label)
		{
			range_start = test_entry + 1;
		}
	}

	return result;
}

bool c_model_animation_graph::animation_is_part_of_a_variation_chain(c_animation_id animation_id) const
{
	bool result = false;

	if (animation_id.valid())
	{
		c_model_animation const *animation = get_animation(animation_id);

		result = animation->runtime_parent_animation_index != NONE || animation->next_animation_index != NONE;
	}

	return result;
}

c_animation_id c_model_animation_graph::find_top_of_variation_chain(c_animation_id animation_id) const
{
	c_animation_id result = animation_id;

	if (animation_is_part_of_a_variation_chain(animation_id))
	{
		c_model_animation const *animation = get_animation(animation_id);

		if (animation->runtime_parent_animation_index != NONE)
		{
			result.set_index(animation->runtime_parent_animation_index);
		}
	}

	return result;
}

c_animation_id c_model_animation_graph::choose_random_permutation(c_animation_id animation_id, bool randomness_affects_game_state) const
{
	if (animation_id.valid())
	{
		match_assert(THIS_FILE, 6136, test_inheritance_list());
		match_assert(THIS_FILE, 6138, animation_id.subgraph() >= NONE && animation_id.subgraph()<runtime_data.inheritence_block.count);

		if (animation_is_part_of_a_variation_chain(animation_id))
		{
			c_model_animation_graph const *local_graph = this;

			if (animation_id.subgraph() != NONE)
			{
				local_graph = get_inherited_graph(animation_id.subgraph());
			}

			animation_id = find_top_of_variation_chain(animation_id);

			match_assert(THIS_FILE, 6150, animation_id.index() >= 0 && animation_id.index()<local_graph->resources.animations.count);

			c_model_animation const *animation = local_graph->get_local_animation(animation_id.index());

			if (animation->weight < 1.0f)
			{
				real random_number;

				if (randomness_affects_game_state)
				{
					random_number = _real_random(get_random_seed_address(), "animation-permutation", THIS_FILE, 6163);
				}
				else
				{
					random_number = _real_random(get_local_random_seed_address(), NULL, THIS_FILE, 6167);
				}

				while (animation->next_animation_index != NONE)
				{
					match_assert(THIS_FILE, 6173, animation->next_animation_index >= 0 && animation->next_animation_index<local_graph->resources.animations.count);

					if (random_number <= animation->weight)
					{
						break;
					}

					animation_id.set_index(animation->next_animation_index);
					animation = local_graph->get_local_animation(animation->next_animation_index);
				}
			}
		}

		match_assert(THIS_FILE, 6189, animation_id.valid());

		if (animation_id.valid())
		{
			precache_animation(animation_id);
		}
	}

	return animation_id;
}

long c_model_animation_graph::count_max_chain_length_below_node(long node_index) const
{
	long result = 0;

	if (node_index != NONE)
	{
		animation_graph_node const *node = get_node(node_index);

		if (node->first_child_node_index != NONE)
		{
			long sub_nodes = count_max_chain_length_below_node(node->first_child_node_index);
			animation_graph_node const *child_node = get_node(node->first_child_node_index);

			while (child_node->next_sibling_node_index != NONE)
			{
				long max_below_sibling = count_max_chain_length_below_node(child_node->next_sibling_node_index);

				sub_nodes = MAX(sub_nodes, max_below_sibling);
				child_node = get_node(child_node->next_sibling_node_index);
			}

			result = sub_nodes + 1;
		}
	}

	return result;
}

long c_model_animation_graph::count_chain_length_above_node(long node_index) const
{
	long result = 0;
	animation_graph_node const *node = get_node(node_index);

	if (node->parent_node_index != NONE)
	{
		result = count_chain_length_above_node(node->parent_node_index) + 1;
	}

	return result;
}

void suspension_animation_iterator::clear()
{
	marker_name = _string_id_invalid;
	offset = 0.0f;
	extension_distance = 0.0f;
	compression_distance = 0.0f;
	suspension_index = NONE;
	animation_id.clear();
	subgraph = NONE;
	index = NONE;
}

void ik_point_iterator::clear()
{
	marker_name = _string_id_invalid;
	attach_to_marker_name = _string_id_invalid;
	index = NONE;
	pass = 0;
	mode_name = _string_id_invalid;
	weapon_class_name = _string_id_invalid;
}

void c_model_animation_graph::build_left_arm_node_flags()
{
	long node_index = find_node(_string_id_l_clavicle);

	if (node_index == NONE)
	{
		node_index = find_node(_string_id_l_upperarm);
	}

	if (node_index != NONE)
	{
		animation_graph_node *node = get_node(node_index);

		SET_FLAG(node->model_flags, k_animation_node_model_left_arm_bit, true);
		set_left_arm_node_flags_recursive(this, node->first_child_node_index);
	}
}

static void set_left_arm_node_flags_recursive(c_model_animation_graph *graph, long node_index)
{
	if (node_index != NONE)
	{
		animation_graph_node *node = graph->get_node(node_index);

		SET_FLAG(node->model_flags, k_animation_node_model_left_arm_bit, true);
		set_left_arm_node_flags_recursive(graph, node->first_child_node_index);
		set_left_arm_node_flags_recursive(graph, node->next_sibling_node_index);
	}
}

void c_model_animation_graph::build_runtime_arm_node_bit_vectors()
{
	runtime_data.left_arm_bit_vector.clear();
	runtime_data.right_arm_bit_vector.clear();

	match_assert(THIS_FILE, 7240, get_node_count() <= k_max_nodes_per_animation);

	for (long node_index = 0; node_index < get_node_count(); node_index++)
	{
		animation_graph_node const *node = get_node(node_index);
		bool left_arm_node = TEST_FLAG(node->model_flags, k_animation_node_model_left_arm_bit);

		runtime_data.left_arm_bit_vector.set(node_index, left_arm_node);
		runtime_data.right_arm_bit_vector.set(node_index, !left_arm_node);
	}
}

s_additional_node_data const *c_model_animation_graph::get_additional_node_data(long node_index) const
{
	match_assert(THIS_FILE, 7255, node_index>=0);

	if (node_index < additional_node_data.count)
	{
		return TAG_BLOCK_GET_ELEMENT(&additional_node_data, node_index, s_additional_node_data const);
	}

	return NULL;
}

byte const *c_model_animation_graph::get_animation_data_address(c_animation_id animation_id) const
{
	match_assert(THIS_FILE, 7296, animation_id.valid());

	c_model_animation_graph const *parent_graph = this;

	if (animation_id.subgraph() != NONE)
	{
		parent_graph = get_inherited_graph(animation_id.subgraph());
	}

	match_assert(THIS_FILE, 7303, parent_graph != NULL);

	return parent_graph->get_animation_data_address_from_local_animation(animation_id.index());
}

#ifdef OPENH2_NATIVE
/* port: validate the layout before computing offsets into the animation block. */
static bool animation_data_sizes_valid(c_model_animation const *animation, long available)
{
	c_animation_data_sizes const &sizes = animation->data_sizes;
	long default_size = sizes.get_default_data_size();
	long compressed_size = sizes.get_compressed_data_size();
	long flag_size = BIT_VECTOR_SIZE_IN_LONGS(animation->node_count) * sizeof(unsigned long) * k_total_orientation_components;
	if (!animation->node_count || animation->node_count >= k_max_nodes_per_animation ||
		sizes.get_static_node_flags_data_size() != (default_size ? flag_size : 0) ||
		sizes.get_animated_node_flags_data_size() != (compressed_size ? flag_size : 0) ||
		(default_size && default_size < (long)sizeof(s_animation_codec_header)) ||
		(compressed_size && compressed_size < (long)sizeof(s_animation_codec_header)))
		return false;

	long parts[] = {default_size, compressed_size, sizes.get_static_node_flags_data_size(),
		sizes.get_animated_node_flags_data_size(), sizes.get_movement_data_size(),
		sizes.get_pill_offset_data_size(), sizes.get_uncompressed_data_size()};
	for (long size : parts)
	{
		if (size < 0 || size > available)
			return false;
		available -= size;
	}
	return default_size || compressed_size;
}

/* port: codec zero has no decompression functions. */
static bool animation_codec_header_valid(byte const *data, long node_count)
{
	if (!data || (unsigned long)data % alignof(s_animation_codec_header))
		return false;
	s_animation_codec_header const *header = (s_animation_codec_header const *)data;
	return header->compression_type > _no_compression_codec && header->compression_type < k_total_animation_codecs &&
		header->total_rotated_nodes <= node_count && header->total_translated_nodes <= node_count &&
		header->total_scaled_nodes <= node_count;
}
#endif

byte const *c_model_animation_graph::get_animation_data_address_from_local_animation(long local_index) const
{
	byte const *result = NULL;
	c_model_animation const *animation = get_local_animation(local_index);
#ifdef OPENH2_NATIVE
	/* port: data retrieval requires a concrete animation. */
	if (!animation)
		throw std::runtime_error("Missing local animation");
#endif

	if (TEST_FLAG(animation->internal_flags, _animation_written_to_cache_bit))
	{
#ifdef OPENH2_NATIVE
		/* port: resolve the containing block before doing offset arithmetic. */
		if (animation->parent_graph_block_index < 0 || animation->parent_graph_block_index >= animation_cache_blocks.count ||
			!cache_file_tag_block_valid<s_animation_block_info>(animation_cache_blocks))
			throw std::runtime_error("Invalid animation block");
#endif
		match_assert(THIS_FILE, 7317, animation->animation_tag_data.size == 0);
		match_assert(THIS_FILE, 7318, animation->parent_graph_block_index != NONE);
		match_assert(THIS_FILE, 7319, animation->parent_graph_block_index < animation_cache_blocks.count);

		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, animation->parent_graph_block_index, s_animation_block_info);

#ifdef OPENH2_NATIVE
		/* port: keep the complete animation within the cache block. */
		long offset = animation->parent_graph_block_offset;
		if (!subblock_info->written_to_cache || offset < 0 || offset > subblock_info->animation_block_size ||
			!animation_data_sizes_valid(animation, subblock_info->animation_block_size - offset))
			throw std::runtime_error("Invalid animation size");
#endif
		match_assert(THIS_FILE, 7323, subblock_info->written_to_cache== true);
		match_assert(THIS_FILE, 7324, animation->parent_graph_block_offset>=0);
		match_assert(THIS_FILE, 7325, animation->parent_graph_block_offset + animation->data_sizes.total_size() <= subblock_info->animation_block_size);

		result = (byte const *)animation_cache_retrieve_data(subblock_info, animation->name);
#ifdef OPENH2_NATIVE
		/* port: no data is available after a failed cache read. */
		if (!result)
			throw std::runtime_error("Animation block unavailable");
#endif
		result += animation->parent_graph_block_offset;
	}
	else
	{
#ifdef OPENH2_NATIVE
		/* port: inline animations use the same layout within tag storage. */
		tag_block data = { animation->animation_tag_data.size, animation->animation_tag_data.address };
		if (!cache_file_tag_block_valid<byte>(data) || !animation_data_sizes_valid(animation, data.count))
			throw std::runtime_error("Invalid inline animation");
#endif
		match_assert(THIS_FILE, 7332, animation->animation_tag_data.size != 0);

		result = (byte const *)tag_data_get_pointer(&animation->animation_tag_data, 0, 0);
	}

#ifdef OPENH2_NATIVE
	/* port: validate both parts before any component is decompressed. */
	c_animation_data_sizes const &sizes = animation->data_sizes;
	if (!result || (sizes.contains_default_data() && !animation_codec_header_valid(result, animation->node_count)) ||
		(sizes.contains_compressed_data() && !animation_codec_header_valid(result + sizes.get_compressed_data_offset(), animation->node_count)))
		throw std::runtime_error("Invalid animation codec");
#endif
	match_assert(THIS_FILE, 7336, result!=NULL);

	return result;
}

byte const *c_model_animation_graph::get_animation_data_address(string_id animation_name, long subblock_index) const
{
	match_assert(THIS_FILE, 7345, subblock_index != NONE);
	match_assert(THIS_FILE, 7346, subblock_index < animation_cache_blocks.count);

	byte const *result = NULL;
	s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

	match_assert(THIS_FILE, 7351, subblock_info->written_to_cache== true);

	result = (byte const *)animation_cache_retrieve_data(subblock_info, animation_name);

	return result;
}

void c_model_animation_graph::precache_animation_data_from_local_animation(long local_index) const
{
	match_assert(THIS_FILE, 7375, local_index>=0 && local_index<resources.animations.count);

	c_model_animation const *animation = get_local_animation(local_index);

	if (TEST_FLAG(animation->internal_flags, _animation_written_to_cache_bit))
	{
		match_assert(THIS_FILE, 7381, animation->parent_graph_block_index != NONE);
		match_assert(THIS_FILE, 7382, animation->animation_tag_data.size == 0);

		precache_animation_data(animation->parent_graph_block_index, true);
	}
}

void c_model_animation_graph::precache_animation_data(long subblock_index, bool important) const
{
	match_assert(THIS_FILE, 7392, subblock_index != NONE);
	match_assert(THIS_FILE, 7393, subblock_index < animation_cache_blocks.count);

	s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

	if (subblock_info->written_to_cache)
	{
		animation_cache_preload_data(subblock_info, important);
	}
}

void c_model_animation_graph::update_parent_graph_index(long graph_index)
{
	for (long subblock_index = 0; subblock_index < animation_cache_blocks.count; subblock_index++)
	{
		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

		subblock_info->owner_tag_index = graph_index;
	}
}

void c_model_animation_graph::get_graph_and_animation(c_animation_id animation_id, c_model_animation_graph const **graph, c_model_animation const **animation) const
{
	match_assert(THIS_FILE, 7810, animation_id.valid());
	match_assert(THIS_FILE, 7811, graph);
	match_assert(THIS_FILE, 7812, animation);
	match_assert(THIS_FILE, 7814, test_inheritance_list());

	*graph = NULL;
	*animation = NULL;

	if (animation_id.subgraph() == NONE)
	{
		*graph = this;
	}
	else
	{
		*graph = get_inherited_graph(animation_id.subgraph());
	}

	match_assert(THIS_FILE, 7828, *graph);
	*animation = (*graph)->get_local_animation(animation_id.index());
	match_assert(THIS_FILE, 7830, *animation);
}

bool c_model_animation_graph::get_animation_starting_point(c_animation_id animation_id, real_orientation *orientation) const
{
	match_assert(THIS_FILE, 7837, orientation);
	match_assert(THIS_FILE, 7838, animation_id.valid());

	c_model_animation_graph const *graph;
	c_model_animation const *animation;
	bool result = false;

	get_graph_and_animation(animation_id, &graph, &animation);

	match_assert(THIS_FILE, 7844, graph);
	match_assert(THIS_FILE, 7845, animation);

	if (animation->parent_graph_starting_index != NONE)
	{
		match_assert(THIS_FILE, 7849, animation->parent_graph_starting_index<graph->animation_starting_points.count);

		c_quantized_orientation const *starting_point = TAG_BLOCK_GET_ELEMENT(&graph->animation_starting_points, animation->parent_graph_starting_index, c_quantized_orientation const);

		starting_point->decompress(orientation);
		precache_animation(animation_id);
		result = true;
	}
	else
	{
		*orientation = *global_identity_orientation;
	}

	return result;
}

bool c_model_animation_graph::test_inheritance_list() const
{
	bool result = true;

	for (long i = 0; i < runtime_data.inheritence_block.count; i++)
	{
		s_animation_inheritence const *this_data = TAG_BLOCK_GET_ELEMENT(&runtime_data.inheritence_block, i, s_animation_inheritence const);

		if (this_data->inherited_tag_reference.index == NONE ||
			this_data->node_remap_flags.count <= 0 ||
			this_data->node_remap.count <= 0 ||
			this_data->node_remap_flags.address == NULL ||
			this_data->node_remap.address == NULL)
		{
			result = false;
		}
	}

	return result;
}

void c_model_animation_graph::precache_animation(c_animation_id animation_id) const
{
	c_profile_section_scoped profile_scope_precache_animation(&profile_section_precache_animation);

	if (!animation_cache_unavailable() && animation_id.valid())
	{
		c_model_animation_graph const *local_graph = this;

		if (animation_id.subgraph() != NONE)
		{
			local_graph = get_inherited_graph(animation_id.subgraph());
		}

		c_model_animation const *animation = local_graph->get_local_animation(animation_id.index());

		if (animation->runtime_parent_animation_index != NONE)
		{
			animation = local_graph->get_local_animation(animation->runtime_parent_animation_index);
		}

		local_graph->precache_animation_data_from_local_animation(animation_id.index());

		while (animation->next_animation_index != NONE)
		{
			local_graph->precache_animation_data_from_local_animation(animation->next_animation_index);
			animation = local_graph->get_local_animation(animation->next_animation_index);
		}
	}
}

void c_model_animation_graph::precache_all_local_animations() const
{
	for (long subblock_index = 0; subblock_index < animation_cache_blocks.count; subblock_index++)
	{
		s_animation_block_info *subblock_info = TAG_BLOCK_GET_ELEMENT(&animation_cache_blocks, subblock_index, s_animation_block_info);

		if (subblock_info->written_to_cache)
		{
			animation_cache_preload_data(subblock_info, false);
		}
	}
}

void c_model_animation_graph::precache_all_animations() const
{
	precache_all_local_animations();

	for (long subgraph_index = 0; subgraph_index < runtime_data.inheritence_block.count; subgraph_index++)
	{
		c_model_animation_graph const *subgraph = get_inherited_graph(subgraph_index);

		match_assert(THIS_FILE, 7946, subgraph);
		subgraph->precache_all_local_animations();
	}
}

void c_model_animation::get_local_animation_data(c_animation_data *animation_data) const
{
	match_unreachable(THIS_FILE, 7962);
}

void c_model_animation_graph::get_animation_data(c_animation_id animation_id, c_animation_data *animation_data) const
{
	c_profile_section_scoped profile_scope_get_animation_data(&profile_section_get_animation_data);

	match_assert(THIS_FILE, 7971, animation_data);

	if (animation_id.valid())
	{
		c_model_animation const *animation = get_animation(animation_id);
		byte const *data_address = get_animation_data_address(animation_id);

		animation_data->setup(data_address, animation->node_count, animation->frame_info_type, animation->frame_count, &animation->data_sizes);
	}
}

void animation_graph_flag_deterministic_nodes(long animation_graph_index, c_static_flags<k_max_nodes_per_animation> *flags)
{
	c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);
	long physics_node = graph->find_node(_string_id_physics_control);
	long camera_node = graph->find_node(_string_id_camera_control);
	long origin_marker_node = graph->find_node(_string_id_origin_marker);

	if (physics_node >= 0)
	{
		flags->set(physics_node, true);
	}

	if (camera_node >= 0)
	{
		flags->set(camera_node, true);
	}

	if (origin_marker_node >= 0)
	{
		flags->set(origin_marker_node, true);
	}
}

bool animation_graph_verify_cached_data(long animation_graph_index)
{
	bool result = true;

	return result;
}

void precache_animation_by_name(long animation_graph_index, string_id animation_name)
{
	if (animation_graph_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(animation_graph_index);
		graph->find_animation(animation_name);
	}
}

void c_model_animation_graph::internal_precache_animations_for_weapon_type(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		c_weapon_type const *weapon_type = find_weapon_type(mode_name, weapon_class_name, weapon_type_name);

		if (weapon_type != NULL)
		{
			if (high_priority)
			{
				for (long high_index = 0; high_index < weapon_type->high_precache_list.count; high_index++)
				{
					long const *subblock_index = TAG_BLOCK_GET_ELEMENT(&weapon_type->high_precache_list, high_index, long const);

					precache_animation_data(*subblock_index, true);
				}
			}

			if (low_priority)
			{
				for (long low_index = 0; low_index < weapon_type->low_precache_list.count; low_index++)
				{
					long const *subblock_index = TAG_BLOCK_GET_ELEMENT(&weapon_type->low_precache_list, low_index, long const);

					precache_animation_data(*subblock_index, false);
				}
			}
		}
	}
}

void c_model_animation_graph::internal_precache_local_animations(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		internal_precache_animations_for_weapon_type(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, weapon_class_name, _string_id_any, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, _string_id_any, weapon_type_name, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(mode_name, _string_id_any, _string_id_any, high_priority, low_priority);
		internal_precache_animations_for_weapon_type(_string_id_any, _string_id_any, _string_id_any, high_priority, low_priority);
	}
}

void c_model_animation_graph::precache_animations_in_precache_lists(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool high_priority, bool low_priority) const
{
	if (high_priority || low_priority)
	{
		internal_precache_local_animations(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);

		for (long subgraph_index = 0; subgraph_index < runtime_data.inheritence_block.count; subgraph_index++)
		{
			c_model_animation_graph const *subgraph = get_inherited_graph(subgraph_index);

			match_assert(THIS_FILE, 8101, subgraph);
			subgraph->internal_precache_local_animations(mode_name, weapon_class_name, weapon_type_name, high_priority, low_priority);
		}
	}
}
