/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/cseries_errors.h"
#include "cache/cache_files.h"
#include "cache/xbox_sound_cache.h"
#include "cache/sound_cache.h"
#include "game/game_time.h"
#include "math/random_math.h"
#include "math/real_math.h"
#include "sound/platform_sound.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_groups.h"
#include "text/text_group.h"
#include <math.h>
#include <stdio.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_definitions.cpp"

#ifdef TAG_BUILD

enum
{
	k_minimum_gain_decibels = -100,
	k_cents_per_octave = 1200
};

/* ---------- prototypes */

static real convert_to_decibels_from_gain(real gain);
static real convert_to_gain_from_decibels(real decibels);
static real convert_to_cents_from_pitch(real pitch);
static real convert_to_pitch_from_cents(real cents);
static real sound_permutation_get_play_time(sound_definition *sound, sound_pitch_range *range, sound_permutation *permutation);
static void byte_swap_sound_sample_data(sound_permutation *permutation, void *samples, long size);
static bool sound_permutation_postprocess(long tag_index, void *element, bool for_editing);
static void sound_permutation_delete(tag_block *block, long permutation_index);
static bool sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing);
static char *sound_pitch_range_format(long tag_index, tag_block *block, long pitch_range_index, char *string);
static unsigned char looping_sound_detail_postprocess(long tag_index, looping_sound_detail *detail, unsigned char for_editing);
static unsigned char looping_sound_track_postprocess(long tag_index, looping_sound_track *track, unsigned char for_editing);
static unsigned char sound_definition_postprocess(long sound_definition_index, unsigned char for_editing);
static void update_looping_sound_max_distance(tag_reference const *sound, real *maximum_distance);
static unsigned char looping_sound_definition_postprocess(long looping_sound_definition_index, unsigned char for_editing);

#endif

static void try_to_reset_permutations(sound_pitch_range *range, unsigned long *played_permutation_flags, short last_played_permutation_index);

/* ---------- globals */

long const sound_sample_rate_samples_per_second[NUMBER_OF_SOUND_SAMPLE_RATES] = { 22050, 44100 };
#ifdef TAG_BUILD
static real const sound_encoding_oo_channel_counts[NUMBER_OF_SOUND_ENCODINGS] = { 1.0f, 0.5f };
static real const sound_compression_samples_per_byte[NUMBER_OF_SOUND_COMPRESSION_TYPES] = { 0.5f, 64.0f / 36.0f };
#endif
static real const oo_unsigned_char_max = 1.0f / UNSIGNED_CHAR_MAX;

#ifdef TAG_BUILD

tag_reference_definition global_sound_reference = { FLAG(_tag_reference_sound_bit), SOUND_DEFINITION_TAG };
tag_reference_definition global_looping_sound_reference = { FLAG(_tag_reference_sound_bit), LOOPING_SOUND_DEFINITION_TAG };

real_definition gain_decibel_definition = { convert_to_decibels_from_gain, convert_to_gain_from_decibels };
real_definition pitch_cent_definition = { convert_to_cents_from_pitch, convert_to_pitch_from_cents };

TAG_FLAGS(sound_flags, NUMBER_OF_SOUND_DEFINITION_FLAGS)
{
	"fit to adpcm blocksize",
	"split long sound into permutations",
	"always spatialize#always play as 3d sound, even in first person"
};

TAG_ENUM(sound_compression_enum, NUMBER_OF_SOUND_COMPRESSION_TYPES)
{
	"none (big endian)",
	"xbox adpcm",
	"ima adpcm",
	"none (little endian)"
};

TAG_ENUM(sound_encoding_enum, NUMBER_OF_SOUND_ENCODINGS)
{
	"mono",
	"stereo"
};

TAG_ENUM(sound_sample_rate_enum, NUMBER_OF_SOUND_SAMPLE_RATES)
{
	"22kHz",
	"44kHz"
};

TAG_ENUM(sound_output_effect_enum, k_number_of_platform_sound_output_effects)
{
	"none",
	"output front speakers",
	"output rear speakers",
	"output center speakers"
};

TAG_ENUM(sound_import_type_enum, NUMBER_OF_SOUND_IMPORT_TYPES)
{
	"unknown",
	"single-shot",
	"single-layer",
	"multi-layer"
};

