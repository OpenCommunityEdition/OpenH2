/* ---------- headers */

#include "cseries/cseries.h"
#include "cseries/sort.h"
#include "math/function_definitions.h"
#include "math/real_math.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_groups.h"

/* ---------- constants */

#define THIS_FILE "..\\sound\\old_sound_definitions_v2.cpp"

/* ---------- types */

/* Sounds as they were before their definitions, there called large, got shorter. */

struct s_large_sound_definition_playback_parameters_v1
{
	real minimum_distance;
	real maximum_distance;
	real skip_fraction;
	real maximum_bend;
	real_decibel gain_base_db;
	real_decibel gain_attenuation_range_db;
	s_sound_parameter_range pitch_bounds;
	real inner_cone_angle;
	real outer_cone_angle;
	real_decibel outer_cone_gain_db;
};

struct s_large_sound_definition_playback_parameters
{
	real minimum_distance;
	real maximum_distance;
	real skip_fraction;
	real maximum_bend;
	real_decibel gain_base_db;
	real_decibel gain_attenuation_range_db;
	s_sound_parameter_range pitch_bounds;
	real inner_cone_angle;
	real outer_cone_angle;
	real_decibel outer_cone_gain_db;
	s_sound_override_playback_location override_location;
};

struct s_large_sound_definition_scale_modifiers
{
	s_sound_parameter_range_decibels gain_bounds;
	s_sound_parameter_range pitch_bounds;
	s_sound_parameter_range skip_fraction_bounds;
};

struct s_large_sound_permutation
{
	string_id name;
	real skip_fraction;
	real_decibel gain_db;
	tag_data samples;
	tag_data mouth_data;
	tag_block chunks;                             /* s_sound_permutation_chunk */
	short compression;
	short pad;
	tag_data lipsync_data;
	tag_block markers;                            /* s_sound_permutation_marker */
};

struct s_large_sound_pitch_range
{
	string_id name;
	real natural_pitch;
	s_sound_parameter_range bend;
	s_sound_parameter_range runtime_bend;
	c_function_definition function;
	long unused[3];
	tag_block permutations;                       /* s_large_sound_permutation */
};

struct s_large_sound_definition
{
	unsigned long flags;
	short class_index;
	short sample_rate;
	short output_effect;
	short import_type;
	s_large_sound_definition_playback_parameters playback;
	s_large_sound_definition_scale_modifiers scale;
	short encoding;
	short compression;
	s_sound_promotion_parameters promotion;
	long unused[3];
	tag_block pitch_ranges;                       /* s_large_sound_pitch_range */
	tag_block platform_parameters;
};

/* ---------- prototypes */

