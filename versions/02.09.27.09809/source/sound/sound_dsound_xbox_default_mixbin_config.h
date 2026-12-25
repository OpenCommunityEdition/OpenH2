#ifndef __SOUND_DSOUND_XBOX_DEFAULT_MIXBIN_CONFIG_H__
#define __SOUND_DSOUND_XBOX_DEFAULT_MIXBIN_CONFIG_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/sound_dsound_xbox_mixbin_config.h"

/* ---------- classes */

class c_default_dsound_mixbin_config : public c_dsound_mixbin_config
{
public:
	virtual void initialize(s_dsound_sound_mix_config const *sound_mix_config, s_dsound_speaker_config const *speaker_config, bool supermix_enabled);
	virtual void dispose();
	virtual void set_speaker_reverb(s_speaker_reverb_definition const *speaker_reverb, bool supermix_enabled);
	virtual void setup_source_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins);
	virtual void setup_voice_mixbins(e_dsound_mixbin voice_mixbin, long channel_type, real_decibel gain_db, c_platform_sound_mixbins *mixbins);
	virtual void setup_speaker_mixbins(s_platform_sound_source_properties const *source_properties, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins);
	virtual void setup_override_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins);

private:
	void build_first_person_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins);
	void build_ambient_mixbins(s_platform_sound_source_volumes const *source_volumes, bool supermix_enabled, long channel_type, c_platform_sound_mixbins *mixbins);

	s_dsound_sound_mix_config m_sound_mix_config;
	s_dsound_speaker_config const *m_speaker_config;
};

#endif // __SOUND_DSOUND_XBOX_DEFAULT_MIXBIN_CONFIG_H__
