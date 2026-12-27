/* ---------- headers */

#ifdef _XBOX

#include <xtl.h>
#include "cseries/cseries.h"
#include "cseries/profile.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_dsound_xbox_default_mixbin_config.h"
#include "sound/sound_preferences.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_dsound_xbox_default_mixbin_config.cpp"

/* ---------- globals */

static real_decibel const k_default_speaker_gain_db = k_maximum_sound_gain_db;

static profile_section profile_section_platform_sound_build_mixbins = { "platform_sound_build_mixbins", NONE, true };

/* ---------- public code */

void c_default_dsound_mixbin_config::initialize(s_dsound_sound_mix_config const *sound_mix_config, s_dsound_speaker_config const *speaker_config, bool supermix_enabled)
{
	match_assert(THIS_FILE, 38, speaker_config);

	m_speaker_config = speaker_config;
	m_sound_mix_config = *sound_mix_config;

	real_decibel first_person_front_gain_db = m_sound_mix_config.first_person_mix.front_surround_mix;
	real_decibel first_person_rear_gain_db = m_sound_mix_config.first_person_mix.rear_surround_mix;

	{
		c_platform_sound_mixbins left_supermix;

		left_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_LEFT, first_person_front_gain_db);
		if (supermix_enabled)
		{
			left_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_LEFT, first_person_rear_gain_db);
		}
		else
		{
			left_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_LEFT, k_minimum_sound_gain_db);
		}
		left_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_RIGHT, k_minimum_sound_gain_db);
		left_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_RIGHT, k_minimum_sound_gain_db);
		left_supermix.submit(m_speaker_config->speaker_voices[_dsound_speaker_voice_left], NULL);
		m_speaker_config->speaker_voices[_dsound_speaker_voice_left]->SetVolume(DSBVOLUME_MAX);
		m_speaker_config->spatialized_voices[_dsound_speaker_voice_left]->SetVolume(DSBVOLUME_HW_MIN);
	}

	{
		c_platform_sound_mixbins right_supermix;

		right_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_LEFT, k_minimum_sound_gain_db);
		right_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_LEFT, k_minimum_sound_gain_db);
		right_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_RIGHT, first_person_front_gain_db);
		if (supermix_enabled)
		{
			right_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_RIGHT, first_person_rear_gain_db);
		}
		else
		{
			right_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_RIGHT, k_minimum_sound_gain_db);
		}
		right_supermix.submit(m_speaker_config->speaker_voices[_dsound_speaker_voice_right], NULL);
		m_speaker_config->speaker_voices[_dsound_speaker_voice_right]->SetVolume(DSBVOLUME_MAX);
		m_speaker_config->spatialized_voices[_dsound_speaker_voice_right]->SetVolume(DSBVOLUME_HW_MIN);
	}

	{
		c_platform_sound_mixbins reverb_supermix;

		reverb_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_LEFT, k_minimum_sound_gain_db);
		reverb_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_LEFT, k_minimum_sound_gain_db);
		reverb_supermix.add_mixbin_volume(DSMIXBIN_XTLK_FRONT_RIGHT, k_minimum_sound_gain_db);
		reverb_supermix.add_mixbin_volume(DSMIXBIN_XTLK_BACK_RIGHT, k_minimum_sound_gain_db);
		reverb_supermix.add_mixbin_volume(DSMIXBIN_I3DL2, k_maximum_sound_gain_db);
		reverb_supermix.submit(m_speaker_config->spatialized_voices[_dsound_speaker_voice_reverb], NULL);
		m_speaker_config->spatialized_voices[_dsound_speaker_voice_reverb]->SetVolume(DSBVOLUME_MAX);
		m_speaker_config->speaker_voices[_dsound_speaker_voice_reverb]->SetVolume(DSBVOLUME_HW_MIN);
	}
}

void c_default_dsound_mixbin_config::dispose()
{
}

