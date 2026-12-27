/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\old_sound_definitions.cpp"

enum
{
	k_old_maximum_permutations_per_pitch_range = 1024,
	k_old_maximum_random_permutations_per_pitch_range = 32,
	MAXIMUM_SOUND_SUBTITLE_DATA_SIZE = 512
};

/* ---------- structures */

struct sound_permutation_v1
{
	char name[32];
	real skip_fraction;
	real gain;
	short compression;
	short next_permutation_index;
	long runtime_unused[5];
	tag_data samples;
	tag_data mouth_data;
	tag_data subtitle_data;
};

struct s_sound_permutation_info_v1
{
	long unused[3];
	tag_data mouth_data;
};

struct sound_pitch_range_v1
{
	char name[32];
	real natural_pitch;
	real bend_lower_bound;
	real bend_upper_bound;
	short actual_permutation_count;
	unsigned short pad;
	real runtime_oo_natural_pitch;
	unsigned long runtime_permutation_flags;
	short runtime_last_permutation_index;
	short runtime_discarded_permutation_index;
	tag_block permutations;                       /* sound_permutation_v1 */
	tag_block permutation_infos;                  /* s_sound_permutation_info_v1 */
};

struct sound_scale_modifiers_v1
{
	real skip_fraction;
	real gain;
	real pitch;
	long unused[3];
};

struct sound_definition_v1
{
	unsigned long flags;
	short class_index;
	short sample_rate;
	real minimum_distance;
	real maximum_distance;
	real skip_fraction;
	real pitch_lower_bound;
	real pitch_upper_bound;
	real inner_cone_angle;
	real outer_cone_angle;
	real outer_cone_gain;
	real gain;
	real maximum_bend;
	short output_effect;
	short import_type;
	long unused[2];
	sound_scale_modifiers_v1 scale_lower_bound;
	sound_scale_modifiers_v1 scale_upper_bound;
	short encoding;
	short compression;
	tag_reference promotion_sound;
	short promotion_count;
	unsigned short pad;
	long runtime_maximum_play_time;
	long runtime_unused[4];
	tag_block pitch_ranges;                       /* sound_pitch_range_v1 */
};

/* ---------- prototypes */

static void byte_swap_sound_sample_data(sound_permutation_v1 *permutation, void *samples, long size);
static bool sound_permutation_postprocess(long tag_index, void *element, bool for_editing);
static bool sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing);
void sound_pitch_range_fix_for_linked_permutations(sound_definition_v1 *sound, short pitch_range_index);
bool convert_sound_permutation_v1(sound_definition *new_sound, sound_pitch_range_v1 *old_pitch_range, short old_permutation_index, s_sound_permutation *new_permutation);
bool convert_sound_pitch_range_v1(sound_definition *new_sound, sound_pitch_range_v1 *old_pitch_range, s_sound_pitch_range *new_pitch_range);
static bool convert_sound_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

static TAG_DATA_DEFINITION(old_sound_samples, FLAG(_tag_data_never_streamed_bit), 0, MAXIMUM_SOUND_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_sound_sample_data, NULL);

static TAG_DATA_DEFINITION(sound_subtitle_data, 0, 0, MAXIMUM_SOUND_SUBTITLE_DATA_SIZE, NULL, NULL);

TAG_BLOCK(old_sound_permutations_block, k_old_maximum_permutations_per_pitch_range, sizeof(struct sound_permutation_v1), sound_permutation_postprocess, NULL, NULL)
{
	{ _field_string, "name*^#name of the file from which this sample was imported" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this permutation that are ignored (a different permutation is selected.)" },
	{ _field_real, "gain:dB#fraction of recorded volume to play at." },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_short_integer, "next permutation index*" },
	FIELD_PAD(20),
	{ _field_data, "samples#sampled sound data", &old_sound_samples },
	{ _field_data, "mouth data", &sound_mouth_data },
	{ _field_data, "subtitle data", &sound_subtitle_data },
	FIELD_TERMINATOR
};

TAG_BLOCK(old_sound_permutation_info_block, k_old_maximum_random_permutations_per_pitch_range, sizeof(s_sound_permutation_info_v1), NULL, NULL, NULL)
{
	FIELD_PAD(12),
	{ _field_data, "mouth data", &sound_mouth_data },
	FIELD_TERMINATOR
};

