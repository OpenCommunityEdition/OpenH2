/* ---------- headers */

#include <stddef.h>
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "math/function_definitions.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "sound/game_sound.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_effect_template_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef TAG_BUILD
#include "cseries/cseries_errors.h"
#include "cseries/runtime_platform.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_files.h"
#include "tag_files/tag_group_editing.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\platform_sound_effect_postprocess_xbox.cpp"

#ifdef TAG_BUILD
enum
{
	k_maximum_number_of_sound_effect_inputs = 16,
	k_maximum_number_of_sound_effect_components = 16,
	k_maximum_number_of_sound_effect_templates = 8
};
#endif

/* ---------- macros */

#define TAG_BLOCK_TRY_AND_GET_ELEMENT(block, index, type) \
	(IN_RANGE(index, 0, (block)->count - 1) ? TAG_BLOCK_GET_ELEMENT(block, index, type) : NULL)

#ifdef TAG_BUILD
/* what the inputs of a function can be, and the category of the additional inputs */
static string_id const _string_id_input_time = (string_id)0x04000552;
static string_id const _string_id_input_scale = (string_id)0x05000553;
static string_id const _string_id_input_rolloff = (string_id)0x07000554;
static string_id const _string_id_sfx_extra_sound_inputs = (string_id)0x1600012b;
#endif

/* ---------- prototypes */

static void platform_sound_effect_dump_effect_data(s_platform_sound_effect_template const *sfx_template, s_platform_sound_effect_definition const *platform_sound_effect, s_platform_sound_effect_input_parameters const *input_parameters, e_platform_sound_effect_speaker_type speaker, s_platform_sound_effect_data *dsp_effect_data);
static real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker);

/* ---------- globals */

#ifdef TAG_BUILD

extern enum_definition platform_sound_effect_input_enum;
extern tag_struct_definition mapping_function;

