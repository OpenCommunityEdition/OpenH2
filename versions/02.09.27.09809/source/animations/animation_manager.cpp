/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_compute_orientations.h"
#include "animations/animation_constants.h"
#include "animations/animation_data.h"
#include "animations/animation_definitions.h"
#include "animations/animation_interpolation.h"
#include "animations/animation_manager.h"
#include "cache/animation_cache.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "game/game_time.h"
#include "game/player_control.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "models/model_definitions.h"
#include "objects/damage.h"
#include "objects/objects.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\animations\\animation_manager.cpp"

enum
{
	k_ignore_event_flags = FLAG(_animation_playback_ignore_frame_events_bit)
		| FLAG(_animation_playback_ignore_sound_events_bit)
		| FLAG(_animation_playback_ignore_effect_events_bit)
};

#define ANALOG_SCALE_FULLY_OFF 0.0001f

/* the codecs of the game write orientations with SSE */
#ifdef _XBOX
#define ALIGNED_REAL_ORIENTATION __declspec(align(16)) real_orientation
#else
#define ALIGNED_REAL_ORIENTATION real_orientation
#endif
#define ANALOG_SCALE_FULLY_ON (1.0f - ANALOG_SCALE_FULLY_OFF)

/* ---------- prototypes */

static short damage_part_get_parent(short damage_part);
static short damage_direction_get_alternate(short damage_direction);

/* ---------- globals */

static short damage_part_parents[NUMBER_OF_DAMAGE_PARTS] =
{
	_damage_part_head,
	_damage_part_gut,
	_damage_part_chest,
	_damage_part_chest,
	_damage_part_left_shoulder,
	_damage_part_gut,
	_damage_part_left_leg,
	_damage_part_chest,
	_damage_part_right_shoulder,
	_damage_part_gut,
	_damage_part_right_leg
};

static short const damage_direction_alternates[NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS] =
{
	_animation_damage_direction_left,
	_animation_damage_direction_back,
	_animation_damage_direction_front,
	_animation_damage_direction_right
};

bool enable_analog_movement = true;
bool enable_transition_animations = true;

static s_matched_animation_state matched_blending_states[4] =
{
	{ _string_id_move_front, _string_id_walk_front },
	{ _string_id_move_back, _string_id_walk_back },
	{ _string_id_move_left, _string_id_walk_left },
	{ _string_id_move_right, _string_id_walk_right }
};

/* ---------- code */

string_id find_matched_state(string_id state, s_matched_animation_state *list, long pairs)
{
	for (long i = 0; i < pairs; i++)
	{
		if (state == list[i].state_a)
		{
			return list[i].state_b;
		}
	}

	return _string_id_invalid;
}

c_animation_manager::c_animation_manager()
{
	initialize();
}

void c_animation_manager::initialize()
{
	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index].initialize();
	}

	m_flags = 0;
	m_internal_flags = 0;
	m_graph_tag_index = NONE;
	m_animation_node_interpolator.disable();
	m_analog_blend_interpolator.disable();
	m_goal_settings.mode = _string_id_invalid;
	m_goal_settings.state = _string_id_invalid;
	m_goal_settings.weapon_class = _string_id_invalid;
	m_goal_settings.weapon_type = _string_id_invalid;
	m_analog_scale = 0.0f;
}

c_animation_manager::c_animation_manager(c_animation_manager const &source) :
	m_analog_blend_interpolator(source.m_analog_blend_interpolator),
	m_animation_node_interpolator(source.m_animation_node_interpolator)
{
	m_graph_tag_index = source.m_graph_tag_index;
	m_flags = source.m_flags;
	m_internal_flags = source.m_internal_flags;
	m_goal_settings = source.m_goal_settings;
	m_goal_settings.weapon_class = source.m_goal_settings.weapon_class;
	m_goal_settings.weapon_type = source.m_goal_settings.weapon_type;
	m_analog_scale = source.m_analog_scale;

	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index] = source.m_animation_channel[channel_index];
	}
}

c_animation_manager &c_animation_manager::operator=(c_animation_manager const &source)
{
	m_flags = source.m_flags;
	m_animation_node_interpolator = source.m_animation_node_interpolator;
	m_analog_blend_interpolator = source.m_analog_blend_interpolator;
	m_goal_settings = source.m_goal_settings;
	m_graph_tag_index = source.m_graph_tag_index;
	m_goal_settings.weapon_class = source.m_goal_settings.weapon_class;
	m_goal_settings.weapon_type = source.m_goal_settings.weapon_type;
	m_analog_scale = source.m_analog_scale;
	m_internal_flags = source.m_internal_flags;

	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index] = source.m_animation_channel[channel_index];
	}

	return *this;
}

c_animation_manager::~c_animation_manager()
{
}

bool c_animation_manager::compare_graph_indices(long graph_index) const
{
	return m_graph_tag_index == graph_index;
}

bool c_animation_manager::validate_graph(long graph_index, long model_index)
{
	bool result = false;

	if (graph_index != NONE && model_index != NONE)
	{
		c_model_animation_graph const *graph = c_model_animation_graph::get(graph_index);
		s_model_definition const *model = (s_model_definition const *)tag_get(MODEL_DEFINITION_TAG, model_index);

		result = graph->get_node_count() == model->runtime_nodes.count;
	}

	return result;
}

bool c_animation_manager::reset_graph(long graph_index, long model_index, bool randomness_affects_game_state)
{
	bool result = false;
	bool valid_graph = true;

	match_vassert(THIS_FILE, 154, graph_index != NONE, "invalid tag index passed to c_animation_manager::reset_graph");
	match_vassert(THIS_FILE, 155, tag_get_group_tag(graph_index) == MODEL_ANIMATION_GRAPH_TAG, "non-animation graph tag index passed to c_animation_manager::reset_graph");

	if (model_index != NONE)
	{
		valid_graph = validate_graph(graph_index, model_index);
		if (!valid_graph)
		{
			error(_error_category_animation, _error_silent, "graph '%s' is not compatible with model '%s'",
				tag_name_strip_path(tag_get_name(graph_index)),
				tag_name_strip_path(tag_get_name(model_index)));
		}
	}

	if (valid_graph)
	{
		SET_FLAG(m_flags, _animation_manager_randomness_affects_game_state_bit, randomness_affects_game_state);
		m_graph_tag_index = graph_index;
		m_goal_settings.weapon_class = _string_id_invalid;
		m_goal_settings.weapon_type = _string_id_invalid;
		m_goal_settings.mode = _string_id_invalid;
		m_goal_settings.state = _string_id_invalid;
		reset_weapon();

		for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
		{
			m_animation_channel[channel_index].reset();
		}

		set_goal(
			_string_id_default,
			_string_id_default,
			_string_id_default,
			_string_id_default,
			FLAG(_allow_weapon_change_bit)
				| FLAG(_allow_default_state_bit)
				| FLAG(_animation_not_required_bit)
				| FLAG(_stop_current_animation_bit)
				| FLAG(_disable_analog_blending_bit)
				| FLAG(_disable_transitions_bit),
			k_animation_playback_default_flags);
		m_animation_node_interpolator.disable();
		m_animation_node_interpolator.set_interpolation_type(k_light_ease_in_out_interpolation);
		m_analog_blend_interpolator.disable();
		m_analog_scale = 0.0f;
		m_internal_flags = 0;
		result = true;
	}

	return result;
}

bool c_animation_manager::update_animation_channel_on_graph_change(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name) const
{
	match_assert(THIS_FILE, 213, anim_channel);

	bool success = false;

	if (anim_channel->valid())
	{
		c_model_animation_graph const *graph = get_graph();
		c_animation_id old_animation_id = anim_channel->get_animation_id();
		c_animation_id new_animation_id;
		string_id impulse_name = anim_channel->get_impulse_name();

		weapon_class_name = weapon_class_name != _string_id_current ? weapon_class_name : m_goal_settings.weapon_class;
		weapon_type_name = weapon_type_name != _string_id_current ? weapon_type_name : m_goal_settings.weapon_type;

		char graph_location = anim_channel->get_graph_location();

		switch (graph_location)
		{
			case _animation_graph_action:
				new_animation_id = graph->find_action(m_goal_settings.mode, weapon_class_name, weapon_type_name, impulse_name, NULL, NULL, NULL);
				break;
			case _animation_graph_overlay:
				new_animation_id = graph->find_overlay(m_goal_settings.mode, weapon_class_name, weapon_type_name, impulse_name, NULL, NULL, NULL);
				break;
			case _animation_graph_vehicle_suspension:
			{
				c_vehicle_suspension const *suspension = graph->find_suspension(impulse_name);

				if (suspension)
				{
					new_animation_id = suspension->animation;
				}
				break;
			}
			case _animation_graph_object_overlay:
			{
				s_object_overlay const *overlay = graph->find_object_overlay(impulse_name);

				if (overlay)
				{
					new_animation_id = overlay->animation;
				}
				break;
			}
			case _animation_graph_death_and_damage:
			case _animation_graph_transition:
				break;
		}

		if (new_animation_id.valid())
		{
			success = new_animation_id == old_animation_id;
			if (!success)
			{
				success = internal_setup_animation_channel(anim_channel, new_animation_id, impulse_name, NONE, NONE, graph_location, anim_channel->playback_flags());
			}
		}

		if (!success)
		{
			anim_channel->reset();
		}
	}

	return success;
}

