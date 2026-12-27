#include "mcc/vista.h"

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

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\units\\lipsync_animation.cpp"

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