TAG_BLOCK(platform_sound_effect_function_block, k_maximum_number_of_sound_effect_inputs, sizeof(s_platform_sound_effect_function), NULL, NULL, NULL)
{
	{ _field_enum, "input", &platform_sound_effect_input_enum, 'fnin' },
	{ _field_enum, "range", &platform_sound_effect_input_enum, 'fnir' },
	{ _field_struct, "function", &mapping_function },
	{ _field_real, "time period: seconds" },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_effect_constant_block, k_maximum_number_of_sound_effect_inputs, sizeof(real), NULL, NULL, NULL)
{
	{ _field_real, "constant value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_effect_override_descriptor_block, k_maximum_number_of_sound_effect_inputs, sizeof(s_platform_sound_effect_override_descriptor), NULL, NULL, NULL)
{
	{ _field_char_integer, "override descriptor" },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_effect_block, k_maximum_number_of_sound_effect_templates, sizeof(s_platform_sound_effect_definition), NULL, NULL, NULL)
{
	{ _field_block, "function inputs", &platform_sound_effect_function_block },
	{ _field_block, "constant inputs", &platform_sound_effect_constant_block },
	{ _field_block, "template override descriptors", &platform_sound_effect_override_descriptor_block },
	{ _field_long_integer, "input overrides" },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(platform_sound_effect_collection_block, 1, sizeof(s_platform_sound_effect_collection), NULL, NULL, NULL)
{
	{ _field_block, "sound effects*", &platform_sound_effect_block },
	{ _field_block, "low frequency input*", &platform_sound_effect_function_block },
	{ _field_long_integer, "sound effect overrides" },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_effect_template_component_block, k_maximum_number_of_sound_effect_components, sizeof(s_platform_sound_effect_template_component), NULL, NULL, NULL)
{
	{ _field_long_enum, "value type", &platform_sound_effect_input_enum },
	{ _field_real, "default value" },
	{ _field_real, "minimum value" },
	{ _field_real, "maximum value" },
	FIELD_TERMINATOR
};

TAG_BLOCK(platform_sound_effect_template_block, k_maximum_number_of_sound_effect_templates, sizeof(s_platform_sound_effect_template), NULL, NULL, NULL)
{
	{ _field_string_id, "input dsp effect name" },
	FIELD_PAD(12),
	{ _field_block, "components", &platform_sound_effect_template_component_block },
	FIELD_TERMINATOR
};

GLOBAL_TAG_BLOCK(platform_sound_effect_template_collection_block, 1, sizeof(s_platform_sound_effect_template_collection), NULL, NULL, NULL)
{
	{ _field_block, "platform effect templates", &platform_sound_effect_template_block },
	{ _field_string_id, "input dsp effect name" },
	FIELD_TERMINATOR
};

#endif // TAG_BUILD

/* ---------- code */

inline ENUM_PREFIX_INCREMENT(e_platform_sound_effect_speaker_type)

void platform_sound_effect_build_effect(s_platform_sound_effect_collection const *platform_sound_effect_collection, s_platform_sound_effect_template_collection const *platform_sound_effect_template, s_platform_sound_effect_input_parameters const *submit_parameters, s_platform_sound_effect_hardware_format_storage *effect_storage, long *out_effect_size)
{
	match_assert(THIS_FILE, 177, platform_sound_effect_collection);
	match_assert(THIS_FILE, 178, platform_sound_effect_template);
	match_assert(THIS_FILE, 179, submit_parameters);
	match_assert(THIS_FILE, 180, effect_storage);
	match_assert(THIS_FILE, 181, out_effect_size);
	match_assert(THIS_FILE, 183, (long)count_bits(platform_sound_effect_collection->sound_effect_overrides.get_unsafe())==platform_sound_effect_collection->sound_effects.count);

	c_platform_sound_dsp_effect_iterator iterator(&effect_storage->dsp_effect_header, sizeof(effect_storage->dsp_effect_header));
	effect_storage->dsp_effect_header.effect_count = platform_sound_effect_template->effect_templates.count;
	*out_effect_size = offsetof(s_platform_sound_dsp_effect_header, effect_data_storage);

	long override_index = 0;
	for (long template_index = 0; template_index < platform_sound_effect_template->effect_templates.count; template_index++)
	{
		s_platform_sound_effect_template *sfx_template = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect_template->effect_templates, template_index, s_platform_sound_effect_template);
		s_platform_sound_effect_definition *platform_sound_effect = NULL;

		if (platform_sound_effect_collection->sound_effect_overrides.test(template_index))
		{
			platform_sound_effect = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect_collection->sound_effects, override_index, s_platform_sound_effect_definition);
			override_index++;
		}

		bool use_3d_positioning = platform_sound_effect_supports_3d_positioning(sfx_template->dsp_effect_name);
		e_platform_sound_effect_speaker_type speaker_begin = use_3d_positioning ? _platform_sound_effect_speaker_front_left : _platform_sound_effect_speaker_none;
		e_platform_sound_effect_speaker_type speaker_end = use_3d_positioning ? k_number_of_platform_sound_effect_speakers : _platform_sound_effect_speaker_front_left;

		for (e_platform_sound_effect_speaker_type speaker = speaker_begin; speaker < speaker_end; ++speaker)
		{
			s_platform_sound_effect_data *effect_data = iterator.get_sound_effect_data();

			platform_sound_effect_dump_effect_data(sfx_template, platform_sound_effect, submit_parameters, speaker, effect_data);
			*out_effect_size += iterator.get_sound_effect_size();
			iterator.next();
		}
	}
}

static void platform_sound_effect_dump_effect_data(s_platform_sound_effect_template const *sfx_template, s_platform_sound_effect_definition const *platform_sound_effect, s_platform_sound_effect_input_parameters const *input_parameters, e_platform_sound_effect_speaker_type speaker, s_platform_sound_effect_data *dsp_effect_data)
{
	match_assert(THIS_FILE, 58, dsp_effect_data);
	match_assert(THIS_FILE, 59, sfx_template->components.count*sizeof(dword)<=sfx_template->effect_header.effect_size);

	long override_index = 0;
	if (platform_sound_effect)
	{
		match_assert(THIS_FILE, 64, (long)count_bits(platform_sound_effect->input_overrides.get_unsafe())==platform_sound_effect->overrides.count);
	}

	dsp_effect_data->header = sfx_template->effect_header;
	dsp_effect_data->header.dsp_effect_index_flags = platform_sound_effect_dsp_index_flags_from_name_and_speaker(sfx_template->dsp_effect_name, speaker);
	if (TEST_BIT(sfx_template->effect_header.flags, _platform_sound_effect_high_level_bit))
	{
		dsp_effect_data->high_level.effect_type = platform_sound_effect_dsp_type_from_name(sfx_template->dsp_effect_name);
	}

	for (long template_parameter_index = 0; template_parameter_index < sfx_template->components.count; template_parameter_index++)
	{
		s_platform_sound_effect_template_component *component = TAG_BLOCK_GET_ELEMENT(&sfx_template->components, template_parameter_index, s_platform_sound_effect_template_component);
		real value = component->default_value;

		if (platform_sound_effect && platform_sound_effect->input_overrides.test(template_parameter_index))
		{
			s_platform_sound_effect_override_descriptor *sfx_component = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect->overrides, override_index, s_platform_sound_effect_override_descriptor);

			if (sfx_component->function_input)
			{
				s_platform_sound_effect_function *function_input = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect->function_inputs, sfx_component->input_index, s_platform_sound_effect_function);
				real input = input_parameters->inputs[function_input->input];
				real range_input = function_input->function.get_ranged() ? input_parameters->inputs[function_input->range_input] : 0.0f;

				if (function_input->input == _platform_sound_effect_input_time)
				{
					input = fmodf(input / function_input->time_period, 1.0f);
				}
				if (speaker != _platform_sound_effect_speaker_none && function_input->input == _platform_sound_effect_input_rolloff)
				{
					input *= calculate_speaker_volume(&input_parameters->local_position, speaker);
				}
				if (function_input->function.get_ranged())
				{
					if (function_input->range_input == _platform_sound_effect_input_time)
					{
						range_input = fmodf(range_input / function_input->time_period, 1.0f);
					}
					if (speaker != _platform_sound_effect_speaker_none && function_input->range_input == _platform_sound_effect_input_rolloff)
					{
						range_input *= calculate_speaker_volume(&input_parameters->local_position, speaker);
					}
				}

				value = function_input->function.evaluate_and_map_to_output_range(input, range_input);
			}
			else
			{
				value = *TAG_BLOCK_GET_ELEMENT(&platform_sound_effect->constant_inputs, sfx_component->input_index, real);
			}

			override_index++;
		}

		value = PIN(value, component->minimum_value, component->maximum_value);

		if (TEST_BIT(sfx_template->effect_header.flags, _platform_sound_effect_high_level_bit))
		{
			switch (component->type)
			{
			case _platform_sound_effect_component_real:
				dsp_effect_data->high_level.parameters[template_parameter_index].real_value = value;
				break;
			case _platform_sound_effect_component_integer:
				dsp_effect_data->high_level.parameters[template_parameter_index].integer_value = real_to_long_round(value);
				break;
			}
		}
		else
		{
			switch (component->type)
			{
			case _platform_sound_effect_component_real:
				dsp_effect_data->effect_state[template_parameter_index] = dsound_dsp_float_to_dword(value);
				break;
			case _platform_sound_effect_component_integer:
				dsp_effect_data->effect_state[template_parameter_index] = real_to_long_round(value);
				break;
			}
		}
	}
}