static char const *sound_effects_directory_names[] =
{
	"",
	"front_speakers",
	"rear_speakers",
	"center_speakers"
};

enum_definition sound_effects_directory_enum =
{
	k_number_of_platform_sound_output_effects,
	sound_effects_directory_names
};

enum_definition sound_class_enum =
{
	NUMBER_OF_SOUND_CLASSES,
	sound_class_names
};

static TAG_DATA_DEFINITION(sound_samples, FLAG(_tag_data_never_streamed_bit), 0, MAXIMUM_SOUND_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_sound_sample_data, NULL);

static TAG_DATA_DEFINITION(sound_mouth_data, 0, 0, MAXIMUM_SOUND_MOUTH_DATA_SIZE, NULL, NULL);

static TAG_DATA_DEFINITION(sound_subtitle_data, 0, 0, MAXIMUM_SOUND_SUBTITLE_DATA_SIZE, (byte_swap_tag_data_proc)byteswap_unicode_data, NULL);

TAG_BLOCK(sound_permutations_block, MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE, sizeof(sound_permutation), sound_permutation_postprocess, NULL, sound_permutation_delete)
{
	{ _field_string, "name*^#name of the file from which this sample was imported" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this permutation that are ignored (a different permutation is selected.)" },
	{ _field_real, "gain:dB#fraction of recorded volume to play at.", &gain_decibel_definition },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_short_integer, "next permutation index*" },
	FIELD_PAD(20),
	{ _field_data, "samples#sampled sound data", &sound_samples },
	{ _field_data, "mouth data", &sound_mouth_data },
	{ _field_data, "subtitle data", &sound_subtitle_data },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_permutation_info_block, MAXIMUM_PERMUTATIONS_PER_RANDOM_PITCH_RANGE, sizeof(s_sound_permutation_info), NULL, NULL, NULL)
{
	FIELD_PAD(12),
	{ _field_data, "mouth data", &sound_mouth_data },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_pitch_range_block, MAXIMUM_PITCH_RANGES_PER_SOUND, sizeof(sound_pitch_range), sound_pitch_range_postprocess, sound_pitch_range_format, NULL)
{
	{ _field_string, "name*#the name of the imported pitch range directory" },
	FIELD_EXPLANATION("pitch control", "these settings control what pitches this set of samples represents. if there is only one pitch range, all three values are ignored."),
	{ _field_real, "natural pitch:cents#the apparent pitch when these samples are played at their recorded pitch.", &pitch_cent_definition },
	{ _field_real_bounds, "bend bounds:cents#the range of pitches that will be represented using this sample. this should always contain the natural pitch.", &pitch_cent_definition },
	{ _field_short_integer, "actual permutation count*" },
	FIELD_PAD(2),
	FIELD_PAD(12),
	{ _field_block, "permutations#permutations represent equivalent variations of this sound.", &sound_permutations_block },
	{ _field_block, "permutation info", &sound_permutation_info_block },
	FIELD_TERMINATOR
};