TAG_BLOCK(old_sound_pitch_range_block, MAXIMUM_PITCH_RANGES_PER_SOUND, sizeof(struct sound_pitch_range_v1), sound_pitch_range_postprocess, NULL, NULL)
{
	{ _field_string, "name*#the name of the imported pitch range directory" },
	FIELD_EXPLANATION("pitch control", "these settings control what pitches this set of samples represents. if there is only one pitch range, all three values are ignored."),
	{ _field_real, "natural pitch:cents#the apparent pitch when these samples are played at their recorded pitch.", NULL, 'cent' },
	{ _field_real_bounds, "bend bounds:cents#the range of pitches that will be represented using this sample. this should always contain the natural pitch.", NULL, 'cent' },
	{ _field_short_integer, "actual permutation count*" },
	FIELD_PAD(2),
	FIELD_PAD(12),
	{ _field_block, "permutations#permutations represent equivalent variations of this sound.", &old_sound_permutations_block },
	{ _field_block, "permutation info", &old_sound_permutation_info_block },
	FIELD_TERMINATOR
};

static tag_field old_sound_definition_fields[] =
{
	{ _field_long_flags, "flags", &sound_flags },
	{ _field_enum, "class", &sound_class_enum },
	{ _field_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_real, "minimum distance:world units#the distance below which this sound no longer gets louder" },
	{ _field_real, "maximum distance:world units#the distance beyond which this sound is no longer audible" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this sound that will be ignored (0 means always play.)" },
	{ _field_real_bounds, "random pitch bounds:cents#the sound's pitch will be modulated randomly within this range." },
	{ _field_angle, "inner cone angle:degrees#within the cone defined by this angle and the sound's direction, the sound plays with a gain of 1.0." },
	{ _field_angle, "outer cone angle:degrees#outside the cone defined by this angle and the sound's direction, the sound plays with a gain of OUTER CONE GAIN. (0 means the sound does not attenuate with direction.)" },
	{ _field_real, "outer cone gain:dB#the gain to use when the sound is directed away from the listener" },
	{ _field_real, "gain modifier:dB" },
	{ _field_real, "maximum bend per second:cents" },
	{ _field_enum, "output effect", &sound_output_effect_enum },
	{ _field_enum, "import type*", &sound_import_type_enum },
	FIELD_PAD(8),
	{ _field_real_fraction, "skip fraction modifier" },
	{ _field_real, "gain modifier:dB" },
	{ _field_real, "pitch modifier:cents" },
	FIELD_PAD(12),
	{ _field_real_fraction, "skip fraction modifier" },
	{ _field_real, "gain modifier:dB" },
	{ _field_real, "pitch modifier:cents" },
	FIELD_PAD(12),
	{ _field_enum, "encoding*", &sound_encoding_enum },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_tag_reference, "promotion sound", &global_sound_reference },
	{ _field_short_integer, "promotion count#when there are this many instances of the sound, promote to the new sound." },
	FIELD_PAD(2),
	FIELD_PAD(20),
	{ _field_block, "pitch ranges#pitch ranges allow multiple samples to represent the same sound at different pitches", &old_sound_pitch_range_block },
	FIELD_TERMINATOR
};

extern tag_field_set old_sound_definition_field_set = TAG_FIELD_SET(old_sound_definition_fields, 0, convert_sound_definition_v1, sizeof(sound_definition_v1));

/* ---------- code */

static void byte_swap_sound_sample_data(sound_permutation_v1 *permutation, void *samples, long size)
{
	sound_byte_swap_samples(permutation->compression, samples, size);
}

static bool sound_permutation_postprocess(long tag_index, void *element, bool for_editing)
{
	sound_permutation_v1 *permutation = (sound_permutation_v1 *)element;

	if (!for_editing)
	{
		permutation->skip_fraction = PIN(permutation->skip_fraction, 0.0f, 1.0f);

		if (permutation->gain == 0.0f)
		{
			permutation->gain = 1.0f;
		}
	}

	if (for_editing
		&& permutation->samples.offset_from_base_address != NONE
		&& permutation->samples.size
		&& permutation->compression != _sound_compression_xbox_adpcm
		&& permutation->compression != _sound_compression_ima_adpcm)
	{
		permutation->compression = _sound_compression_none_le;
	}

	return true;
}