static real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker)
{
	real volume = 1.0f;

	if (IN_RANGE(speaker, _platform_sound_effect_speaker_front_left, k_number_of_platform_sound_effect_speakers))
	{
		real_vector3d normalized_position = *(real_vector3d const *)local_position;

		normalize3d(&normalized_position);
		volume = calculate_individual_positional_speaker_gain(&normalized_position, (e_sound_speaker)speaker, true);
	}

	return PIN(volume, 0.0f, 1.0f);
}

void platform_sound_postprocess_sound_impulse_definition(long definition_index, s_sound_impulse_definition *impulse_definition)
{
	match_assert(THIS_FILE, 234, !TEST_BIT(impulse_definition->valid_flags, _sound_impulse_override_voice_index_valid_bit));

	long playback_designator = TEST_BIT(impulse_definition->valid_flags, _sound_impulse_playback_designator_valid_bit) ? impulse_definition->playback_designator : NONE;
	s_platform_sound_playback_definition const *playback = game_sound_get_platform_playback_definition(definition_index, playback_designator);
	s_platform_sound_playback_definition const *default_playback = game_sound_get_default_platform_playback_definition(definition_index);
	s_platform_sound_playback_definition const *effect_playback = NULL;

	if (default_playback && default_playback->sound_effect.count > 0)
	{
		effect_playback = default_playback;
	}
	if (playback && playback->sound_effect.count > 0)
	{
		effect_playback = playback;
	}

	if (effect_playback)
	{
		s_platform_sound_effect_playback *sound_effect = effect_playback->sound_effect.count > 0 ? TAG_BLOCK_GET_ELEMENT(&effect_playback->sound_effect, 0, s_platform_sound_effect_playback) : NULL;

		if (sound_effect->sound_effect_template.index != NONE)
		{
			s_sound_effect_template_collection *template_definition = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);

			if (template_definition->platform_templates.count > 0)
			{
				s_platform_sound_effect_template_collection *effect_template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->platform_templates, 0, s_platform_sound_effect_template_collection);

				short effect_voice_index = platform_sound_xbox_get_voice_index_from_dsp_effect_name(effect_template_collection->input_dsp_effect_name);
				if (effect_voice_index != NONE)
				{
					impulse_definition->override_voice_index = effect_voice_index;
					SET_BIT(impulse_definition->valid_flags, _sound_impulse_override_voice_index_valid_bit, true);
				}

				short effect_speaker_index = platform_sound_xbox_get_speaker_index_from_dsp_effect_name(effect_template_collection->input_dsp_effect_name);
				if (effect_speaker_index != NONE)
				{
					impulse_definition->override_speaker_index = (char)effect_speaker_index;
					SET_BIT(impulse_definition->valid_flags, _sound_impulse_override_speaker_index_valid_bit, true);
				}
			}
		}
	}
}