TAG_GROUP(sound, SOUND_DEFINITION_TAG, SOUND_DEFINITION_VERSION, sizeof(sound_definition), FLAG(_tag_group_can_be_reloaded_bit), NONE, sound_definition_postprocess)
{
	FIELD_CUSTOM('sply'),
	{ _field_long_flags, "flags", &sound_flags },
	{ _field_enum, "class", &sound_class_enum },
	{ _field_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_real, "minimum distance:world units#the distance below which this sound no longer gets louder" },
	{ _field_real, "maximum distance:world units#the distance beyond which this sound is no longer audible" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this sound that will be ignored (0 means always play.)" },
	FIELD_EXPLANATION("randomization", "these settings control random variation of volume and pitch."),
	{ _field_real_bounds, "random pitch bounds:cents#the sound's pitch will be modulated randomly within this range.", &pitch_cent_definition },
	{ _field_angle, "inner cone angle:degrees#within the cone defined by this angle and the sound's direction, the sound plays with a gain of 1.0." },
	{ _field_angle, "outer cone angle:degrees#outside the cone defined by this angle and the sound's direction, the sound plays with a gain of OUTER CONE GAIN. (0 means the sound does not attenuate with direction.)" },
	{ _field_real, "outer cone gain:dB#the gain to use when the sound is directed away from the listener", &gain_decibel_definition },
	{ _field_real, "gain modifier:dB", &gain_decibel_definition },
	{ _field_real, "maximum bend per second:cents", &pitch_cent_definition },
	{ _field_enum, "output effect", &sound_output_effect_enum },
	{ _field_enum, "import type*", &sound_import_type_enum },
	FIELD_PAD(8),
	FIELD_EXPLANATION("when scale is ZERO", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the values specified above. (0 values are ignored.)"),
	{ _field_real_fraction, "skip fraction modifier" },
	{ _field_real, "gain modifier:dB", &gain_decibel_definition },
	{ _field_real, "pitch modifier:cents", &pitch_cent_definition },
	FIELD_PAD(12),
	FIELD_EXPLANATION("when scale is ONE", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the values specified above. (0 values are ignored.)"),
	{ _field_real_fraction, "skip fraction modifier" },
	{ _field_real, "gain modifier:dB", &gain_decibel_definition },
	{ _field_real, "pitch modifier:cents", &pitch_cent_definition },
	FIELD_PAD(12),
	FIELD_EXPLANATION("import properties", ""),
	{ _field_enum, "encoding*", &sound_encoding_enum },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_tag_reference, "promotion sound", &global_sound_reference },
	{ _field_short_integer, "promotion count#when there are this many instances of the sound, promote to the new sound." },
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_block, "pitch ranges#pitch ranges allow multiple samples to represent the same sound at different pitches", &sound_pitch_range_block },
	FIELD_TERMINATOR
};

#include "sound/looping_sound_detail_definition.inl"
#include "sound/looping_sound_track_definition.inl"
#include "sound/looping_sound_definition.inl"

#endif

/* ---------- public code */

#ifdef TAG_BUILD

static real convert_to_decibels_from_gain(real gain)
{
	real pinned_gain = PIN(gain, 0.0f, 1.0f);
	real decibels = 0.0f;

	if (gain > 0.0f)
	{
		decibels = log10(pinned_gain) * 20.0;
		decibels = PIN(decibels, k_minimum_gain_decibels, 0.0f);
	}

	return decibels;
}

static real convert_to_gain_from_decibels(real decibels)
{
	real pinned_decibels = MAX(decibels, k_minimum_gain_decibels);
	real gain = pow(10.0, pinned_decibels * (1.0f / 20.0f));

	return gain;
}

static real convert_to_cents_from_pitch(real pitch)
{
	real cents = log(pitch == 0.0f ? 1.0f : pitch) * (k_cents_per_octave / 0.693147182f);

	return cents;
}

static real convert_to_pitch_from_cents(real cents)
{
	real pitch = pow(2.0, cents * (1.0f / k_cents_per_octave));

	return pitch;
}

static void byte_swap_sound_sample_data(sound_permutation *permutation, void *samples, long size)
{
	switch (permutation->duplicate_compression)
	{
		case _sound_compression_none_big_endian:
		{
			byte_swap_memory(samples, size / 2, _2byte);
			break;
		}
		case _sound_compression_xbox_adpcm:
		case _sound_compression_none_little_endian:
		{
			break;
		}
		default:
		{
			match_vassert(THIS_FILE, 202, false, NULL);
			break;
		}
	}
}

static real sound_permutation_get_play_time(sound_definition *sound, sound_pitch_range *range, sound_permutation *permutation)
{
	real sample_size = permutation->samples.size;
	real minimum_pitch;
	real minimum_pitch_modifier;

	match_assert(THIS_FILE, 389, sound->encoding>=0 && sound->encoding<NUMBER_OF_SOUND_ENCODINGS);
	match_assert(THIS_FILE, 390, sound->compression>=0 && sound->compression<NUMBER_OF_SOUND_COMPRESSION_TYPES);

	minimum_pitch = MIN(sound->pitch_lower_bound, sound->pitch_upper_bound);
	minimum_pitch_modifier = MIN(sound->scale_lower_bound.pitch, sound->scale_upper_bound.pitch);

	return sound_compression_samples_per_byte[sound->compression] * sound_encoding_oo_channel_counts[sound->encoding] * range->natural_pitch * sample_size * 1000.0f / (sound_samples_per_second(sound->sample_rate) * minimum_pitch_modifier * minimum_pitch);
}

void sound_pitch_range_fix_for_linked_permutations(long sound_definition_index, short pitch_range_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);

	if (!range->actual_permutation_count)
	{
		short permutation_index;

		if (TEST_FLAG(sound->flags, _sound_definition_linked_permutations_bit))
		{
			range->actual_permutation_count = range->permutations.count != 0;

			for (permutation_index = 0; permutation_index < range->permutations.count - 1; permutation_index++)
			{
				TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation)->next_permutation_index = permutation_index + 1;
			}

			if (range->permutations.count)
			{
				TAG_BLOCK_GET_ELEMENT(&range->permutations, range->permutations.count - 1, sound_permutation)->next_permutation_index = NONE;
			}
		}
		else
		{
			range->actual_permutation_count = (short)range->permutations.count;

			for (permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation)->next_permutation_index = NONE;
			}
		}
	}
}

