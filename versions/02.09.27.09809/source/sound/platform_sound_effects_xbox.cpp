/* ---------- headers */

#ifdef _XBOX
#include <xtl.h>
#endif
#include "cseries/cseries.h"
#ifdef _XBOX
#include "cache/physical_memory_map.h"
#include "cseries/debug_memory.h"
#include "cseries/runtime_state.h"
#endif
#include "memory/static_arrays.h"
#ifdef _XBOX
#include "networking/online/voice_xbox.h"
#endif
#include "sound/platform_sound_effects_xbox.h"
#ifdef _XBOX
#include "sound/sound_dsound_xbox.h"
#endif
#include "tag_files/string_ids.h"

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\platform_sound_effects_xbox.cpp"

#define DSP_IMAGE_SECTION_NAME "DSPImage"

/* The effects' states hold mixbins as addresses in the memory of the DSP. */
#define DSP_VP_MIXBIN_BASE_ADDRESS 0x1400
#define DSP_GP_MIXBIN_BASE_ADDRESS 0xc00
#define DSP_MIXBIN_SIZE 32

/* The scatter gather tables of the audio processor: address and entry count of each. */
#define APU_SCATTER_GATHER_ADDRESSES 0xfe802040
#define APU_SCATTER_GATHER_COUNTS 0xfe8020d4

enum
{
	k_apu_scatter_gather_table_count = 4,
	k_apu_page_size = 4096,

	k_dsp_effect_mixbin_count = 10,
	k_dsp_chorus_parameters_offset = 32,
	k_dsp_distortion_parameters_offset = 28
};

enum
{
	/* Which effects get a voice of their own, one that is 3d, and one that sounds can be routed to. */
	k_dsp_effect_voice_mask = FLAG(GraphDistortion_MonoDistortion),
	k_dsp_effect_3d_voice_mask = 0,
	k_dsp_effect_input_voice_mask = 0
};

/* ---------- types */

#ifndef _XBOX
/* the effect types of the Xbox's DirectSound that the code names */
typedef enum _DSFX_EFFECT_TYPE
{
	DSFX_EFFECT_TYPE_DISTORTION = 4,
	DSFX_EFFECT_TYPE_IIR2 = 10
} DSFX_EFFECT_TYPE;
#endif

struct s_scatter_gather_entry
{
	unsigned long physical_address;
	unsigned long control;
};

/* The start of every effect's state, see dsstdfx.h. Input mixbins come before output mixbins. */
struct s_dsp_effect_state
{
	unsigned long scratch_offset;
	unsigned long scratch_length;
	unsigned long y_memory_offset;
	unsigned long y_memory_length;
	unsigned long flags;
	unsigned long mixbin_addresses[k_dsp_effect_mixbin_count];
};

struct s_dsp_chorus_parameters
{
	unsigned long values[2];
};

struct s_dsp_distortion_parameters
{
	unsigned long values[11];
};

#ifdef _XBOX

struct s_dsp_effect_voice_definition
{
	long dsp_effect_index;
	long mixbin_index;
};

struct s_dsound_effects_globals_definition
{
	DSEFFECTIMAGEDESC *dsp_effects_image;
	short effect_voice_indices[DSP_IMAGE_FX_COUNT];
	c_flags_no_init<long, unsigned short, DSP_IMAGE_FX_COUNT> used_effects;
	c_flags_no_init<long, unsigned short, DSP_IMAGE_FX_COUNT> last_used_effects;
	s_dsp_chorus_parameters default_front_left_chorus;
	s_dsp_chorus_parameters default_front_right_chorus;
	s_dsp_chorus_parameters default_back_left_chorus;
	s_dsp_chorus_parameters default_back_right_chorus;
};

/* ---------- globals */

s_dsound_effects_globals_definition *g_dsound_effects_globals = NULL;

static s_dsp_effect_voice_definition const k_dsp_effect_voices[] =
{
	{ GraphDistortion_MonoDistortion, 1 },
	{ GraphVoice_Voice_0, 1 },
	{ GraphVoice_Voice_1, 1 },
	{ GraphVoice_Voice_2, 1 },
	{ GraphVoice_Voice_3, 1 }
};

/* ---------- public code */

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