void platform_sound_build_playback_submit_parameters(long definition_index, long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_playback_submit_parameters *submit_parameters)
{
	match_assert(THIS_FILE, 299, submit_parameters);

	s_platform_sound_playback_definition const *playback = game_sound_get_platform_playback_definition(definition_index, playback_designator);
	s_platform_sound_playback_definition const *default_playback = game_sound_get_default_platform_playback_definition(definition_index);
	s_platform_sound_playback_definition const *effect_playback = NULL;

	if (default_playback)
	{
		s_platform_sound_mixbin const *override_mixbins = NULL;
		long mixbin_count = 0;
		s_platform_sound_source_filter const *filter = TAG_BLOCK_TRY_AND_GET_ELEMENT(&default_playback->filter, 0, s_platform_sound_source_filter);
		s_platform_sound_source_pitch_lfo const *pitch_lfo = TAG_BLOCK_TRY_AND_GET_ELEMENT(&default_playback->pitch_lfo, 0, s_platform_sound_source_pitch_lfo);
		s_platform_sound_source_filter_lfo const *filter_lfo = TAG_BLOCK_TRY_AND_GET_ELEMENT(&default_playback->filter_lfo, 0, s_platform_sound_source_filter_lfo);
		s_platform_sound_effect_playback const *sound_effect = TAG_BLOCK_TRY_AND_GET_ELEMENT(&default_playback->sound_effect, 0, s_platform_sound_effect_playback);

		submit_parameters->override_mixbins = override_mixbins;
		submit_parameters->mixbin_count = mixbin_count;
		submit_parameters->filter = filter;
		submit_parameters->pitch_lfo = pitch_lfo;
		submit_parameters->filter_lfo = filter_lfo;

		if (sound_effect && sound_effect->sound_effect_template.index != NONE && sound_effect->platform_sound_effect_collections.count > 0)
		{
			effect_playback = default_playback;
		}
	}

	if (playback && playback != default_playback)
	{
		s_platform_sound_mixbin const *override_mixbins = NULL;
		long mixbin_count = 0;
		s_platform_sound_source_filter const *filter = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->filter, 0, s_platform_sound_source_filter);
		s_platform_sound_source_pitch_lfo const *pitch_lfo = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->pitch_lfo, 0, s_platform_sound_source_pitch_lfo);
		s_platform_sound_source_filter_lfo const *filter_lfo = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->filter_lfo, 0, s_platform_sound_source_filter_lfo);
		s_platform_sound_effect_playback const *sound_effect = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->sound_effect, 0, s_platform_sound_effect_playback);

		if (override_mixbins)
		{
			submit_parameters->override_mixbins = override_mixbins;
			submit_parameters->mixbin_count = mixbin_count;
		}
		if (filter)
		{
			submit_parameters->filter = filter;
		}
		if (pitch_lfo)
		{
			submit_parameters->pitch_lfo = pitch_lfo;
		}
		if (filter_lfo)
		{
			submit_parameters->filter_lfo = filter_lfo;
		}

		if (sound_effect && sound_effect->sound_effect_template.index != NONE && sound_effect->platform_sound_effect_collections.count > 0)
		{
			effect_playback = playback;
		}
	}

	if (effect_playback)
	{
		/* an original bug: this should be effect_playback, so it crashes when the effect comes from the default playback and playback has none */
		s_platform_sound_effect_playback *sound_effect = playback->sound_effect.count > 0 ? TAG_BLOCK_GET_ELEMENT(&playback->sound_effect, 0, s_platform_sound_effect_playback) : NULL;
		s_sound_effect_template_collection *template_definition = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);
		s_platform_sound_effect_template_collection *template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->platform_templates, 0, s_platform_sound_effect_template_collection);
		s_platform_sound_effect_collection *collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

		platform_sound_effect_build_effect(collection, template_collection, input_parameters, (s_platform_sound_effect_hardware_format_storage *)submit_parameters->dsp_effect_data, &submit_parameters->dsp_effect_size);
	}
	else
	{
		submit_parameters->dsp_effect_size = 0;
	}
}

void platform_sound_build_global_playback_submit_parameters(long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_global_effect_submit_parameters *submit_parameters)
{
	match_assert(THIS_FILE, 397, submit_parameters);

	s_platform_sound_playback_definition const *playback = game_sound_get_platform_playback_definition(NONE, playback_designator);
	if (playback)
	{
		s_platform_sound_effect_playback const *sound_effect = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->sound_effect, 0, s_platform_sound_effect_playback);

		if (sound_effect && sound_effect->sound_effect_template.index != NONE && sound_effect->platform_sound_effect_collections.count > 0)
		{
			s_sound_effect_template_collection *template_definition = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);
			s_platform_sound_effect_template_collection *template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->platform_templates, 0, s_platform_sound_effect_template_collection);
			s_platform_sound_effect_collection *collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

			platform_sound_effect_build_effect(collection, template_collection, input_parameters, (s_platform_sound_effect_hardware_format_storage *)submit_parameters->dsp_effect_data, &submit_parameters->dsp_effect_size);
		}
	}
}

void platform_sound_build_low_frequency_output(long definition_index, long playback_designator, s_platform_sound_low_frequency_output_definition *low_frequency_output)
{
	match_assert(THIS_FILE, 429, low_frequency_output);

	low_frequency_output->mixbin_index = NONE;
	low_frequency_output->function = NULL;
	low_frequency_output->function_identifier = NONE;

	s_platform_sound_playback_definition const *playback = game_sound_get_platform_playback_definition(definition_index, playback_designator);
	if (playback)
	{
		s_platform_sound_effect_playback const *sound_effect = TAG_BLOCK_TRY_AND_GET_ELEMENT(&playback->sound_effect, 0, s_platform_sound_effect_playback);

		if (sound_effect && sound_effect->sound_effect_template.index != NONE)
		{
			s_sound_effect_template_collection *template_definition = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);

			if (template_definition->additional_sound_inputs.count > 0)
			{
				s_sound_effect_template_sound_input_definition *additional_input = TAG_BLOCK_GET_ELEMENT(&template_definition->additional_sound_inputs, 0, s_sound_effect_template_sound_input_definition);

				low_frequency_output->mixbin_index = platform_sound_xbox_get_speaker_index_from_dsp_effect_name(additional_input->dsp_effect_name);

				if (sound_effect->platform_sound_effect_collections.count > 0)
				{
					s_platform_sound_effect_collection *collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

					if (collection->low_frequency_input.count > 0)
					{
						s_platform_sound_effect_function *low_frequency_input = TAG_BLOCK_GET_ELEMENT(&collection->low_frequency_input, 0, s_platform_sound_effect_function);

						low_frequency_output->time_period = low_frequency_input->time_period;
						low_frequency_output->function = &low_frequency_input->function;
					}
				}

				if (!low_frequency_output->function)
				{
					low_frequency_output->time_period = additional_input->time_period;
					low_frequency_output->function = &additional_input->low_frequency_sound;
				}

				low_frequency_output->function_identifier = (long)low_frequency_output->function;
			}
		}
	}
}