static void sound_permutation_delete(tag_block *block, long permutation_index)
{
	sound_cache_sound_delete(TAG_BLOCK_GET_ELEMENT(block, permutation_index, sound_permutation));
}

static unsigned char sound_definition_postprocess(long sound_definition_index, unsigned char for_editing)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	unsigned char success = true;

	if (!for_editing)
	{
		real *lower_bounds;
		real *upper_bounds;
		short modifier_index;
		short pitch_range_index;

		if (sound->class_index < 0 || sound->class_index >= NUMBER_OF_SOUND_CLASSES)
		{
			error(_error_silent, "ERROR %s: sound has invalid class.", tag_get_name(sound_definition_index));
			success = false;
		}

		sound->inner_cone_angle = PIN(sound->inner_cone_angle, 0.0f, _full_circle);
		sound->outer_cone_angle = PIN(sound->outer_cone_angle, 0.0f, _full_circle);
		sound->outer_cone_gain = PIN(sound->outer_cone_gain, 0.0f, 1.0f);

		if (sound->maximum_bend > 1.0f)
		{
			/* from a bend per second to one per tick */
			sound->maximum_bend = sound->maximum_bend != 0.0f ? pow(sound->maximum_bend, 1.0 / TICKS_PER_SECOND) : 0.0;
		}
		else
		{
			sound->maximum_bend = 0.0f;
		}

		if (sound->outer_cone_angle == 0.0f)
		{
			sound->inner_cone_angle = _full_circle;
			sound->outer_cone_angle = _full_circle;
			sound->outer_cone_gain = 1.0f;
		}

		if (sound->pitch_lower_bound <= 0.0f)
		{
			sound->pitch_lower_bound = 1.0f;
		}

		if (sound->pitch_upper_bound <= 0.0f)
		{
			sound->pitch_upper_bound = 1.0f;
		}

		lower_bounds = (real *)&sound->scale_lower_bound;
		upper_bounds = (real *)&sound->scale_upper_bound;

		for (modifier_index = 0; modifier_index < sizeof(sound_scale_modifiers) / sizeof(real); modifier_index++)
		{
			real *lower_bound = &lower_bounds[modifier_index];
			real *upper_bound = &upper_bounds[modifier_index];

			*lower_bound = MAX(*lower_bound, 0.0f);
			*upper_bound = MAX(*upper_bound, 0.0f);

			if (*lower_bound == 0.0f && *upper_bound == 0.0f)
			{
				if (lower_bound == &sound->scale_lower_bound.gain)
				{
					*lower_bound = sound_class_get(sound->class_index)->gain_lower_bound;
					*upper_bound = sound_class_get(sound->class_index)->gain_upper_bound;
				}
				else
				{
					*lower_bound = *upper_bound = 1.0f;
				}
			}
		}

		sound->scale_lower_bound.gain = PIN(sound->scale_lower_bound.gain, 0.0f, 1.0f);
		sound->scale_upper_bound.gain = PIN(sound->scale_upper_bound.gain, 0.0f, 1.0f);
		sound->scale_lower_bound.gain = PIN(sound->scale_lower_bound.gain, 0.0f, 1.0f);
		sound->scale_upper_bound.gain = PIN(sound->scale_upper_bound.gain, 0.0f, 1.0f);

		sound->runtime_maximum_play_time = 0;

		if (sound->gain == 0.0f)
		{
			sound->gain = 1.0f;
		}

		for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
		{
			sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
			short permutation_index;

			range->runtime_permutation_flags = NONE;
			range->runtime_last_permutation_index = NONE;
			range->runtime_discarded_permutation_index = NONE;

			for (permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation);
				real play_time = sound_permutation_get_play_time(sound, range, permutation);

				sound->runtime_maximum_play_time = (long)MAX(sound->runtime_maximum_play_time, play_time);
				sound_cache_sound_new(sound_definition_index, permutation);

				if (permutation->gain == 0.0f)
				{
					permutation->gain = 0.75f;
				}

				permutation->gain = PIN(permutation->gain, 0.0f, 1.0f);
				permutation->runtime_tag_index = sound_definition_index;
			}

			sound_pitch_range_fix_for_linked_permutations(sound_definition_index, pitch_range_index);

			for (permutation_index = 0; permutation_index < range->actual_permutation_count; permutation_index++)
			{
				sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation);
				real play_time = sound_permutation_get_play_time(sound, range, permutation);
				short next_permutation_index = permutation->next_permutation_index;

				permutation->runtime_permutation_index = permutation_index;

				while (next_permutation_index != NONE)
				{
					sound_permutation *next_permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, next_permutation_index, sound_permutation);

					play_time += sound_permutation_get_play_time(sound, range, next_permutation);
					next_permutation->gain = permutation->gain;
					next_permutation_index = next_permutation->next_permutation_index;
					next_permutation->runtime_permutation_index = permutation_index;
				}

				sound->runtime_maximum_play_time = (long)MAX(sound->runtime_maximum_play_time, play_time);
			}
		}

		sound->runtime_promotion_counter = 0;
		sound->runtime_promotion_time = 0;
		sound->runtime_scripting_sound_index = NONE;
		sound->runtime_scripting_time = NONE;
	}

	return success;
}

