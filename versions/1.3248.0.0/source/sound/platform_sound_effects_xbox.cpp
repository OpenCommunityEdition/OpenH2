#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "sound/platform_sound_effects_xbox.h"
#include "tag_files/string_ids.h"

/* The effects' states hold mixbins as addresses in the memory of the DSP. */
#define DSP_VP_MIXBIN_BASE_ADDRESS 0x1400
#define DSP_GP_MIXBIN_BASE_ADDRESS 0xc00
#define DSP_MIXBIN_SIZE 32

/* the effect types of the Xbox's DirectSound that the code names */
typedef enum _DSFX_EFFECT_TYPE
{
	DSFX_EFFECT_TYPE_DISTORTION = 4,
	DSFX_EFFECT_TYPE_IIR2 = 10
} DSFX_EFFECT_TYPE;

/* the mixbins of the Xbox's DirectSound that the code names */
enum
{
	DSMIXBIN_FXSEND_2 = 13,
	DSMIXBIN_FXSEND_3 = 14,
	DSMIXBIN_VOICE_0 = 27,
	DSMIXBIN_VOICE_1 = 28,
	DSMIXBIN_VOICE_2 = 29,
	DSMIXBIN_VOICE_3 = 30,
	DSMIXBIN_LAST = 31
};

unsigned long encode_dsp_gp_mixbin(long mixbin)
{
	return mixbin * DSP_MIXBIN_SIZE + DSP_GP_MIXBIN_BASE_ADDRESS;
}

e_dsound_mixbin decode_dsp_vp_mixbin(unsigned long mixbin_address)
{
	e_dsound_mixbin mixbin = k_dsound_mixbin_none;

	if (IN_RANGE(mixbin_address, DSP_VP_MIXBIN_BASE_ADDRESS, DSP_VP_MIXBIN_BASE_ADDRESS + DSMIXBIN_LAST * DSP_MIXBIN_SIZE))
	{
		mixbin = (e_dsound_mixbin)((mixbin_address - DSP_VP_MIXBIN_BASE_ADDRESS) / DSP_MIXBIN_SIZE);
	}

	return mixbin;
}

e_dsound_mixbin decode_dsp_gp_mixbin(unsigned long mixbin_address)
{
	e_dsound_mixbin mixbin = k_dsound_mixbin_none;

	if (IN_RANGE(mixbin_address, DSP_GP_MIXBIN_BASE_ADDRESS, DSP_GP_MIXBIN_BASE_ADDRESS + DSMIXBIN_LAST * DSP_MIXBIN_SIZE))
	{
		mixbin = (e_dsound_mixbin)((mixbin_address - DSP_GP_MIXBIN_BASE_ADDRESS) / DSP_MIXBIN_SIZE);
	}

	return mixbin;
}

short platform_sound_xbox_get_speaker_index_from_dsp_effect_name(string_id dsp_effect_name)
{
	short speaker_index = NONE;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_oscillator_input:
		speaker_index = DSMIXBIN_FXSEND_3;
		break;
	case _string_id_sfx_mono_distortion:
		speaker_index = DSMIXBIN_FXSEND_2;
		break;
	case _string_id_sfx_controller_voice_0:
		speaker_index = DSMIXBIN_VOICE_0;
		break;
	case _string_id_sfx_controller_voice_1:
		speaker_index = DSMIXBIN_VOICE_1;
		break;
	case _string_id_sfx_controller_voice_2:
		speaker_index = DSMIXBIN_VOICE_2;
		break;
	case _string_id_sfx_controller_voice_3:
		speaker_index = DSMIXBIN_VOICE_3;
		break;
	}

	return speaker_index;
}

long platform_sound_effect_dsp_index_from_name(string_id dsp_effect_name)
{
	long dsp_effect_index = NONE;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_mono_distortion:
		dsp_effect_index = GraphDistortion_MonoDistortion;
		break;
	}

	return dsp_effect_index;
}

unsigned long platform_sound_effect_dsp_index_flags_from_name(string_id dsp_effect_name)
{
	unsigned long dsp_effect_index_flags = 0;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_global_chorus:
		dsp_effect_index_flags = FLAG(GraphChorus_FrontLeftChorus) | FLAG(GraphChorus_FrontRightChorus) | FLAG(GraphChorus_BackLeftChorus) | FLAG(GraphChorus_BackRightChorus);
		break;
	case _string_id_sfx_front_speaker_chorus:
		dsp_effect_index_flags = FLAG(GraphChorus_FrontLeftChorus) | FLAG(GraphChorus_FrontRightChorus);
		break;
	case _string_id_sfx_back_speaker_chorus:
		dsp_effect_index_flags = FLAG(GraphChorus_BackLeftChorus) | FLAG(GraphChorus_BackRightChorus);
		break;
	default:
		long dsp_effect_index = platform_sound_effect_dsp_index_from_name(dsp_effect_name);
		if (dsp_effect_index != NONE)
		{
			dsp_effect_index_flags = FLAG(dsp_effect_index);
		}
		break;
	}

	return dsp_effect_index_flags;
}

DSFX_EFFECT_TYPE platform_sound_effect_dsp_type_from_name(string_id dsp_effect_name)
{
	DSFX_EFFECT_TYPE effect_type = (DSFX_EFFECT_TYPE)NONE;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_mono_distortion:
		effect_type = DSFX_EFFECT_TYPE_DISTORTION;
		break;
	case _string_id_sfx_mono_iir2:
		effect_type = DSFX_EFFECT_TYPE_IIR2;
		break;
	}

	return effect_type;
}

unsigned long platform_sound_effect_dsp_index_flags_from_name_and_speaker(string_id dsp_effect_name, e_platform_sound_effect_speaker_type speaker)
{
	unsigned long dsp_effect_index_flags = 0;

	if (speaker == _platform_sound_effect_speaker_none)
	{
		dsp_effect_index_flags = platform_sound_effect_dsp_index_flags_from_name(dsp_effect_name);
	}

	return dsp_effect_index_flags;
}