c_platform_sound_dsp_effect_iterator::c_platform_sound_dsp_effect_iterator(s_platform_sound_dsp_effect_header const *dsp_effect_header, long total_size) :
	m_dsp_effect_header(dsp_effect_header),
	m_effect_data_storage_index(0),
	m_max_effect_data_storage_index((total_size - offsetof(s_platform_sound_dsp_effect_header, effect_data_storage)) / sizeof(dword))
{
	match_assert(THIS_FILE, 490, m_dsp_effect_header);
	match_assert(THIS_FILE, 491, (total_size-offsetof(s_platform_sound_dsp_effect_header, effect_data_storage))%sizeof(dword)==0);
}

s_platform_sound_effect_data *c_platform_sound_dsp_effect_iterator::get_sound_effect_data() const
{
	match_assert(THIS_FILE, 496, m_effect_data_storage_index<m_max_effect_data_storage_index);

	return (s_platform_sound_effect_data *)&m_dsp_effect_header->effect_data_storage[m_effect_data_storage_index];
}

unsigned long c_platform_sound_dsp_effect_iterator::get_sound_effect_size() const
{
	s_platform_sound_effect_data *effect_data = get_sound_effect_data();

	return effect_data->header.effect_size + sizeof(effect_data->header);
}

void c_platform_sound_dsp_effect_iterator::next()
{
	s_platform_sound_effect_data *effect_data = get_sound_effect_data();
	long effect_size = align_up(effect_data->header.effect_size + sizeof(effect_data->header), 2);

	m_effect_data_storage_index += effect_size >> 2;
	match_assert(THIS_FILE, 512, m_effect_data_storage_index<=m_max_effect_data_storage_index);
}

bool c_platform_sound_dsp_effect_iterator::done() const
{
	return m_effect_data_storage_index >= m_max_effect_data_storage_index;
}

#ifdef TAG_BUILD