static bool sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing)
{
	sound_pitch_range *range = (sound_pitch_range *)element;

	if (!for_editing)
	{
		range->natural_pitch = MAX(0.0f, range->natural_pitch);
		range->bend_lower_bound = MAX(0.0f, range->bend_lower_bound);
		range->bend_upper_bound = MAX(0.0f, range->bend_upper_bound);

		if (range->natural_pitch == 0.0f)
		{
			range->natural_pitch = 1.0f;
		}

		range->runtime_oo_natural_pitch = 1.0f / range->natural_pitch;
		range->bend_lower_bound = MIN(range->natural_pitch, range->bend_lower_bound);
		range->bend_upper_bound = MAX(range->natural_pitch, range->bend_upper_bound);
	}

	return true;
}

static char *sound_pitch_range_format(long tag_index, tag_block *block, long pitch_range_index, char *string)
{
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(block, pitch_range_index, sound_pitch_range);

	if (block->count == 1)
	{
		sprintf(string, "always played");
	}
	else
	{
		sprintf(string, "%s:%.2f to %.2f", range->name, convert_to_cents_from_pitch(range->bend_lower_bound), convert_to_cents_from_pitch(range->bend_upper_bound));
	}

	return string;
}

static bool sound_permutation_postprocess(long tag_index, void *element, bool for_editing)
{
	sound_permutation *permutation = (sound_permutation *)element;

	if (!for_editing)
	{
		permutation->skip_fraction = PIN(permutation->skip_fraction, 0.0f, 1.0f);

		if (permutation->gain == 0.0f)
		{
			permutation->gain = 1.0f;
		}
	}

	if (permutation->samples.address
		&& permutation->samples.size
		&& permutation->duplicate_compression != _sound_compression_xbox_adpcm
		&& permutation->duplicate_compression != _sound_compression_ima_adpcm)
	{
		permutation->duplicate_compression = _sound_compression_none_little_endian;
	}

	return true;
}

static void update_looping_sound_max_distance(tag_reference const *sound, real *maximum_distance)
{
	if (sound->index != NONE)
	{
		*maximum_distance = MAX(sound_definition_get_maximum_distance(sound->index), *maximum_distance);
	}
}