void platform_sound_xbox_reset_effects(void)
{
	platform_sound_set_dsp_image_protection(true);

	IDirectSound *dsound = dsound_get();
	dsound->SetEffectData(GraphChorus_FrontLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_left_chorus, sizeof(g_dsound_effects_globals->default_front_left_chorus), DSFX_IMMEDIATE);
	dsound->SetEffectData(GraphChorus_FrontRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_right_chorus, sizeof(g_dsound_effects_globals->default_front_right_chorus), DSFX_IMMEDIATE);
	dsound->SetEffectData(GraphChorus_BackLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_left_chorus, sizeof(g_dsound_effects_globals->default_back_left_chorus), DSFX_IMMEDIATE);
	dsound->SetEffectData(GraphChorus_BackRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_right_chorus, sizeof(g_dsound_effects_globals->default_back_right_chorus), DSFX_IMMEDIATE);

	platform_sound_set_dsp_image_protection(false);

	if (g_dsound_effects_globals)
	{
		g_dsound_effects_globals->last_used_effects.clear();
		g_dsound_effects_globals->used_effects.clear();
	}
}

bool platform_sound_xbox_initialize_effects(IDirectSound *dsound)
{
	bool success = false;
	void *image_section = XLoadSection(DSP_IMAGE_SECTION_NAME);

	if (image_section)
	{
		DSEFFECTIMAGELOC image_location;

		g_dsound_effects_globals = (s_dsound_effects_globals_definition *)runtime_state_malloc("dsp effects", NULL, sizeof(*g_dsound_effects_globals));
		match_assert(THIS_FILE, 251, g_dsound_effects_globals);

		csmemset(g_dsound_effects_globals->effect_voice_indices, NONE, sizeof(g_dsound_effects_globals->effect_voice_indices));
		g_dsound_effects_globals->used_effects.clear();
		g_dsound_effects_globals->last_used_effects.clear();

		image_location.dwI3DL2ReverbIndex = GraphI3DL2_I3DL2Reverb;
		image_location.dwCrosstalkIndex = GraphXTalk_XTalk;

		system_debug_memory_internal("before g_dsound_globals->dsound_object->DownloadEffectsImage()", THIS_FILE, 267);
		HRESULT result = XAudioDownloadEffectsImage(DSP_IMAGE_SECTION_NAME, &image_location, XAUDIO_DOWNLOADFX_XBESECTION, &g_dsound_effects_globals->dsp_effects_image);
		if (FAILED(result))
		{
			dsound_error_internal(result, "could not download effects image.");
		}
		else
		{
			success = true;
		}

		XFreeSection(DSP_IMAGE_SECTION_NAME);

		if (success)
		{
			unsigned long const *table_addresses = (unsigned long const *)APU_SCATTER_GATHER_ADDRESSES;
			long const *table_counts = (long const *)APU_SCATTER_GATHER_COUNTS;

			for (long table_index = 0; table_index < k_apu_scatter_gather_table_count; table_index++)
			{
				unsigned long table_address = table_addresses[table_index];
				s_scatter_gather_entry *table = (s_scatter_gather_entry *)physical_memory_map_physical_address(table_address);

				for (long entry_index = 0; entry_index < table_counts[table_index]; entry_index++)
				{
					void *page = physical_memory_map_physical_address(table[entry_index].physical_address);
					unsigned long old_protection = XQueryMemoryProtect(page);

					if (old_protection == PAGE_READWRITE)
					{
						XPhysicalProtect(page, k_apu_page_size, PAGE_READONLY);
						unsigned long new_protection = XQueryMemoryProtect(page);
						match_assert(THIS_FILE, 305, new_protection==PAGE_READONLY);
					}
				}
			}

			if (g_dsound_effects_globals->dsp_effects_image->dwEffectCount == DSP_IMAGE_FX_COUNT)
			{
				unsigned long total_code_size = 0;
				unsigned long total_state_size = 0;
				unsigned long total_y_memory_size = 0;
				unsigned long total_scratch_size = 0;

				for (unsigned long effect_index = 0; effect_index < g_dsound_effects_globals->dsp_effects_image->dwEffectCount; effect_index++)
				{
					DSEFFECTMAP *effect_map = &g_dsound_effects_globals->dsp_effects_image->aEffectMaps[effect_index];

					total_code_size += effect_map->dwCodeSize;
					total_state_size += effect_map->dwStateSize;
					total_y_memory_size += effect_map->dwYMemorySize;
					total_scratch_size += effect_map->dwScratchSize;

					if (effect_map->dwCodeSize)
					{
						debug_track_nonheap_alloc(effect_map->lpvCodeSegment, effect_map->dwCodeSize, _debug_memory_type_normal, THIS_FILE, 331, "dsp", "effect code", csnzprintf(temporary, sizeof(temporary), "%d", effect_index));
					}
					if (effect_map->dwStateSize)
					{
						debug_track_nonheap_alloc(effect_map->lpvStateSegment, effect_map->dwStateSize, _debug_memory_type_normal, THIS_FILE, 336, "dsp", "effect state", csnzprintf(temporary, sizeof(temporary), "%d", effect_index));
					}
					if (effect_map->dwYMemorySize)
					{
						debug_track_nonheap_alloc(effect_map->lpvYMemorySegment, effect_map->dwYMemorySize, _debug_memory_type_normal, THIS_FILE, 341, "dsp", "effect Y memory", csnzprintf(temporary, sizeof(temporary), "%d", effect_index));
					}
					if (effect_map->dwScratchSize)
					{
						debug_track_nonheap_alloc(effect_map->lpvScratchSegment, effect_map->dwScratchSize, _debug_memory_type_normal, THIS_FILE, 346, "dsp", "effect scratch", csnzprintf(temporary, sizeof(temporary), "%d", effect_index));
					}
				}
			}

			dsound->GetEffectData(GraphChorus_FrontLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_left_chorus, sizeof(g_dsound_effects_globals->default_front_left_chorus));
			dsound->GetEffectData(GraphChorus_FrontRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_right_chorus, sizeof(g_dsound_effects_globals->default_front_right_chorus));
			dsound->GetEffectData(GraphChorus_BackLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_left_chorus, sizeof(g_dsound_effects_globals->default_back_left_chorus));
			dsound->GetEffectData(GraphChorus_BackRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_right_chorus, sizeof(g_dsound_effects_globals->default_back_right_chorus));
		}

		system_debug_memory_internal("after IDirectSound_DownloadEffectsImage()", THIS_FILE, 376);
	}

	return success;
}