void c_default_dsound_mixbin_config::set_speaker_reverb(s_speaker_reverb_definition const *speaker_reverb, bool supermix_enabled)
{
	match_assert(THIS_FILE, 117, m_speaker_config);
	match_assert(THIS_FILE, 118, speaker_reverb);

	m_speaker_config->spatialized_voices[_dsound_speaker_voice_reverb]->SetI3DL2Source(&speaker_reverb->reverb, DS3D_DEFERRED);

	DSFILTERDESC filter;

	filter.dwMode = DSFILTER_MODE_DLS2;
	filter.dwQCoefficient = 0;
	filter.adwCoefficients[0] = dsound_frequency_to_filter_coefficient((real)speaker_reverb->filter_frequency);
	filter.adwCoefficients[1] = dsound_resonance_to_filter_coefficient(speaker_reverb->filter_gain);
	filter.adwCoefficients[2] = 0;
	filter.adwCoefficients[3] = 0;
	m_speaker_config->speaker_voices[_dsound_speaker_voice_left]->SetFilter(&filter);
	m_speaker_config->speaker_voices[_dsound_speaker_voice_right]->SetFilter(&filter);
}

void c_default_dsound_mixbin_config::build_first_person_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	if (source_volumes->flags.test(_dsound_source_volume_use_center_channel_bit))
	{
		long left_mixbin = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_LEFT : DSMIXBIN_XTLK_FRONT_LEFT;
		long right_mixbin = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_RIGHT : DSMIXBIN_XTLK_FRONT_RIGHT;
		real_decibel front_gain = supermix_enabled
			? m_sound_mix_config.global_mix.surround_center_mix.front_speaker_gain_db
			: m_sound_mix_config.global_mix.stereo_center_mix.front_speaker_gain_db;
		real_decibel center_gain = supermix_enabled
			? m_sound_mix_config.global_mix.surround_center_mix.center_speaker_gain_db
			: m_sound_mix_config.global_mix.stereo_center_mix.center_speaker_gain_db;

		mixbins->add_mixbin_volume(left_mixbin, source_volumes->first_person_gain_db + front_gain);
		mixbins->add_mixbin_volume(right_mixbin, source_volumes->first_person_gain_db + front_gain);
		setup_voice_mixbins((e_dsound_mixbin)DSMIXBIN_FRONT_CENTER, channel_type, source_volumes->first_person_gain_db + center_gain, mixbins);
		setup_voice_mixbins((e_dsound_mixbin)DSMIXBIN_I3DL2, channel_type, source_volumes->reverb_gain_db, mixbins);
	}
	else
	{
		real_decibel attenuation_db = channel_type == _sound_channel_source_stereo
			? (source_volumes->flags.test(_dsound_source_volume_ignore_stereo_headroom_bit)
				? k_maximum_sound_gain_db
				: m_sound_mix_config.global_mix.stereo_unspatialized_attenuation_db)
			: m_sound_mix_config.global_mix.mono_unspatialized_attenuation_db;

		if (!source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit))
		{
			real_decibel gain = source_volumes->first_person_gain_db;
			real_decibel reverb_send = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;
			long speaker_left_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_left];
			long speaker_right_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_right];
			long speaker_reverb_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_reverb];

			mixbins->add_mixbin_volume(speaker_left_mixbin, gain + attenuation_db + source_volumes->left_stereo_mix_db);
			mixbins->add_mixbin_volume(speaker_right_mixbin, gain + attenuation_db + source_volumes->right_stereo_mix_db);

			switch (channel_type)
			{
			case _sound_channel_source_stereo:
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, reverb_send + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, reverb_send + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
				break;

			case _sound_channel_source_mono:
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, reverb_send);
				break;

			default:
				match_vwarn(THIS_FILE, 199, false, "false");
				break;
			}
		}
		else
		{
			real_decibel gain = source_volumes->first_person_gain_db;
			real_decibel reverb_send = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;
			s_sound_surround_mix_definition const *surround_mix = &m_sound_mix_config.first_person_mix;

			if (surround_mix->front_surround_mix > k_minimum_sound_gain_db)
			{
				mixbins->add_mixbin_volume(DSMIXBIN_FRONT_LEFT, gain + attenuation_db + surround_mix->front_surround_mix + source_volumes->left_stereo_mix_db);
				mixbins->add_mixbin_volume(DSMIXBIN_FRONT_RIGHT, gain + attenuation_db + surround_mix->front_surround_mix + source_volumes->right_stereo_mix_db);
			}

			if (supermix_enabled && surround_mix->rear_surround_mix > k_minimum_sound_gain_db)
			{
				mixbins->add_mixbin_volume(DSMIXBIN_BACK_LEFT, gain + attenuation_db + surround_mix->rear_surround_mix + source_volumes->left_stereo_mix_db);
				mixbins->add_mixbin_volume(DSMIXBIN_BACK_RIGHT, gain + attenuation_db + surround_mix->rear_surround_mix + source_volumes->right_stereo_mix_db);
			}

			switch (channel_type)
			{
			case _sound_channel_source_stereo:
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + source_volumes->left_stereo_mix_db);
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + source_volumes->right_stereo_mix_db);
				break;

			case _sound_channel_source_mono:
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send);
				break;

			default:
				match_vwarn(THIS_FILE, 234, false, "false");
				break;
			}
		}
	}
}

