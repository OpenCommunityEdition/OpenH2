/* ---------- headers */

#include "cseries/cseries.h"
#include "animations/animation_channel.h"
#include "animations/animation_data.h"
#include "animations/animation_id.h"
#include "animations/animation_manager.h"
#include "cache/cache_files.h"
#include "cseries/profile.h"
#include "math/color_math.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "objects/object_types.h"
#include "objects/objects.h"
#include "objects/objects_profile.h"
#include "render/render_debug.h"
#include "tag_files/tag_groups.h"
#include "units/lipsync_animation.h"
#include "units/unit_animation.h"
#include "units/unit_definitions.h"
#include "units/unit_scripting.h"
#include "units/units.h"

/* ---------- constants */

#define THIS_FILE "..\\units\\lipsync_animation.cpp"

enum
{
	k_lipsync_version = 2412,
	k_lipsync_maximum_tracks = 24
};

/* The mouth phoneme animation has a frame for each track of the lipsync data. These come after the phonemes. */
enum
{
	_lipsync_track_blink = 17,
	_lipsync_track_head_pitch,
	_lipsync_track_head_roll,
	_lipsync_track_head_yaw
};

/* In ticks. blink_countdown counts down: the eyes close, then open. */
enum
{
	k_blink_open_ticks = 3,
	k_blink_total_ticks = 7,
	k_blink_minimum_delay_ticks = 30
};

/* Below this nothing is said, but the animations are already loaded. */
#define k_minimum_speak_scale 0.0001f

#define k_speak_scale_loading_attack 0.000033f

#define k_key_weight_scale 10000.0f
#define k_inverse_key_weight_scale 0.0001f

static real const k_speak_scale_attack = 0.15f;
static real const k_speak_scale_decay = 0.075f;
static real const k_track_weight_scale = 128.0f;
static real const k_default_decay_weight = 0.9f;
static real const k_default_attack_weight = 0.95f;
static real const k_inverse_track_weight_scale = 1.0f / k_track_weight_scale;

/* ---------- types */

struct s_lipsync_header
{
	short track_count;
	short version_number;
	long unknown4;
	real key_time_scale;
	real inverse_key_time_scale;
};

struct s_lipsync_track
{
	short key_count;
	short first_key_index;
};

struct s_lipsync_key
{
	short time;
	short weight;
};

/* ---------- prototypes */

inline real fast_abs(real x);

/* ---------- globals */

long lipsync_interpolation_method = 0;

static profile_section profile_section_animation_process_lipsync_data = { "animation_process_lipsync_data", NONE, true };
static profile_section profile_section_animation_apply_lipsync_data = { "animation_apply_lipsync_data", NONE, true };

/* ---------- public code */

bool unit_is_recieving_lipsync_data(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 33, unit)->unit.animation_storage);

	return unit_animation_data->lipsync_data.sound_definition_index != NONE;
}

bool unit_can_animate_lipsync(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 42, unit)->unit.animation_storage);

	return unit_animation_data->lipsync_data.mouth_phoneme_animation_id.valid();
}

bool unit_requires_facial_animation(long unit_index)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 51, unit)->unit.animation_storage);
	bool speaking = unit_animation_data->lipsync_data.speak_scale >= k_minimum_speak_scale;
	bool blinking = unit_animation_data->blink_countdown > 0 && unit_animation_data->blink_countdown < k_blink_total_ticks;

	return unit_animation_data->lipsync_data.mouth_phoneme_animation_id.valid() && (speaking || blinking);
}

void setup_lipsync_data(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 63, unit)->unit.animation_storage);
	c_animation_manager *animation_manager = (c_animation_manager *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 64, unit)->object.animation_manager);

	csmemset(&unit_animation_data->lipsync_data, 0, sizeof(unit_animation_data->lipsync_data));
	unit_animation_data->lipsync_data.mouth_phoneme_animation_id = animation_manager->find_mouth_phoneme_animation();
	unit_animation_data->lipsync_data.mouth_replacement_animation_id = animation_manager->find_mouth_replacement_animation();
	unit_animation_data->lipsync_data.speak_scale = 0.0f;
	unit_animation_data->lipsync_data.sound_definition_index = NONE;
}