void platform_sound_xbox_initialize_effect_voices(IDirectSound *dsound)
{
	if (g_dsound_effects_globals->dsp_effects_image->dwEffectCount == DSP_IMAGE_FX_COUNT)
	{
		for (unsigned long index = 0; index < NUMBEROF(k_dsp_effect_voices); index++)
		{
			s_dsp_effect_voice_definition const *effect_voice = &k_dsp_effect_voices[index];
			s_dsp_effect_state effect_state;

			dsound->GetEffectData(effect_voice->dsp_effect_index, 0, &effect_state, sizeof(effect_state));
			e_dsound_mixbin voice_mixbin = decode_dsp_gp_mixbin(effect_state.mixbin_addresses[effect_voice->mixbin_index]);
			if (voice_mixbin == k_dsound_mixbin_none)
			{
				voice_mixbin = decode_dsp_vp_mixbin(effect_state.mixbin_addresses[effect_voice->mixbin_index]);
			}

			if (TEST_MASK(FLAG(effect_voice->dsp_effect_index), k_dsp_effect_voice_mask) && voice_mixbin != k_dsound_mixbin_none)
			{
				short new_voice_index = dsound_xbox_allocate_effect_voice(voice_mixbin, TEST_MASK(FLAG(effect_voice->dsp_effect_index), k_dsp_effect_3d_voice_mask) ? FLAG(_effect_voice_3d_bit) : 0);
				match_assert(THIS_FILE, 417, new_voice_index!=NONE);

				if (TEST_MASK(FLAG(effect_voice->dsp_effect_index), k_dsp_effect_input_voice_mask))
				{
					g_dsound_effects_globals->effect_voice_indices[effect_voice->dsp_effect_index] = new_voice_index;
				}
			}
		}
	}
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

short platform_sound_xbox_get_voice_index_from_dsp_effect_name(string_id dsp_effect_name)
{
	short voice_index = NONE;
	long dsp_effect_index = platform_sound_effect_dsp_index_from_name(dsp_effect_name);

	if (dsp_effect_index != NONE)
	{
		match_assert(THIS_FILE, 473, IN_RANGE(dsp_effect_index, 0, DSP_IMAGE_FX_COUNT-1));

		voice_index = g_dsound_effects_globals->effect_voice_indices[dsp_effect_index];
	}

	return voice_index;
}

bool platform_sound_xbox_effect_data_valid(long dsp_effect_index, s_platform_sound_effect_data const *effect_data)
{
	match_assert(THIS_FILE, 484, IN_RANGE(dsp_effect_index, 0, DSP_IMAGE_FX_COUNT-1));
	match_assert(THIS_FILE, 485, effect_data);
	match_assert(THIS_FILE, 486, !TEST_BIT(effect_data->header.flags, _platform_sound_effect_high_level_bit));
	match_assert(THIS_FILE, 487, IN_RANGE(dsp_effect_index, 0, (long)g_dsound_effects_globals->dsp_effects_image->dwEffectCount-1));

	DSEFFECTMAP const *effect_map = &g_dsound_effects_globals->dsp_effects_image->aEffectMaps[dsp_effect_index];

	return effect_data->header.initial_offset + effect_data->header.effect_size <= effect_map->dwStateSize * sizeof(dword);
}

bool platform_sound_xbox_effect_image_difference(long dsp_effect_index, s_platform_sound_effect_data const *effect_data)
{
	match_assert(THIS_FILE, 497, IN_RANGE(dsp_effect_index, 0, DSP_IMAGE_FX_COUNT-1));
	match_assert(THIS_FILE, 498, effect_data);
	match_assert(THIS_FILE, 499, !TEST_BIT(effect_data->header.flags, _platform_sound_effect_high_level_bit));
	match_assert(THIS_FILE, 500, IN_RANGE(dsp_effect_index, 0, (long)g_dsound_effects_globals->dsp_effects_image->dwEffectCount-1));

	DSEFFECTMAP const *effect_map = &g_dsound_effects_globals->dsp_effects_image->aEffectMaps[dsp_effect_index];
	match_assert(THIS_FILE, 504, IN_RANGE(effect_data->header.initial_offset, 0, effect_map->dwStateSize*sizeof(dword)));
	match_assert(THIS_FILE, 505, effect_data->header.initial_offset+effect_data->header.effect_size<=effect_map->dwStateSize*sizeof(dword));

	return csmemcmp(effect_data->effect_state, offset_pointer(effect_map->lpvStateSegment, effect_data->header.initial_offset), effect_data->header.effect_size) != 0;
}

void platform_sound_xbox_mark_dsp_effects_used(unsigned long dsp_effect_index_flags)
{
	g_dsound_effects_globals->used_effects.set_unsafe(g_dsound_effects_globals->used_effects.get_unsafe() | dsp_effect_index_flags);
}

void platform_sound_xbox_reset_unused_dsp_effects(void)
{
	unsigned long unused_effect_flags = g_dsound_effects_globals->last_used_effects.get_unsafe() & ~g_dsound_effects_globals->used_effects.get_unsafe();
	IDirectSound *dsound = dsound_get();

	platform_sound_set_dsp_image_protection(true);

	if (TEST_BIT(unused_effect_flags, GraphChorus_FrontLeftChorus))
	{
		dsound->SetEffectData(GraphChorus_FrontLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_left_chorus, sizeof(g_dsound_effects_globals->default_front_left_chorus), DSFX_IMMEDIATE);
	}
	if (TEST_BIT(unused_effect_flags, GraphChorus_FrontRightChorus))
	{
		dsound->SetEffectData(GraphChorus_FrontRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_front_right_chorus, sizeof(g_dsound_effects_globals->default_front_right_chorus), DSFX_IMMEDIATE);
	}
	if (TEST_BIT(unused_effect_flags, GraphChorus_BackLeftChorus))
	{
		dsound->SetEffectData(GraphChorus_BackLeftChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_left_chorus, sizeof(g_dsound_effects_globals->default_back_left_chorus), DSFX_IMMEDIATE);
	}
	if (TEST_BIT(unused_effect_flags, GraphChorus_BackRightChorus))
	{
		dsound->SetEffectData(GraphChorus_BackRightChorus, k_dsp_chorus_parameters_offset, &g_dsound_effects_globals->default_back_right_chorus, sizeof(g_dsound_effects_globals->default_back_right_chorus), DSFX_IMMEDIATE);
	}

	platform_sound_set_dsp_image_protection(false);

	g_dsound_effects_globals->last_used_effects = g_dsound_effects_globals->used_effects;
	g_dsound_effects_globals->used_effects.clear();
}

DSEFFECTIMAGEDESC *platform_sound_xbox_get_effect_image(void)
{
	match_assert(THIS_FILE, 572, g_dsound_effects_globals);

	return g_dsound_effects_globals->dsp_effects_image;
}

void platform_sound_reset_dsp_image(void)
{
	void *image_section = XLoadSection(DSP_IMAGE_SECTION_NAME);

	if (image_section)
	{
		DSEFFECTIMAGELOC image_location;

		image_location.dwI3DL2ReverbIndex = GraphI3DL2_I3DL2Reverb;
		image_location.dwCrosstalkIndex = GraphXTalk_XTalk;

		voice_dispose_voice_engine();
		platform_sound_set_dsp_image_protection(true);
		HRESULT result = XAudioDownloadEffectsImage(DSP_IMAGE_SECTION_NAME, &image_location, XAUDIO_DOWNLOADFX_XBESECTION, &g_dsound_effects_globals->dsp_effects_image);
		platform_sound_set_dsp_image_protection(false);
		voice_initialize_voice_engine();
		XFreeSection(DSP_IMAGE_SECTION_NAME);
	}
}

void platform_sound_set_dsp_image_protection(bool writable)
{
	unsigned long const *table_addresses = (unsigned long const *)APU_SCATTER_GATHER_ADDRESSES;
	long const *table_counts = (long const *)APU_SCATTER_GATHER_COUNTS;
	unsigned long table_address = table_addresses[0];
	s_scatter_gather_entry *table = (s_scatter_gather_entry *)physical_memory_map_physical_address(table_address);

	for (long entry_index = 0; entry_index < table_counts[0]; entry_index++)
	{
		void *page = physical_memory_map_physical_address(table[entry_index].physical_address);
		unsigned long old_protection = XQueryMemoryProtect(page);

		if (writable && old_protection == PAGE_READONLY)
		{
			XPhysicalProtect(page, k_apu_page_size, PAGE_READWRITE);
			unsigned long new_protection = XQueryMemoryProtect(page);
			match_assert(THIS_FILE, 627, new_protection==PAGE_READWRITE);
		}
		else if (!writable && old_protection == PAGE_READWRITE)
		{
			XPhysicalProtect(page, k_apu_page_size, PAGE_READONLY);
			unsigned long new_protection = XQueryMemoryProtect(page);
			match_assert(THIS_FILE, 636, new_protection==PAGE_READONLY);
		}
	}
}

#endif // _XBOX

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

bool platform_sound_effect_supports_3d_positioning(string_id dsp_effect_name)
{
	bool result = false;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_global_chorus:
		result = true;
		break;
	}

	return result;
}