static unsigned char looping_sound_definition_postprocess(long looping_sound_definition_index, unsigned char for_editing)
{
	looping_sound_definition *sound = looping_sound_definition_get(looping_sound_definition_index);

	if (!for_editing)
	{
		real *lower_bound = &sound->zero_detail_sound_period;
		real *upper_bound = &sound->one_detail_sound_period;
		short track_index;
		short detail_index;

		*lower_bound = MAX(*lower_bound, 0.0f);
		*upper_bound = MAX(*upper_bound, 0.0f);

		if (*lower_bound == 0.0f && *upper_bound == 0.0f)
		{
			*lower_bound = *upper_bound = 1.0f;
		}

		sound->runtime_maximum_distance = 0.0f;

		for (track_index = 0; track_index < sound->tracks.count; track_index++)
		{
			looping_sound_track *track = TAG_BLOCK_GET_ELEMENT(&sound->tracks, track_index, looping_sound_track);

			update_looping_sound_max_distance(&track->start_sound, &sound->runtime_maximum_distance);
			update_looping_sound_max_distance(&track->loop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_max_distance(&track->stop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_max_distance(&track->alternate_loop_sound, &sound->runtime_maximum_distance);
			update_looping_sound_max_distance(&track->alternate_stop_sound, &sound->runtime_maximum_distance);
		}

		for (detail_index = 0; detail_index < sound->details.count; detail_index++)
		{
			tag_reference *detail_sound = &TAG_BLOCK_GET_ELEMENT(&sound->details, detail_index, looping_sound_detail)->sound;

			update_looping_sound_max_distance(detail_sound, &sound->runtime_maximum_distance);
		}
	}

	return true;
}

static unsigned char looping_sound_track_postprocess(long tag_index, looping_sound_track *track, unsigned char for_editing)
{
	if (!for_editing)
	{
		track->gain = MAX(0.0f, track->gain);

		if (track->gain == 0.0f)
		{
			track->gain = 1.0f;
		}

		track->fade_in_duration = MAX(0.0f, track->fade_in_duration);
		track->fade_out_duration = MAX(0.0f, track->fade_out_duration);
	}

	return true;
}

static unsigned char looping_sound_detail_postprocess(long tag_index, looping_sound_detail *detail, unsigned char for_editing)
{
	if (!for_editing)
	{
		detail->gain = MAX(0.0f, detail->gain);

		if (detail->gain == 0.0f)
		{
			detail->gain = 1.0f;
		}

		detail->period_lower_bound = MAX(0.0f, detail->period_lower_bound);
		detail->period_upper_bound = MAX(0.0f, detail->period_upper_bound);

		if (detail->theta_lower_bound == 0.0f && detail->theta_upper_bound == 0.0f)
		{
			detail->theta_lower_bound = -_pi;
			detail->theta_upper_bound = _pi;
		}

		if (detail->phi_lower_bound == 0.0f && detail->phi_upper_bound == 0.0f)
		{
			detail->phi_lower_bound = -0.5f * _pi;
			detail->phi_upper_bound = 0.5f * _pi;
		}

		detail->distance_lower_bound = MAX(0.0f, detail->distance_lower_bound);
		detail->distance_upper_bound = MAX(0.0f, detail->distance_upper_bound);
	}

	return true;
}

#endif

real sound_definition_get_maximum_distance(long sound_definition_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	real maximum_distance = sound->maximum_distance;

	if (maximum_distance == 0.0f)
	{
		maximum_distance = sound_class_get(sound->class_index)->maximum_distance;
	}

	return maximum_distance;
}

real sound_definition_get_minimum_distance(long sound_definition_index)
{
	sound_definition *definition = sound_definition_get(sound_definition_index);
	real minimum_distance = definition->minimum_distance;

	if (minimum_distance == 0.0f)
	{
		minimum_distance = sound_class_get(definition->class_index)->minimum_distance;
	}

	return minimum_distance;
}

real sound_permutation_get_real_mouth_aperture(long sound_definition_index, short pitch_range_index, short permutation_index, short estimated_tick_index)
{
	sound_definition *sound = sound_definition_get(sound_definition_index);
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);

	if (IN_RANGE(permutation_index, 0, range->permutation_infos.count - 1))
	{
		s_sound_permutation_info *permutation_info = TAG_BLOCK_GET_ELEMENT(&range->permutation_infos, permutation_index, s_sound_permutation_info);

		if (permutation_info->mouth_data.size)
		{
			estimated_tick_index = PIN(estimated_tick_index, 0, permutation_info->mouth_data.size - 1);

			return *sound_permutation_get_mouth_aperture(permutation_info, estimated_tick_index) * oo_unsigned_char_max;
		}
	}

	sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation);

	error(_error_silent, "but how can you speak if you have no mouth data? (permutation %s)", permutation->name);

	return 0.0f;
}