void c_default_dsound_mixbin_config::build_ambient_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	real_decibel attenuation_db = channel_type == _sound_channel_source_stereo
		? (source_volumes->flags.test(_dsound_source_volume_ignore_stereo_headroom_bit)
			? k_maximum_sound_gain_db
			: m_sound_mix_config.global_mix.stereo_unspatialized_attenuation_db)
		: m_sound_mix_config.global_mix.mono_unspatialized_attenuation_db;
	real_decibel gain = source_volumes->first_person_gain_db;
	real_decibel reverb_send = source_volumes->reverb_gain_db;
	s_sound_surround_mix_definition const *surround_mix = &m_sound_mix_config.stereo_mix;
	long output_front_left_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_LEFT : DSMIXBIN_XTLK_FRONT_LEFT;
	long output_front_right_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_RIGHT : DSMIXBIN_XTLK_FRONT_RIGHT;
	long output_back_left_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_BACK_LEFT : DSMIXBIN_XTLK_BACK_LEFT;
	long output_back_right_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_BACK_RIGHT : DSMIXBIN_XTLK_BACK_RIGHT;

	if (surround_mix->front_surround_mix > k_minimum_sound_gain_db)
	{
		mixbins->add_mixbin_volume(output_front_left_mixbin_index, gain + attenuation_db + surround_mix->front_surround_mix + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(output_front_right_mixbin_index, gain + attenuation_db + surround_mix->front_surround_mix + source_volumes->right_stereo_mix_db);
	}

	if (supermix_enabled && surround_mix->rear_surround_mix > k_minimum_sound_gain_db)
	{
		mixbins->add_mixbin_volume(output_back_left_mixbin_index, gain + attenuation_db + surround_mix->rear_surround_mix + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(output_back_right_mixbin_index, gain + attenuation_db + surround_mix->rear_surround_mix + source_volumes->right_stereo_mix_db);
	}

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + source_volumes->right_stereo_mix_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send);
		break;

	default:
		match_vwarn(THIS_FILE, 293, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_source_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 305, m_speaker_config);

	if (source_volumes->flags.test(_dsound_source_volume_default_output_bit))
	{
		if (!source_volumes->flags.test(_dsound_source_volume_ambient_mix_bit))
		{
			build_first_person_mixbins(source_volumes, supermix_enabled, channel_type, mixbins);
		}
		else
		{
			build_ambient_mixbins(source_volumes, supermix_enabled, channel_type, mixbins);
		}
	}
}