static bool load_large_sound_playback_parameters_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static void byte_swap_large_permutation_sample_data(void *element, void *samples, long size);
static bool large_sound_permutation_postprocess(long tag_index, void *element, bool for_editing);
static bool large_sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing);
static bool load_large_sound_definition(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_large_sound_definition_with_gains_and_pitches(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);
static bool load_large_sound_definition_with_pitches(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements);

/* ---------- globals */

extern tag_struct_definition mapping_function;

TAG_STRUCT(large_sound_scale_modifiers_struct, 'snsc', "", sizeof(s_large_sound_definition_scale_modifiers))
{
	FIELD_EXPLANATION("scale modifiers", "as the sound's input scale changes from zero to one, these modifiers move between the two values specified here. the sound will play using the current scale modifier multiplied by the values specified above. (0 values are ignored.)"),
	{ _field_real_bounds, "gain modifier:dB", NULL, '+dB+' },
	{ _field_real_bounds, "pitch modifier:cents", NULL, 'cent' },
	{ _field_real_fraction_bounds, "skip fraction modifier" },
	FIELD_TERMINATOR
};

static tag_field large_sound_playback_parameters_fields_v1[] =
{
	{ _field_real, "minimum distance:world units#the distance below which this sound no longer gets louder" },
	{ _field_real, "maximum distance:world units#the distance beyond which this sound is no longer audible" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this sound that will be ignored (0 means always play.)" },
	{ _field_real, "maximum bend per second:cents", NULL, 'cent' },
	{ _field_real, "gain base:dB#sound's random gain will start here", NULL, '+dB+' },
	{ _field_real, "gain variance:dB#sound's gain will be randomly modulated within this range", NULL, '+dB+' },
	{ _field_real_bounds, "random pitch bounds:cents#the sound's pitch will be modulated randomly within this range.", NULL, 'cent' },
	{ _field_angle, "inner cone angle:degrees#within the cone defined by this angle and the sound's direction, the sound plays with a gain of 1.0." },
	{ _field_angle, "outer cone angle:degrees#outside the cone defined by this angle and the sound's direction, the sound plays with a gain of OUTER CONE GAIN. (0 means the sound does not attenuate with direction.)" },
	{ _field_real, "outer cone gain:dB#the gain to use when the sound is directed away from the listener", NULL, '+dB+' },
	FIELD_TERMINATOR
};

static tag_field large_sound_playback_parameters_fields[] =
{
	{ _field_real, "minimum distance:world units#the distance below which this sound no longer gets louder" },
	{ _field_real, "maximum distance:world units#the distance beyond which this sound is no longer audible" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this sound that will be ignored (0 means always play.)" },
	{ _field_real, "maximum bend per second:cents", NULL, 'cent' },
	FIELD_EXPLANATION("randomization", 
		"these settings control random variation of volume and pitch.\n"
		" the second parameter gets clipped to the first."),
	{ _field_real, "gain base:dB#sound's random gain will start here", NULL, '+dB+' },
	{ _field_real, "gain variance:dB#sound's gain will be randomly modulated within this range", NULL, '+dB+' },
	{ _field_real_bounds, "random pitch bounds:cents#the sound's pitch will be modulated randomly within this range.", NULL, 'cent' },
	FIELD_EXPLANATION("directional sounds", "these settings allow sounds to be directional, fading as they turn away from the listener"),
	{ _field_angle, "inner cone angle:degrees#within the cone defined by this angle and the sound's direction, the sound plays with a gain of 1.0." },
	{ _field_angle, "outer cone angle:degrees#outside the cone defined by this angle and the sound's direction, the sound plays with a gain of OUTER CONE GAIN. (0 means the sound does not attenuate with direction.)" },
	{ _field_real, "outer cone gain:dB#the gain to use when the sound is directed away from the listener", NULL, '+dB+' },
	FIELD_EXPLANATION("SCRIPTED LOCATION OVERRIDE", 
		"NOTE: this will only apply when the sound is started via script\n"
		"azimuth:\n"
		"    0 => front\n"
		"    90 => left\n"
		"    180 => back\n"
		"    270 => right\n"),
	{ _field_long_flags, "flags", &sound_override_location_flags },
	{ _field_angle, "azimuth" },
	{ _field_real, "positional gain:dB" },
	{ _field_real, "first person gain:dB" },
	FIELD_TERMINATOR
};

static tag_field_set large_sound_playback_parameters_struct_block_field_sets[] =
{
	TAG_FIELD_SET(large_sound_playback_parameters_fields_v1, 0, load_large_sound_playback_parameters_v1, sizeof(s_large_sound_definition_playback_parameters_v1)),
	TAG_FIELD_SET(large_sound_playback_parameters_fields, 0, NULL, sizeof(s_large_sound_definition_playback_parameters))
};

static TAG_BLOCK_WITH_FIELD_SETS(large_sound_playback_parameters_struct_block, "large_sound_playback_parameters_struct", 1, large_sound_playback_parameters_struct_block_field_sets, NULL, NULL, NULL, NULL);

static tag_struct_definition large_sound_playback_parameters_struct = { "large_sound_playback_parameters_struct", 'snpl', "", &large_sound_playback_parameters_struct_block };

static TAG_DATA_DEFINITION(large_permutation_sound_samples, 1, 0, MAXIMUM_SOUND_DATA_SIZE, (byte_swap_tag_data_proc)byte_swap_large_permutation_sample_data, NULL);

TAG_BLOCK(large_sound_permutations_block, MAXIMUM_PERMUTATIONS_PER_PITCH_RANGE, sizeof(s_large_sound_permutation), large_sound_permutation_postprocess, NULL, NULL)
{
	{ _field_string_id, "name*^#name of the file from which this sample was imported" },
	{ _field_real_fraction, "skip fraction#fraction of requests to play this permutation that are ignored (a different permutation is selected.)" },
	{ _field_real, "gain:dB#additional attenuation when played", NULL, '+dB+' },
	{ _field_data, "", &large_permutation_sound_samples },
	{ _field_data, "", &sound_mouth_data },
	{ _field_block, "", &sound_permutation_chunk_block },
	{ _field_enum, "compression*", &sound_compression_enum },
	FIELD_PAD(2),
	{ _field_data, "", &sound_lipsync_data },
	{ _field_block, "", &sound_permutation_marker_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(large_sound_pitch_range_block, MAXIMUM_PITCH_RANGES_PER_SOUND, sizeof(s_large_sound_pitch_range), large_sound_pitch_range_postprocess, NULL, NULL)
{
	{ _field_string_id, "name*#the name of the imported pitch range directory" },
	{ _field_real, "natural pitch:cents#the apparent pitch when these samples are played at their recorded pitch.", NULL, 'cent' },
	{ _field_real_bounds, "bend bounds:cents#the range of pitches that will be represented using this sample.", NULL, 'cent' },
	{ _field_real_bounds, "" },
	{ _field_struct, "", &mapping_function },
	FIELD_PAD(12),
	{ _field_block, "permutations*#permutations represent equivalent variations of this sound.", &large_sound_permutations_block },
	FIELD_TERMINATOR
};

static tag_field large_sound_definition_fields[] =
{
	FIELD_CUSTOM('sply'),
	{ _field_long_flags, "flags", &sound_flags },
	{ _field_enum, "class", &sound_class_enum },
	{ _field_enum, "sample rate*", &sound_sample_rate_enum },
	{ _field_enum, "output effect", &sound_output_effect_enum },
	{ _field_enum, "import type*", &sound_import_type_enum },
	{ _field_struct, "playback", &large_sound_playback_parameters_struct },
	{ _field_struct, "scale", &large_sound_scale_modifiers_struct },
	FIELD_EXPLANATION("import properties", ""),
	{ _field_enum, "encoding*", &sound_encoding_enum },
	{ _field_enum, "compression*", &sound_compression_enum },
	{ _field_struct, "promotion", &sound_promotion_parameters_struct },
	FIELD_PAD(12),
	{ _field_block, "pitch ranges*#pitch ranges allow multiple samples to represent the same sound at different pitches", &large_sound_pitch_range_block },
	{ _field_block, "platform parameters", &sound_platform_sound_playback_block },
	FIELD_TERMINATOR
};

/* the fields stayed the same, but the first two versions had gains and pitches in other units */
tag_field_set large_sound_definition_field_sets[3] =
{
	TAG_FIELD_SET(large_sound_definition_fields, 0, load_large_sound_definition_with_gains_and_pitches, sizeof(s_large_sound_definition)),
	TAG_FIELD_SET(large_sound_definition_fields, 0, load_large_sound_definition_with_pitches, sizeof(s_large_sound_definition)),
	TAG_FIELD_SET(large_sound_definition_fields, 0, load_large_sound_definition, sizeof(s_large_sound_definition))
};

/* ---------- private code */

static bool load_large_sound_playback_parameters_v1(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 240, version==0);
	match_assert(THIS_FILE, 241, old_element_size==sizeof(s_large_sound_definition_playback_parameters_v1));
	match_assert(THIS_FILE, 242, old_count==1);
	match_assert(THIS_FILE, 244, new_element_size==sizeof(s_large_sound_definition_playback_parameters));
	match_assert(THIS_FILE, 245, new_count==1);

	s_large_sound_definition_playback_parameters *new_parameters = (s_large_sound_definition_playback_parameters *)new_elements;
	real average_gain = (new_parameters->gain_base_db.db + new_parameters->gain_attenuation_range_db.db) / 2.0f;
	real attenuation_range = (MAX(new_parameters->gain_base_db.db, new_parameters->gain_attenuation_range_db.db) - average_gain) / MAX(average_gain, 0.001f);

	/* the copy overwrites these two, in the original too */
	new_parameters->gain_base_db.db = average_gain;
	new_parameters->gain_attenuation_range_db.db = attenuation_range;
	csmemcpy(new_elements, old_elements, MIN(old_element_size, new_element_size));

	return true;
}

static void byte_swap_large_permutation_sample_data(void *element, void *samples, long size)
{
	s_large_sound_permutation *permutation = (s_large_sound_permutation *)element;

	sound_byte_swap_samples(permutation->compression, samples, size);
}

bool large_sound_permutation_names_out_of_order(void const *element0, void const *element1, void const *data)
{
	string_id lhs_permutation_name = ((s_large_sound_permutation const *)element0)->name;
	string_id rhs_permutation_name = ((s_large_sound_permutation const *)element1)->name;

	if (lhs_permutation_name == _string_id_invalid)
	{
		lhs_permutation_name = _string_id_empty_string;
	}

	if (rhs_permutation_name == _string_id_invalid)
	{
		rhs_permutation_name = _string_id_empty_string;
	}

	return csstricmp(match_assert_return(THIS_FILE, 401, string_id_get_string_const(lhs_permutation_name)), match_assert_return(THIS_FILE, 401, string_id_get_string_const(rhs_permutation_name))) > 0;
}

static bool large_sound_permutation_postprocess(long tag_index, void *element, bool for_editing)
{
	bool success = true;
	s_large_sound_permutation *permutation = (s_large_sound_permutation *)element;

	for (long chunk_index = 0; chunk_index < permutation->chunks.count; chunk_index++)
	{
		s_sound_permutation_chunk *chunk = TAG_BLOCK_GET_ELEMENT(&permutation->chunks, chunk_index, s_sound_permutation_chunk);

		chunk->cache_block_index = NONE;
	}

	return success;
}

bool load_large_sound_pitch_ranges(sound_definition *new_definition, s_large_sound_definition *old_definition)
{
	bool success = false;

	if (tag_block_resize(&new_definition->pitch_ranges, old_definition->pitch_ranges.count))
	{
		for (long range_index = 0; range_index < old_definition->pitch_ranges.count; range_index++)
		{
			s_large_sound_pitch_range *old_range = TAG_BLOCK_GET_ELEMENT(&old_definition->pitch_ranges, range_index, s_large_sound_pitch_range);
			s_sound_pitch_range *new_range = sound_definition_get_pitch_range(new_definition, range_index);

			new_range->name = old_range->name;
			new_range->natural_pitch = (short)old_range->natural_pitch;
			new_range->bend.lower_bound = (short)old_range->bend.lower_bound;
			new_range->bend.upper_bound = (short)old_range->bend.upper_bound;

			if (tag_block_resize(&new_range->permutations, old_range->permutations.count))
			{
				for (long permutation_index = 0; permutation_index < old_range->permutations.count; permutation_index++)
				{
					s_large_sound_permutation *old_permutation = TAG_BLOCK_GET_ELEMENT(&old_range->permutations, permutation_index, s_large_sound_permutation);
					s_sound_permutation *new_permutation = sound_pitch_range_get_permutation(new_range, permutation_index);

					match_assert(THIS_FILE, 449, new_permutation->permutation_info_index==NONE);
					new_permutation->permutation_info_index = (short)sound_definition_add_permutation_info(new_definition);
					match_assert(THIS_FILE, 451, new_permutation->permutation_info_index!=NONE);

					s_sound_permutation_raw_info *raw_info = sound_definition_get_default_permutation_raw_info(new_definition, new_permutation->permutation_info_index);

					new_permutation->import_name = old_permutation->name;
					new_permutation->skip_fraction = old_permutation->skip_fraction;
					new_permutation->gain_db = old_permutation->gain_db;

					tag_data_definition *samples_definition = raw_info->samples.definition;

					reassign_tag_data_and_memory(&raw_info->samples, &old_permutation->samples);
					raw_info->samples.definition = samples_definition;
					tag_block_move(&new_permutation->chunks, &old_permutation->chunks);
					reassign_tag_data_and_memory(&raw_info->mouth_data, &old_permutation->mouth_data);
					raw_info->compression = old_permutation->compression;
					reassign_tag_data_and_memory(&raw_info->lipsync_data, &old_permutation->lipsync_data);
					tag_block_move(&raw_info->markers, &old_permutation->markers);
				}
			}
			else
			{
				goto done;
			}
		}

		success = true;
	}

done:
	if (success)
	{
		tag_block_delete_all_elements(&old_definition->pitch_ranges);
	}

	return success;
}

static bool large_sound_pitch_range_postprocess(long tag_index, void *element, bool for_editing)
{
	s_large_sound_pitch_range *range = (s_large_sound_pitch_range *)element;

	if (!for_editing)
	{
		real lower_bound = MIN(range->bend.lower_bound, range->bend.upper_bound);
		real upper_bound = MAX(range->bend.lower_bound, range->bend.upper_bound);

		range->bend.lower_bound = lower_bound;
		range->bend.upper_bound = upper_bound;
	}

	if (range->permutations.count)
	{
		qsort_elements(tag_block_get_element(&range->permutations, 0), range->permutations.count, sizeof(s_large_sound_permutation), large_sound_permutation_names_out_of_order, NULL);
	}

	return true;
}

static bool load_large_sound_definition(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	bool success = true;

	match_assert(THIS_FILE, 503, old_count==new_count);

	if (old_element_size != sizeof(s_large_sound_definition))
	{
		match_halt(THIS_FILE, 508);

		return false;
	}

	if (new_element_size != sizeof(sound_definition))
	{
		match_halt(THIS_FILE, 515);

		return false;
	}

	sound_definition *new_definition = (sound_definition *)new_elements;
	s_large_sound_definition *old_definition = (s_large_sound_definition *)old_elements;

	new_definition->flags = old_definition->flags;
	new_definition->class_index = (char)old_definition->class_index;
	new_definition->sample_rate = (e_sound_sample_rate)old_definition->sample_rate;
	new_definition->import_type = (char)old_definition->import_type;
	new_definition->playback.minimum_distance = old_definition->playback.minimum_distance;
	new_definition->playback.maximum_distance = old_definition->playback.maximum_distance;
	new_definition->playback.skip_fraction = old_definition->playback.skip_fraction;
	new_definition->playback.maximum_bend = old_definition->playback.maximum_bend;
	new_definition->playback.gain_base_db = old_definition->playback.gain_base_db;
	new_definition->playback.gain_attenuation_range_db = old_definition->playback.gain_attenuation_range_db;
	new_definition->playback.pitch_bounds.lower_bound = (short)old_definition->playback.pitch_bounds.lower_bound;
	new_definition->playback.pitch_bounds.upper_bound = (short)old_definition->playback.pitch_bounds.upper_bound;
	new_definition->playback.inner_cone_angle = old_definition->playback.inner_cone_angle;
	new_definition->playback.outer_cone_angle = old_definition->playback.outer_cone_angle;
	new_definition->playback.outer_cone_gain_db = old_definition->playback.outer_cone_gain_db;
	new_definition->playback.override_location = old_definition->playback.override_location;
	new_definition->scale.gain_bounds = old_definition->scale.gain_bounds;
	new_definition->scale.pitch_bounds.lower_bound = (short)old_definition->scale.pitch_bounds.lower_bound;
	new_definition->scale.pitch_bounds.upper_bound = (short)old_definition->scale.pitch_bounds.upper_bound;
	new_definition->scale.skip_fraction_bounds = old_definition->scale.skip_fraction_bounds;
	new_definition->encoding = (e_sound_encoding)old_definition->encoding;
	new_definition->compression = (e_sound_compression)old_definition->compression;
	tag_block_move(&new_definition->promotion.rules, &old_definition->promotion.rules);
	tag_block_move(&new_definition->platform_parameters, &old_definition->platform_parameters);
	tag_block_resize(&new_definition->extra_infos, 1);

	success = load_large_sound_pitch_ranges(new_definition, old_definition);

	return success;
}

static bool load_large_sound_definition_with_gains_and_pitches(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 582, old_count==1);
	match_assert(THIS_FILE, 583, new_count==1);
	match_assert(THIS_FILE, 584, old_count==new_count);
	match_assert(THIS_FILE, 585, old_fields==large_sound_definition_fields);

	convert_gain_and_pitch_fields(old_fields, old_elements, old_element_size);

	return load_large_sound_definition(version, old_fields, old_count, old_element_size, old_elements, new_fields, new_count, new_element_size, new_elements);
}

static bool load_large_sound_definition_with_pitches(unsigned long version, tag_field const *old_fields, long old_count, long old_element_size, void *old_elements, tag_field const *new_fields, long new_count, long new_element_size, void *new_elements)
{
	match_assert(THIS_FILE, 602, old_count==1);
	match_assert(THIS_FILE, 603, new_count==1);
	match_assert(THIS_FILE, 604, old_count==new_count);
	match_assert(THIS_FILE, 605, old_fields==large_sound_definition_fields);

	convert_pitch_fields(old_fields, old_elements, old_element_size);

	return load_large_sound_definition(version, old_fields, old_count, old_element_size, old_elements, new_fields, new_count, new_element_size, new_elements);
}