static bool sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing)
{
	sound_pitch_range_v1 *range = (sound_pitch_range_v1 *)element;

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

void sound_pitch_range_fix_for_linked_permutations(sound_definition_v1 *sound, short pitch_range_index)
{
	sound_pitch_range_v1 *range = TAG_BLOCK_GET_ELEMENT(&sound->pitch_ranges, pitch_range_index, sound_pitch_range_v1);
	short permutation_index;

	if (range->actual_permutation_count == 0)
	{
		if (TEST_BIT(sound->flags, _sound_definition_linked_permutations_bit))
		{
			range->actual_permutation_count = range->permutations.count != 0;

			for (permutation_index = 0; permutation_index < range->permutations.count - 1; permutation_index++)
			{
				sound_permutation_v1 *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation_v1);

				permutation->next_permutation_index = permutation_index + 1;
			}

			if (range->permutations.count)
			{
				TAG_BLOCK_GET_ELEMENT(&range->permutations, range->permutations.count - 1, sound_permutation_v1)->next_permutation_index = NONE;
			}
		}
		else
		{
			range->actual_permutation_count = (short)range->permutations.count;

			for (permutation_index = 0; permutation_index < range->permutations.count; permutation_index++)
			{
				sound_permutation_v1 *permutation = TAG_BLOCK_GET_ELEMENT(&range->permutations, permutation_index, sound_permutation_v1);

				permutation->next_permutation_index = NONE;
			}
		}
	}
}

bool convert_sound_permutation_v1(sound_definition *new_sound, sound_pitch_range_v1 *old_pitch_range, short old_permutation_index, s_sound_permutation *new_permutation)
{
	bool success = true;

	match_assert(THIS_FILE, 258, new_permutation->permutation_info_index==NONE);
	new_permutation->permutation_info_index = (short)sound_definition_add_permutation_info(new_sound);
	match_assert(THIS_FILE, 260, new_permutation->permutation_info_index!=NONE);

	s_sound_permutation_raw_info *raw_info = sound_definition_get_default_permutation_raw_info(new_sound, new_permutation->permutation_info_index);
	long linked_permutation_index = old_permutation_index;

	/* The linked permutations of the old sound become the chunks of one. */
	while (linked_permutation_index != NONE)
	{
		sound_permutation_v1 *linked_permutation = TAG_BLOCK_GET_ELEMENT(&old_pitch_range->permutations, linked_permutation_index, sound_permutation_v1);

		linked_permutation_index = linked_permutation->next_permutation_index;

		if (linked_permutation->samples.offset_from_base_address != NONE)
		{
			long old_size = raw_info->samples.size;

			if (tag_data_resize(&raw_info->samples, raw_info->samples.size + linked_permutation->samples.size))
			{
				csmemcpy(TAG_DATA_GET_POINTER(&raw_info->samples, old_size, linked_permutation->samples.size, void), tag_data_get_address(&linked_permutation->samples), linked_permutation->samples.size);
			}
			else
			{
				success = false;
				break;
			}
		}
		else
		{
			long chunk_index = tag_block_add_element(&new_permutation->chunks);

			if (chunk_index != NONE)
			{
				s_sound_permutation_chunk *chunk = sound_permutation_get_chunk(new_permutation, chunk_index);

				chunk->cache_block_index = NONE;
				chunk->file_offset = linked_permutation->samples.stream_position;
				chunk->set_sample_size(linked_permutation->samples.size);
				chunk->set_flags(0);
				raw_info->samples.size += chunk->get_sample_size();
			}
			else
			{
				success = false;
				break;
			}
		}
	}

	sound_permutation_v1 *old_permutation = TAG_BLOCK_GET_ELEMENT(&old_pitch_range->permutations, old_permutation_index, sound_permutation_v1);

	new_permutation->import_name = string_id_new(old_permutation->name);
	new_permutation->gain_db = tag_convert_to_real_decibel(old_permutation->gain);
	new_permutation->skip_fraction = old_permutation->skip_fraction;
	raw_info->compression = old_permutation->compression;

	if (IN_RANGE(old_permutation_index, 0, old_pitch_range->permutation_infos.count - 1))
	{
		s_sound_permutation_info_v1 *old_permutation_info = TAG_BLOCK_GET_ELEMENT(&old_pitch_range->permutation_infos, old_permutation_index, s_sound_permutation_info_v1);

		tag_data_resize(&raw_info->mouth_data, old_permutation_info->mouth_data.size);
		csmemcpy(
			TAG_DATA_GET_POINTER(&raw_info->mouth_data, 0, raw_info->mouth_data.size, void),
			TAG_DATA_GET_POINTER(&old_permutation_info->mouth_data, 0, old_permutation_info->mouth_data.size, void),
			old_permutation_info->mouth_data.size);
	}

	return success;
}

