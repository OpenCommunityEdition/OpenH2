#include "mcc/vista.h"

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/sound_dsound_pc_default_mixbin_config.h"
#include "sound/sound_preferences.h"

/* The file of the Xbox without the calls to its hardware. */

/* ---------- constants */

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc_default_mixbin_config.cpp"

/* ---------- globals */

static real_decibel const k_minimum_mixbin_gain_db = { -64.0f };

/* ---------- public code */

void c_default_dsound_mixbin_config::initialize(s_dsound_sound_mix_config const *sound_mix_config, s_dsound_speaker_config const *speaker_config, bool supermix_enabled)
{
}

void c_default_dsound_mixbin_config::dispose()
{
}

void c_default_dsound_mixbin_config::set_speaker_reverb(s_speaker_reverb_definition const *speaker_reverb, bool supermix_enabled)
{
}

void c_default_dsound_mixbin_config::build_first_person_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	if (source_volumes->flags.test(_dsound_source_volume_use_center_channel_bit))
	{
		long left_mixbin = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_LEFT : DSMIXBIN_XTLK_FRONT_LEFT;
		long right_mixbin = source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_FRONT_RIGHT : DSMIXBIN_XTLK_FRONT_RIGHT;
		real_decibel front_speaker_gain_db = supermix_enabled
			? m_sound_mix_config.global_mix.surround_center_mix.front_speaker_gain_db
			: m_sound_mix_config.global_mix.stereo_center_mix.front_speaker_gain_db;
		real_decibel center_speaker_gain_db = supermix_enabled
			? m_sound_mix_config.global_mix.surround_center_mix.center_speaker_gain_db
			: m_sound_mix_config.global_mix.stereo_center_mix.center_speaker_gain_db;

		mixbins->add_mixbin_volume(left_mixbin, source_volumes->first_person_gain_db + front_speaker_gain_db);
		mixbins->add_mixbin_volume(right_mixbin, source_volumes->first_person_gain_db + front_speaker_gain_db);
		setup_voice_mixbins((e_dsound_mixbin)DSMIXBIN_FRONT_CENTER, channel_type, source_volumes->first_person_gain_db + center_speaker_gain_db, mixbins);
		setup_voice_mixbins((e_dsound_mixbin)DSMIXBIN_I3DL2, channel_type, source_volumes->reverb_gain_db, mixbins);
	}
	else
	{
		real_decibel k_sound_gain_offset_db = channel_type == _sound_channel_source_stereo
			? (source_volumes->flags.test(_dsound_source_volume_ignore_stereo_headroom_bit)
				? k_maximum_sound_gain_db
				: m_sound_mix_config.global_mix.stereo_unspatialized_attenuation_db)
			: m_sound_mix_config.global_mix.mono_unspatialized_attenuation_db;

		if (!source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit))
		{
			real_decibel true_first_person_gain_db = source_volumes->first_person_gain_db;
			real_decibel true_reverb_gain_db = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;
			long speaker_left_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_left];
			long speaker_right_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_right];
			long speaker_reverb_mixbin = m_speaker_config->mixbins[_dsound_speaker_voice_reverb];

			mixbins->add_mixbin_volume(speaker_left_mixbin, true_first_person_gain_db + k_sound_gain_offset_db + source_volumes->left_stereo_mix_db);
			mixbins->add_mixbin_volume(speaker_right_mixbin, true_first_person_gain_db + k_sound_gain_offset_db + source_volumes->right_stereo_mix_db);

			switch (channel_type)
			{
			case _sound_channel_source_stereo:
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, true_reverb_gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, true_reverb_gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
				break;

			case _sound_channel_source_mono:
				mixbins->add_mixbin_volume(speaker_reverb_mixbin, true_reverb_gain_db);
				break;

			default:
				match_vwarn(THIS_FILE, 208, false, "false");
				break;
			}
		}
		else
		{
			real_decibel true_first_person_gain_db = source_volumes->first_person_gain_db;
			real_decibel true_reverb_gain_db = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;
			s_sound_surround_mix_definition const *surround_mix = &m_sound_mix_config.first_person_mix;

			if (surround_mix->front_surround_mix > k_minimum_mixbin_gain_db)
			{
				mixbins->add_mixbin_volume(DSMIXBIN_FRONT_LEFT, true_first_person_gain_db + k_sound_gain_offset_db + surround_mix->front_surround_mix + source_volumes->left_stereo_mix_db);
				mixbins->add_mixbin_volume(DSMIXBIN_FRONT_RIGHT, true_first_person_gain_db + k_sound_gain_offset_db + surround_mix->front_surround_mix + source_volumes->right_stereo_mix_db);
			}

			if (supermix_enabled && surround_mix->rear_surround_mix.to_real() > k_minimum_mixbin_gain_db.to_real())
			{
				real_decibel const mix_db = true_first_person_gain_db + k_sound_gain_offset_db;
				mixbins->add_mixbin_volume(DSMIXBIN_BACK_LEFT, real_decibel{mix_db.db + surround_mix->rear_surround_mix.db + source_volumes->left_stereo_mix_db.db});
				mixbins->add_mixbin_volume(DSMIXBIN_BACK_RIGHT, real_decibel{mix_db.db + surround_mix->rear_surround_mix.db + source_volumes->right_stereo_mix_db.db});
			}

			switch (channel_type)
			{
			case _sound_channel_source_stereo:
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + source_volumes->left_stereo_mix_db);
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + source_volumes->right_stereo_mix_db);
				break;

			case _sound_channel_source_mono:
				mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db);
				break;

			default:
				match_vwarn(THIS_FILE, 243, false, "false");
				break;
			}
		}
	}
}