void unit_lipsync_notify_sound_ending(long unit_index, long sound_definition_index)
{
	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 78, unit)->unit.animation_storage);
	s_lipsync_packed_data *lipsync = &unit_animation_data->lipsync_data;

	if (lipsync->sound_definition_index == sound_definition_index)
	{
		lipsync->sound_definition_index = NONE;
	}
}

bool unit_update_lipsync_state(long unit_index)
{
	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 97, unit);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 98, unit)->unit.animation_storage);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	s_lipsync_packed_data *lipsync = &unit_animation_data->lipsync_data;
	bool updated = false;

	if (unit_is_recieving_lipsync_data(unit_index))
	{
		if (lipsync->speak_scale < k_minimum_speak_scale)
		{
			lipsync->speak_scale = MAX(lipsync->speak_scale + k_speak_scale_loading_attack, 0.0f);
		}
		else
		{
			lipsync->speak_scale = MIN(lipsync->speak_scale + k_speak_scale_attack, 1.0f);
		}

		updated = true;
	}
	else
	{
		lipsync->speak_scale = MAX(lipsync->speak_scale - k_speak_scale_decay, 0.0f);

		for (long slot_index = 0; slot_index < k_lipsync_total_slots; slot_index++)
		{
			real decay_weight = k_default_decay_weight;
			long track_index;
			real track_weight;

			match_assert(THIS_FILE, 124, unit_definition);
			if (unit_definition->unit.lipsync_scales.decay_weight > 0.0f)
			{
				decay_weight = unit_definition->unit.lipsync_scales.decay_weight;
			}

			lipsync_unpack_track_data(lipsync, slot_index, &track_index, &track_weight);
			track_weight = track_weight * decay_weight;
			lipsync_pack_track_data(lipsync, slot_index, track_index, track_weight);

			if (lipsync->track_weights[slot_index])
			{
				updated = true;
			}
		}

		if (unit_can_animate_lipsync(unit_index))
		{
			if (lipsync->speak_scale != 0.0f)
			{
				unit_animation_data->blink_countdown = UNSIGNED_CHAR_MAX;
			}
			else if (unit_animation_data->blink_countdown == 0)
			{
				unit_animation_data->blink_countdown = (byte)_random_range(get_local_random_seed_address(), NULL, THIS_FILE, 161, k_blink_minimum_delay_ticks, UNSIGNED_CHAR_MAX);
			}
			else
			{
				unit_animation_data->blink_countdown--;
			}
		}
	}

	return updated;
}

void lipsync_pack_track_data(s_lipsync_packed_data *packed_data, long slot_index, long track_index, real track_weight)
{
	match_assert(THIS_FILE, 180, slot_index>=0 && slot_index<k_lipsync_total_slots);

	packed_data->track_indices[slot_index] = (char)track_index;

	long packed_weight = real_to_long_chop(track_weight * k_track_weight_scale);

	packed_weight = PIN(packed_weight, CHAR_MIN, CHAR_MAX);
	packed_data->track_weights[slot_index] = (char)packed_weight;
}

void lipsync_unpack_track_data(s_lipsync_packed_data const *packed_data, long slot_index, long *track_index, real *track_weight)
{
	match_assert(THIS_FILE, 195, track_index);
	match_assert(THIS_FILE, 196, track_weight);
	match_assert(THIS_FILE, 197, slot_index>=0 && slot_index<k_lipsync_total_slots);

	*track_index = packed_data->track_indices[slot_index];
	*track_weight = packed_data->track_weights[slot_index] * k_inverse_track_weight_scale;
}