void c_default_dsound_mixbin_config::setup_voice_mixbins(e_dsound_mixbin voice_mixbin, long channel_type, real_decibel gain_db, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 328, m_speaker_config);

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(voice_mixbin, gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		mixbins->add_mixbin_volume(voice_mixbin, gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(voice_mixbin, gain_db);
		break;

	default:
		match_vwarn(THIS_FILE, 341, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_override_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	long output_front_left_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_LEFT : DSMIXBIN_XTLK_FRONT_LEFT;
	long output_front_right_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_RIGHT : DSMIXBIN_XTLK_FRONT_RIGHT;
	long output_back_left_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_BACK_LEFT : DSMIXBIN_XTLK_BACK_LEFT;
	long output_back_right_mixbin_index = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_BACK_RIGHT : DSMIXBIN_XTLK_BACK_RIGHT;
	real_decibel reverb_send = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;

	mixbins->add_mixbin_volume(output_front_left_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_front_left]);
	mixbins->add_mixbin_volume(output_front_right_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_front_right]);
	mixbins->add_mixbin_volume(output_back_left_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_back_left]);
	mixbins->add_mixbin_volume(output_back_right_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_back_right]);

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, reverb_send);
		break;

	default:
		match_vwarn(THIS_FILE, 384, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_speaker_mixbins(s_platform_sound_source_properties const *source_properties, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 396, m_speaker_config);

	bool output = false;
	long free_mixbins = mixbins->free_mixbins();
	real_decibel gain_db = k_maximum_sound_gain_db;
	long output_front_left_mixbin_index = source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit) ? DSMIXBIN_FRONT_LEFT : DSMIXBIN_XTLK_FRONT_LEFT;
	long output_front_right_mixbin_index = source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit) ? DSMIXBIN_FRONT_RIGHT : DSMIXBIN_XTLK_FRONT_RIGHT;
	long output_back_left_mixbin_index = source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit) ? DSMIXBIN_BACK_LEFT : DSMIXBIN_XTLK_BACK_LEFT;
	long output_back_right_mixbin_index = source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit) ? DSMIXBIN_BACK_RIGHT : DSMIXBIN_XTLK_BACK_RIGHT;

	profile_enter(profile_section_platform_sound_build_mixbins);

	switch (source_properties->effect_type)
	{
	case _sound_effect_none:
		output = true;
		break;

	case _sound_output_front_speakers:
		if (free_mixbins >= 2)
		{
			mixbins->add_mixbin_volume(output_front_left_mixbin_index, gain_db);
			mixbins->add_mixbin_volume(output_front_right_mixbin_index, gain_db);
			output = true;
		}
		break;

	case _sound_output_rear_speakers:
		if (free_mixbins >= 2)
		{
			if (supermix_enabled)
			{
				mixbins->add_mixbin_volume(output_back_left_mixbin_index, gain_db);
				mixbins->add_mixbin_volume(output_back_right_mixbin_index, gain_db);
			}
			else
			{
				mixbins->add_mixbin_volume(output_front_left_mixbin_index, gain_db);
				mixbins->add_mixbin_volume(output_front_right_mixbin_index, gain_db);
			}
			output = true;
		}
		break;

	case _sound_output_center_speakers:
		if (supermix_enabled)
		{
			if (free_mixbins >= 2)
			{
				mixbins->add_mixbin_volume(DSMIXBIN_FRONT_CENTER, gain_db);
				mixbins->add_mixbin_volume(DSMIXBIN_LOW_FREQUENCY, gain_db);
				output = true;
			}
		}
		else
		{
			if (free_mixbins >= 4)
			{
				mixbins->add_mixbin_volume(output_front_left_mixbin_index, gain_db + k_half_amplitude_sound_gain_db);
				mixbins->add_mixbin_volume(output_front_left_mixbin_index, k_minimum_sound_gain_db);
				mixbins->add_mixbin_volume(output_front_right_mixbin_index, gain_db + k_half_amplitude_sound_gain_db);
				mixbins->add_mixbin_volume(output_front_right_mixbin_index, k_minimum_sound_gain_db);
				output = true;
			}
		}
		break;
	}

	if (source_properties->override_speaker_index != NONE)
	{
		match_assert(THIS_FILE, 481, IN_RANGE(source_properties->override_speaker_index, 0, k_number_of_dsound_mixbins-1));
		setup_voice_mixbins((e_dsound_mixbin)source_properties->override_speaker_index, channel_type, gain_db, mixbins);
	}

	profile_exit(profile_section_platform_sound_build_mixbins);
}

#endif // _XBOX
