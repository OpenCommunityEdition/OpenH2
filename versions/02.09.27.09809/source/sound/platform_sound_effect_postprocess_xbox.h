#ifndef __PLATFORM_SOUND_EFFECT_POSTPROCESS_XBOX_H__
#define __PLATFORM_SOUND_EFFECT_POSTPROCESS_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound_effect_definitions.h"

/* ---------- forward declarations */

struct s_sound_impulse_definition;

/* ---------- classes */

/* Walks over the effects in the storage that platform_sound_effect_build_effect filled. */
class c_platform_sound_dsp_effect_iterator
{
public:
	c_platform_sound_dsp_effect_iterator(s_platform_sound_dsp_effect_header const *dsp_effect_header, long total_size);

	s_platform_sound_effect_data *get_sound_effect_data() const;
	unsigned long get_sound_effect_size() const;
	void next();
	bool done() const;

private:
	s_platform_sound_dsp_effect_header const *m_dsp_effect_header;
	long m_effect_data_storage_index;
	long m_max_effect_data_storage_index;
};

/* ---------- prototypes */

void platform_sound_effect_build_effect(s_platform_sound_effect_collection const *platform_sound_effect_collection, s_platform_sound_effect_template_collection const *platform_sound_effect_template, s_platform_sound_effect_input_parameters const *submit_parameters, s_platform_sound_effect_hardware_format_storage *effect_storage, long *out_effect_size);
void platform_sound_postprocess_sound_impulse_definition(long definition_index, s_sound_impulse_definition *impulse_definition);
void platform_sound_build_playback_submit_parameters(long definition_index, long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_playback_submit_parameters *submit_parameters);
void platform_sound_build_global_playback_submit_parameters(long playback_designator, s_platform_sound_effect_input_parameters const *input_parameters, s_platform_sound_global_effect_submit_parameters *submit_parameters);
void platform_sound_build_low_frequency_output(long definition_index, long playback_designator, s_platform_sound_low_frequency_output_definition *low_frequency_output);

#ifdef TAG_BUILD
bool sound_effect_template_postprocess(long tag_index, bool for_editing);

/* builds from the template of a sound effect what the DSP gets */
void platform_sound_effect_postprocess(s_platform_sound_effect_playback *sound_effect);
#endif

#endif // __PLATFORM_SOUND_EFFECT_POSTPROCESS_XBOX_H__