bool convert_sound_pitch_range_v1(sound_definition *new_sound, sound_pitch_range_v1 *old_pitch_range, s_sound_pitch_range *new_pitch_range)
{
	bool success = true;

	new_pitch_range->name = string_id_new(old_pitch_range->name);
	new_pitch_range->natural_pitch = (short)old_pitch_range->natural_pitch;
	new_pitch_range->bend.lower_bound = (short)old_pitch_range->bend_lower_bound;
	new_pitch_range->bend.upper_bound = (short)old_pitch_range->bend_upper_bound;

	for (long permutation_index = 0; permutation_index < old_pitch_range->actual_permutation_count; permutation_index++)
	{
		long new_permutation_index = tag_block_add_element(&new_pitch_range->permutations);

		if (new_permutation_index == permutation_index)
		{
			s_sound_permutation *new_permutation = sound_pitch_range_get_permutation(new_pitch_range, permutation_index);

			convert_sound_permutation_v1(new_sound, old_pitch_range, (short)permutation_index, new_permutation);
		}
		else
		{
			success = false;
			break;
		}
	}

	return success;
}

static bool convert_sound_definition_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	match_assert(THIS_FILE, 372, old_count==new_count);

	if (version != 0)
	{
		match_halt(THIS_FILE, 377);

		return false;
	}

	if (old_element_size != sizeof(sound_definition_v1))
	{
		match_halt(THIS_FILE, 384);

		return false;
	}

	if (new_element_size != sizeof(sound_definition))
	{
		match_halt(THIS_FILE, 391);

		return false;
	}

	sound_definition *new_sound = (sound_definition *)new_elements;
	sound_definition_v1 *old_sound = (sound_definition_v1 *)old_elements;

	new_sound->flags = old_sound->flags;
	new_sound->class_index = (char)old_sound->class_index;
	new_sound->sample_rate = (e_sound_sample_rate)old_sound->sample_rate;
	new_sound->import_type = (char)old_sound->import_type;
	new_sound->playback.minimum_distance = old_sound->minimum_distance;
	new_sound->playback.maximum_distance = old_sound->maximum_distance;
	new_sound->playback.skip_fraction = old_sound->skip_fraction;
	new_sound->playback.pitch_bounds.lower_bound = (short)old_sound->pitch_lower_bound;
	new_sound->playback.pitch_bounds.upper_bound = (short)old_sound->pitch_upper_bound;
	new_sound->playback.inner_cone_angle = old_sound->inner_cone_angle;
	new_sound->playback.outer_cone_angle = old_sound->outer_cone_angle;
	new_sound->playback.outer_cone_gain_db = tag_convert_to_real_decibel(old_sound->outer_cone_gain);
	new_sound->playback.gain_base_db = tag_convert_to_real_decibel(old_sound->gain);
	new_sound->playback.gain_attenuation_range_db = tag_convert_to_real_decibel(0.0f);
	new_sound->playback.maximum_bend = old_sound->maximum_bend;
	new_sound->scale.gain_bounds.lower_bound_db = tag_convert_to_real_decibel(old_sound->scale_lower_bound.gain);
	new_sound->scale.gain_bounds.upper_bound_db = tag_convert_to_real_decibel(old_sound->scale_upper_bound.gain);
	new_sound->scale.pitch_bounds.lower_bound = (short)old_sound->scale_lower_bound.pitch;
	new_sound->scale.pitch_bounds.upper_bound = (short)old_sound->scale_upper_bound.pitch;
	new_sound->scale.skip_fraction_bounds.lower_bound = old_sound->scale_lower_bound.skip_fraction;
	new_sound->scale.skip_fraction_bounds.upper_bound = old_sound->scale_upper_bound.skip_fraction;
	new_sound->encoding = (e_sound_encoding)old_sound->encoding;
	new_sound->compression = (e_sound_compression)old_sound->compression;
	destroy_tag_reference(&old_sound->promotion_sound);
	new_sound->maximum_play_milliseconds = old_sound->runtime_maximum_play_time;
	tag_block_resize(&new_sound->extra_infos, 1);

	for (long pitch_range_index = 0; pitch_range_index < old_sound->pitch_ranges.count; pitch_range_index++)
	{
		if (tag_block_add_element(&new_sound->pitch_ranges) == pitch_range_index)
		{
			sound_pitch_range_fix_for_linked_permutations(old_sound, (short)pitch_range_index);
			convert_sound_pitch_range_v1(new_sound, TAG_BLOCK_GET_ELEMENT(&old_sound->pitch_ranges, pitch_range_index, sound_pitch_range_v1), sound_definition_get_pitch_range(new_sound, pitch_range_index));
		}
		else
		{
			success = false;
			break;
		}
	}

	if (success)
	{
		tag_block_delete_all_elements(&old_sound->pitch_ranges);
	}

	convert_gain_and_pitch_fields(new_fields, new_elements, new_element_size);

	return success;
}