void lipsync_pack_data_for_frame(s_lipsync_packed_data *packed_data, long sound_definition_index, tag_data const *lipsync_data, real time, real attack_weight, bool prevent_head_movement)
{
	match_assert(THIS_FILE, 211, packed_data);
	match_assert(THIS_FILE, 212, lipsync_data);

	packed_data->time = time;

	match_assert(THIS_FILE, 218, packed_data->sound_definition_index== sound_definition_index);

	if (lipsync_data->size > sizeof(s_lipsync_header) && tag_data_get_address(lipsync_data))
	{
		s_lipsync_header const *header_ptr = (s_lipsync_header const *)tag_data_get_address(lipsync_data);

		if (header_ptr->version_number == k_lipsync_version)
		{
			long top_indices[k_lipsync_total_slots];
			real top_weights[k_lipsync_total_slots];
			real current_weight[k_lipsync_maximum_tracks];
			long slot_count = 0;

			csmemset(current_weight, 0, sizeof(current_weight));

			for (long slot_index = 0; slot_index < k_lipsync_total_slots; slot_index++)
			{
				long frame_index;
				real weight;

				lipsync_unpack_track_data(packed_data, slot_index, &frame_index, &weight);

				if (frame_index >= 0 && frame_index < header_ptr->track_count && frame_index < k_lipsync_maximum_tracks)
				{
					current_weight[frame_index] = weight;
				}
			}

			csmemset(top_indices, 0, sizeof(top_indices));
			csmemset(top_weights, 0, sizeof(top_weights));
			csmemset(packed_data->track_indices, 0, sizeof(packed_data->track_indices));
			csmemset(packed_data->track_weights, 0, sizeof(packed_data->track_weights));

			match_assert(THIS_FILE, 255, header_ptr->track_count >= 0);
			match_assert(THIS_FILE, 256, lipsync_data->size > sizeof(s_lipsync_header)+(sizeof(s_lipsync_track)*header_ptr->track_count));

			s_lipsync_track const *tracks = (s_lipsync_track const *)(header_ptr + 1);
			s_lipsync_key const *track_keys = (s_lipsync_key const *)&tracks[header_ptr->track_count];

			for (long track_index = 0; track_index < header_ptr->track_count; track_index++)
			{
				real weight = 0.0f;
				s_lipsync_track const *track = &tracks[track_index];
				s_lipsync_key const *first_key = &track_keys[track->first_key_index];
				bool ignore_track = prevent_head_movement
					&& (track_index == _lipsync_track_head_pitch || track_index == _lipsync_track_head_roll || track_index == _lipsync_track_head_yaw);

				if (track->key_count > 0 && !ignore_track)
				{
					s_lipsync_key const *last_key = track->key_count > 1 ? first_key + track->key_count - 1 : first_key;
					real first_key_time;
					real first_key_weight;
					real last_key_time;
					real last_key_weight;

					lipsync_unpack_key_data(header_ptr, first_key, &first_key_time, &first_key_weight);
					lipsync_unpack_key_data(header_ptr, last_key, &last_key_time, &last_key_weight);

					if (time <= first_key_time || track->key_count == 1)
					{
						weight = first_key_weight;
					}
					else if (time >= last_key_time)
					{
						weight = last_key_weight;
					}
					else
					{
						s_lipsync_key const *key = first_key;
						long previous_key_index = NONE;

						for (long key_index = 0; key_index < track->key_count; key_index++)
						{
							real key_time;
							real key_weight;

							lipsync_unpack_key_data(header_ptr, key, &key_time, &key_weight);
							key++;

							if (key_time > time)
							{
								previous_key_index = key_index - 1;
								break;
							}
						}

						if (previous_key_index >= 0)
						{
							s_lipsync_key const *start_key = first_key + previous_key_index;
							s_lipsync_key const *end_key = first_key + previous_key_index + 1;
							real start_time;
							real start_weight;
							real end_time;
							real end_weight;

							lipsync_unpack_key_data(header_ptr, start_key, &start_time, &start_weight);
							lipsync_unpack_key_data(header_ptr, end_key, &end_time, &end_weight);

							real time_delta = end_time - start_time;

							if (time_delta > k_real_epsilon)
							{
								real t = (time - start_time) / time_delta;

								t = ease_in_ease_out(t);
								weight = interpolate_linear(start_weight, end_weight, t);

								if (realcmp(weight, 0.0f))
								{
									weight = 0.0f;
								}
							}
							else
							{
								weight = start_weight;
							}
						}
					}

					weight = (weight - current_weight[track_index]) * attack_weight + current_weight[track_index];

					if (!realcmp(weight, 0.0f))
					{
						if (slot_count < k_lipsync_total_slots)
						{
							top_weights[slot_count] = weight;
							top_indices[slot_count] = track_index;
							slot_count++;
						}
						else
						{
							long smallest_slot_index = 0;
							real smallest_weight = k_real_max;

							for (long slot_index = 0; slot_index < k_lipsync_total_slots; slot_index++)
							{
								if (fast_abs(top_weights[slot_index]) < smallest_weight)
								{
									smallest_slot_index = slot_index;
									smallest_weight = fabsf(top_weights[slot_index]);
								}
							}

							real discarded_weight = 0.0f;

							if (fabsf(weight) > smallest_weight)
							{
								discarded_weight = smallest_weight;
								top_weights[smallest_slot_index] = weight;
								top_indices[smallest_slot_index] = track_index;
							}
							else
							{
								discarded_weight = fast_abs(smallest_weight);
							}
						}
					}
				}
			}

			if (slot_count)
			{
				for (long slot_index = 0; slot_index < slot_count; slot_index++)
				{
					lipsync_pack_track_data(packed_data, slot_index, top_indices[slot_index], top_weights[slot_index]);
				}
			}
		}
	}
}