#ifdef TAG_BUILD
/* the tag of the graph, or of one that it inherits from, was loaded again */
bool c_animation_manager::graph_is_orphan() const
{
	bool result = false;

	if (valid_graph())
	{
		result = tag_is_orphan(m_graph_tag_index);

		if (!result)
		{
			result = get_graph()->inherited_graph_is_orphan();
		}
	}

	return result;
}

bool c_animation_manager::update_animation_channels_on_graph_change()
{
	bool success = true;

	for (long channel_index = 0; success && channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		c_animation_channel *channel = &m_animation_channel[channel_index];

		if (channel->valid())
		{
			success &= update_animation_channel_on_graph_change(channel, _string_id_current, _string_id_current);
		}
	}

	return success;
}
#endif

bool c_animation_manager::update_animation_channel_on_weapon_change(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name) const
{
	bool result = false;

	if (valid_graph())
	{
		match_assert(THIS_FILE, 307, anim_channel);

		result = update_animation_channel_on_graph_change(anim_channel, weapon_class_name, weapon_type_name);
	}

	return result;
}

c_animation_id c_animation_manager::choose_random_variation(c_animation_id animation_id) const
{
	c_animation_id variation = animation_id;

	if (animation_id.valid())
	{
		c_model_animation_graph const *graph = get_graph();

		if (graph)
		{
			variation = graph->choose_random_permutation(animation_id, get_randomness_affects_game_state());
		}
	}

	return variation;
}

real c_animation_manager::choose_random_playback_speed(c_animation_id animation_id) const
{
	real playback_speed = 1.0f;

	return playback_speed;
}

long c_animation_manager::choose_random_start_time(c_animation_id animation_id) const
{
	long start_frame = 0;

	return start_frame;
}

bool c_animation_manager::internal_setup_animation_channel(c_animation_channel *anim_channel, c_animation_id animation_id, string_id impulse_name, short subindex_a, short subindex_b, char graph_location, unsigned long playback_flags) const
{
	match_assert(THIS_FILE, 412, anim_channel);

	bool result = false;

	if (valid_graph())
	{
		if (TEST_BIT(playback_flags, _animation_playback_allow_random_variation_bit))
		{
			animation_id = choose_random_variation(animation_id);
		}

		if (anim_channel->set_animation(get_graph_tag_index(), animation_id, impulse_name, subindex_a, subindex_b, graph_location, playback_flags))
		{
			if (TEST_BIT(playback_flags, _animation_playback_allow_random_start_bit))
			{
				anim_channel->set_frame_time((real)choose_random_start_time(animation_id));
			}

			if (TEST_BIT(playback_flags, _animation_playback_allow_random_speed_bit))
			{
				anim_channel->set_playback_speed(choose_random_playback_speed(animation_id));
			}

			result = true;
		}
	}

	return result;
}

bool c_animation_manager::setup_animation_channel_by_index(c_animation_channel *anim_channel, c_animation_id animation_id, unsigned long playback_flags) const
{
	match_assert(THIS_FILE, 457, anim_channel);

	bool result = false;

	if (valid_graph())
	{
		result = internal_setup_animation_channel(anim_channel, animation_id, _string_id_invalid, NONE, NONE, NONE, playback_flags);
	}

	return result;
}

bool c_animation_manager::setup_animation_channel_by_name(c_animation_channel *anim_channel, string_id animation_name, unsigned long playback_flags) const
{
	match_assert(THIS_FILE, 479, anim_channel);

	bool success = false;

	if (valid_graph())
	{
		c_model_animation_graph const *graph = get_graph();
		c_animation_id animation_id = graph->find_animation(animation_name);

		if (animation_id.valid())
		{
			success = internal_setup_animation_channel(anim_channel, animation_id, animation_name, NONE, NONE, _animation_graph_action, playback_flags);
		}
	}

	return success;
}

bool c_animation_manager::setup_animation_channel_by_parallel_impulse(c_animation_channel *anim_channel, string_id weapon_class_name, string_id weapon_type_name, string_id impulse_name, unsigned long playback_flags) const
{
	match_assert(THIS_FILE, 512, anim_channel);

	bool success = false;

	if (weapon_class_name == _string_id_current || weapon_class_name == NONE)
	{
		weapon_class_name = m_goal_settings.weapon_class;
	}

	if (weapon_type_name == _string_id_current || weapon_type_name == NONE)
	{
		weapon_type_name = m_goal_settings.weapon_type;
	}

	if (valid_graph())
	{
		c_animation_id animation_id = get_graph()->find_overlay(m_goal_settings.mode, weapon_class_name, weapon_type_name, impulse_name, NULL, NULL, NULL);

		if (animation_id.valid())
		{
			success = internal_setup_animation_channel(anim_channel, animation_id, impulse_name, NONE, NONE, _animation_graph_overlay, playback_flags);
		}
	}

	return success;
}

bool c_animation_manager::set_weapon(string_id weapon_class_name, string_id weapon_type_name)
{
	match_assert(THIS_FILE, 546, valid_graph());

	bool success = set_goal(_string_id_current, weapon_class_name, weapon_type_name, _string_id_current, FLAG(_allow_default_state_bit), k_animation_playback_default_flags);

	return success;
}

bool c_animation_manager::validate_weapon(string_id weapon_class_name, string_id weapon_type_name) const
{
	return find_goal(_string_id_current, weapon_class_name, weapon_type_name, _string_id_current, FLAG(_allow_default_state_bit));
}

void c_animation_manager::reset_weapon()
{
	m_goal_settings.weapon_class = _string_id_invalid;
	m_goal_settings.weapon_type = _string_id_invalid;
}

bool c_animation_manager::weapon_is_valid() const
{
	return m_goal_settings.weapon_class != NONE && m_goal_settings.weapon_type != NONE;
}

bool c_animation_manager::update_animation_channel(c_animation_channel *animation_channel, void (*callback)(long, real, s_animation_key_event const *), long user_param) const
{
	match_assert(THIS_FILE, 586, animation_channel);

	bool awake = false;

	if (valid_graph() && animation_channel->valid())
	{
		if (!TEST_BIT(m_flags, _animation_manager_pause_animation_bit))
		{
			animation_channel->update(this, callback, user_param);
		}

		awake = true;
	}

	return awake;
}

void c_animation_manager::pause_playback(bool pause_setting)
{
	SET_FLAG(m_flags, _animation_manager_pause_animation_bit, pause_setting);
}

void c_animation_manager::pause_state_channel(bool pause_setting)
{
	if (m_animation_channel[_animation_manager_transition_channel].valid())
	{
		m_animation_channel[_animation_manager_transition_channel].pause_playback(pause_setting);
	}

	if (pause_setting || !m_animation_channel[_animation_manager_transition_channel].valid())
	{
		if (m_animation_channel[k_state_channel].valid())
		{
			m_animation_channel[k_state_channel].pause_playback(pause_setting);
		}

		if (m_animation_channel[k_blend_state_channel].valid())
		{
			m_animation_channel[k_blend_state_channel].pause_playback(pause_setting);
		}
	}
}

bool c_animation_manager::start_interpolation(real interpolation_time, long orientation_count, real_orientation *original_orientations, real_orientation *current_orientations)
{
	bool result = false;

	if (orientation_count > 0 && interpolation_time > 0.0f)
	{
		c_interpolator_control *interpolator = animation_interpolator();

		if (!interpolator->enabled() || interpolator->finished() || interpolator->get_time_remaining() <= interpolation_time)
		{
			interpolator->disable();
			csmemcpy(original_orientations, current_orientations, orientation_count * sizeof(real_orientation));
			animation_interpolator()->set_status(true, interpolation_time);
			result = true;
		}
	}

	return result;
}

void c_animation_manager::stop_interpolation()
{
	animation_interpolator()->disable();
}

void c_animation_manager::update_state_keyframe_event_handlers()
{
	unsigned long state_flags = m_animation_channel[k_state_channel].playback_flags();
	unsigned long blend_flags = m_animation_channel[k_blend_state_channel].playback_flags();

	if (!enable_analog_movement || !m_animation_channel[k_blend_state_channel].valid() || get_analog_scale() < 0.45f)
	{
		SET_FLAG(m_flags, _animation_manager_analog_blend_events_on_bit, false);
		state_flags &= ~k_ignore_event_flags;
		blend_flags |= k_ignore_event_flags;

		if (m_animation_channel[k_state_channel].valid())
		{
			m_animation_channel[k_state_channel].set_playback_flags(state_flags);
		}

		if (m_animation_channel[k_blend_state_channel].valid())
		{
			m_animation_channel[k_blend_state_channel].set_playback_flags(blend_flags);
		}
	}
	else if (get_analog_scale() > 0.55f)
	{
		SET_FLAG(m_flags, _animation_manager_analog_blend_events_on_bit, true);
		state_flags |= k_ignore_event_flags;
		blend_flags &= ~k_ignore_event_flags;

		if (m_animation_channel[k_state_channel].valid())
		{
			m_animation_channel[k_state_channel].set_playback_flags(state_flags);
		}

		if (m_animation_channel[k_blend_state_channel].valid())
		{
			m_animation_channel[k_blend_state_channel].set_playback_flags(blend_flags);
		}
	}
}

