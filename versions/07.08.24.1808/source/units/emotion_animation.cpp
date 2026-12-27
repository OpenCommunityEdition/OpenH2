/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cseries/profile.h"
#include "game/game_time.h"
#include "math/color_math.h"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"
#include "units/emotion_animation.h"
#include "units/unit_animation.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\emotion_animation.cpp"

/* ---------- prototypes */

static byte pack_weight_value(real weight);
static real unpack_weight_value(byte packed_weight);
static string_id get_emotional_state_name(short emotion);

/* ---------- globals */

string_id const k_emotion_state_names[k_emotion_state_count] =
{
	_string_id_asleep,
	_string_id_amorous,
	_string_id_happy,
	_string_id_inquisitive,
	_string_id_repulsed,
	_string_id_disappointed,
	_string_id_shocked,
	_string_id_scared,
	_string_id_arrogant,
	_string_id_annoyed,
	_string_id_angry,
	_string_id_pensive,
	_string_id_pain
};

static real const k_weight_scale = 128.0f;
static real const k_inverse_weight_scale = 1.0f / k_weight_scale;

static profile_section profile_section_animation_process_emotion_data = { "animation_process_emotion_data", NONE, true };
static profile_section profile_section_animation_apply_emotion_data = { "animation_apply_emotion_data", NONE, true };

/* ---------- code */

void setup_emotional_data(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 63, unit)->object.animation_manager);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 64, unit)->unit.animation_storage);

	csmemset(&unit_animation_data->emotional_data, 0, sizeof(unit_animation_data->emotional_data));
	unit_animation_data->emotional_data.current_emotion = NONE;
	unit_animation_data->emotional_data.animation_id = animation_manager->find_emotion_animation();
}

void unit_set_emotional_state_by_name(long unit_index, string_id emotion_name, real weight, real seconds)
{
	bool found = false;

	if (emotion_name == _string_id_default)
	{
		unit_set_emotional_state(unit_index, NONE, weight, seconds);
	}
	else
	{
		for (long emotion = 0; emotion < k_emotion_state_count; emotion++)
		{
			if (emotion_name == k_emotion_state_names[emotion])
			{
				unit_set_emotional_state(unit_index, (short)emotion, weight, seconds);
				found = true;
				break;
			}
		}

		if (!found)
		{
			unit_set_emotional_state(unit_index, NONE, weight, seconds);
		}
	}
}

void unit_set_emotional_state(long unit_index, short emotion, real weight, real seconds)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 111, unit)->unit.animation_storage);
	c_animation_id anim_id = unit_animation_data->emotional_data.animation_id;

	if (anim_id.valid())
	{
		if (emotion != NONE && emotion < k_emotion_state_count)
		{
			unit_animation_data->emotional_data.current_emotion = emotion;
			unit_animation_data->emotional_data.desired_weight = weight;
		}
		else
		{
			unit_animation_data->emotional_data.current_emotion = NONE;
			unit_animation_data->emotional_data.desired_weight = 0.0f;
		}

		if (seconds > 0.0f)
		{
			unit_animation_data->emotional_data.transition_rate = 1.0f / game_seconds_to_ticks_real(seconds);
			unit_animation_data->emotional_data.transition_ticks = 0.0f;
		}
		else
		{
			for (long index = 0; index < k_emotion_state_count; index++)
			{
				unit_animation_data->emotional_data.weights[index] = pack_weight_value(0.0f);
			}

			/* an original bug: emotion can be NONE here, then this writes in front of weights and turns current_emotion from NONE into 255 */
			unit_animation_data->emotional_data.weights[emotion] = pack_weight_value(unit_animation_data->emotional_data.desired_weight);
			unit_animation_data->emotional_data.transition_rate = 0.0f;
			unit_animation_data->emotional_data.transition_ticks = 0.0f;
		}
	}
}

static byte pack_weight_value(real weight)
{
	dword packed_weight = real_to_long_chop(weight * k_weight_scale);

	return (byte)PIN(packed_weight, 0, UNSIGNED_CHAR_MAX);
}

short unit_get_emotional_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 149, unit)->unit.animation_storage);

	return unit_animation_data->emotional_data.current_emotion;
}