unsigned long platform_sound_effect_dsp_index_flags_from_name_and_speaker(string_id dsp_effect_name, e_platform_sound_effect_speaker_type speaker)
{
	unsigned long dsp_effect_index_flags = 0;

	if (speaker == _platform_sound_effect_speaker_none)
	{
		dsp_effect_index_flags = platform_sound_effect_dsp_index_flags_from_name(dsp_effect_name);
	}
	else if (platform_sound_effect_supports_3d_positioning(dsp_effect_name))
	{
		switch (dsp_effect_name)
		{
		case _string_id_sfx_global_chorus:
			switch (speaker)
			{
			case _platform_sound_effect_speaker_front_left:
				SET_FLAG(dsp_effect_index_flags, GraphChorus_FrontLeftChorus, true);
				break;
			case _platform_sound_effect_speaker_front_right:
				SET_FLAG(dsp_effect_index_flags, GraphChorus_FrontRightChorus, true);
				break;
			case _platform_sound_effect_speaker_back_left:
				SET_FLAG(dsp_effect_index_flags, GraphChorus_BackLeftChorus, true);
				break;
			case _platform_sound_effect_speaker_back_right:
				SET_FLAG(dsp_effect_index_flags, GraphChorus_BackRightChorus, true);
				break;
			}
			break;
		}
	}

	return dsp_effect_index_flags;
}

