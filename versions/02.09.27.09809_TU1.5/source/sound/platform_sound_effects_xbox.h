#ifndef __PLATFORM_SOUND_EFFECTS_XBOX_H__
#define __PLATFORM_SOUND_EFFECTS_XBOX_H__
#pragma once

/* ---------- headers */

#include "cseries/cseries.h"
#include "sound/platform_sound_effect_definitions.h"
#include <xtl.h>
#include "sound/sound_dsound.h"

/* ---------- constants */

/* The effects of the game's DSP image, the ones the code names. */
enum _DSP_IMAGE_halofx_FX_INDICES
{
	GraphDistortion_MonoDistortion = 1,
	GraphChorus_FrontLeftChorus = 4,
	GraphChorus_FrontRightChorus,
	GraphChorus_BackLeftChorus,
	GraphChorus_BackRightChorus,
	GraphSecondaryI3DL2_I3DL2Reverb = 8,
	GraphI3DL2_I3DL2Reverb = 9,
	GraphXTalk_XTalk,
	GraphVoice_Voice_0,
	GraphVoice_Voice_1,
	GraphVoice_Voice_2,
	GraphVoice_Voice_3,
	DSP_IMAGE_FX_COUNT
};

/* DirectSound's DSMIXBIN_ constants */
enum e_dsound_mixbin
{
	k_dsound_mixbin_none = -1
};

/* ---------- macros */

#define PLATFORM_SOUND_EFFECTS_XBOX_H "..\\..\\source\\sound\\platform_sound_effects_xbox.h"

/* ---------- forward declarations */

#ifndef OPENH2_NATIVE
/* port: keep the native width from platform_sound_effect_definitions.h. */
enum _DSFX_EFFECT_TYPE;
#endif
enum string_id;
struct IDirectSound;
struct _DSEFFECTIMAGEDESC;

/* ---------- classes */

/* The mixbins that a voice plays to, with their volumes. */
class c_platform_sound_mixbins
{
public:
	c_platform_sound_mixbins()
	{
		m_mixbins.dwMixBinCount = 0;
		m_mixbins.lpMixBinVolumePairs = m_mixbin_volumes;
	}

	long free_mixbins() const
	{
		return DSMIXBIN_ASSIGNMENT_MAX - m_mixbins.dwMixBinCount;
	}

