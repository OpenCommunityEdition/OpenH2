/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/sound_effect_definitions.h"
#include "tag_files/tag_groups.h"

/* The name of this file is inferred. */

/* ---------- constants */

#define THIS_FILE "..\\sound\\platform_sound_effect_definitions.cpp"

enum
{
	k_maximum_number_of_override_mixbins = 8
};

/* ---------- prototypes */

static void platform_sound_source_filter_initialize(void *element);
static bool sound_effect_collection_postprocess(long tag_index, bool for_editing);

/* ---------- globals */

extern tag_struct_definition sound_effect_struct_definition;
extern tag_struct_definition sound_playback_parameter_definition;

TAG_ENUM(platform_sound_mixbin_enum, k_number_of_sound_mixbins)
{
	"front left",
	"front right",
	"back left",
	"back right",
	"center",
	"low frequency",
	"reverb",
	"3d front left",
	"3d front right",
	"3d back left",
	"3d back right",
	"default left speakers",
	"default right speakers"
};

TAG_BLOCK(platform_sound_override_mixbins_block, k_maximum_number_of_override_mixbins, sizeof(s_platform_sound_mixbin), NULL, NULL, NULL)
{
	{ _field_long_enum, "mixbin", &platform_sound_mixbin_enum },
	{ _field_real, "gain:dB" },
	FIELD_TERMINATOR
};

TAG_ENUM(platform_sound_filter_type_enum, k_number_of_sound_filter_types)
{
	"parametric EQ",
	"DLS2",
	"both (only valid for mono)"
};