static __forceinline bool sound_effect_template_build_platform_templates(long tag_index, bool for_editing, s_sound_effect_template_collection *collection)
{
	if (!for_editing && get_runtime_platform_type() == _runtime_platform_xbox)
	{
		tag_block *platform_templates = &collection->platform_templates;

		tag_block_delete_all_elements(platform_templates);

		if (tag_block_add_element(platform_templates) != 0 || platform_templates->count != 1)
		{
			error(_error_category_sound, _error_silent, "### ERROR: sound effect template '%s' could not correctly allocate platform effect template collection", tag_name_strip_path(tag_get_name(tag_index)));

			return false;
		}

		s_platform_sound_effect_template_collection *platform_collection = TAG_BLOCK_GET_ELEMENT(platform_templates, 0, s_platform_sound_effect_template_collection);
		c_static_array<long, k_maximum_platform_sound_effects> platform_template_indices;
		long next_platform_template_index = 0;
		long template_index;

		csmemset(platform_template_indices.get_elements(), NONE, platform_template_indices.get_total_element_size());

		long platform_sfx_template_count = 0;

		for (template_index = 0; template_index < collection->templates.count; template_index++)
		{
			if (platform_sound_effect_dsp_index_flags_from_name(TAG_BLOCK_GET_ELEMENT(&collection->templates, template_index, s_sound_effect_template_definition)->effect_name))
			{
				platform_sfx_template_count++;
				platform_template_indices[template_index] = next_platform_template_index++;
			}
		}

		if (!tag_block_resize(&platform_collection->effect_templates, platform_sfx_template_count))
		{
			error(_error_category_sound, _error_silent, "### ERROR: sound effect template '%s' could not correctly allocate enough platform effect templates", tag_name_strip_path(tag_get_name(tag_index)));

			return false;
		}

		c_flags<unsigned long, unsigned long, k_maximum_platform_sound_effects> used_sfx_templates;

		for (template_index = 0; template_index < collection->templates.count; template_index++)
		{
			long platform_template_index = platform_template_indices[template_index];

			if (platform_template_index != NONE)
			{
				s_sound_effect_template_definition const *sfx_template = TAG_BLOCK_GET_ELEMENT(&collection->templates, template_index, s_sound_effect_template_definition);
				s_platform_sound_effect_template *platform_template = TAG_BLOCK_GET_ELEMENT(&platform_collection->effect_templates, platform_template_index, s_platform_sound_effect_template);

				if (!tag_block_resize(&platform_template->components, sfx_template->parameters.count))
				{
					error(_error_category_sound, _error_silent, "###WARNING: sound effect template '%s' could not create platform effect", tag_name_strip_path(tag_get_name(tag_index)));

					return false;
				}

				platform_template->dsp_effect_name = sfx_template->effect_name;
				platform_template->effect_header.dsp_effect_index_flags = platform_sound_effect_dsp_index_flags_from_name(sfx_template->effect_name);
				platform_template->effect_header.flags = 0;

				if (TEST_BIT(sfx_template->flags, 0))
				{
					platform_template->effect_header.flags = FLAG(_platform_sound_effect_high_level_bit);
					platform_template->effect_header.effect_size = sizeof(s_dsound_effect_high_level_definition);
					platform_template->effect_header.initial_offset = 0;
				}
				else
				{
					platform_template->effect_header.effect_size = (unsigned short)platform_sound_xbox_effect_size_from_dsp_effect_name(sfx_template->effect_name);
					platform_template->effect_header.initial_offset = (unsigned short)platform_sound_xbox_effect_offset_from_dsp_effect_name(sfx_template->effect_name);
				}

				if (sfx_template->parameters.count * sizeof(dword) > platform_template->effect_header.effect_size)
				{
					error(_error_category_sound, _error_silent, "###WARNING: sound effect template '%s:%s' state is bigger than the hardware state (%d>%d)", tag_name_strip_path(tag_get_name(tag_index)), string_id_get_string_const(sfx_template->effect_name), sfx_template->parameters.count * sizeof(dword), platform_template->effect_header.effect_size);

					return false;
				}

				for (long parameter_index = 0; parameter_index < sfx_template->parameters.count; parameter_index++)
				{
					s_sound_effect_template_parameter_definition const *parameter = TAG_BLOCK_GET_ELEMENT(&sfx_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);
					s_platform_sound_effect_template_component *component = TAG_BLOCK_GET_ELEMENT(&platform_template->components, parameter_index, s_platform_sound_effect_template_component);

					component->minimum_value = parameter->minimum_real_value;
					component->maximum_value = parameter->maximum_real_value;

					switch (parameter->type)
					{
						case _sound_effect_template_parameter_type_integer:
						case _sound_effect_template_parameter_type_filter_type:
						{
							component->type = _platform_sound_effect_component_integer;

							if (parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit) && TEST_MASK(FLAG(parameter->type), FLAG(_sound_effect_template_parameter_type_integer) | FLAG(_sound_effect_template_parameter_type_real)))
							{
								if (!parameter->default_function.is_constant())
								{
									error(_error_category_sound, _error_silent, "### WARNING: sound effect template '%s:%s:%s' has a default function that is not constant", tag_name_strip_path(tag_get_name(tag_index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name));
								}

								component->default_value = (real)real_to_long_round(parameter->default_function.evaluate_and_map_to_output_range(0.0f, 0.0f));
							}
							else
							{
								component->default_value = (real)parameter->default_integer_value;
							}

							break;
						}
						case _sound_effect_template_parameter_type_real:
						{
							component->type = _platform_sound_effect_component_real;

							if (parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit) && TEST_MASK(FLAG(parameter->type), FLAG(_sound_effect_template_parameter_type_integer) | FLAG(_sound_effect_template_parameter_type_real)))
							{
								if (!parameter->default_function.is_constant())
								{
									error(_error_category_sound, _error_silent, "### WARNING: sound effect template '%s:%s:%s' has a default function that is not constant", tag_name_strip_path(tag_get_name(tag_index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name));
								}

								component->default_value = parameter->default_function.evaluate_and_map_to_output_range(0.0f, 0.0f);
							}
							else
							{
								component->default_value = parameter->default_real_value;
							}

							break;
						}
						default:
						{
							match_halt(THIS_FILE, 1105);
							break;
						}
					}
				}

				used_sfx_templates.set(template_index, true);
			}
		}

		match_assert(THIS_FILE, 1113, (long)count_bits(used_sfx_templates.get_unsafe())==platform_sfx_template_count);

		platform_collection->input_dsp_effect_name = collection->input_effect_name;
	}

	return true;
}

bool sound_effect_template_postprocess(long tag_index, bool for_editing)
{
	s_sound_effect_template_collection *collection = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, tag_index);
	bool success = true;

	if (!sound_effect_template_build_platform_templates(tag_index, for_editing, collection))
	{
		tag_block_delete_all_elements(&collection->platform_templates);
		success = false;
	}

	return success;
}