void lipsync_pack_key_data(s_lipsync_header const *header, s_lipsync_key *key, real time, real weight)
{
	match_assert(THIS_FILE, 415, header->version_number == k_lipsync_version);

	long packed_time = real_to_long_chop(time * header->key_time_scale);
	long packed_weight = real_to_long_chop(weight * k_key_weight_scale);

	key->time = (short)PIN(packed_time, SHORT_MIN, SHORT_MAX);
	key->weight = (short)PIN(packed_weight, SHORT_MIN, SHORT_MAX);
}

void lipsync_unpack_key_data(s_lipsync_header const *header, s_lipsync_key const *key, real *time, real *weight)
{
	if (header->version_number == k_lipsync_version)
	{
		*time = key->time * header->inverse_key_time_scale;
		*weight = key->weight * k_inverse_key_weight_scale;
	}
}

void unit_animation_process_lipsync_data(long unit_index, long sound_definition_index, tag_data const *lipsync_data, real time)
{
	match_assert(THIS_FILE, 448, lipsync_data);

	profile_enter(profile_section_animation_process_lipsync_data);

	unit_datum *unit = unit_get(unit_index);
	match_assert(THIS_FILE, 453, unit);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 454, unit)->unit.animation_storage);
	unit_definition const *unit_definition = unit_definition_get(unit->definition_index);
	match_assert(THIS_FILE, 456, unit_definition);
	real attack_weight = k_default_attack_weight;

	if (unit_definition->unit.lipsync_scales.attack_weight > 0.0f)
	{
		attack_weight = unit_definition->unit.lipsync_scales.attack_weight;
	}

	unit_animation_data->lipsync_data.sound_definition_index = sound_definition_index;

	if (unit_animation_data->lipsync_data.mouth_phoneme_animation_id.valid())
	{
		bool prevent_head_movement = false;

		if (object_custom_animations_prevent_lipsync_head_movement() && unit_is_playing_custom_animation(unit_index))
		{
			prevent_head_movement = true;
		}

		lipsync_pack_data_for_frame(&unit_animation_data->lipsync_data, sound_definition_index, lipsync_data, time, attack_weight, prevent_head_movement);
	}

	profile_exit(profile_section_animation_process_lipsync_data);
}