TAG_BLOCK_CONSTRUCTED(static, platform_sound_filter_block, "platform_sound_filter_block", 1, sizeof(s_platform_sound_source_filter), NULL, NULL, platform_sound_source_filter_initialize, NULL)
{
	FIELD_EXPLANATION("parameter description", 
		"DLS2 filtering:\n"
		"    resonance gain range: [0, 22.5] dB\n"
		"\n"
		"parametric EQ:\n"
		"    gain range: [-64, 14] dB\n"
		"\n"
		"for mono sounds:\n"
		"    the left filter controls the DLS 2 parameters\n"
		"    the right filter controls the Parametric EQ parameters\n"
		"\n"
		"for stereo sounds:\n"
		"    both left and right channels must have the same filter\n"
		"    i.e., filter type both is invalid"),
	{ _field_long_enum, "filter type", &platform_sound_filter_type_enum },
	{ _field_long_integer, "filter width:[0,7]" },
	FIELD_EXPLANATION("left filter frequency", "in Hz [0,8000]"),
	{ _field_struct, "left filter frequency", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("left filter gain", "in dB"),
	{ _field_struct, "left filter gain", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("right filter frequency", "in Hz [0,8000]"),
	{ _field_struct, "right filter frequency", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("right filter gain", "in dB"),
	{ _field_struct, "right filter gain", &sound_playback_parameter_definition },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_pitch_lfo_block, 1, sizeof(s_platform_sound_source_pitch_lfo), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("delay", "seconds"),
	{ _field_struct, "delay", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("frequency", "Hz[0,43.7]"),
	{ _field_struct, "frequency", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("pitch modulation", "octaves[-1,1]"),
	{ _field_struct, "pitch modulation", &sound_playback_parameter_definition },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_filter_lfo_block, 1, sizeof(s_platform_sound_source_filter_lfo), NULL, NULL, NULL)
{
	FIELD_EXPLANATION("delay", "in seconds"),
	{ _field_struct, "delay", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("frequency", "in Hz[0,43.7]"),
	{ _field_struct, "frequency", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("cutoff modulation", "octaves[-8,8]"),
	{ _field_struct, "cutoff modulation", &sound_playback_parameter_definition },
	FIELD_EXPLANATION("gain modulation", "dB[-16,16]"),
	{ _field_struct, "gain modulation", &sound_playback_parameter_definition },
	FIELD_TERMINATOR
};

TAG_BLOCK(sound_effect_playback_block, 1, sizeof(s_sound_effect_definition), NULL, NULL, NULL)
{
	{ _field_struct, "sound effect struct", &sound_effect_struct_definition },
	FIELD_TERMINATOR
};

TAG_FLAGS(platform_sound_playback_flags, k_number_of_platform_sound_playback_bits)
{
	"use 3d radio hack"
};

TAG_STRUCT(platform_sound_playback_struct, 'plsn', "", sizeof(s_platform_sound_playback_definition))
{
	{ _field_block, "", &platform_sound_override_mixbins_block },
	{ _field_long_flags, "flags", &platform_sound_playback_flags },
	FIELD_PAD(8),
	{ _field_block, "filter", &platform_sound_filter_block },
	{ _field_block, "pitch lfo", &platform_sound_pitch_lfo_block },
	{ _field_block, "filter lfo", &platform_sound_filter_lfo_block },
	{ _field_block, "sound effect", &sound_effect_playback_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_STRUCT(simple_platform_sound_playback_struct, 'plsn', "", sizeof(s_platform_sound_playback_definition))
{
	{ _field_block, "", &platform_sound_override_mixbins_block },
	{ _field_long_flags, "flags", &platform_sound_playback_flags },
	FIELD_PAD(8),
	{ _field_block, "filter", &platform_sound_filter_block },
	{ _field_block, "pitch lfo", &platform_sound_pitch_lfo_block },
	{ _field_block, "filter lfo", &platform_sound_filter_lfo_block },
	{ _field_block, "sound effect", &sound_effect_playback_block },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_playback_block, 128, sizeof(s_platform_sound_playback_named_definition), NULL, NULL, NULL)
{
	{ _field_string_id, "name^" },
	{ _field_struct, "playback", &platform_sound_playback_struct },
	FIELD_TERMINATOR
};

TAG_GROUP(sound_effect_collection, SOUND_EFFECT_COLLECTION_TAG, 1, sizeof(s_platform_sound_playback_collection), FLAG(_tag_group_can_be_reloaded_bit), NONE, sound_effect_collection_postprocess)
{
	{ _field_block, "sound effects", &platform_sound_playback_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_ENUM(platform_sound_effect_input_enum, k_number_of_platform_sound_effect_inputs)
{
	"zero",
	"time",
	"scale",
	"rolloff"
};

/* ---------- private code */

/* a filter that lets everything through */
static void platform_sound_source_filter_initialize(void *element)
{
	s_platform_sound_source_filter *filter = (s_platform_sound_source_filter *)element;

	filter->left_filter_frequency.scale_lower_bound = 8000.0f;
	filter->left_filter_frequency.scale_upper_bound = 8000.0f;
	filter->right_filter_frequency.scale_lower_bound = 8000.0f;
	filter->right_filter_frequency.scale_upper_bound = 8000.0f;
}

static bool sound_effect_collection_postprocess(long tag_index, bool for_editing)
{
	bool success = true;

	if (!for_editing)
	{
		s_platform_sound_playback_collection const *playback_collection = (s_platform_sound_playback_collection const *)tag_get(SOUND_EFFECT_COLLECTION_TAG, tag_index);

		match_assert(THIS_FILE, 169, playback_collection);

		for (long playback_index = 0; playback_index < playback_collection->playback_collection.count; playback_index++)
		{
			s_platform_sound_playback_named_definition const *playback = TAG_BLOCK_GET_ELEMENT(&playback_collection->playback_collection, playback_index, s_platform_sound_playback_named_definition);
			s_platform_sound_effect_playback *sound_effect = playback->playback.sound_effect.count > 0 ? TAG_BLOCK_GET_ELEMENT(&playback->playback.sound_effect, 0, s_platform_sound_effect_playback) : NULL;

			if (sound_effect)
			{
				platform_sound_effect_postprocess(sound_effect);
			}
		}
	}

	return success;
}