void c_default_dsound_mixbin_config::build_ambient_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	real_decibel k_sound_gain_offset_db = channel_type == _sound_channel_source_stereo
		? (source_volumes->flags.test(_dsound_source_volume_ignore_stereo_headroom_bit)
			? k_maximum_sound_gain_db
			: m_sound_mix_config.global_mix.stereo_unspatialized_attenuation_db)
		: m_sound_mix_config.global_mix.mono_unspatialized_attenuation_db;
	real_decibel true_first_person_gain_db = source_volumes->first_person_gain_db;
	real_decibel true_reverb_gain_db = source_volumes->reverb_gain_db;
	s_sound_surround_mix_definition const *surround_mix = &m_sound_mix_config.stereo_mix;
	long output_front_left_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_FRONT_LEFT : DSMIXBIN_FRONT_LEFT;
	long output_front_right_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_FRONT_RIGHT : DSMIXBIN_FRONT_RIGHT;
	long output_back_left_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_BACK_LEFT : DSMIXBIN_BACK_LEFT;
	long output_back_right_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_BACK_RIGHT : DSMIXBIN_BACK_RIGHT;

	if (surround_mix->front_surround_mix > k_minimum_mixbin_gain_db)
	{
		real_decibel const mix_db = true_first_person_gain_db + k_sound_gain_offset_db;
		mixbins->add_mixbin_volume(output_front_left_mixbin_index, mix_db + surround_mix->front_surround_mix + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(output_front_right_mixbin_index, mix_db + surround_mix->front_surround_mix + source_volumes->right_stereo_mix_db);
	}

	if (supermix_enabled && surround_mix->rear_surround_mix > k_minimum_mixbin_gain_db)
	{
		mixbins->add_mixbin_volume(output_back_left_mixbin_index, true_first_person_gain_db + k_sound_gain_offset_db + surround_mix->rear_surround_mix + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(output_back_right_mixbin_index, true_first_person_gain_db + k_sound_gain_offset_db + surround_mix->rear_surround_mix + source_volumes->right_stereo_mix_db);
	}

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + source_volumes->left_stereo_mix_db);
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + source_volumes->right_stereo_mix_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db);
		break;

	default:
		match_vwarn(THIS_FILE, 302, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_source_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	match_assert(THIS_FILE, 314, m_speaker_config);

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
	match_assert(THIS_FILE, 337, m_speaker_config);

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
		match_vwarn(THIS_FILE, 350, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_override_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
	long output_front_left_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_FRONT_LEFT : DSMIXBIN_FRONT_LEFT;
	long output_front_right_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_FRONT_RIGHT : DSMIXBIN_FRONT_RIGHT;
	long output_back_left_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_BACK_LEFT : DSMIXBIN_BACK_LEFT;
	long output_back_right_mixbin_index = !source_volumes->flags.test(_dsound_source_volume_bypass_global_effects_bit) ? DSMIXBIN_XTLK_BACK_RIGHT : DSMIXBIN_BACK_RIGHT;
	real_decibel true_reverb_gain_db = source_volumes->first_person_gain_db + source_volumes->reverb_gain_db;

	mixbins->add_mixbin_volume(output_front_left_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_front_left]);
	mixbins->add_mixbin_volume(output_front_right_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_front_right]);
	mixbins->add_mixbin_volume(output_back_left_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_back_left]);
	mixbins->add_mixbin_volume(output_back_right_mixbin_index, source_volumes->override_speaker_gain_db[_platform_sound_effect_speaker_back_right]);

	switch (channel_type)
	{
	case _sound_channel_source_stereo:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db + m_sound_mix_config.global_mix.stereo_to_3d_attenuation_db);
		break;

	case _sound_channel_source_mono:
		mixbins->add_mixbin_volume(DSMIXBIN_I3DL2, true_reverb_gain_db);
		break;

	default:
		match_vwarn(THIS_FILE, 393, false, "false");
		break;
	}
}

void c_default_dsound_mixbin_config::setup_speaker_mixbins(s_platform_sound_source_properties const *source_properties, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins)
{
}