bool c_animation_manager::update_state_animation(void (*callback)(long, real, s_animation_key_event const *), long user_param, long orientation_count, real_orientation *original_orientations, real_orientation *current_orientations)
{
	bool awake = true;

	for (long channel_index = 0; awake && channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		if (m_animation_channel[channel_index].valid())
		{
			awake = awake & update_animation_channel(&m_animation_channel[channel_index], callback, user_param);
		}
	}

	if (m_animation_channel[_animation_manager_transition_channel].valid() && m_animation_channel[_animation_manager_transition_channel].playback_complete())
	{
		if (m_animation_channel[_animation_manager_transition_channel].animation_allows_interpolation_out())
		{
			start_interpolation(k_standard_interpolation_time, orientation_count, original_orientations, current_orientations);
		}

		m_animation_channel[_animation_manager_transition_channel].reset();

		if (m_animation_channel[k_state_channel].valid())
		{
			m_animation_channel[k_state_channel].pause_playback(false);
		}
	}

	update_state_keyframe_event_handlers();

	if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid())
	{
		c_model_animation const *animation = m_animation_channel[k_state_channel].get_animation();
		real synchronized_frame_time = 0.0f;

		if (animation->frame_count > 0)
		{
			synchronized_frame_time = m_animation_channel[k_state_channel].get_frame_time() / animation->frame_count;
			synchronized_frame_time = PIN(synchronized_frame_time, 0.0f, 1.0f);
		}

		animation = m_animation_channel[k_blend_state_channel].get_animation();
		synchronized_frame_time = animation->frame_count * synchronized_frame_time;
		m_animation_channel[k_blend_state_channel].update_frame_time(synchronized_frame_time, this, callback, user_param);
	}

	return awake;
}

bool c_animation_manager::validate_mode(string_id mode_name) const
{
	bool result = false;

	if (valid_graph())
	{
		result = get_graph()->find_mode(mode_name) != NULL;
		if (result)
		{
			precache_goal(mode_name, _string_id_current, _string_id_current, true, false);
		}
	}

	return result;
}

bool c_animation_manager::validate_state(string_id weapon_class_name, string_id weapon_type_name, string_id state_name) const
{
	if (weapon_class_name == _string_id_current || weapon_class_name == NONE)
	{
		weapon_class_name = m_goal_settings.weapon_class;
	}

	if (weapon_type_name == _string_id_current || weapon_type_name == NONE)
	{
		weapon_type_name = m_goal_settings.weapon_type;
	}

	return find_goal(_string_id_current, weapon_class_name, weapon_type_name, state_name, 0);
}

c_animation_id c_animation_manager::find_state_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const
{
	c_animation_id result;
	s_animation_settings filtered_settings;
	s_animation_settings actual_settings;
	c_animation_id animation_id;

	if (internal_validate_goal_state(m_goal_settings.mode, weapon_class_name, weapon_type_name, search_name, 0, &filtered_settings, &actual_settings, &animation_id))
	{
		result = animation_id;
	}

	return result;
}

c_animation_id c_animation_manager::find_parallel_impulse_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const
{
	c_animation_id result;

	if (valid_graph())
	{
		c_animation_channel temp_channel;

		if (setup_animation_channel_by_parallel_impulse(&temp_channel, weapon_class_name, weapon_type_name, search_name, 0))
		{
			result = temp_channel.get_animation_id();
		}
	}

	return result;
}

