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
#include "sound/sound_manager.h"
#include "sound/sound_math.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#ifdef OPENH2_NATIVE
/* port: check effect templates against loaded sound data. */
#include "cache/cache_file_tag_blocks.h"
#endif

/* ---------- constants */

#define THIS_FILE "\\halo2\\main\\source\\sound\\platform_sound_effect_postprocess_xbox.cpp"

/* ---------- macros */

#define TAG_BLOCK_TRY_AND_GET_ELEMENT(block, index, type) \
	(IN_RANGE(index, 0, (block)->count - 1) ? TAG_BLOCK_GET_ELEMENT(block, index, type) : NULL)

/* ---------- types */

/* The iterator and DirectSound reader share this effect buffer layout. */
typedef char t_dsp_effect_header_layout[
	sizeof(s_platform_sound_dsp_effect_header) == 0x210 &&
	offsetof(s_platform_sound_dsp_effect_header, effect_data_storage) == 0x4 ? 1 : -1];

typedef char t_effect_header_layout[
	sizeof(s_platform_sound_effect_header) == 0xC &&
	offsetof(s_platform_sound_effect_header, effect_size) == 0xA ? 1 : -1];

typedef char t_effect_data_layout[
	offsetof(s_platform_sound_effect_data, effect_state) == 0xC &&
	sizeof(s_dsound_effect_high_level_definition) == 0x34 ? 1 : -1];

/* ---------- code */

inline ENUM_PREFIX_INCREMENT(e_platform_sound_effect_speaker_type)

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
		s_platform_sound_effect_component *component = TAG_BLOCK_GET_ELEMENT(&sfx_template->components, template_parameter_index, s_platform_sound_effect_component);
		real value = component->default_value;

		if (platform_sound_effect && platform_sound_effect->input_overrides.test(template_parameter_index))
		{
			s_platform_sound_effect_override_descriptor *sfx_component = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect->overrides, override_index, s_platform_sound_effect_override_descriptor);

			if (sfx_component->function_input)
			{
				s_platform_sound_effect_function_input *function_input = TAG_BLOCK_GET_ELEMENT(&platform_sound_effect->function_inputs, sfx_component->input_index, s_platform_sound_effect_function_input);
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

#ifdef OPENH2_NATIVE
/* port: the iterator advances by a whole record per speaker, in dwords. */
static bool platform_sound_effect_storage_fits(s_platform_sound_effect_template_collection const *collection)
{
	tag_block const &templates = collection->effect_templates;
	if (templates.count > k_maximum_platform_sound_effects ||
		!cache_file_tag_block_valid<s_platform_sound_effect_template>(templates))
		return false;

	long remaining = k_maximum_platform_dsp_effect_storage_dwords;
	for (long index = 0; index < templates.count; index++)
	{
		s_platform_sound_effect_template const *effect = TAG_BLOCK_GET_ELEMENT(&templates, index, s_platform_sound_effect_template);
		long count = effect->components.count;
		bool high_level = TEST_BIT(effect->effect_header.flags, _platform_sound_effect_high_level_bit);
		if (count > (high_level ? k_maximum_high_level_effect_parameters : k_maximum_platform_sound_effect_components) ||
			!cache_file_tag_block_valid<s_platform_sound_effect_component>(effect->components))
			return false;

		long bytes = effect->effect_header.effect_size;
		if (bytes % sizeof(dword) || (high_level && bytes != sizeof(s_dsound_effect_high_level_definition)) ||
			count * sizeof(dword) > (unsigned long)bytes)
			return false;
		long words = (bytes + sizeof(effect->effect_header)) / sizeof(dword);
		long speakers = platform_sound_effect_supports_3d_positioning(effect->dsp_effect_name) ? k_number_of_platform_sound_effect_speakers : 1;
		if (words > remaining / speakers)
			return false;
		remaining -= words * speakers;
	}
	return true;
}
#endif

void platform_sound_effect_build_effect(s_platform_sound_effect_collection const *platform_sound_effect_collection, s_platform_sound_effect_template_collection const *platform_sound_effect_template, s_platform_sound_effect_input_parameters const *submit_parameters, s_platform_sound_effect_hardware_format_storage *effect_storage, long *out_effect_size)
{
	match_assert(THIS_FILE, 177, platform_sound_effect_collection);
	match_assert(THIS_FILE, 178, platform_sound_effect_template);
	match_assert(THIS_FILE, 179, submit_parameters);
	match_assert(THIS_FILE, 180, effect_storage);
	match_assert(THIS_FILE, 181, out_effect_size);
#ifdef OPENH2_NATIVE
	/* port: validate the whole submission before the first speaker writes to it. */
	if (!platform_sound_effect_storage_fits(platform_sound_effect_template))
	{
		effect_storage->dsp_effect_header.effect_count = 0;
		*out_effect_size = 0;
		return;
	}
#endif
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
			s_sound_effect_template_definition *template_definition = (s_sound_effect_template_definition *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);

			if (template_definition->template_collections.count > 0)
			{
				s_platform_sound_effect_template_collection *effect_template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->template_collections, 0, s_platform_sound_effect_template_collection);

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
		s_sound_effect_template_definition *template_definition = (s_sound_effect_template_definition *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);
		s_platform_sound_effect_template_collection *template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->template_collections, 0, s_platform_sound_effect_template_collection);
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
			s_sound_effect_template_definition *template_definition = (s_sound_effect_template_definition *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);
			s_platform_sound_effect_template_collection *template_collection = TAG_BLOCK_GET_ELEMENT(&template_definition->template_collections, 0, s_platform_sound_effect_template_collection);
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
			s_sound_effect_template_definition *template_definition = (s_sound_effect_template_definition *)tag_get(SOUND_EFFECT_TEMPLATE_DEFINITION_TAG, sound_effect->sound_effect_template.index);

			if (template_definition->additional_sound_inputs.count > 0)
			{
				s_platform_sound_additional_input *additional_input = TAG_BLOCK_GET_ELEMENT(&template_definition->additional_sound_inputs, 0, s_platform_sound_additional_input);

				low_frequency_output->mixbin_index = platform_sound_xbox_get_speaker_index_from_dsp_effect_name(additional_input->dsp_effect_name);

				if (sound_effect->platform_sound_effect_collections.count > 0)
				{
					s_platform_sound_effect_collection *collection = TAG_BLOCK_GET_ELEMENT(&sound_effect->platform_sound_effect_collections, 0, s_platform_sound_effect_collection);

					if (collection->low_frequency_input.count > 0)
					{
						s_platform_sound_effect_function_input *low_frequency_input = TAG_BLOCK_GET_ELEMENT(&collection->low_frequency_input, 0, s_platform_sound_effect_function_input);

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