bool unit_update_emotional_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 157, unit)->unit.animation_storage);
	bool updated = false;

	profile_enter(profile_section_animation_process_emotion_data);

	if (unit_animation_data->emotional_data.transition_rate > 0.0f)
	{
		unit_animation_data->emotional_data.transition_ticks++;

		real ratio = unit_animation_data->emotional_data.transition_ticks * unit_animation_data->emotional_data.transition_rate;
		ratio = PIN(ratio, 0.0f, 1.0f);
		real inverse_ratio = 1.0f - ratio;

		for (long index = 0; index < k_emotion_state_count; index++)
		{
			real weight = unpack_weight_value(unit_animation_data->emotional_data.weights[index]);

			if (index == unit_animation_data->emotional_data.current_emotion)
			{
				real delta = unit_animation_data->emotional_data.desired_weight - weight;
				weight = delta * ratio + weight;
			}
			else
			{
				weight = weight * inverse_ratio;
			}

			unit_animation_data->emotional_data.weights[index] = pack_weight_value(weight);
		}

		if (realcmp(ratio, 1.0f))
		{
			unit_animation_data->emotional_data.transition_rate = 0.0f;
			unit_animation_data->emotional_data.transition_ticks = 0.0f;
		}

		updated = true;
	}

	profile_exit(profile_section_animation_process_emotion_data);

	return updated;
}

static real unpack_weight_value(byte packed_weight)
{
	return packed_weight * k_inverse_weight_scale;
}

void unit_animation_apply_emotional_state(long unit_index, c_animation_manager *animation_manager, render_model_definition const *render_model, c_static_flags<255> const *node_flags, long node_count, real_orientation *node_orientations, c_static_flags<255> *animated_node_flags)
{
	profile_enter(profile_section_animation_apply_emotion_data);

	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 220, unit)->unit.animation_storage);
	c_animation_id anim_id = unit_animation_data->emotional_data.animation_id;

	if (anim_id.valid())
	{
		c_animation_channel emotion_channel;

		if (animation_manager->setup_animation_channel_by_index(&emotion_channel, anim_id, FLAG(_animation_playback_force_subframe_interpolation)))
		{
			c_model_animation const *animation = emotion_channel.get_animation();
			bool applied = false;

			for (long index = 0; index < k_emotion_state_count; index++)
			{
				/* Every emotion has two frames, one for each end of the speak scale. */
				real frame_time = index * 2.0f + unit_animation_data->lipsync_data.speak_scale;

				if (frame_time >= 0.0f && frame_time < animation->get_frame_count() && unit_animation_data->emotional_data.weights[index])
				{
					real weight = unpack_weight_value(unit_animation_data->emotional_data.weights[index]);

					emotion_channel.set_frame_time(frame_time);
					emotion_channel.apply_weighted_node_orientations(render_model, weight, node_flags, node_count, node_orientations, object_profile_record_animation_timing, unit_index);
					applied = true;
				}
			}

			if (applied)
			{
				c_animation_data animation_data;

				emotion_channel.get_animation_data(&animation_data);
				animation_data.flag_nodes_used_by_animation(animated_node_flags);
			}
		}
	}

	profile_exit(profile_section_animation_apply_emotion_data);
}

bool unit_has_active_emotional_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 266, unit)->unit.animation_storage);
	bool active = false;
	c_animation_id anim_id = unit_animation_data->emotional_data.animation_id;

	if (anim_id.valid())
	{
		for (long index = 0; !active && index < k_emotion_state_count; index++)
		{
			if (unit_animation_data->emotional_data.weights[index])
			{
				active = true;
			}
		}
	}

	return active;
}

void emotion_animation_render_debug(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 290, unit)->unit.animation_storage);
	long const max_text_length = 512;
	char tempstring[max_text_length];
	real_point3d head_point;

	unit_get_head_position(unit_index, &head_point);

	string_id name = get_emotional_state_name(unit_animation_data->emotional_data.current_emotion);

	csnzprintf(tempstring, max_text_length, "current emotion= %i (%s)\r\n", unit_animation_data->emotional_data.current_emotion, string_id_get_string_const(name));
	csnzappendf(tempstring, max_text_length, "desired strength= %1.03f \r\n", unit_animation_data->emotional_data.desired_weight);
	csnzappendf(tempstring, max_text_length, "speak scale= %1.03f \r\n", unit_animation_data->lipsync_data.speak_scale);

	for (long index = 0; index < k_emotion_state_count; index++)
	{
		csnzappendf(tempstring, max_text_length, "%s = %1.03f\r\n", string_id_get_string_const(get_emotional_state_name((short)index)), unpack_weight_value(unit_animation_data->emotional_data.weights[index]));
	}

	render_debug_string_at_point(&head_point, tempstring, global_real_argb_blue);
}

static string_id get_emotional_state_name(short emotion)
{
	if (emotion == NONE || emotion >= k_emotion_state_count)
	{
		return _string_id_default;
	}

	return k_emotion_state_names[emotion];
}