static __forceinline bool platform_sound_effect_build_collection(s_platform_sound_effect_playback *sound_effect)
{
	if (sound_effect->sound_effect_template.index != NONE)
	{
		s_sound_effect_template_collection *sfx_templates = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);

		tag_block_delete_all_elements(&sound_effect->platform_sound_effect_collections);

		if (tag_block_add_element(&sound_effect->platform_sound_effect_collections) != 0 || sound_effect->platform_sound_effect_collections.count != 1)
		{
			error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s' could not correctly allocate platform effect collection", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)));

			return false;
		}

		s_platform_sound_effect_collection *platform_effect_collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

		if (VALID_INDEX(0, sfx_templates->platform_templates.count))
		{
			s_platform_sound_effect_template_collection const *platform_template_collection = TAG_BLOCK_GET_ELEMENT(&sfx_templates->platform_templates, 0, s_platform_sound_effect_template_collection);
			c_static_array<long, k_maximum_platform_sound_effects> platform_template_to_override_index_map;
			long platform_template_index;

			csmemset(platform_template_to_override_index_map.get_elements(), NONE, platform_template_to_override_index_map.get_total_element_size());

			long platform_effect_override_count = 0;

			for (platform_template_index = 0; platform_template_index < platform_template_collection->effect_templates.count; platform_template_index++)
			{
				s_platform_sound_effect_template const *platform_template = TAG_BLOCK_GET_ELEMENT(&platform_template_collection->effect_templates, platform_template_index, s_platform_sound_effect_template);
				long override_collection_index = tag_block_find_element_by_string_id(&sound_effect->template_overrides, platform_template->dsp_effect_name);

				if (override_collection_index != NONE)
				{
					platform_template_to_override_index_map[platform_template_index] = override_collection_index;
					platform_effect_override_count++;
					platform_effect_collection->sound_effect_overrides.set(platform_template_index, true);
				}
			}

			match_assert(THIS_FILE, 640, (long)count_bits(platform_effect_collection->sound_effect_overrides.get_unsafe())==platform_effect_override_count);

			c_flags<unsigned long, unsigned long, k_maximum_platform_sound_effects> used_override_flags;

			for (platform_template_index = 0; platform_template_index < platform_template_collection->effect_templates.count; platform_template_index++)
			{
				s_platform_sound_effect_template const *platform_template = TAG_BLOCK_GET_ELEMENT(&platform_template_collection->effect_templates, platform_template_index, s_platform_sound_effect_template);
				long override_collection_index = platform_template_to_override_index_map[platform_template_index];

				if (override_collection_index != NONE)
				{
					long sfx_template_index = tag_block_find_element_by_string_id(&sfx_templates->templates, platform_template->dsp_effect_name);
					long platform_effect_index = tag_block_add_element(&platform_effect_collection->sound_effects);

					if (sfx_template_index == NONE)
					{
						error(_error_category_sound, _error_silent, "### WARNING: couldn't find sfx template '%s:%s' we already mapped. YAY.", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(platform_template->dsp_effect_name));

						return false;
					}

					s_sound_effect_template_definition const *sfx_template = TAG_BLOCK_GET_ELEMENT(&sfx_templates->templates, sfx_template_index, s_sound_effect_template_definition);

					if (platform_effect_index == NONE)
					{
						error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s:%s' could not allocate platform effect", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name));

						return false;
					}

					s_platform_sound_effect_definition *platform_effect = TAG_BLOCK_GET_ELEMENT(&platform_effect_collection->sound_effects, platform_effect_index, s_platform_sound_effect_definition);

					if (used_override_flags.test(platform_effect_index))
					{
						error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s:%s' already set up", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name));

						return false;
					}

					used_override_flags.set(platform_effect_index, true);

					s_sound_effect_override_collection const *sfx_override_collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->template_overrides, override_collection_index, s_sound_effect_override_collection);
					match_assert(THIS_FILE, 696, sfx_override_collection->sfx_category_name==sfx_template->effect_name);

					for (long parameter_index = 0; parameter_index < sfx_template->parameters.count; parameter_index++)
					{
						s_sound_effect_template_parameter_definition const *parameter = TAG_BLOCK_GET_ELEMENT(&sfx_template->parameters, parameter_index, s_sound_effect_template_parameter_definition);
						long override_index = tag_block_find_element_by_string_id(&sfx_override_collection->overrides, parameter->name);

						if (override_index != NONE)
						{
							platform_effect->input_overrides.set(parameter_index, true);

							long descriptor_index = tag_block_add_element(&platform_effect->overrides);

							if (descriptor_index == NONE)
							{
								error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s:%s:%s' could not allocate override", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name));

								return false;
							}

							s_sound_effect_override_parameter const *override_parameter = TAG_BLOCK_GET_ELEMENT(&sfx_override_collection->overrides, override_index, s_sound_effect_override_parameter);
							s_platform_sound_effect_override_descriptor *descriptor = TAG_BLOCK_GET_ELEMENT(&platform_effect->overrides, descriptor_index, s_platform_sound_effect_override_descriptor);
							bool has_function = TEST_MASK(FLAG(parameter->type), FLAG(_sound_effect_template_parameter_type_integer) | FLAG(_sound_effect_template_parameter_type_real)) && parameter->flags.test(_sound_effect_template_parameter_expose_as_function_bit);

							descriptor->function_input = has_function && !override_parameter->function_value.is_constant();

							long input_index;

							if (descriptor->function_input)
							{
								input_index = tag_block_add_element(&platform_effect->function_inputs);

								if (input_index == NONE)
								{
									error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s:%s:%s' could not allocate function", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name));

									return false;
								}

								s_platform_sound_effect_function *function_input = TAG_BLOCK_GET_ELEMENT(&platform_effect->function_inputs, input_index, s_platform_sound_effect_function);

								function_input->function.duplicate(&override_parameter->function_value);
								function_input->time_period = MAX(fabs(override_parameter->time_period), 0.001f) * SGN(override_parameter->time_period);

								switch (override_parameter->input)
								{
									case _string_id_input_time:
									{
										function_input->input = _platform_sound_effect_input_time;
										break;
									}
									case _string_id_input_scale:
									{
										function_input->input = _platform_sound_effect_input_scale;
										break;
									}
									case _string_id_input_rolloff:
									{
										function_input->input = _platform_sound_effect_input_rolloff;
										break;
									}
									default:
									{
										if (override_parameter->input != _string_id_empty_string && override_parameter->input != _string_id_invalid && override_parameter->function_value.get_function_type() != c_function_definition::_function_type_constant)
										{
											error(_error_category_sound, _error_silent, "### WARNING: sound effect using '%s:%s:%s' is mapping input '%s' to zero", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name), string_id_get_string_const(override_parameter->input));
										}

										function_input->input = _platform_sound_effect_input_zero;
										break;
									}
								}

								switch (override_parameter->range)
								{
									case _string_id_input_time:
									{
										function_input->range_input = _platform_sound_effect_input_time;
										break;
									}
									case _string_id_input_scale:
									{
										function_input->range_input = _platform_sound_effect_input_scale;
										break;
									}
									case _string_id_input_rolloff:
									{
										function_input->range_input = _platform_sound_effect_input_rolloff;
										break;
									}
									default:
									{
										if (override_parameter->range != _string_id_empty_string && override_parameter->range != _string_id_invalid && !override_parameter->function_value.get_ranged())
										{
											error(_error_category_sound, _error_silent, "### WARNING: sound effect using '%s:%s:%s' is mapping input '%s' to zero", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name), string_id_get_string_const(override_parameter->range));
										}

										function_input->range_input = _platform_sound_effect_input_zero;
										break;
									}
								}

								descriptor->input_index = (char)input_index;
							}
							else
							{
								input_index = tag_block_add_element(&platform_effect->constant_inputs);

								if (input_index == NONE)
								{
									error(_error_category_sound, _error_silent, "### ERROR: sound effect using '%s:%s:%s' could not allocate constant", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sfx_template->effect_name), string_id_get_string_const(parameter->name));

									return false;
								}

								real *constant = TAG_BLOCK_GET_ELEMENT(&platform_effect->constant_inputs, input_index, real);

								if (has_function)
								{
									*constant = override_parameter->function_value.evaluate_and_map_to_output_range(0.0f, 0.0f);

									switch (parameter->type)
									{
										case _sound_effect_template_parameter_type_integer:
										case _sound_effect_template_parameter_type_filter_type:
										{
											*constant = (real)real_to_long_round(*constant);
											break;
										}
									}
								}
								else
								{
									switch (parameter->type)
									{
										case _sound_effect_template_parameter_type_integer:
										case _sound_effect_template_parameter_type_filter_type:
										{
											*constant = (real)override_parameter->integer_value;
											break;
										}
										case _sound_effect_template_parameter_type_real:
										{
											*constant = override_parameter->real_value;
											break;
										}
									}
								}

								descriptor->input_index = (char)input_index;
							}
						}
					}
				}
			}

			match_assert(THIS_FILE, 869, used_override_flags==platform_effect_collection->sound_effect_overrides);
		}

		if (sfx_templates->additional_sound_inputs.count > 0)
		{
			s_sound_effect_template_sound_input_definition const *sound_input = TAG_BLOCK_GET_ELEMENT(&sfx_templates->additional_sound_inputs, 0, s_sound_effect_template_sound_input_definition);
			long override_collection_index = tag_block_find_element_by_string_id(&sound_effect->template_overrides, _string_id_sfx_extra_sound_inputs);

			if (override_collection_index != NONE)
			{
				s_sound_effect_override_collection const *sfx_override_collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->template_overrides, override_collection_index, s_sound_effect_override_collection);

				long override_index = tag_block_find_element_by_string_id(&sfx_override_collection->overrides, sound_input->dsp_effect_name);

				if (override_index != NONE)
				{
					if (tag_block_add_element(&platform_effect_collection->low_frequency_input) == NONE)
					{
						error(_error_category_sound, _error_silent, "### ERROR: sound effect could not allocate low frequency input function '%s:%s'", tag_name_strip_path(tag_get_name(sound_effect->sound_effect_template.index)), string_id_get_string_const(sound_input->dsp_effect_name));

						return false;
					}

					s_sound_effect_override_parameter const *override_parameter = TAG_BLOCK_GET_ELEMENT(&sfx_override_collection->overrides, override_index, s_sound_effect_override_parameter);
					s_platform_sound_effect_function *function_input = TAG_BLOCK_GET_ELEMENT(&platform_effect_collection->low_frequency_input, 0, s_platform_sound_effect_function);

					function_input->input = _platform_sound_effect_input_time;
					function_input->range_input = _platform_sound_effect_input_zero;
					function_input->function.duplicate(&override_parameter->function_value);
					function_input->time_period = override_parameter->time_period;
				}
			}
		}

		return true;
	}

	return false;
}

void platform_sound_effect_postprocess(s_platform_sound_effect_playback *sound_effect)
{
	match_assert(THIS_FILE, 593, sound_effect);

	if (get_runtime_platform_type() == _runtime_platform_xbox)
	{
		if (!platform_sound_effect_build_collection(sound_effect))
		{
			tag_block_delete_all_elements(&sound_effect->platform_sound_effect_collections);
			tag_reference_set(&sound_effect->sound_effect_template, NONE, "");
		}

		if (runtime_platform_building_for_cache_file())
		{
			tag_block_delete_all_elements(&sound_effect->template_overrides);
		}
	}
}

#endif // TAG_BUILD
