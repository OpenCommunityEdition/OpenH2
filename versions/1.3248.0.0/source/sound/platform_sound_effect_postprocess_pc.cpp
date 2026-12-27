#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "memory/crc.h" /* only for the number of its declarations: it decides the registers in some functions */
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
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\platform_sound_effect_postprocess_pc.cpp"

/* ---------- macros */

#define TAG_BLOCK_TRY_AND_GET_ELEMENT(block, index, type) \
	(IN_RANGE(index, 0, (block)->count - 1) ? TAG_BLOCK_GET_ELEMENT(block, index, type) : NULL)

/* ---------- prototypes */

real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker);

/* ---------- code */

real calculate_speaker_volume(real_point3d const *local_position, e_platform_sound_effect_speaker_type speaker)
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

c_platform_sound_dsp_effect_iterator::c_platform_sound_dsp_effect_iterator(s_platform_sound_dsp_effect_header const *dsp_effect_header, long total_size) :
	m_dsp_effect_header(dsp_effect_header),
	m_effect_data_storage_index(0),
	m_max_effect_data_storage_index((total_size - offsetof(s_platform_sound_dsp_effect_header, effect_data_storage)) / sizeof(dword))
{
	match_assert(THIS_FILE, 480, m_dsp_effect_header);
	match_assert(THIS_FILE, 481, (total_size-offsetof(s_platform_sound_dsp_effect_header, effect_data_storage))%sizeof(dword)==0);
}

s_platform_sound_effect_data *c_platform_sound_dsp_effect_iterator::get_sound_effect_data() const
{
	match_assert(THIS_FILE, 486, m_effect_data_storage_index<m_max_effect_data_storage_index);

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
	match_assert(THIS_FILE, 502, m_effect_data_storage_index<=m_max_effect_data_storage_index);
}

bool c_platform_sound_dsp_effect_iterator::done() const
{
	return m_effect_data_storage_index >= m_max_effect_data_storage_index;
}

void platform_sound_effect_dump_effect_data(s_platform_sound_effect_template const *sfx_template, s_platform_sound_effect_definition const *platform_sound_effect, s_platform_sound_effect_input_parameters const *input_parameters, e_platform_sound_effect_speaker_type speaker, s_platform_sound_effect_data *dsp_effect_data);

inline ENUM_PREFIX_INCREMENT(e_platform_sound_effect_speaker_type)

void platform_sound_effect_build_effect(s_platform_sound_effect_collection const *platform_sound_effect_collection, s_platform_sound_effect_template_collection const *platform_sound_effect_template, s_platform_sound_effect_input_parameters const *submit_parameters, s_platform_sound_effect_hardware_format_storage *effect_storage, long *out_effect_size)
{
	match_assert(THIS_FILE, 180, platform_sound_effect_collection);
	match_assert(THIS_FILE, 181, platform_sound_effect_template);
	match_assert(THIS_FILE, 182, submit_parameters);
	match_assert(THIS_FILE, 183, effect_storage);
	match_assert(THIS_FILE, 184, out_effect_size);
	match_assert(THIS_FILE, 186, (long)count_bits(platform_sound_effect_collection->sound_effect_overrides.get_unsafe())==platform_sound_effect_collection->sound_effects.count);

	c_platform_sound_dsp_effect_iterator dsp_effect_iterator(&effect_storage->dsp_effect_header, sizeof(effect_storage->dsp_effect_header));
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

		e_platform_sound_effect_speaker_type speaker_begin = _platform_sound_effect_speaker_none;
		e_platform_sound_effect_speaker_type speaker_end = _platform_sound_effect_speaker_front_left;

		for (e_platform_sound_effect_speaker_type speaker = speaker_begin; speaker < speaker_end; ++speaker)
		{
			s_platform_sound_effect_data *effect_data = dsp_effect_iterator.get_sound_effect_data();

			platform_sound_effect_dump_effect_data(sfx_template, platform_sound_effect, submit_parameters, speaker, effect_data);
			*out_effect_size += dsp_effect_iterator.get_sound_effect_size();
			dsp_effect_iterator.next();
		}
	}
}

void platform_sound_effect_dump_effect_data(s_platform_sound_effect_template const *sfx_template, s_platform_sound_effect_definition const *platform_sound_effect, s_platform_sound_effect_input_parameters const *input_parameters, e_platform_sound_effect_speaker_type speaker, s_platform_sound_effect_data *dsp_effect_data)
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

			match_assert(THIS_FILE, 91, sfx_component);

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
		match_assert(THIS_FILE, 140, template_parameter_index>=0);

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

void platform_sound_postprocess_sound_impulse_definition(long definition_index, s_sound_impulse_definition *impulse_definition)
{
	match_assert(THIS_FILE, 231, !TEST_BIT(impulse_definition->valid_flags, _sound_impulse_override_voice_index_valid_bit));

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
	match_assert(THIS_FILE, 286, submit_parameters);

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

		if (sound_effect->sound_effect_template.index != NONE)
		{
			s_sound_effect_template_collection *template_definition = (s_sound_effect_template_collection *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);
			s_platform_sound_effect_template_collection *template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->platform_templates, 0, s_platform_sound_effect_template_collection);
			s_platform_sound_effect_collection *collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

			platform_sound_effect_build_effect(collection, template_collection, input_parameters, (s_platform_sound_effect_hardware_format_storage *)submit_parameters->dsp_effect_data, &submit_parameters->dsp_effect_size);
		}
	}
	else
	{
		submit_parameters->dsp_effect_size = 0;
	}
}

void platform_sound_build_global_playback_submit_parameters(long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_global_effect_submit_parameters *submit_parameters)
{
	match_assert(THIS_FILE, 387, submit_parameters);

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
	match_assert(THIS_FILE, 419, low_frequency_output);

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

				low_frequency_output->function_identifier = (long)(size_t)low_frequency_output->function;
			}
		}
	}
}