byte *sound_permutation_get_mouth_aperture(s_sound_permutation_info const *permutation_info, short tick_index)
{
	match_assert(THIS_FILE, 892, tick_index>=0 && tick_index<permutation_info->mouth_data.size);

	return (byte *)permutation_info->mouth_data.address + tick_index;
}

short sound_definition_find_pitch_range_by_pitch(sound_definition *sound, real pitch, short old_range_index)
{
	short range_index = NONE;

	if (old_range_index != NONE && old_range_index < sound->pitch_ranges.count)
	{
		sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, old_range_index, sound_pitch_range);

		if (range->bend_lower_bound <= pitch && pitch <= range->bend_upper_bound && range->permutations.count)
		{
			range_index = old_range_index;
		}
	}

	if (range_index == NONE)
	{
		short pitch_range_index;
		real best_range_error = FLT_MAX;

		for (pitch_range_index = 0; pitch_range_index < sound->pitch_ranges.count; pitch_range_index++)
		{
			sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);
			real ratio;

			if (range->permutations.count)
			{
				if (range->bend_lower_bound <= pitch && pitch <= range->bend_upper_bound)
				{
					range_index = pitch_range_index;
					break;
				}
				else
				{
					if (range->bend_upper_bound < pitch)
					{
						ratio = pitch / range->bend_upper_bound;
					}
					else
					{
						ratio = range->bend_lower_bound / pitch;
					}

					if (ratio < best_range_error)
					{
						range_index = pitch_range_index;
						best_range_error = ratio;
					}
				}
			}
		}
	}

	return range_index;
}

short sound_definition_next_permutation(sound_definition *sound, short pitch_range_index, short looping_last_permutation_index)
{
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);

	return sound_definition_next_permutation_deterministic(sound, pitch_range_index, looping_last_permutation_index, &range->runtime_permutation_flags, get_global_local_random_seed_address());
}

short sound_definition_next_permutation_deterministic(sound_definition *sound, short pitch_range_index, short looping_last_permutation_index, unsigned long *played_permutation_flags, unsigned long *random_seed)
{
	short permutation_index;
	sound_pitch_range *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range);

	match_assert(THIS_FILE, 998, range->permutations.count);

	if (range->runtime_discarded_permutation_index != NONE && played_permutation_flags == &range->runtime_permutation_flags)
	{
		permutation_index = range->runtime_discarded_permutation_index;
		range->runtime_discarded_permutation_index = NONE;
		range->runtime_last_permutation_index = permutation_index;
	}
	else if (TEST_FLAG(sound->flags, _sound_definition_linked_permutations_bit) && looping_last_permutation_index != NONE)
	{
		sound_permutation *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, looping_last_permutation_index, sound_permutation);

		permutation_index = permutation->next_permutation_index;
	}
	else
	{
		short attempts = 0;

		permutation_index = _random_range(random_seed, THIS_FILE, 1020, 0, range->actual_permutation_count);

		while (true)
		{
			try_to_reset_permutations(range, played_permutation_flags, looping_last_permutation_index);

			if (!TEST_FLAG(*played_permutation_flags, permutation_index))
			{
				SET_FLAG(*played_permutation_flags, permutation_index, true);

				if (attempts++ == 16
					|| _real_random(random_seed, THIS_FILE, 1031) >= TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation)->skip_fraction)
				{
					break;
				}
			}

			permutation_index++;

			if (permutation_index == range->actual_permutation_count)
			{
				permutation_index = 0;
			}
		}

		if (played_permutation_flags == &range->runtime_permutation_flags)
		{
			range->runtime_last_permutation_index = permutation_index;
		}
	}

	return permutation_index;
}

static void try_to_reset_permutations(sound_pitch_range *range, unsigned long *played_permutation_flags, short last_played_permutation_index)
{
	if (!(~*played_permutation_flags & MASK(range->actual_permutation_count)))
	{
		*played_permutation_flags = 0;

		if (last_played_permutation_index != NONE && range->actual_permutation_count > 1)
		{
			SET_FLAG(*played_permutation_flags, last_played_permutation_index, true);
		}
	}
}