long platform_sound_xbox_effect_offset_from_dsp_effect_name(string_id dsp_effect_name)
{
	long offset = 0;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_mono_distortion:
		offset = k_dsp_distortion_parameters_offset;
		break;
	case _string_id_sfx_mono_chorus:
	case _string_id_sfx_front_speaker_chorus:
	case _string_id_sfx_back_speaker_chorus:
	case _string_id_sfx_global_chorus:
		offset = k_dsp_chorus_parameters_offset;
		break;
	default:
		match_vassert(THIS_FILE, 815, false, "unsupported dsp effect");
		break;
	}

	return offset;
}

long platform_sound_xbox_effect_size_from_dsp_effect_name(string_id dsp_effect_name)
{
	long size = 0;

	switch (dsp_effect_name)
	{
	case _string_id_sfx_mono_distortion:
		size = sizeof(s_dsp_distortion_parameters);
		break;
	case _string_id_sfx_mono_chorus:
	case _string_id_sfx_front_speaker_chorus:
	case _string_id_sfx_back_speaker_chorus:
	case _string_id_sfx_global_chorus:
		size = sizeof(s_dsp_chorus_parameters);
		break;
	default:
		match_vassert(THIS_FILE, 842, false, "unsupported dsp effect");
		break;
	}

	return size;
}

void platform_sound_effect_dsp_enable_debug(string_id dsp_effect_name, bool enable)
{
}

void platform_sound_effect_dsp_set_parameter(string_id dsp_effect_name, long parameter_index, real value)
{
}