	void add_mixbin_volume(unsigned long mixbin, real_decibel gain_db)
	{
		match_assert(PLATFORM_SOUND_EFFECTS_XBOX_H, 221, m_mixbins.dwMixBinCount<DSMIXBIN_ASSIGNMENT_MAX);

		m_mixbin_volumes[m_mixbins.dwMixBinCount].dwMixBin = mixbin;
		m_mixbin_volumes[m_mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain_db(gain_db, DSBVOLUME_MAX);
		m_mixbins.dwMixBinCount++;
	}

	/* Sends the voice only what differs from its current properties, if they are known. */
	template<typename t_voice>
	void submit(t_voice *voice, DSVOICEPROPS const *current_properties)
	{
		match_assert(PLATFORM_SOUND_EFFECTS_XBOX_H, 238, m_mixbins.dwMixBinCount<=DSMIXBIN_ASSIGNMENT_MAX);

		DSMIXBINVOLUMEPAIR master_mixbin_volumes[DSMIXBIN_ASSIGNMENT_MAX];
		bool submit_volumes = true;
		bool mixbins_dirty = true;
		DSMIXBINS master_mixbin = { 0, master_mixbin_volumes };
		unsigned long used_mixbins = 0;
		unsigned long changed_mixbins = 0;
		long mixbin_volumes[DSMIXBIN_COUNT];

		if (current_properties && current_properties->dwMixBinCount == m_mixbins.dwMixBinCount)
		{
			DSMIXBINVOLUMEPAIR const *current_volumes = current_properties->MixBinVolumePairs;

			mixbins_dirty = false;
			submit_volumes = false;

			for (long mixbin_index = 0, mixbin_count = current_properties->dwMixBinCount; mixbin_index < mixbin_count; mixbin_index++)
			{
				if (current_volumes[mixbin_index].dwMixBin != m_mixbin_volumes[mixbin_index].dwMixBin)
				{
					mixbins_dirty = true;
					break;
				}

				unsigned long mixbin = m_mixbin_volumes[mixbin_index].dwMixBin;
				long volume = m_mixbin_volumes[mixbin_index].lVolume;

				if (current_volumes[mixbin_index].lVolume != volume)
				{
					if (TEST_BIT(used_mixbins, mixbin)
						&& (volume != mixbin_volumes[mixbin_index] || TEST_BIT(changed_mixbins, mixbin)))
					{
						mixbins_dirty = true;
						break;
					}

					SET_BIT(changed_mixbins, mixbin, true);
					submit_volumes = true;
				}

				if (!TEST_BIT(used_mixbins, mixbin))
				{
					match_assert(PLATFORM_SOUND_EFFECTS_XBOX_H, 294, master_mixbin.dwMixBinCount<DSMIXBIN_ASSIGNMENT_MAX);

					SET_BIT(used_mixbins, mixbin, true);
					mixbin_volumes[mixbin] = volume;
					master_mixbin_volumes[master_mixbin.dwMixBinCount].lVolume = m_mixbin_volumes[mixbin_index].lVolume;
					master_mixbin_volumes[master_mixbin.dwMixBinCount].dwMixBin = mixbin;
					master_mixbin.dwMixBinCount++;
				}
			}
		}

		if (mixbins_dirty)
		{
			voice->SetMixBins(&m_mixbins);
		}
		else if (submit_volumes)
		{
			voice->SetMixBinVolumes(&master_mixbin);
		}
	}

private:
	DSMIXBINVOLUMEPAIR m_mixbin_volumes[DSMIXBIN_ASSIGNMENT_MAX];
	DSMIXBINS m_mixbins;
};

/* ---------- prototypes */

unsigned long encode_dsp_gp_mixbin(long mixbin);
e_dsound_mixbin decode_dsp_vp_mixbin(unsigned long mixbin_address);
e_dsound_mixbin decode_dsp_gp_mixbin(unsigned long mixbin_address);
void platform_sound_xbox_reset_effects(void);
bool platform_sound_xbox_initialize_effects(IDirectSound *dsound);
void platform_sound_xbox_initialize_effect_voices(IDirectSound *dsound);
short platform_sound_xbox_get_speaker_index_from_dsp_effect_name(string_id dsp_effect_name);
short platform_sound_xbox_get_voice_index_from_dsp_effect_name(string_id dsp_effect_name);
bool platform_sound_xbox_effect_data_valid(long dsp_effect_index, s_platform_sound_effect_data const *effect_data);
bool platform_sound_xbox_effect_image_difference(long dsp_effect_index, s_platform_sound_effect_data const *effect_data);
void platform_sound_xbox_mark_dsp_effects_used(unsigned long dsp_effect_index_flags);
void platform_sound_xbox_reset_unused_dsp_effects(void);
_DSEFFECTIMAGEDESC *platform_sound_xbox_get_effect_image(void);
void platform_sound_reset_dsp_image(void);
void platform_sound_set_dsp_image_protection(bool writable);
long platform_sound_effect_dsp_index_from_name(string_id dsp_effect_name);
unsigned long platform_sound_effect_dsp_index_flags_from_name(string_id dsp_effect_name);
_DSFX_EFFECT_TYPE platform_sound_effect_dsp_type_from_name(string_id dsp_effect_name);
bool platform_sound_effect_supports_3d_positioning(string_id dsp_effect_name);
unsigned long platform_sound_effect_dsp_index_flags_from_name_and_speaker(string_id dsp_effect_name, e_platform_sound_effect_speaker_type speaker);
long platform_sound_xbox_effect_offset_from_dsp_effect_name(string_id dsp_effect_name);
long platform_sound_xbox_effect_size_from_dsp_effect_name(string_id dsp_effect_name);
void platform_sound_effect_dsp_enable_debug(string_id dsp_effect_name, bool enable);
void platform_sound_effect_dsp_set_parameter(string_id dsp_effect_name, long parameter_index, real value);

/* ---------- inline code */

/* The DSP has 24 bit fixed point numbers from -1 to 1. */
inline unsigned long dsound_dsp_float_to_dword(real value)
{
	unsigned long result;

	value = PIN(value, -1.0f, 1.0f);
	if (value >= 0.0f)
	{
		result = (unsigned long)(value * 8388607.0f);
	}
	else
	{
		result = 0x1000000 - (unsigned long)(-value * 8388608.0f);
	}

	return result;
}

inline real dsound_dsp_dword_to_float(unsigned long value)
{
	real result = 0.0f;

	if (value >= 0x800000)
	{
		result = -((real)(0x1000000 - value) / 8388608.0f);
	}
	else
	{
		result = (real)value / 8388607.0f;
	}

	return result;
}

#endif // __PLATFORM_SOUND_EFFECTS_XBOX_H__