void unit_animation_apply_facial_animation(long unit_index, c_animation_manager *animation_manager, render_model_definition const *render_model, c_static_flags<255> const *node_flags, long node_count, real_orientation *node_orientations, c_static_flags<255> *animated_node_flags)
{
	profile_enter(profile_section_animation_apply_lipsync_data);

	unit_datum *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 496, unit)->unit.animation_storage);

	match_assert(THIS_FILE, 497, animation_manager);

	if (unit_animation_data->lipsync_data.speak_scale > k_minimum_speak_scale)
	{
		c_animation_channel lipsync_channel;
		c_animation_id anim_id = unit_animation_data->lipsync_data.mouth_replacement_animation_id;

		if (anim_id.valid() && animation_manager->setup_animation_channel_by_index(&lipsync_channel, anim_id, 0))
		{
			lipsync_channel.set_frame_time(0.0f);
			lipsync_channel.apply_weighted_node_orientations(render_model, unit_animation_data->lipsync_data.speak_scale, node_flags, node_count, node_orientations, object_profile_record_animation_timing, unit_index);

			c_animation_data animation_data;

			lipsync_channel.get_animation_data(&animation_data);
			animation_data.flag_nodes_used_by_animation(animated_node_flags);
		}

		anim_id = unit_animation_data->lipsync_data.mouth_phoneme_animation_id;

		if (anim_id.valid() && animation_manager->setup_animation_channel_by_index(&lipsync_channel, anim_id, 0))
		{
			c_model_animation const *animation = lipsync_channel.get_animation();
			bool applied = false;

			for (long slot_index = 0; slot_index < k_lipsync_total_slots; slot_index++)
			{
				long frame_index;
				real weight;

				lipsync_unpack_track_data(&unit_animation_data->lipsync_data, slot_index, &frame_index, &weight);
				weight = weight * unit_animation_data->lipsync_data.speak_scale;

				if (frame_index < animation->get_frame_count() && !realcmp(weight, 0.0f))
				{
					lipsync_channel.set_frame_time((real)frame_index);
					lipsync_channel.apply_weighted_node_orientations(render_model, weight, node_flags, node_count, node_orientations, object_profile_record_animation_timing, unit_index);
					applied = true;
				}
			}

			if (applied)
			{
				c_animation_data animation_data;

				lipsync_channel.get_animation_data(&animation_data);
				animation_data.flag_nodes_used_by_animation(animated_node_flags);
			}
		}
	}

	else if (unit_animation_data->lipsync_data.mouth_phoneme_animation_id.valid()
		&& unit_animation_data->blink_countdown > 0
		&& unit_animation_data->blink_countdown < k_blink_total_ticks)
	{
		c_animation_channel lipsync_channel;

		if (animation_manager->setup_animation_channel_by_index(&lipsync_channel, unit_animation_data->lipsync_data.mouth_phoneme_animation_id, 0))
		{
			c_model_animation const *animation = lipsync_channel.get_animation();

			if (animation->get_frame_count() > _lipsync_track_blink)
			{
				real weight = 0.0f;

				if (unit_animation_data->blink_countdown >= k_blink_open_ticks)
				{
					real const close_rate = 1.0f / (k_blink_total_ticks - k_blink_open_ticks);

					weight = (real)(k_blink_total_ticks - unit_animation_data->blink_countdown);
					weight = weight * close_rate;
				}
				else
				{
					real const open_rate = 1.0f / k_blink_open_ticks;

					weight = unit_animation_data->blink_countdown * open_rate;
				}

				lipsync_channel.set_frame_time((real)_lipsync_track_blink);
				lipsync_channel.apply_weighted_node_orientations(render_model, weight, node_flags, node_count, node_orientations, object_profile_record_animation_timing, unit_index);

				c_animation_data animation_data;

				lipsync_channel.get_animation_data(&animation_data);
				animation_data.flag_nodes_used_by_animation(animated_node_flags);
			}
		}
	}

	profile_exit(profile_section_animation_apply_lipsync_data);
}

void lipsync_animation_render_debug(long unit_index, bool verbose)
{
	unit_datum const *unit = unit_get(unit_index);
	s_unit_animation *unit_animation_data = (s_unit_animation *)OBJECT_HEADER_BLOCK_GET(unit_index, unit, &match_assert_return(THIS_FILE, 622, unit)->unit.animation_storage);
	long const max_text_length = 512;
	char tempstring[max_text_length];
	real_point3d head_point;

	unit_get_head_position(unit_index, &head_point);

	if (unit_animation_data->lipsync_data.speak_scale > k_minimum_speak_scale)
	{
		bool can_animate = false;

		if (unit_animation_data->lipsync_data.mouth_phoneme_animation_id.valid())
		{
			csnzprintf(tempstring, max_text_length, ":0 \r\n");
			can_animate = true;
		}
		else
		{
			csnzprintf(tempstring, max_text_length, ":( \r\n");
			can_animate = false;
		}

		if (verbose)
		{
			csnzappendf(tempstring, max_text_length, "time= %.03f\r\n", unit_animation_data->lipsync_data.time);

			for (long slot_index = 0; slot_index < k_lipsync_total_slots; slot_index++)
			{
				long index;
				real weight;

				lipsync_unpack_track_data(&unit_animation_data->lipsync_data, slot_index, &index, &weight);
				csnzappendf(tempstring, max_text_length, "%i  %0.03f \r\n", index, weight);
			}

			csnzappendf(tempstring, max_text_length, "speak scale= %1.03f \r\n", unit_animation_data->lipsync_data.speak_scale);
		}

		render_debug_string_at_point(&head_point, tempstring, can_animate ? global_real_argb_green : global_real_argb_red);
	}
}

inline real fast_abs(real x)
{
	*(unsigned long *)&x &= ~FLAG(31);

	return x;
}