c_model_animation const *c_animation_manager::find_impulse_or_state_animation(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const
{
	c_model_animation const *result = NULL;
	c_animation_id animation_id = find_impulse_or_state_animation_id(weapon_class_name, weapon_type_name, search_name);

	if (animation_id.valid())
	{
		result = get_graph()->get_animation_interface(animation_id);
	}

	return result;
}

c_animation_id c_animation_manager::find_impulse_or_state_animation_id(string_id weapon_class_name, string_id weapon_type_name, string_id search_name) const
{
	c_animation_id result;

	if (weapon_class_name == _string_id_current || weapon_class_name == NONE)
	{
		weapon_class_name = m_goal_settings.weapon_class;
	}

	if (weapon_type_name == _string_id_current || weapon_type_name == NONE)
	{
		weapon_type_name = m_goal_settings.weapon_type;
	}

	result = find_parallel_impulse_animation_id(weapon_class_name, weapon_type_name, search_name);
	if (!result.valid())
	{
		result = find_state_animation_id(weapon_class_name, weapon_type_name, search_name);
	}

	return result;
}

bool c_animation_manager::setup_animation_channel_by_death_or_damage(c_animation_channel *animation_channel, string_id damage_type, short desired_direction, short desired_region, short *actual_direction, short *actual_region) const
{
	match_assert(THIS_FILE, 965, valid_graph());
	match_assert(THIS_FILE, 966, desired_region>=0 && desired_region<NUMBER_OF_DAMAGE_PARTS);
	match_assert(THIS_FILE, 967, desired_direction>=0 && desired_direction<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);

	bool success = false;
	c_animation_id animation_id;
	c_model_animation_graph const *graph = get_graph();
	short original_direction = desired_direction;
	short original_region = desired_region;
	bool search_directions = true;
	bool search_regions = true;
	long direction_search_counter = 0;

	while (search_directions && direction_search_counter < NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS)
	{
		direction_search_counter++;
		search_regions = true;
		desired_region = original_region;

		long region_search_counter = 0;

		while (search_regions && region_search_counter < NUMBER_OF_DAMAGE_PARTS)
		{
			string_id actual_mode;
			string_id actual_weapon_class;
			string_id actual_weapon_type;

			region_search_counter++;
			animation_id = graph->find_damage_animation(
				m_goal_settings.mode,
				m_goal_settings.weapon_class,
				m_goal_settings.weapon_type,
				damage_type,
				desired_direction,
				desired_region,
				&actual_mode,
				&actual_weapon_class,
				&actual_weapon_type);

			if (animation_id.valid())
			{
				search_regions = false;
				search_directions = false;
			}
			else
			{
				desired_region = damage_part_get_parent(desired_region);
				if (desired_region == original_region)
				{
					search_regions = false;
				}
			}
		}

		if (!animation_id.valid())
		{
			desired_direction = damage_direction_get_alternate(desired_direction);
			if (desired_direction == original_direction)
			{
				search_directions = false;
			}
		}
	}

	if (animation_id.valid())
	{
		unsigned long playback_flags = k_animation_playback_default_flags;

		if (damage_type == _string_id_s_ping)
		{
			playback_flags |= FLAG(_animation_playback_delay_start_bit);
		}

		success = internal_setup_animation_channel(animation_channel, animation_id, damage_type, desired_direction, desired_region, _animation_graph_death_and_damage, playback_flags);

		if (actual_direction)
		{
			*actual_direction = desired_direction;
		}

		if (actual_region)
		{
			*actual_region = desired_region;
		}
	}

	return success;
}

static short damage_part_get_parent(short damage_part)
{
	match_assert(THIS_FILE, 921, damage_part>=0 && damage_part<NUMBER_OF_DAMAGE_PARTS);

	short return_part_index = damage_part_parents[damage_part];

	match_assert(THIS_FILE, 927, return_part_index>=0 && return_part_index<NUMBER_OF_DAMAGE_PARTS);
	match_assert(THIS_FILE, 928, return_part_index!=damage_part);

	return return_part_index;
}

static short damage_direction_get_alternate(short damage_direction)
{
	match_assert(THIS_FILE, 945, damage_direction>=0 && damage_direction<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);

	short return_direction_index = damage_direction_alternates[damage_direction];

	match_assert(THIS_FILE, 951, return_direction_index>=0 && return_direction_index<NUMBER_OF_ANIMATION_DAMAGE_DIRECTIONS);
	match_assert(THIS_FILE, 952, return_direction_index!=damage_direction);

	return return_direction_index;
}

bool c_animation_manager::set_goal_by_death_or_damage(string_id damage_type, short desired_direction, short desired_region, short *actual_direction, short *actual_region)
{
	bool result = setup_animation_channel_by_death_or_damage(&m_animation_channel[k_state_channel], damage_type, desired_direction, desired_region, actual_direction, actual_region);

	if (result)
	{
		reset_auxilary_channels();
	}

	return result;
}

bool c_animation_manager::find_next_object_overlay(object_overlay_iterator *iterator) const
{
	match_assert(THIS_FILE, 1072, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->find_next_object_overlay(iterator);
}

bool c_animation_manager::find_next_vehicle_suspension(suspension_animation_iterator *iterator) const
{
	match_assert(THIS_FILE, 1080, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->find_next_vehicle_suspension(iterator);
}

bool c_animation_manager::setup_animation_channel_from_vehicle_suspension_iterator(c_animation_channel *animation_channel, suspension_animation_iterator const *iterator) const
{
	match_assert(THIS_FILE, 1089, valid_graph());
	match_assert(THIS_FILE, 1090, animation_channel);
	match_assert(THIS_FILE, 1091, iterator);

	return setup_animation_channel_by_index(animation_channel, iterator->animation_id, 0);
}

bool c_animation_manager::setup_animation_channel_from_object_overlay_iterator(c_animation_channel *animation_channel, object_overlay_iterator const *iterator) const
{
	match_assert(THIS_FILE, 1099, valid_graph());
	match_assert(THIS_FILE, 1100, animation_channel);
	match_assert(THIS_FILE, 1101, iterator);

	return setup_animation_channel_by_index(animation_channel, iterator->animation_id, k_animation_playback_default_flags | FLAG(_animation_playback_force_subframe_interpolation));
}

bool c_animation_manager::find_next_mode_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 1108, iterator);
	match_assert(THIS_FILE, 1109, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	iterator->mode_name = m_goal_settings.mode;
	iterator->weapon_class_name = get_weapon_class_name();

	return graph->find_next_mode_ik_point(iterator);
}

bool c_animation_manager::find_next_weapon_ik_point(ik_point_iterator *iterator) const
{
	match_assert(THIS_FILE, 1119, iterator);
	match_assert(THIS_FILE, 1120, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	iterator->mode_name = m_goal_settings.mode;
	iterator->weapon_class_name = get_weapon_class_name();

	return graph->find_next_weapon_ik_point(iterator);
}

c_animation_id c_animation_manager::find_animation(string_id animation_name) const
{
	match_assert(THIS_FILE, 1128, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->find_animation(animation_name);
}

short c_animation_manager::get_node_count() const
{
	match_assert(THIS_FILE, 1135, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->get_node_count();
}

void c_animation_manager::node_matrices_from_orientations(real_matrix4x3 *out_node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix) const
{
	match_assert(THIS_FILE, 1145, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	graph->node_matrices_from_orientations(out_node_matrices, node_orientations, root_matrix);
}

void c_animation_manager::node_matrices_from_orientations_with_reparenting(real_matrix4x3 *out_node_matrices, real_orientation const *node_orientations, real_matrix4x3 const *root_matrix, short child_node_index, short alternate_parent_node_index) const
{
	match_assert(THIS_FILE, 1157, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	graph->node_matrices_from_orientations_with_reparenting(out_node_matrices, node_orientations, root_matrix, child_node_index, alternate_parent_node_index);
}

c_model_animation const *c_animation_manager::get_animation(c_animation_id animation_id) const
{
	match_assert(THIS_FILE, 1164, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->get_animation_interface(animation_id);
}

bool c_animation_manager::build_model_mapping_table(long model_index, long *model_node_count, long *model_node_indices_to_animation_node_indices)
{
	match_assert(THIS_FILE, 1174, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->build_model_mapping_table(model_index, model_node_count, model_node_indices_to_animation_node_indices);
}

long c_animation_manager::find_node(string_id node_name) const
{
	match_assert(THIS_FILE, 1182, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->find_node(node_name);
}

animation_graph_sound_reference const *c_animation_manager::get_sound_reference(long index) const
{
	match_assert(THIS_FILE, 1190, valid_graph());

	c_model_animation_graph const *graph = get_graph();

	return graph->get_sound_reference(index);
}

s_animation_inheritence const *c_animation_manager::get_node_remap_data(c_animation_id animation_id) const
{
	match_assert(THIS_FILE, 1198, valid_graph());

	s_animation_inheritence const *result = NULL;

	if (animation_id.valid() && animation_id.subgraph() != NONE)
	{
		c_model_animation_graph const *graph = get_graph();

		match_assert(THIS_FILE, 1205, graph);

		result = graph->get_node_remap_data_for_animation(m_graph_tag_index, animation_id);
	}

	return result;
}

long c_animation_manager::get_total_graph_nodes() const
{
	long total_nodes = 0;
	c_model_animation_graph const *graph = get_graph();

	if (graph)
	{
		total_nodes = graph->get_node_count();
	}

	return total_nodes;
}

bool c_animation_manager::animation_get_root_starting_point(c_animation_id animation_id, real_orientation *frame_orientation) const
{
	match_assert(THIS_FILE, 1227, valid_graph());
	match_assert(THIS_FILE, 1228, frame_orientation);
	match_assert(THIS_FILE, 1229, get_total_graph_nodes()>0);

	c_model_animation_graph const *graph = get_graph();

	return graph->get_animation_starting_point(animation_id, frame_orientation);
}

void c_animation_manager::animation_get_root_orientation(c_animation_id animation_id, real animation_time, render_model_definition const *model, real_orientation *frame_orientation) const
{
	match_assert(THIS_FILE, 1241, valid_graph());
	match_assert(THIS_FILE, 1242, frame_orientation);
	match_assert(THIS_FILE, 1243, get_total_graph_nodes()>0);

	bool result = false;
	real frame_time = animation_time * k_animation_frames_per_second;

	if (realcmp(frame_time, 0.0f))
	{
		result = animation_get_root_starting_point(animation_id, frame_orientation);
	}

	if (!result)
	{
		compute_node_orientations(get_graph(), animation_id, 1, frame_time, 1.0f, get_node_remap_data(animation_id), NULL, frame_orientation, true);
	}
}

void c_animation_manager::animation_get_root_matrix(c_animation_id animation_id, real animation_time, render_model_definition const *model, real_matrix4x3 *matrix) const
{
	ALIGNED_REAL_ORIENTATION frame_orientation = *global_identity_orientation;

	animation_get_root_orientation(animation_id, animation_time, model, &frame_orientation);
	matrix4x3_from_point_and_quaternion(matrix, &frame_orientation.translation, &frame_orientation.rotation);
}

void c_animation_manager::animation_get_root_velocity(c_animation_id animation_id, real animation_time, real playback_speed, render_model_definition const *model, real_vector3d *velocity) const
{
	real const seconds_per_frame = 1.0f / k_animation_frames_per_second;

	match_assert(THIS_FILE, 1292, animation_time>=0.0f);

	animation_time = MAX(animation_time, seconds_per_frame);

	ALIGNED_REAL_ORIENTATION frame_orientation_a = *global_identity_orientation;
	ALIGNED_REAL_ORIENTATION frame_orientation_b = *global_identity_orientation;

	animation_get_root_orientation(animation_id, animation_time - seconds_per_frame, model, &frame_orientation_a);
	animation_get_root_orientation(animation_id, animation_time, model, &frame_orientation_b);
	vector_from_points3d(&frame_orientation_a.translation, &frame_orientation_b.translation, velocity);
	scale_vector3d(velocity, k_animation_frames_per_second * playback_speed, velocity);
}

bool c_animation_manager::acceleration_screen_exists_in_current_mode() const
{
	match_assert(THIS_FILE, 1312, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_front_back, NULL, NULL, NULL);

	if (!animation_id.valid())
	{
		animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_left_right, NULL, NULL, NULL);

		if (!animation_id.valid())
		{
			animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_up_down, NULL, NULL, NULL);
		}
	}

	return animation_id.valid();
}

char const *c_animation_manager::get_graph_name() const
{
	match_assert(THIS_FILE, 1331, valid_graph());

	return tag_get_name(get_graph_tag_index());
}

c_animation_id c_animation_manager::find_emotion_animation() const
{
	match_assert(THIS_FILE, 1338, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_animation(_string_id_emotions);

	return animation_id;
}

c_animation_id c_animation_manager::find_mouth_replacement_animation() const
{
	match_assert(THIS_FILE, 1346, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_animation(_string_id_mouth_closed);

	return animation_id;
}

c_animation_id c_animation_manager::find_mouth_phoneme_animation() const
{
	match_assert(THIS_FILE, 1354, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_animation(_string_id_phonemes);

	return animation_id;
}

c_animation_id c_animation_manager::find_mouth_aperature_animation() const
{
	match_assert(THIS_FILE, 1362, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_talk, NULL, NULL, NULL);

	return animation_id;
}

c_animation_id c_animation_manager::find_acceleration_axis_animation(long direction_index) const
{
	match_assert(THIS_FILE, 1371, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id;

	if (direction_index == _accel_impulse_left_right)
	{
		animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_left_right, NULL, NULL, NULL);
	}
	else if (direction_index == _accel_impulse_front_back)
	{
		animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_front_back, NULL, NULL, NULL);
	}
	else if (direction_index == _accel_impulse_up_down)
	{
		animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, _string_id_acc_up_down, NULL, NULL, NULL);
	}

	return animation_id;
}

c_animation_id c_animation_manager::find_parallel_impulse(string_id impulse_name) const
{
	match_assert(THIS_FILE, 1392, valid_graph());

	c_model_animation_graph const *graph = get_graph();
	c_animation_id animation_id = graph->find_overlay(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, impulse_name, NULL, NULL, NULL);

	return animation_id;
}

string_id c_animation_manager::get_weapon_class_name() const
{
	return m_goal_settings.weapon_class;
}

string_id c_animation_manager::get_weapon_type_name() const
{
	return m_goal_settings.weapon_type;
}

void c_animation_manager::interpolate_node_orientations(short node_count, c_static_flags<k_max_nodes_per_animation> const *node_mask, real_orientation *original_node_orientations, real_orientation *target_node_orientations)
{
	m_animation_node_interpolator.interpolate_node_orientations(node_count, node_mask, original_node_orientations, target_node_orientations);
}

c_model_animation_graph const *c_animation_manager::get_graph() const
{
	return c_model_animation_graph::get(m_graph_tag_index);
}

string_id c_animation_manager::filter_weapon_class_name(string_id desired_class_name, string_id desired_type_name) const
{
	string_id animation_graph_weapon_class = get_graph()->find_weapon_class_name(desired_type_name);

	if (animation_graph_weapon_class != NONE && animation_graph_weapon_class != _string_id_any && desired_class_name != _string_id_dual)
	{
		desired_class_name = animation_graph_weapon_class;
	}

	return desired_class_name;
}

void c_animation_manager::internal_determine_goal_state(string_id input_mode_name, string_id input_weapon_class_name, string_id input_weapon_type_name, string_id input_state_name, s_animation_settings *filtered_result) const
{
	filtered_result->mode = input_mode_name;
	filtered_result->weapon_class = input_weapon_class_name;
	filtered_result->weapon_type = input_weapon_type_name;
	filtered_result->state = input_state_name;

	if (filtered_result->mode == _string_id_current)
	{
		filtered_result->mode = m_goal_settings.mode;

		if (filtered_result->mode == NONE)
		{
			filtered_result->mode = _string_id_combat;
		}
	}

	if (filtered_result->mode == _string_id_default)
	{
		filtered_result->mode = _string_id_combat;
	}

	if (filtered_result->weapon_class == _string_id_current)
	{
		filtered_result->weapon_class = m_goal_settings.weapon_class;
	}

	if (filtered_result->weapon_class == _string_id_default || filtered_result->weapon_class == NONE)
	{
		filtered_result->weapon_class = _string_id_unarmed;
	}

	if (filtered_result->weapon_type == _string_id_current)
	{
		filtered_result->weapon_type = m_goal_settings.weapon_type;
	}

	if (filtered_result->weapon_type == _string_id_default || filtered_result->weapon_type == NONE)
	{
		filtered_result->weapon_type = _string_id_any;
	}

	filtered_result->weapon_class = filter_weapon_class_name(filtered_result->weapon_class, filtered_result->weapon_type);

	if (filtered_result->state == _string_id_current)
	{
		filtered_result->state = m_goal_settings.state;

		if (filtered_result->state == NONE)
		{
			filtered_result->state = _string_id_idle;
		}
	}

	if (filtered_result->state == _string_id_default)
	{
		filtered_result->state = _string_id_idle;
	}
}

bool c_animation_manager::internal_validate_goal_state(string_id input_mode_name, string_id input_weapon_class_name, string_id input_weapon_type_name, string_id input_state_name, long flags, s_animation_settings *filtered_settings, s_animation_settings *actual_settings, c_animation_id *animation_id) const
{
	match_assert(THIS_FILE, 1516, filtered_settings);
	match_assert(THIS_FILE, 1517, actual_settings);
	match_assert(THIS_FILE, 1518, animation_id);

	bool success = false;
	c_model_animation_graph const *graph = get_graph();

	internal_determine_goal_state(input_mode_name, input_weapon_class_name, input_weapon_type_name, input_state_name, filtered_settings);
	*actual_settings = *filtered_settings;
	*animation_id = graph->find_action(filtered_settings->mode, filtered_settings->weapon_class, filtered_settings->weapon_type, filtered_settings->state, &actual_settings->mode, &actual_settings->weapon_class, &actual_settings->weapon_type);

	if (animation_id->valid())
	{
		success = true;
	}
	else
	{
		if (TEST_BIT(flags, _allow_default_state_bit))
		{
			*animation_id = graph->find_action(filtered_settings->mode, filtered_settings->weapon_class, filtered_settings->weapon_type, _string_id_idle, &actual_settings->mode, &actual_settings->weapon_class, &actual_settings->weapon_type);

			if (animation_id->valid())
			{
				actual_settings->state = _string_id_idle;
				success = true;
			}
		}

		if (!animation_id->valid() && TEST_BIT(flags, _animation_not_required_bit))
		{
			c_weapon_type const *weapon = graph->find_weapon_type(filtered_settings->mode, filtered_settings->weapon_class, filtered_settings->weapon_type);

			if (weapon)
			{
				success = true;
			}
			else
			{
				weapon = graph->find_weapon_type(filtered_settings->mode, filtered_settings->weapon_class, _string_id_any);

				if (weapon)
				{
					success = true;
					actual_settings->weapon_type = _string_id_any;
				}
				else
				{
					weapon = graph->find_weapon_type(filtered_settings->mode, _string_id_any, filtered_settings->weapon_type);

					if (weapon)
					{
						success = true;
						actual_settings->weapon_class = _string_id_any;
					}
					else
					{
						weapon = graph->find_weapon_type(filtered_settings->mode, _string_id_any, _string_id_any);

						if (weapon)
						{
							success = true;
							actual_settings->weapon_class = _string_id_any;
							actual_settings->weapon_type = _string_id_any;
						}
						else
						{
							weapon = graph->find_weapon_type(_string_id_any, _string_id_any, _string_id_any);

							if (weapon)
							{
								success = true;
								actual_settings->mode = _string_id_any;
								actual_settings->weapon_class = _string_id_any;
								actual_settings->weapon_type = _string_id_any;
							}
						}
					}
				}
			}
		}
	}

	if (success)
	{
		graph->precache_animations_in_precache_lists(actual_settings->mode, actual_settings->weapon_class, actual_settings->weapon_type, true, false);
	}

	return success;
}

bool c_animation_manager::set_custom_goal(c_animation_id animation_id, long flags)
{
	set_goal(_string_id_current, _string_id_current, _string_id_current, _string_id_user_animation, FLAG(_animation_not_required_bit), k_animation_playback_default_flags);

	bool success = setup_animation_channel_by_index(&m_animation_channel[k_state_channel], animation_id, flags);

	if (success)
	{
		reset_auxilary_channels();
	}

	return success;
}

real c_animation_manager::get_state_animation_fractional_time() const
{
	real fractional_time = 0.0f;

	if (m_animation_channel[k_state_channel].valid())
	{
		fractional_time = m_animation_channel[k_state_channel].get_fractional_time();
	}

	return fractional_time;
}

real c_animation_manager::get_state_animation_time() const
{
	real animation_time = 0.0f;

	if (m_animation_channel[k_state_channel].valid())
	{
		animation_time = m_animation_channel[k_state_channel].get_animation_time();
	}

	return animation_time;
}

real c_animation_manager::get_state_animation_duration() const
{
	real duration = 0.0f;

	if (m_animation_channel[k_state_channel].valid())
	{
		duration = m_animation_channel[k_state_channel].get_animation_duration();
	}

	return duration;
}

void c_animation_manager::set_state_animation_time(real animation_time)
{
	if (m_animation_channel[k_state_channel].valid())
	{
		m_animation_channel[k_state_channel].set_animation_time(animation_time);
	}
}

void c_animation_manager::set_state_playback_speed(real speed)
{
	if (m_animation_channel[k_state_channel].valid())
	{
		m_animation_channel[k_state_channel].set_playback_speed(speed);
	}
}

void c_animation_manager::reset_state_channels()
{
	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		m_animation_channel[channel_index].reset();
	}
}

void c_animation_manager::reset_auxilary_channels()
{
	for (long channel_index = 0; channel_index < NUMBER_OF_ANIMATION_MANAGER_CHANNELS; channel_index++)
	{
		if (channel_index != k_state_channel)
		{
			m_animation_channel[channel_index].reset();
		}
	}
}

c_animation_id c_animation_manager::locate_blend_animation(string_id dest_mode_name, string_id dest_weapon_class, string_id dest_weapon_type, string_id dest_state_name, string_id *blend_state_name)
{
	match_assert(THIS_FILE, 1711, blend_state_name);

	c_animation_id result;
	string_id blend_mode_to_find = find_matched_state(dest_state_name, matched_blending_states, NUMBEROF(matched_blending_states));

	*blend_state_name = _string_id_invalid;

	if (enable_analog_movement && blend_mode_to_find != NONE)
	{
		c_animation_id blend_animation_id;
		s_animation_settings filtered_settings;
		s_animation_settings actual_settings;

		if (internal_validate_goal_state(dest_mode_name, dest_weapon_class, dest_weapon_type, blend_mode_to_find, 0, &filtered_settings, &actual_settings, &result))
		{
			*blend_state_name = blend_mode_to_find;
		}
		else
		{
			result.clear();
		}
	}

	return result;
}

c_animation_id c_animation_manager::locate_transition_animation(string_id dest_mode_name, string_id dest_state_name, bool *wait_required)
{
	match_assert(THIS_FILE, 1753, wait_required);

	*wait_required = false;

	c_animation_id result;

	if (enable_transition_animations)
	{
		string_id current_state = m_goal_settings.state;
		real blend_scale = get_animation_blend_scale();

		if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && blend_scale > 0.55f)
		{
			string_id blended_state = find_matched_state(m_goal_settings.state, matched_blending_states, NUMBEROF(matched_blending_states));

			if (blended_state != NONE)
			{
				current_state = blended_state;
			}
		}

#ifdef DEBUG
		if (force_player_walking)
		{
			string_id new_source_state = find_matched_state(m_goal_settings.state, matched_blending_states, NUMBEROF(matched_blending_states));

			if (new_source_state != NONE)
			{
				current_state = new_source_state;
			}

			string_id new_dest_state = find_matched_state(dest_state_name, matched_blending_states, NUMBEROF(matched_blending_states));

			if (new_dest_state != NONE)
			{
				dest_state_name = new_dest_state;
			}
		}
#endif

		c_animation_id universal_transition_id = get_graph()->find_transition(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, current_state, NONE, NONE, dest_mode_name, dest_state_name, NONE, NONE, k_transition_all);
		c_animation_id keyframe_transition_id;
		c_animation_channel const *state_channel = get_animation_channel();
		c_model_animation const *state_animation = state_channel->get_animation();
		bool keyframe_transitions_found = false;

		if (state_animation)
		{
			long current_frame = real_to_long_chop(state_channel->get_frame_time());

			for (long transition_type = k_transition_type_a; transition_type <= k_transition_type_d; transition_type++)
			{
				c_animation_id transition_id = get_graph()->find_transition(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, m_goal_settings.state, NONE, NONE, dest_mode_name, dest_state_name, NONE, NONE, (char)transition_type);

				if (transition_id.valid())
				{
					long key_type = _animation_frame_event_transition_frame_a_bit;

					if (transition_type == k_transition_type_a)
					{
						key_type = _animation_frame_event_transition_frame_a_bit;
					}
					else if (transition_type == k_transition_type_b)
					{
						key_type = _animation_frame_event_transition_frame_b_bit;
					}
					else if (transition_type == k_transition_type_c)
					{
						key_type = _animation_frame_event_transition_frame_c_bit;
					}
					else if (transition_type == k_transition_type_d)
					{
						key_type = _animation_frame_event_transition_frame_d_bit;
					}

					long linked_key_frame = state_animation->find_next_key_of_type(key_type, NONE);

					while (linked_key_frame != NONE && !keyframe_transition_id.valid())
					{
						keyframe_transitions_found = true;

						long time_delta = current_frame - linked_key_frame;

						if (time_delta < 1 && time_delta > -3)
						{
							keyframe_transition_id = transition_id;
						}
						else
						{
							linked_key_frame = state_animation->find_next_key_of_type(key_type, linked_key_frame);
						}
					}
				}
			}
		}

		if (universal_transition_id.valid() && !keyframe_transition_id.valid())
		{
			result = universal_transition_id;
		}
		else if (keyframe_transition_id.valid())
		{
			result = keyframe_transition_id;
		}
		else
		{
			*wait_required = keyframe_transitions_found;
		}
	}

	return result;
}

bool c_animation_manager::set_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags, unsigned long playback_flags)
{
	match_assert(THIS_FILE, 1904, valid_graph());

	bool result = false;
	c_animation_id animation_id;
	s_animation_settings filtered_settings = { mode_name, weapon_class_name, weapon_type_name, state_name };
	s_animation_settings actual_settings;
	bool interpolation_allowed = m_animation_channel[k_state_channel].animation_allows_interpolation_out();

	if (TEST_BIT(flags, _stop_current_animation_bit))
	{
		reset_state_channels();
	}

	SET_BIT(m_internal_flags, _animation_manager_waiting_for_transition_bit, false);

	if (internal_validate_goal_state(mode_name, weapon_class_name, weapon_type_name, state_name, flags, &filtered_settings, &actual_settings, &animation_id)
		&& animation_id.valid()
		&& !TEST_BIT(flags, _do_not_play_animation_bit))
	{
		c_animation_id transition_animation;
		bool wait_for_next_transition = false;

		if (!TEST_BIT(flags, _disable_transitions_bit))
		{
			transition_animation = locate_transition_animation(filtered_settings.mode, filtered_settings.state, &wait_for_next_transition);
			wait_for_next_transition &= !paused();
			wait_for_next_transition &= m_animation_channel[k_state_channel].valid() && !m_animation_channel[k_state_channel].paused();
			wait_for_next_transition &= TEST_BIT(flags, _allow_transition_delays_bit);
		}

		SET_BIT(m_internal_flags, _animation_manager_waiting_for_transition_bit, wait_for_next_transition);

		if (transition_animation.valid() || !wait_for_next_transition)
		{
			real transfer_fraction = 0.0f;

			if ((TEST_BIT(flags, _transfer_relative_frame_position_bit) || TEST_BIT(flags, _transfer_inverted_relative_frame_position_bit)) && m_animation_channel[k_state_channel].valid())
			{
				c_model_animation const *animation = m_animation_channel[k_state_channel].get_animation();

				match_assert(THIS_FILE, 1976, animation);

				real frame_time = m_animation_channel[k_state_channel].get_frame_time();
				real max_frame_time = animation->get_max_frame_time();

				if (max_frame_time > 0.0f)
				{
					frame_time = PIN(frame_time, 0.0f, max_frame_time);
					transfer_fraction = frame_time / max_frame_time;

					if (TEST_BIT(flags, _transfer_inverted_relative_frame_position_bit))
					{
						transfer_fraction = 1.0f - transfer_fraction;
					}

					transfer_fraction = PIN(transfer_fraction, 0.0f, 1.0f);
				}
			}

			c_animation_id blend_animation;
			string_id blend_state_name = _string_id_invalid;

			if (!TEST_BIT(flags, _disable_analog_blending_bit))
			{
				blend_animation = locate_blend_animation(filtered_settings.mode, filtered_settings.weapon_class, filtered_settings.weapon_type, filtered_settings.state, &blend_state_name);
			}

			reset_state_channels();

			if (internal_setup_animation_channel(&m_animation_channel[k_state_channel], animation_id, actual_settings.state, NONE, NONE, _animation_graph_action, playback_flags))
			{
				result = true;
				interpolation_allowed &= m_animation_channel[k_state_channel].animation_allows_interpolation_in();

				if (transition_animation.valid()
					&& internal_setup_animation_channel(&m_animation_channel[_animation_manager_transition_channel], transition_animation, filtered_settings.state, NONE, NONE, _animation_graph_transition, k_animation_transition_default_flags))
				{
					m_animation_channel[k_state_channel].pause_playback(true);
					interpolation_allowed &= m_animation_channel[_animation_manager_transition_channel].animation_allows_interpolation_in();

					if (interpolation_allowed)
					{
						setup_transition_delta();
					}
				}

				if (!m_animation_channel[_animation_manager_transition_channel].valid()
					&& (TEST_BIT(flags, _transfer_relative_frame_position_bit) || TEST_BIT(flags, _transfer_inverted_relative_frame_position_bit))
					&& transfer_fraction > 0.0f)
				{
					c_model_animation const *animation = m_animation_channel[k_state_channel].get_animation();

					match_assert(THIS_FILE, 2057, animation);

					real max_frame_time = animation->get_max_frame_time();

					m_animation_channel[k_state_channel].set_frame_time(max_frame_time * transfer_fraction);
				}

				SET_BIT(m_flags, _animation_manager_interpolation_discouraged_bit, !interpolation_allowed);

				if (blend_animation.valid()
					&& internal_setup_animation_channel(&m_animation_channel[k_blend_state_channel], blend_animation, blend_state_name, NONE, NONE, _animation_graph_action, FLAG_RANGE(_animation_playback_force_subframe_interpolation, _animation_playback_ignore_effect_events_bit)))
				{
					m_analog_scale = 0.0f;
				}
			}
		}
	}

	if (!result)
	{
		if (TEST_BIT(flags, _animation_not_required_bit))
		{
			result = true;
		}
	}
	else
	{
		pause_playback(false);
	}

	if (result)
	{
		bool mode_changed = m_goal_settings.mode != filtered_settings.mode;
		bool weapon_class_changed = m_goal_settings.weapon_class != filtered_settings.weapon_class;
		bool weapon_type_changed = m_goal_settings.weapon_type != filtered_settings.weapon_type;

		m_goal_settings = filtered_settings;

		if (mode_changed || weapon_class_changed || weapon_type_changed)
		{
			precache_current_goal(true, true);
			animation_cache_log_event("ANIMATION MANAGER GOAL CHANGE graph[%s] %s:%s:%s",
				tag_name_strip_path(tag_get_name(get_graph_tag_index())),
				string_id_get_string_const(filtered_settings.mode),
				string_id_get_string_const(filtered_settings.weapon_class),
				string_id_get_string_const(filtered_settings.weapon_type));

			if (!m_animation_channel[_animation_manager_transition_channel].valid())
			{
				pause_state_channel(false);
			}
		}
	}

	return result;
}

bool c_animation_manager::find_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags) const
{
	c_animation_id animation_id = find_goal_animation_id(mode_name, weapon_class_name, weapon_type_name, state_name, flags);

	return animation_id.valid();
}

c_animation_id c_animation_manager::find_goal_animation_id(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, string_id state_name, long flags) const
{
	s_animation_settings actual_settings;
	s_animation_settings filtered_settings;

	match_assert(THIS_FILE, 2161, valid_graph());

	c_animation_id animation_id;
	internal_validate_goal_state(mode_name, weapon_class_name, weapon_type_name, state_name, flags, &filtered_settings, &actual_settings, &animation_id);

	return animation_id;
}

bool c_animation_manager::update_interpolators()
{
	bool awake = false;

	awake |= m_animation_node_interpolator.update();
	if (m_animation_node_interpolator.finished())
	{
		m_animation_node_interpolator.disable();
	}
	awake |= m_analog_blend_interpolator.update();

	return awake;
}

c_animation_id c_animation_manager::get_currently_active_animation_id() const
{
	c_animation_id result;

	if (enable_transition_animations && m_animation_channel[_animation_manager_transition_channel].valid())
	{
		result = m_animation_channel[_animation_manager_transition_channel].get_animation_id();
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_fully_on())
	{
		result = m_animation_channel[k_blend_state_channel].get_animation_id();
	}
	else if (m_animation_channel[k_state_channel].valid())
	{
		result = m_animation_channel[k_state_channel].get_animation_id();
	}

	return result;
}

void c_animation_manager::get_node_orientations(render_model_definition const *model, real scale, c_static_flags<k_max_nodes_per_animation> const *node_mask, long node_orientations_count, real_orientation *out_node_orientations, void (*profile_callback)(long, c_model_animation_graph const *, c_animation_id, unsigned long const *, real), long profile_user_data)
{
	match_assert(THIS_FILE, 2263, node_orientations_count<=get_node_count());

	if (enable_transition_animations && m_animation_channel[_animation_manager_transition_channel].valid())
	{
		m_animation_channel[_animation_manager_transition_channel].apply_weighted_node_orientations(model, scale, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
		if (node_orientations_count > 0 && (!node_mask || node_mask->test(0)))
		{
			apply_transition_delta(scale, out_node_orientations);
		}
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_fully_on())
	{
		m_animation_channel[k_blend_state_channel].apply_weighted_node_orientations(model, scale, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_blending())
	{
		real blend_scale = get_animation_blend_scale();

		m_animation_channel[k_state_channel].apply_weighted_node_orientations(model, scale, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
		m_animation_channel[k_blend_state_channel].apply_weighted_node_orientations(model, scale * blend_scale, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
	}
	else
	{
		m_animation_channel[k_state_channel].apply_weighted_node_orientations(model, scale, node_mask, node_orientations_count, out_node_orientations, profile_callback, profile_user_data);
	}
}

bool c_animation_manager::state_contains_motion_data() const
{
	bool result = false;

	if (enable_transition_animations && m_animation_channel[_animation_manager_transition_channel].valid())
	{
		result = m_animation_channel[_animation_manager_transition_channel].contains_motion_data();
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_fully_on())
	{
		result = m_animation_channel[k_blend_state_channel].contains_motion_data();
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_blending())
	{
		result = m_animation_channel[k_blend_state_channel].contains_motion_data();
		result |= m_animation_channel[k_state_channel].contains_motion_data();
	}
	else if (m_animation_channel[k_state_channel].valid())
	{
		result = m_animation_channel[k_state_channel].contains_motion_data();
	}

	return result;
}

void c_animation_manager::read_state_motion_data(long object_index, real_vector3d *velocity, real *yaw_rate) const
{
	match_assert(THIS_FILE, 2328, velocity);
	match_assert(THIS_FILE, 2329, yaw_rate);

	if (!object_prevent_animation_cache_access(object_index))
	{
		if (enable_transition_animations && m_animation_channel[_animation_manager_transition_channel].valid())
		{
			m_animation_channel[_animation_manager_transition_channel].get_motion_data(velocity, yaw_rate);
		}
		else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_fully_on())
		{
			m_animation_channel[k_blend_state_channel].get_motion_data(velocity, yaw_rate);
		}
		else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_blending())
		{
			real_vector3d state_velocity;
			real_vector3d blend_velocity;
			real state_yaw_rate;
			real blend_yaw_rate;
			real blend_scale = get_animation_blend_scale();

			m_animation_channel[k_blend_state_channel].get_motion_data(&blend_velocity, &blend_yaw_rate);
			m_animation_channel[k_state_channel].get_motion_data(&state_velocity, &state_yaw_rate);

			velocity->i = (blend_velocity.i - state_velocity.i) * blend_scale + state_velocity.i;
			velocity->j = (blend_velocity.j - state_velocity.j) * blend_scale + state_velocity.j;
			velocity->k = (blend_velocity.k - state_velocity.k) * blend_scale + state_velocity.k;
			*yaw_rate = (blend_yaw_rate - state_yaw_rate) * blend_scale + state_yaw_rate;
		}
		else if (m_animation_channel[k_state_channel].valid())
		{
			m_animation_channel[k_state_channel].get_motion_data(velocity, yaw_rate);
		}
		else
		{
			*velocity = *global_zero_vector3d;
			*yaw_rate = 0.0f;
		}
	}
	else
	{
		*velocity = *global_zero_vector3d;
		*yaw_rate = 0.0f;
	}
}

bool c_animation_manager::update_analog_movement_from_desired_velocity(long object_index, real_vector3d const *velocity)
{
	match_assert(THIS_FILE, 2381, velocity);

	bool success = false;

	if (!object_prevent_animation_cache_access(object_index) && !TEST_BIT(m_internal_flags, _animation_manager_waiting_for_transition_bit))
	{
		if (enable_analog_movement && m_animation_channel[k_state_channel].valid())
		{
			c_animation_channel *state_channel = &m_animation_channel[k_state_channel];
			c_model_animation const *animation = m_animation_channel[k_state_channel].get_animation();

			if (animation
				&& animation->get_frame_info_type() != _animation_frame_info_none
				&& m_animation_channel[k_blend_state_channel].valid()
				&& m_animation_channel[k_blend_state_channel].get_animation()
				&& m_animation_channel[k_blend_state_channel].get_animation()->frame_count > 0)
			{
				c_animation_data animation_data;
				real_vector3d average_velocity;
				real average_yaw_rate;

				m_animation_channel[k_state_channel].get_animation_data(&animation_data);
				real velocity_magnitude = magnitude3d(velocity);
				animation_data.get_average_motion_data(&average_velocity, &average_yaw_rate);
				real animation_speed = magnitude3d(&average_velocity) * k_animation_frames_per_second;
				real playback_speed = 1.0f;

				m_animation_channel[k_blend_state_channel].get_animation_data(&animation_data);
				animation_data.get_average_motion_data(&average_velocity, &average_yaw_rate);
				real walk_speed = magnitude3d(&average_velocity) * k_animation_frames_per_second;
				real speed_range = animation_speed - walk_speed;
				real analog_scale = 0.0f;

				if (speed_range > 0.0f)
				{
					real speed_ratio = (velocity_magnitude - walk_speed) / speed_range;
					speed_ratio = PIN(speed_ratio, 0.0f, 1.0f);

					real frame_ratio = (real)m_animation_channel[k_state_channel].get_animation()->frame_count / (real)m_animation_channel[k_blend_state_channel].get_animation()->frame_count;
					playback_speed = (1.0f - frame_ratio) * speed_ratio + frame_ratio;
					analog_scale = 1.0f - speed_ratio;
				}

				analog_scale = PIN(analog_scale, 0.0f, 1.0f);
				playback_speed = PIN(playback_speed, 0.0f, 1.0f);
#ifdef TAG_BUILD
				m_analog_scale = 0.1f * analog_scale + 0.9f * m_analog_scale;
#else
				m_analog_scale = 0.9f * m_analog_scale + (0.1f * analog_scale);
#endif
				if (playback_speed > 0.9f)
				{
					playback_speed = 1.0f;
				}
				state_channel->set_playback_speed(playback_speed);
				success = true;
			}
		}

		if (!success)
		{
			set_analog_scale(0.0f);
		}
	}

	return success;
}

bool c_animation_manager::update_analog_movement_from_throttle(long object_index, real_vector3d const *throttle)
{
	match_assert(THIS_FILE, 2455, throttle);

	bool success = false;

	if (!object_prevent_animation_cache_access(object_index) && !TEST_BIT(m_internal_flags, _animation_manager_waiting_for_transition_bit))
	{
		if (enable_analog_movement && m_animation_channel[k_state_channel].valid())
		{
			c_model_animation const *animation = m_animation_channel[k_state_channel].get_animation();

			if (animation
				&& animation->get_frame_info_type() != _animation_frame_info_none
				&& m_animation_channel[k_blend_state_channel].valid()
				&& m_animation_channel[k_blend_state_channel].get_animation()
				&& m_animation_channel[k_blend_state_channel].get_animation()->frame_count > 0)
			{
				c_animation_data animation_data;
				real_vector3d frame_vector;
				real bugus_yaw;

				m_animation_channel[k_state_channel].get_animation_data(&animation_data);
				animation_data.get_average_motion_data(&frame_vector, &bugus_yaw);

				real throttle_squared = magnitude_squared3d(throttle);
				if (throttle_squared > 0.0f)
				{
					real_vector3d velocity;
					real throttle_magnitude = approximate_square_root(throttle_squared);

					throttle_magnitude = PIN(throttle_magnitude, 0.0f, 1.0f);
					scale_vector3d(&frame_vector, game_tick_rate() * throttle_magnitude, &velocity);
					success = update_analog_movement_from_desired_velocity(object_index, &velocity);
				}
			}
		}

		if (!success)
		{
			set_analog_scale(0.0f);
		}
	}

	return success;
}

void c_animation_manager::append_debug_string(char *debug_string, int string_size) const
{
	char const *mode_string = string_id_get_string_const(get_mode_name());
	char const *state_string = string_id_get_string_const(get_state_name());
	char const *weapon_class_string = "<none>";
	char const *weapon_type_string = "<none>";
	string_id weapon_class_name = get_weapon_class_name();
	string_id weapon_type_name = get_weapon_type_name();

	if (weapon_class_name != NONE)
	{
		weapon_class_string = string_id_get_string_const(weapon_class_name);
	}
	if (weapon_type_name != NONE)
	{
		weapon_type_string = string_id_get_string_const(weapon_type_name);
	}

	if (valid())
	{
		real blend_scale = get_animation_blend_scale();
		char blend_ratio[256];

		csnzappendf(debug_string, string_size, "mode= %s:%s:%s:%s \r\n", mode_string, weapon_class_string, weapon_type_string, state_string);
		m_animation_channel[_animation_manager_transition_channel].append_debug_string("transition", "\r\n", debug_string, string_size);
		csnzprintf(blend_ratio, NUMBEROF(blend_ratio), "%.02f%%\r\n", 1.0f - blend_scale);
		m_animation_channel[k_state_channel].append_debug_string("state", blend_ratio, debug_string, string_size);
		csnzprintf(blend_ratio, NUMBEROF(blend_ratio), "%.02f%%\r\n", blend_scale);
		m_animation_channel[k_blend_state_channel].append_debug_string("blend", blend_ratio, debug_string, string_size);
	}
}

void c_animation_manager::enable_analog_blending(bool enable)
{
	if (enable)
	{
		if (!m_animation_channel[k_blend_state_channel].valid())
		{
			setup_analog_blending_channel();
		}
	}
	else
	{
		m_animation_channel[k_blend_state_channel].reset();
	}

	SET_BIT(m_flags, _animation_manager_prevent_analog_blending_bit, !enable);
	update_state_keyframe_event_handlers();
}

bool c_animation_manager::setup_analog_blending_channel()
{
	bool success = false;

	if (enable_analog_movement && !TEST_BIT(m_flags, _animation_manager_prevent_analog_blending_bit) && m_animation_channel[k_state_channel].valid())
	{
		string_id blend_state_name = find_matched_state(m_goal_settings.state, matched_blending_states, NUMBEROF(matched_blending_states));

		if (blend_state_name != NONE)
		{
			s_animation_settings blend_settings;
			s_animation_settings filtered_settings;
			c_animation_id blend_animation_id;

			if (internal_validate_goal_state(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, blend_state_name, 0, &filtered_settings, &blend_settings, &blend_animation_id)
				&& blend_animation_id.valid()
				&& internal_setup_animation_channel(
					&m_animation_channel[k_blend_state_channel],
					blend_animation_id,
					blend_settings.state,
					NONE,
					NONE,
					_animation_graph_action,
					k_ignore_event_flags))
			{
				m_analog_scale = 0.0f;
				success = true;
			}
		}
	}

	return success;
}

bool c_animation_manager::get_pill_offset_data(real_point3d *position, real_vector3d *velocity) const
{
	match_assert(THIS_FILE, 2612, position);
	match_assert(THIS_FILE, 2613, velocity);

	bool result = false;

	if (enable_transition_animations && m_animation_channel[_animation_manager_transition_channel].valid())
	{
		result = m_animation_channel[_animation_manager_transition_channel].get_pill_offset_data(position, velocity);
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_fully_on())
	{
		result = m_animation_channel[k_blend_state_channel].get_pill_offset_data(position, velocity);
	}
	else if (enable_analog_movement && m_animation_channel[k_blend_state_channel].valid() && analog_scale_is_blending())
	{
		real blend_scale = get_animation_blend_scale();
		real_point3d state_position;
		real_point3d blend_position;
		real_vector3d state_velocity;
		real_vector3d blend_velocity;

		result = m_animation_channel[k_blend_state_channel].get_pill_offset_data(&blend_position, &blend_velocity);
		result &= m_animation_channel[k_state_channel].get_pill_offset_data(&state_position, &state_velocity);

		position->x = (blend_position.x - state_position.x) * blend_scale + state_position.x;
		position->y = (blend_position.y - state_position.y) * blend_scale + state_position.y;
		position->z = (blend_position.z - state_position.z) * blend_scale + state_position.z;
		velocity->i = (blend_velocity.i - state_velocity.i) * blend_scale + state_velocity.i;
		velocity->j = (blend_velocity.j - state_velocity.j) * blend_scale + state_velocity.j;
		velocity->k = (blend_velocity.k - state_velocity.k) * blend_scale + state_velocity.k;
	}
	else
	{
		result = m_animation_channel[k_state_channel].get_pill_offset_data(position, velocity);
	}

	return result;
}

bool c_animation_manager::transition_animation_underway() const
{
	return m_animation_channel[_animation_manager_transition_channel].valid();
}

bool c_animation_manager::blended_animation_underway() const
{
	return m_animation_channel[k_blend_state_channel].valid();
}

bool c_animation_manager::analog_scale_is_fully_off() const
{
	return m_analog_scale <= ANALOG_SCALE_FULLY_OFF;
}

bool c_animation_manager::analog_scale_is_fully_on() const
{
	return m_analog_scale >= ANALOG_SCALE_FULLY_ON;
}

bool c_animation_manager::analog_scale_is_blending() const
{
	return !analog_scale_is_fully_off() && !analog_scale_is_fully_on();
}

real c_animation_manager::get_animation_blend_scale() const
{
	real total_range = ANALOG_SCALE_FULLY_ON - ANALOG_SCALE_FULLY_OFF;
	real blend_range = PIN(m_analog_scale + ANALOG_SCALE_FULLY_OFF, 0.0f, ANALOG_SCALE_FULLY_ON);

	match_assert(THIS_FILE, 2683, total_range>0.0f);

	return PIN(blend_range / total_range, 0.0f, 1.0f);
}

void c_animation_manager::go_to_end_of_state_animation()
{
	m_animation_channel[_animation_manager_transition_channel].reset();
	if (m_animation_channel[k_state_channel].valid())
	{
		m_animation_channel[k_state_channel].set_frame_time_to_last_frame();
	}
	if (m_animation_channel[k_blend_state_channel].valid())
	{
		m_animation_channel[k_blend_state_channel].set_frame_time_to_last_frame();
	}
	stop_interpolation();
	pause_state_channel(true);
}

void c_animation_manager::setup_transition_delta()
{
	m_transition_delta = *global_zero_vector3d;
	SET_BIT(m_internal_flags, _animation_manager_sliding_transition_bit, false);
	if (m_animation_channel[_animation_manager_transition_channel].valid() && m_animation_channel[k_state_channel].valid() && m_animation_channel[_animation_manager_transition_channel].animation_allows_transition_adjustments())
	{
		ALIGNED_REAL_ORIENTATION transition_ending_root_orientation = *global_identity_orientation;
		ALIGNED_REAL_ORIENTATION state_begining_root_orientation = *global_identity_orientation;

		animation_get_root_orientation(m_animation_channel[_animation_manager_transition_channel].get_animation_id(), m_animation_channel[_animation_manager_transition_channel].get_animation_duration(), NULL, &transition_ending_root_orientation);
		animation_get_root_orientation(m_animation_channel[k_state_channel].get_animation_id(), 0.0f, NULL, &state_begining_root_orientation);
		vector_from_points3d(&transition_ending_root_orientation.translation, &state_begining_root_orientation.translation, &m_transition_delta);
		SET_BIT(m_internal_flags, _animation_manager_sliding_transition_bit, true);
	}
}

void c_animation_manager::apply_transition_delta(real scale, real_orientation *out_node_orientation)
{
	if (TEST_BIT(m_internal_flags, _animation_manager_sliding_transition_bit))
	{
		if (m_animation_channel[_animation_manager_transition_channel].valid())
		{
			real playback_scale = m_animation_channel[_animation_manager_transition_channel].get_fractional_time();
			real_vector3d delta_to_apply;

			scale_vector3d(&m_transition_delta, scale * playback_scale, &delta_to_apply);
			out_node_orientation->translation.x += delta_to_apply.i;
			out_node_orientation->translation.y += delta_to_apply.j;
			out_node_orientation->translation.z += delta_to_apply.k;
		}
	}
}

void c_animation_manager::precache_goal(string_id mode_name, string_id weapon_class_name, string_id weapon_type_name, bool precache_high, bool precache_low) const
{
	if (valid_graph())
	{
		s_animation_settings settings;

		internal_determine_goal_state(mode_name, weapon_class_name, weapon_type_name, _string_id_current, &settings);

		c_model_animation_graph const *graph = get_graph();
		graph->precache_animations_in_precache_lists(settings.mode, settings.weapon_class, settings.weapon_type, precache_high, precache_low);
	}
}

void c_animation_manager::precache_animation_by_id(c_animation_id animation_id) const
{
	if (valid_graph())
	{
		c_model_animation_graph const *graph = get_graph();

		graph->precache_animation(animation_id);
	}
}

void c_animation_manager::precache_animation_by_name(string_id animation_name) const
{
	if (valid_graph())
	{
		c_model_animation_graph const *graph = get_graph();
		c_animation_id animation_id = graph->find_animation(animation_name);

		if (animation_id.valid())
		{
			graph->precache_animation(animation_id);
		}
	}
}

void c_animation_manager::precache_current_goal(bool precache_high, bool precache_low) const
{
	if (valid_graph() && !paused())
	{
		precache_goal(m_goal_settings.mode, m_goal_settings.weapon_class, m_goal_settings.weapon_type, precache_high, precache_low);
	}
}
