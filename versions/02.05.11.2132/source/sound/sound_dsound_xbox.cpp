/* ---------- headers */

#include <xtl.h>
#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "rasterizer/xbox/rasterizer_xbox_debug.h"
#include "render/old_render_debug.h"
#include "render/render.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_dsound_xbox_source.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_preferences.h"
#include "text/draw_string.h"
#include <math.h>
#include <stdarg.h>
#include <stdio.h>
#include <string.h>

/* ---------- constants */

#define THIS_FILE "\\prophets\\source\\sound\\sound_dsound_xbox.cpp"

/* The effects of the DSP image that DirectSound itself uses. */
enum
{
	GraphI3DL2_I3DL2Reverb = 3,
	GraphXTalk_XTalk
};

enum
{
	MAXIMUM_MIXBINS_PER_SOUND_CHANNEL = 8,
	k_maximum_interrupt_error_length = 256,
	k_debug_string_length = 8192
};

enum
{
	_speaker_output_peak = 0,
	_speaker_output_rms,
	k_number_of_speaker_output_types
};

enum
{
	_speaker_meter_front_left = 0,
	_speaker_meter_front_right,
	_speaker_meter_back_left,
	_speaker_meter_back_right,
	_speaker_meter_front_center,
	_speaker_meter_low_frequency,
	k_number_of_speaker_meters
};

enum
{
	k_speaker_meter_height = 40,
	k_speaker_meter_width = 5,
	k_speaker_meter_spacing = 7,
	k_full_scale_output_level = 0x7fffff,
	k_peak_output_hold_time = 10000,
	k_peak_output_fade_time = 4000
};

static real const k_underwater_direct_gain = 0.25f;

/* ---------- macros */

/* DirectSound's y axis points up. */
#define DSOUND_POINT(point) ((point).x), ((point).z), ((point).y)
#define DSOUND_VECTOR(vector) ((vector).i), ((vector).k), ((vector).j)

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(initial_memory) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(initial_memory); \
	} while (0)

#define END_TRACKING_NONHEAP_ALLOCATION(initial_memory, resource, line, type, subtype) \
	do \
	{ \
		debug_end_tracking_nonheap_allocation(initial_memory, resource, THIS_FILE, line, type, subtype, NULL); \
	} while (0)

/* ---------- types */

struct s_platform_voice_datum
{
	short unknown_00;
	bool spatialized : 1;
	bool underwater : 1;
	bool initialized : 1;
	sound_location location;
	real unknown_30;
	real occlusion;
	real obstruction;
	real minimum_distance;
	real maximum_distance;
	real outer_cone_gain;
	real inner_cone_angle;
	real outer_cone_angle;
	real reverb_damping_factor;
	real doppler_factor;
	IDirectSoundBuffer *mixin_buffer;
};

struct s_dsound_globals_definition
{
	bool initialized;
	bool supermix_enabled;
	short platform_source_count;
	short platform_voice_count;
	c_platform_source_datum platform_sources[MAXIMUM_SOUND_SOURCES];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
	s_platform_voice_datum platform_voices[MAXIMUM_SOUND_VOICES];
	platform_sound_listener_properties listener;
	sound_environment listener_environment;
	DSCAPS capabilities;
	DSEFFECTIMAGEDESC *dsp_effects_image;
	IDirectSound *dsound_object;
	long unknown_4f74;
	bool paused;
	bool synch_playback;
	real pause_gain;
	long unknown_4f80;
	unsigned long last_peak_output_time[k_number_of_speaker_output_types][k_number_of_speaker_meters];
};

/* ---------- prototypes */

static c_platform_source_datum *platform_source_get(short index);
static s_platform_voice_datum *platform_voice_get(short index);
static bool dsound_download_effects_image(void);
static void interrupt_time_error_update(void);
static bool dsound_platform_source_initialize(short source_index, short channel_type);
static void dsound_platform_waveformat_initialize(short channel_type, XBOXADPCMWAVEFORMAT *out_waveformat);
static void dsound_platform_source_dispose(short source_index);
static void __stdcall dsound_platform_source_callback(void *stream_context, void *packet_context, unsigned long status);
static bool dsound_platform_voice_initialize(short voice_index);
static void dsound_platform_voice_dispose(short voice_index);
static void dsound_platform_voice_update_I3DL2_properties(short voice_index);

/* ---------- globals */

long interrupt_result;
static char interrupt_error_string[k_maximum_interrupt_error_length + 1];
s_dsound_globals_definition *g_dsound_globals;

/* ---------- public code */

void interrupt_time_error(long *result, char const *string)
{
	if (result)
	{
		interrupt_result = *result;
	}

	if (strlen(interrupt_error_string) + strlen(string) < k_maximum_interrupt_error_length)
	{
		sprintf(interrupt_error_string + strlen(interrupt_error_string), string);
	}
}

DSEFFECTIMAGEDESC *dsound_xbox_get_effect_image(void)
{
	match_assert(THIS_FILE, 273, g_dsound_globals->dsound_object);
	match_assert(THIS_FILE, 274, g_dsound_globals->dsp_effects_image);

	return g_dsound_globals->dsp_effects_image;
}

void *dsound_get(void)
{
	return g_dsound_globals->dsound_object;
}

bool dsound_paused(void)
{
	return g_dsound_globals->paused;
}

bool platform_sound_initialize(sound_preferences const *preferences)
{
	bool success = false;
	s_system_memory_information memory_information;
	platform_sound_listener_properties listener;
	HRESULT hr;

	g_dsound_globals = (s_dsound_globals_definition *)runtime_state_malloc("dsound globals", NULL, sizeof(s_dsound_globals_definition));
	match_assert(THIS_FILE, 390, g_dsound_globals);
	csmemset(g_dsound_globals, 0, sizeof(s_dsound_globals_definition));
	g_dsound_globals->initialized = false;
	g_dsound_globals->paused = false;
	g_dsound_globals->pause_gain = 1.0f;

	match_assert(THIS_FILE, 397, preferences);

	csmemset(g_dsound_globals->last_peak_output_time, 0, sizeof(g_dsound_globals->last_peak_output_time));

	do
	{
		BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
		hr = DirectSoundCreate(NULL, &g_dsound_globals->dsound_object, NULL);
		END_TRACKING_NONHEAP_ALLOCATION(&memory_information, g_dsound_globals->dsound_object, 408, "dsound", "dsound object");
		system_debug_memory("after DirectSoundCreate()");

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not create direct sound object");
			break;
		}

		hr = g_dsound_globals->dsound_object->GetCaps(&g_dsound_globals->capabilities);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not get caps for sound card?");
			break;
		}

		hr = g_dsound_globals->dsound_object->SetDistanceFactor(3.048f, DS3D_IMMEDIATE);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not adjust distance factor");
			break;
		}

		hr = g_dsound_globals->dsound_object->SetRolloffFactor(1.0f, DS3D_IMMEDIATE);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not adjust rolloff factor");
			break;
		}

		{
			unsigned long speaker_config;

			hr = g_dsound_globals->dsound_object->GetSpeakerConfig(&speaker_config);

			if (FAILED(hr))
			{
				dsound_error_internal(hr, "could not retrieve speaker configuration");
				break;
			}

			g_dsound_globals->supermix_enabled = DSSPEAKER_BASIC(speaker_config) == DSSPEAKER_SURROUND && (DSSPEAKER_ENCODED(speaker_config) & DSSPEAKER_ENABLE_AC3);
		}

		{
			short mixbin;

			for (mixbin = DSMIXBIN_SPEAKERS_FIRST; mixbin <= DSMIXBIN_SPEAKERS_LAST; mixbin++)
			{
				g_dsound_globals->dsound_object->SetMixBinHeadroom(mixbin, 0);
			}

			for (mixbin = DSMIXBIN_3D_FIRST; mixbin <= DSMIXBIN_3D_LAST; mixbin++)
			{
				g_dsound_globals->dsound_object->SetMixBinHeadroom(mixbin, 0);
			}

			g_dsound_globals->dsound_object->SetMixBinHeadroom(DSMIXBIN_I3DL2, 0);

			for (mixbin = DSMIXBIN_FXSEND_FIRST; mixbin <= DSMIXBIN_FXSEND_LAST; mixbin++)
			{
				g_dsound_globals->dsound_object->SetMixBinHeadroom(mixbin, 0);
			}
		}

		DirectSoundUseFullHRTF();
		system_debug_memory("after DirectSoundUseFullHRTF()");

		if (!dsound_download_effects_image())
		{
			break;
		}

		csmemset(&listener, 0, sizeof(listener));
		listener.forward = *global_forward3d;
		listener.up = *global_up3d;
		listener.environment = sound_environment_get(NONE);
		platform_sound_listener_set_properties(&listener);
		system_debug_memory("after everything else");
		success = true;

		{
			short source_index = 0;
			short channel_type;
			short channel_index;
			short voice_index;

			BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);

			for (channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
			{
				g_dsound_globals->source_first_indices[channel_type] = source_index;

				for (channel_index = 0; channel_index < preferences->physical_source_counts[channel_type]; channel_index++)
				{
					g_dsound_globals->platform_source_count++;
					success = success && dsound_platform_source_initialize(source_index++, channel_type);
				}

				g_dsound_globals->source_last_indices[channel_type] = source_index - 1;
			}

			END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_source_get(0), 520, "dsound", "platform sources");

			BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);

			for (voice_index = 0; voice_index < preferences->physical_3d_voice_count; voice_index++)
			{
				g_dsound_globals->platform_voice_count++;
				success = success && dsound_platform_voice_initialize(voice_index);
			}

			END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_voice_get(0), 536, "dsound", "platform voices");
		}
	} while (false);

	if (success)
	{
		g_dsound_globals->initialized = true;
	}
	else
	{
		platform_sound_dispose();
	}

	system_debug_memory("after everything else sound related");

	return success;
}

static c_platform_source_datum *platform_source_get(short index)
{
	match_assert(THIS_FILE, 162, index>=0 && index<g_dsound_globals->platform_source_count);
	match_assert(THIS_FILE, 163, index<MAXIMUM_SOUND_SOURCES);

	return &g_dsound_globals->platform_sources[index];
}

static s_platform_voice_datum *platform_voice_get(short index)
{
	match_assert(THIS_FILE, 171, index>=0 && index<g_dsound_globals->platform_voice_count);
	match_assert(THIS_FILE, 172, index<MAXIMUM_SOUND_VOICES);

	return &g_dsound_globals->platform_voices[index];
}

static bool dsound_download_effects_image(void)
{
	bool success = false;
	void *section_data = XLoadSection("DSPImage");

	if (section_data)
	{
		DSEFFECTIMAGELOC image_location;
		HRESULT hr;

		image_location.dwI3DL2ReverbIndex = GraphI3DL2_I3DL2Reverb;
		image_location.dwCrosstalkIndex = GraphXTalk_XTalk;

		system_debug_memory("before g_dsound_globals->dsound_object->DownloadEffectsImage()");
		hr = XAudioDownloadEffectsImage("DSPImage", &image_location, XAUDIO_DOWNLOADFX_XBESECTION, &g_dsound_globals->dsp_effects_image);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not download effects image.");
		}
		else
		{
			success = true;
		}

		XFreeSection("DSPImage");

		if (success)
		{
			for (unsigned long effect_index = 0; effect_index < g_dsound_globals->dsp_effects_image->dwEffectCount; effect_index++)
			{
				DSEFFECTMAP *effect_map = &g_dsound_globals->dsp_effects_image->aEffectMaps[effect_index];

				if (effect_map->dwCodeSize)
				{
					debug_track_nonheap_alloc(effect_map->lpvCodeSegment, effect_map->dwCodeSize, _debug_memory_type_normal, THIS_FILE, 355, "dsp", "effect code", csprintf(temporary, "%d", effect_index));
				}

				if (effect_map->dwStateSize)
				{
					debug_track_nonheap_alloc(effect_map->lpvStateSegment, effect_map->dwStateSize, _debug_memory_type_normal, THIS_FILE, 360, "dsp", "effect state", csprintf(temporary, "%d", effect_index));
				}

				if (effect_map->dwYMemorySize)
				{
					debug_track_nonheap_alloc(effect_map->lpvYMemorySegment, effect_map->dwYMemorySize, _debug_memory_type_normal, THIS_FILE, 365, "dsp", "effect Y memory", csprintf(temporary, "%d", effect_index));
				}

				if (effect_map->dwScratchSize)
				{
					debug_track_nonheap_alloc(effect_map->lpvScratchSegment, effect_map->dwScratchSize, _debug_memory_type_normal, THIS_FILE, 370, "dsp", "effect scratch", csprintf(temporary, "%d", effect_index));
				}
			}
		}

		system_debug_memory("after IDirectSound_DownloadEffectsImage()");
	}

	return success;
}

void platform_sound_dispose(void)
{
	platform_sound_flush();

	if (g_dsound_globals->platform_sources)
	{
		for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			dsound_platform_source_dispose((short)source_index);
		}

		g_dsound_globals->platform_source_count = 0;
	}

	if (g_dsound_globals->platform_voices)
	{
		for (long voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
		{
			dsound_platform_voice_dispose((short)voice_index);
		}
	}

	if (g_dsound_globals->dsound_object)
	{
		g_dsound_globals->dsound_object->Release();
		g_dsound_globals->dsound_object = NULL;
	}

	g_dsound_globals->initialized = false;
}

void platform_sound_begin_scene(void)
{
	DirectSoundDoWork();
	interrupt_time_error_update();

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get((short)source_index);

		if (source->m_state == _sound_source_stopping)
		{
			source->update_stopped_status(false);
		}
	}
}

static void interrupt_time_error_update(void)
{
	if (strlen(interrupt_error_string))
	{
		dsound_error_internal(interrupt_result, interrupt_error_string);
	}

	interrupt_error_string[0] = '\0';
	interrupt_result = S_OK;
}

void platform_sound_end_scene(void)
{
	HRESULT hr = g_dsound_globals->dsound_object->CommitDeferredSettings();

	if (FAILED(hr))
	{
		dsound_error_internal(hr, "couldn't commit deferred settings.");
	}

	if ((g_dsound_globals->paused && g_dsound_globals->pause_gain != 0.0f)
		|| (!g_dsound_globals->paused && g_dsound_globals->pause_gain != 1.0f))
	{
		match_assert(THIS_FILE, 650, g_dsound_globals->pause_gain>=0 && g_dsound_globals->pause_gain<=1.f);

		if (g_dsound_globals->paused)
		{
			g_dsound_globals->pause_gain = (real)MAX(0.0, g_dsound_globals->pause_gain - 0.15);
		}
		else
		{
			g_dsound_globals->pause_gain = (real)MIN(1.0, g_dsound_globals->pause_gain + 0.15);
		}

		match_assert(THIS_FILE, 661, g_dsound_globals->pause_gain>=0 && g_dsound_globals->pause_gain<=1.f);

		if (g_dsound_globals->paused)
		{
			for (short source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				c_platform_source_datum *source = platform_source_get(source_index);

				if (source->m_state != _sound_source_idle)
				{
					source->m_stream->SetVolume(dsound_volume_from_gain(source->m_gain * g_dsound_globals->pause_gain, 0));
				}
			}
		}
	}

	for (short source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		source->fill(true);
	}

	if (g_dsound_globals->synch_playback)
	{
		g_dsound_globals->dsound_object->SynchPlayback();
		g_dsound_globals->synch_playback = false;
	}
}

void platform_sound_flush(void)
{
	for (short source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		source->flush();
	}
}

void platform_sound_set_pause(bool paused)
{
	short source_index;

	match_assert(THIS_FILE, 714, paused!=g_dsound_globals->paused);

	if (paused)
	{
		for (source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_platform_source_datum *source = platform_source_get(source_index);

			source->pause_channel();
		}
	}
	else
	{
		for (source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_platform_source_datum *source = platform_source_get(source_index);

			source->clear_channel();
		}

		DirectSoundDoWork();

		for (source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_platform_source_datum *source = platform_source_get(source_index);

			source->restart_channel();
			source->verify_channel();
		}
	}

	g_dsound_globals->paused = paused;
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	csmemset(out_platform_status, 0, sizeof(*out_platform_status));

	for (short source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		match_assert(THIS_FILE, 762, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));
		BIT_VECTOR_SET_FLAG(out_platform_status->sources_by_state[source->m_state], source_index, true);
	}

	for (short channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		out_platform_status->source_first_indices[channel_type] = g_dsound_globals->source_first_indices[channel_type];
		out_platform_status->source_last_indices[channel_type] = g_dsound_globals->source_last_indices[channel_type];
	}

	for (short voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
	{
		BIT_VECTOR_SET_FLAG(out_platform_status->available_voices, voice_index, platform_sound_voice_is_idle_async(voice_index));
	}
}

void platform_sound_synch_playback(long hardware_synch_id)
{
	for (short source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		if (source->m_hardware_synch_id == hardware_synch_id && source->m_state != _sound_source_idle)
		{
			HRESULT hr = source->m_stream->Pause(DSSTREAMPAUSE_SYNCHPLAYBACK);

			match_assert(THIS_FILE, 804, hr==S_OK);
		}
	}

	g_dsound_globals->synch_playback = true;
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
	g_dsound_globals->dsound_object->SetDopplerFactor(PIN(doppler_factor, DS3D_MINDOPPLERFACTOR, DS3D_MAXDOPPLERFACTOR), DS3D_DEFERRED);
}

static bool dsound_platform_source_initialize(short source_index, short channel_type)
{
	bool success = false;
	c_platform_source_datum *source = platform_source_get(source_index);
	DSSTREAMDESC desc;
	XBOXADPCMWAVEFORMAT waveformat;

	csmemset(&desc, 0, sizeof(desc));
	dsound_platform_waveformat_initialize(channel_type, &waveformat);
	desc.lpwfxFormat = (WAVEFORMATEX *)&waveformat;
	desc.dwFlags = 0;
	desc.dwMaxAttachedPackets = k_maximum_queued_packets;
	desc.lpfnCallback = dsound_platform_source_callback;
	desc.lpvContext = (void *)source_index;

	success = source->initialize(&desc, channel_type);

	return success;
}

static void dsound_platform_waveformat_initialize(short channel_type, XBOXADPCMWAVEFORMAT *out_waveformat)
{
	match_assert(THIS_FILE, 296, out_waveformat);

	out_waveformat->wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
	out_waveformat->wfx.wBitsPerSample = 4;
	out_waveformat->wfx.nChannels = (unsigned short)(channel_type == _sound_channel_source_stereo ? 2.0f : 1.0f);
	out_waveformat->wfx.nBlockAlign = out_waveformat->wfx.nChannels * 36;
	out_waveformat->wfx.nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
	out_waveformat->wfx.nAvgBytesPerSec = out_waveformat->wfx.nSamplesPerSec / SOUND_COMPRESSION_BLOCK_SIZE * out_waveformat->wfx.nBlockAlign;
	out_waveformat->wfx.cbSize = sizeof(out_waveformat->wSamplesPerBlock);
	out_waveformat->wSamplesPerBlock = SOUND_COMPRESSION_BLOCK_SIZE;
}

static void dsound_platform_source_dispose(short source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->dispose();
}

void platform_sound_source_queue_sound(short source_index, sound_permutation const *sound)
{
	static profile_section profile_section_sound_pssqs_commit_defer = { "sound_pssqs_commit_defer", NONE, true };
	static profile_section profile_section_sound_source_queue = { "sound_source_queue", NONE, true };

	c_platform_source_datum *source;

	match_assert(THIS_FILE, 856, !g_dsound_globals->paused);
	match_assert(THIS_FILE, 857, sound);

	source = platform_source_get(source_index);

	profile_enter(profile_section_sound_pssqs_commit_defer);

	if (source->get_state() == _sound_source_idle)
	{
		HRESULT hr = g_dsound_globals->dsound_object->CommitDeferredSettings();

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't commit deferred settings.");
		}
	}

	profile_exit(profile_section_sound_pssqs_commit_defer);

	profile_enter(profile_section_sound_source_queue);
	source->queue_sound(sound);
	profile_exit(profile_section_sound_source_queue);
}

bool platform_sound_source_verify_sounds(short source_index, sound_permutation const *sound, sound_permutation const *queued_sound)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	return source->verify_sounds(sound, queued_sound);
}

void platform_sound_source_stop(short source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->stop();
}

short platform_sound_source_get_state(short source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	return source->get_state();
}

void platform_sound_source_initialize_properties(short source_index, s_platform_sound_source_properties const *source_properties)
{
	c_platform_source_datum *source = platform_source_get(source_index);
	HRESULT hr;

	match_assert(THIS_FILE, 907, source->m_stream);

	source->m_hardware_synch_id = source_properties->hardware_synch_id;

	if (source->m_hardware_synch_id != NONE)
	{
		source->m_stream->Pause(DSSTREAMPAUSE_PAUSE);
	}
	else
	{
		source->m_stream->Pause(DSSTREAMPAUSE_RESUME);
	}

	if (source_properties->output_3d_channel_index != NONE)
	{
		s_platform_voice_datum *output_voice = platform_voice_get(source_properties->output_3d_channel_index);

		match_assert(THIS_FILE, 922, output_voice->mixin_buffer);
		hr = source->m_stream->SetOutputBuffer(output_voice->mixin_buffer);
	}
	else
	{
		hr = source->m_stream->SetOutputBuffer(NULL);
	}

	if (FAILED(hr))
	{
		dsound_error_internal(hr, "couldn't set channel output.");
	}

	source->m_properties_valid = false;
	platform_sound_source_update_properties(source_index, source_properties, false);
	source->m_properties_valid = true;
}

void platform_sound_source_update_properties(short source_index, s_platform_sound_source_properties const *source_properties, bool gain_only)
{
	static profile_section profile_section_platform_source_get_voiceprops = { "platform_source_get_voiceprops", NONE, true };
	static profile_section profile_section_platform_sound_update_mixbins = { "platform_sound_update_mixbins", NONE, true };
	static profile_section profile_section_platform_sound_set_mixbins = { "platform_sound_set_mixbins", NONE, true };

	DSVOICEPROPS props;
	c_platform_source_datum *source = platform_source_get(source_index);
	real output_gain;
	HRESULT result;

	profile_enter(profile_section_platform_source_get_voiceprops);
	source->m_stream->GetVoiceProperties(&props);
	profile_exit(profile_section_platform_source_get_voiceprops);

	match_assert(THIS_FILE, 957, source_properties->gain>=0.f && source_properties->gain<=1.f);
	match_assert(THIS_FILE, 958, g_dsound_globals->pause_gain>=0 && g_dsound_globals->pause_gain<=1.f);
	match_assert(THIS_FILE, 959, source->m_stream);

	output_gain = source_properties->gain * g_dsound_globals->pause_gain;

	if (!source->m_properties_valid || !_realcmp(output_gain, source->m_gain, 0.001f) || !g_dsound_globals->initialized)
	{
		result = source->m_stream->SetVolume(dsound_volume_from_gain(output_gain, 0));

		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set channel volume.");
		}

		source->m_gain = output_gain;
	}

	profile_enter(profile_section_platform_sound_update_mixbins);

	if (!source->m_properties_valid
		|| !_realcmp(source_properties->first_person_gain, source->m_first_person_gain, 0.001f)
		|| !_realcmp(source_properties->reverb_damping_factor, source->m_reverb_damping_factor, 0.001f)
		|| (source_properties->output_3d_channel_index != NONE && !_realcmp(source_properties->output_3d_gain, source->m_output_3d_gain, 0.001f)))
	{
		DSMIXBINVOLUMEPAIR mixbin_volumes[MAXIMUM_MIXBINS_PER_SOUND_CHANNEL];
		DSMIXBINS mixbins;

		mixbins.dwMixBinCount = 0;
		mixbins.lpMixBinVolumePairs = mixbin_volumes;

		if (!TEST_FLAG(source_properties->flags, _platform_sound_source_suppress_default_output_bit))
		{
			real first_person_gain = source_properties->first_person_gain;

			source->m_first_person_gain = first_person_gain;
			source->m_reverb_damping_factor = source_properties->reverb_damping_factor;

			switch (source->m_channel_type)
			{
				case _sound_channel_source_stereo:
				{
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_FXSEND_0;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(first_person_gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_FXSEND_1;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(first_person_gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_I3DL2;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain((1.0f - source_properties->reverb_damping_factor) * first_person_gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_I3DL2;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain((1.0f - source_properties->reverb_damping_factor) * first_person_gain, 0);
					mixbins.dwMixBinCount++;
					break;
				}
				case _sound_channel_source_mono:
				{
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_FXSEND_0;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(0.5f * first_person_gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_FXSEND_1;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(0.5f * first_person_gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_I3DL2;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain((1.0f - source_properties->reverb_damping_factor) * first_person_gain, 0);
					mixbins.dwMixBinCount++;
					break;
				}
				default:
				{
					match_warn(THIS_FILE, 1047, false);
					break;
				}
			}
		}

		if (source_properties->output_3d_channel_index != NONE)
		{
			real gain = source_properties->output_3d_gain;
			s_platform_voice_datum *output_voice;

			source->m_output_3d_gain = source_properties->output_3d_gain;

			switch (source->m_channel_type)
			{
				case _sound_channel_source_stereo:
				{
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_SUBMIX;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins.dwMixBinCount++;
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_SUBMIX;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins.dwMixBinCount++;
					break;
				}
				case _sound_channel_source_mono:
				{
					mixbin_volumes[mixbins.dwMixBinCount].dwMixBin = DSMIXBIN_SUBMIX;
					mixbin_volumes[mixbins.dwMixBinCount].lVolume = dsound_volume_from_gain(gain, 0);
					mixbins.dwMixBinCount++;
					break;
				}
			}

			output_voice = platform_voice_get(source_properties->output_3d_channel_index);
			match_assert(THIS_FILE, 1079, output_voice->mixin_buffer);
			output_voice->mixin_buffer->SetDopplerFactor(gain * output_voice->doppler_factor, DS3D_DEFERRED);
		}

		{
			long mixbins_left = MAXIMUM_MIXBINS_PER_SOUND_CHANNEL - mixbins.dwMixBinCount;

			platform_sound_xbox_build_mixbins(g_dsound_globals->supermix_enabled, source_properties->output_effect, source->m_channel_type, 1.0f, &mixbin_volumes[mixbins.dwMixBinCount], &mixbins_left);
			mixbins.dwMixBinCount += mixbins_left;
		}

		if (mixbins.dwMixBinCount > 0)
		{
			match_assert(THIS_FILE, 1100, mixbins.dwMixBinCount <= MAXIMUM_MIXBINS_PER_SOUND_CHANNEL);

			profile_enter(profile_section_platform_sound_set_mixbins);
			source->m_stream->SetMixBins(&mixbins);
			profile_exit(profile_section_platform_sound_set_mixbins);
		}
	}

	profile_exit(profile_section_platform_sound_update_mixbins);

	if (!source->m_properties_valid || !gain_only)
	{
		if (!source->m_properties_valid || !_realcmp(source_properties->pitch, source->m_pitch, 0.001f) || !g_dsound_globals->initialized)
		{
			long samples_per_second = sound_samples_per_second(_sound_sample_rate_44k);

			result = source->m_stream->SetFrequency(dsound_frequency_from_pitch(samples_per_second, source_properties->pitch));

			if (FAILED(result))
			{
				dsound_error_internal(result, "couldn't set channel pitch.");
			}

			source->m_pitch = source_properties->pitch;
		}
	}
}

static void __stdcall dsound_platform_source_callback(void *stream_context, void *packet_context, unsigned long status)
{
	short source_index = (short)stream_context;

	if (source_index >= 0 && source_index < g_dsound_globals->platform_source_count)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		source->completion_callback(packet_context, status, g_dsound_globals->paused);
	}
	else
	{
		error(_error_silent, "callback invoked on an invalid channel (%d).", source_index);
	}
}

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
	HRESULT result;

	if (!(_realcmp(properties->position.x, g_dsound_globals->listener.position.x, 0.05f)
		&& _realcmp(properties->position.y, g_dsound_globals->listener.position.y, 0.05f)
		&& _realcmp(properties->position.z, g_dsound_globals->listener.position.z, 0.05f)
		&& g_dsound_globals->initialized))
	{
		result = g_dsound_globals->dsound_object->SetPosition(DSOUND_POINT(properties->position), DS3D_DEFERRED);

		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set listener position.");
		}

		g_dsound_globals->listener.position = properties->position;
	}

	if (!(_realcmp(properties->forward.i, g_dsound_globals->listener.forward.i, 0.05f)
		&& _realcmp(properties->forward.j, g_dsound_globals->listener.forward.j, 0.05f)
		&& _realcmp(properties->forward.k, g_dsound_globals->listener.forward.k, 0.05f)
		&& _realcmp(properties->up.i, g_dsound_globals->listener.up.i, 0.05f)
		&& _realcmp(properties->up.j, g_dsound_globals->listener.up.j, 0.05f)
		&& _realcmp(properties->up.k, g_dsound_globals->listener.up.k, 0.05f)
		&& g_dsound_globals->initialized))
	{
		result = g_dsound_globals->dsound_object->SetOrientation(DSOUND_VECTOR(properties->forward), DSOUND_VECTOR(properties->up), DS3D_DEFERRED);

		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set listener orientation.");
		}

		g_dsound_globals->listener.forward = properties->forward;
		g_dsound_globals->listener.up = properties->up;
	}

	if (!(_realcmp(properties->translational_velocity.i, g_dsound_globals->listener.translational_velocity.i, 0.01f)
		&& _realcmp(properties->translational_velocity.j, g_dsound_globals->listener.translational_velocity.j, 0.01f)
		&& _realcmp(properties->translational_velocity.k, g_dsound_globals->listener.translational_velocity.k, 0.01f)
		&& g_dsound_globals->initialized))
	{
		result = g_dsound_globals->dsound_object->SetVelocity(DSOUND_VECTOR(properties->translational_velocity), DS3D_DEFERRED);

		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set listener velocity.");
		}

		g_dsound_globals->listener.translational_velocity = properties->translational_velocity;
	}

	if (csmemcmp(properties->environment, &g_dsound_globals->listener_environment, sizeof(sound_environment)) || !g_dsound_globals->initialized)
	{
		sound_environment const *environment = properties->environment;
		DSI3DL2LISTENER listener;

		g_dsound_globals->listener_environment = *environment;

		listener.lRoom = dsound_volume_from_gain(sound_global_room_gain * environment->room_intensity, 0);
		listener.lRoomHF = dsound_volume_from_gain(sound_global_room_gain * environment->room_intensity_hf, 0);
		listener.flRoomRolloffFactor = environment->room_rolloff_factor;
		listener.flDecayTime = environment->decay_time;
		listener.flDecayHFRatio = environment->decay_hf_ratio;
		listener.lReflections = dsound_volume_from_gain(sound_global_room_gain * environment->reflections_intensity, 1000);
		listener.flReflectionsDelay = environment->reflections_delay;
		listener.lReverb = dsound_volume_from_gain(sound_global_room_gain * environment->reverb_intensity, 2000);
		listener.flReverbDelay = environment->reverb_delay;
		listener.flDiffusion = 100.0f * environment->diffusion;
		listener.flDensity = 100.0f * environment->density;
		listener.flHFReference = environment->hf_reference;
		g_dsound_globals->dsound_object->SetI3DL2Listener(&listener, DS3D_DEFERRED);
	}
}

static bool dsound_platform_voice_initialize(short voice_index)
{
	bool success = false;
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	DSBUFFERDESC buffer_description;
	HRESULT result;

	csmemset(&buffer_description, 0, sizeof(buffer_description));
	buffer_description.dwSize = sizeof(buffer_description);
	buffer_description.dwFlags = DSBCAPS_MIXIN | DSBCAPS_CTRL3D;
	result = g_dsound_globals->dsound_object->CreateSoundBuffer(&buffer_description, &voice->mixin_buffer, NULL);

	if (SUCCEEDED(result))
	{
		DSMIXBINS mixbins;
		DSMIXBINVOLUMEPAIR mixbin_volumes[] =
		{
			{ DSMIXBIN_3D_FRONT_LEFT, DSBVOLUME_MAX },
			{ DSMIXBIN_3D_BACK_LEFT, DSBVOLUME_MAX },
			{ DSMIXBIN_3D_FRONT_RIGHT, DSBVOLUME_MAX },
			{ DSMIXBIN_3D_BACK_RIGHT, DSBVOLUME_MAX },
			{ DSMIXBIN_FRONT_CENTER, DSBVOLUME_MAX },
			{ DSMIXBIN_I3DL2, DSBVOLUME_MAX }
		};

		mixbins.lpMixBinVolumePairs = mixbin_volumes;
		mixbins.dwMixBinCount = NUMBEROF(mixbin_volumes);
		voice->mixin_buffer->SetMixBins(&mixbins);
		success = true;
	}
	else
	{
		dsound_error_internal(result, "couldn't create sound stream.");
	}

	return success;
}

static void dsound_platform_voice_dispose(short voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);

	if (voice->mixin_buffer)
	{
		voice->mixin_buffer->Release();
		voice->mixin_buffer = NULL;
	}
}

bool platform_sound_voice_is_idle_async(short voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	unsigned long status;

	match_assert(THIS_FILE, 1299, voice->mixin_buffer);

	voice->mixin_buffer->GetStatus(&status);

	return !(status & DSBSTATUS_PLAYING);
}

void platform_sound_voice_set_location(short voice_index, bool spatialized, sound_location const *location, real occlusion, real obstruction, bool underwater)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	bool mode_changed = false;
	HRESULT hr;

	match_assert(THIS_FILE, 1325, voice->mixin_buffer);

	if (!(voice->initialized && voice->spatialized == spatialized && g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetMode(spatialized ? DS3DMODE_NORMAL : DS3DMODE_HEADRELATIVE, DS3D_DEFERRED);
		voice->spatialized = spatialized;
		mode_changed = true;

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel spatialization.");
		}
	}

	if (!(voice->initialized
		&& _realcmp(location->position.x, voice->location.position.x, 0.05f)
		&& _realcmp(location->position.y, voice->location.position.y, 0.05f)
		&& _realcmp(location->position.z, voice->location.position.z, 0.05f)
		&& g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetPosition(DSOUND_POINT(location->position), DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel position.");
		}

		voice->location.position = location->position;
	}

	if (!(voice->initialized
		&& _realcmp(location->forward.i, voice->location.forward.i, 0.05f)
		&& _realcmp(location->forward.j, voice->location.forward.j, 0.05f)
		&& _realcmp(location->forward.k, voice->location.forward.k, 0.05f)
		&& g_dsound_globals->initialized))
	{
		match_assert(THIS_FILE, 1354, magnitude_squared3d(&location->forward)>0.125f);
		hr = voice->mixin_buffer->SetConeOrientation(DSOUND_VECTOR(location->forward), DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel orientation.");
		}

		voice->location.forward = location->forward;
	}

	if (!(voice->initialized
		&& _realcmp(location->translational_velocity.i, voice->location.translational_velocity.i, 0.01f)
		&& _realcmp(location->translational_velocity.j, voice->location.translational_velocity.j, 0.01f)
		&& _realcmp(location->translational_velocity.k, voice->location.translational_velocity.k, 0.01f)
		&& g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetVelocity(DSOUND_VECTOR(location->translational_velocity), DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel velocity.");
		}

		voice->location.translational_velocity = location->translational_velocity;
	}

	if (!(voice->initialized
		&& _realcmp(occlusion, voice->occlusion, 0.001f)
		&& _realcmp(obstruction, voice->obstruction, 0.001f)
		&& voice->underwater == underwater
		&& !mode_changed
		&& g_dsound_globals->initialized))
	{
		voice->occlusion = occlusion;
		voice->obstruction = obstruction;
		voice->underwater = underwater;
		dsound_platform_voice_update_I3DL2_properties(voice_index);
	}

	voice->initialized = true;
}

void platform_sound_voice_initialize_properties(short voice_index, s_platform_sound_voice_properties const *voice_properties)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	HRESULT hr;

	voice->initialized = false;

	if (!(voice->initialized && _realcmp(voice_properties->maximum_distance, voice->maximum_distance, 0.05f) && g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetMaxDistance(voice_properties->maximum_distance, DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel max distance.");
		}

		voice->maximum_distance = voice_properties->maximum_distance;
	}

	if (!(voice->initialized && _realcmp(voice_properties->minimum_distance, voice->minimum_distance, 0.05f) && g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetMinDistance(voice_properties->minimum_distance, DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel min distance.");
		}

		voice->minimum_distance = voice_properties->minimum_distance;
	}

	if (!(voice->initialized
		&& _realcmp(voice_properties->inner_cone_angle, voice->inner_cone_angle, 2.0f * _pi / 180.0f)
		&& _realcmp(voice_properties->outer_cone_angle, voice->outer_cone_angle, 2.0f * _pi / 180.0f)
		&& g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetConeAngles(dsound_angle_from_angle(voice_properties->inner_cone_angle), dsound_angle_from_angle(voice_properties->outer_cone_angle), DS3D_IMMEDIATE);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel cone angles.");
		}

		voice->inner_cone_angle = voice_properties->inner_cone_angle;
		voice->outer_cone_angle = voice_properties->outer_cone_angle;
	}

	if (!(voice->initialized && _realcmp(voice_properties->outer_cone_gain, voice->outer_cone_gain, 0.001f) && g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetConeOutsideVolume(dsound_volume_from_gain(voice_properties->outer_cone_gain, 0), DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel cone volume.");
		}

		voice->outer_cone_gain = voice_properties->outer_cone_gain;
	}

	if (!(voice->initialized && _realcmp(voice_properties->reverb_damping_factor, voice->reverb_damping_factor, 0.001f) && g_dsound_globals->initialized))
	{
		voice->reverb_damping_factor = voice_properties->reverb_damping_factor;
		dsound_platform_voice_update_I3DL2_properties(voice_index);
	}

	if (!(voice->initialized && _realcmp(voice_properties->doppler_factor, voice->doppler_factor, 0.001f) && g_dsound_globals->initialized))
	{
		hr = voice->mixin_buffer->SetDopplerFactor(voice_properties->doppler_factor, DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel doppler factor.");
		}

		voice->doppler_factor = voice_properties->doppler_factor;
	}
}

static void dsound_platform_voice_update_I3DL2_properties(short voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	DSI3DL2BUFFER properties;

	csmemset(&properties, 0, sizeof(properties));
	properties.lDirect = 0;
	properties.lDirectHF = 0;
	properties.flRoomRolloffFactor = 0.0f;
	properties.Obstruction.flLFRatio = 0.0f;
	properties.Occlusion.flLFRatio = 0.25f;

	if (voice->spatialized)
	{
		real room_gain = 1.0f - voice->reverb_damping_factor;

		if (voice->underwater)
		{
			properties.lDirectHF = dsound_volume_from_gain(k_underwater_direct_gain, 0);
			properties.lDirect = dsound_volume_from_gain(k_underwater_direct_gain, 0);
		}

		properties.lRoom = dsound_volume_from_gain(room_gain, 0);
		properties.lRoomHF = properties.lRoom;
		properties.Obstruction.lHFLevel = dsound_obstruction_from_obstruction(voice->obstruction);
		properties.Occlusion.lHFLevel = dsound_occlusion_from_occlusion(voice->occlusion);
	}
	else
	{
		properties.lRoom = DSBVOLUME_MIN;
		properties.lRoomHF = DSBVOLUME_MIN;
		properties.Obstruction.lHFLevel = 0;
		properties.Occlusion.lHFLevel = 0;
	}

	voice->mixin_buffer->SetI3DL2Source(&properties, DS3D_DEFERRED);
}

void dsound_error_internal(long error_code, char *format)
{
	char temporary[4096];
	char const *error_string = "<unknown error>";
	va_list arglist;

	va_start(arglist, format);
	vsprintf(temporary, format, arglist);
	va_end(arglist);

	switch (error_code)
	{
		case DSERR_CONTROLUNAVAIL:
			error_string = "DSERR_CONTROLUNAVAIL";
			break;
		case DSERR_INVALIDCALL:
			error_string = "DSERR_INVALIDCALL";
			break;
		case DSERR_GENERIC:
			error_string = "DSERR_GENERIC";
			break;
		case DSERR_OUTOFMEMORY:
			error_string = "DSERR_OUTOFMEMORY";
			break;
		case DSERR_UNSUPPORTED:
			error_string = "DSERR_UNSUPPORTED";
			break;
		case DSERR_NODRIVER:
			error_string = "DSERR_NODRIVER";
			break;
		case DSERR_NOAGGREGATION:
			error_string = "DSERR_NOAGGREGATION";
			break;
	}

	error(_error_silent, "DirectSound:  '%s' (%s#%d)", temporary, error_string);
}

void platform_sound_debug_render(void)
{
	if (g_dsound_globals->initialized)
	{
		if (debug_sound_channels)
		{
			char string[k_debug_string_length];
			short tab_stops[] = { 320 };
			DSCAPS caps;

			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));
			string[0] = '\0';

			g_dsound_globals->dsound_object->GetCaps(&caps);
			sprintf(string + strlen(string), "Free 2d voices: %d|n", caps.dwFree2DBuffers);
			sprintf(string + strlen(string), "Free 3d voices: %d|n", caps.dwFree3DBuffers);
			sprintf(string + strlen(string), "Sound memory: %d|n", caps.dwMemoryAllocated);

			{
				short active_channel_count = 0;
				short source_index;

				for (source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
				{
					c_platform_source_datum *source = platform_source_get(source_index);

					if (source->m_state != _sound_source_idle || source->m_queued_packet_count)
					{
						DSVOICEPROPS properties;

						source->m_stream->GetVoiceProperties(&properties);
						active_channel_count++;

						sprintf(string + strlen(string), "s%d: %1.2f %1.2f %s:%d(%s:%d)",
							source_index,
							source->m_gain,
							source->m_pitch,
							source->m_sound ? source->m_sound->name : "",
							source->m_sound ? source->m_sound->next_permutation_index : NONE,
							source->m_queued_sound ? source->m_queued_sound->name : "",
							source->m_queued_sound ? source->m_queued_sound->next_permutation_index : NONE);
						sprintf(string + strlen(string), "|t");

						if (active_channel_count & 1)
						{
							sprintf(string + strlen(string), "|n");
						}
					}
				}

				if (!(active_channel_count & 1))
				{
					sprintf(string + strlen(string), "|n");
				}
			}

			{
				short active_voice_count = 0;
				short voice_index;

				for (voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
				{
					s_platform_voice_datum *voice = platform_voice_get(voice_index);

					if (!platform_sound_voice_is_idle_async(voice_index))
					{
						active_voice_count++;
						sprintf(string + strlen(string), "v%d: %1.2f b:%1.2f c:%1.2f", voice_index, voice->unknown_30, voice->obstruction, voice->occlusion);
						sprintf(string + strlen(string), "|t");

						if (active_voice_count & 1)
						{
							sprintf(string + strlen(string), "|n");
						}
					}
				}
			}

			OLD_render_debug_string(string);
		}

		if (debug_speaker_output_peak || debug_speaker_output_rms)
		{
			long x_offsets[k_number_of_speaker_meters];
			long y_offsets[k_number_of_speaker_meters];
			DSOUTPUTLEVELS speaker_output_levels;
			unsigned long peak_levels[k_number_of_speaker_meters];
			unsigned long rms_levels[k_number_of_speaker_meters];
			unsigned long *level_sources[k_number_of_speaker_output_types];
			unsigned long show_flags;
			unsigned long time;
			long output_type;

			x_offsets[_speaker_meter_front_left] = 0;
			x_offsets[_speaker_meter_front_right] = render.camera.window_bounds.x1 - render.camera.window_bounds.x0 - k_speaker_meter_spacing;
			x_offsets[_speaker_meter_back_left] = 0;
			x_offsets[_speaker_meter_back_right] = render.camera.window_bounds.x1 - render.camera.window_bounds.x0 - k_speaker_meter_spacing;
			x_offsets[_speaker_meter_front_center] = (render.camera.window_bounds.x1 - render.camera.window_bounds.x0) / 2 - 12;
			x_offsets[_speaker_meter_low_frequency] = (render.camera.window_bounds.x1 - render.camera.window_bounds.x0) / 2 + 3;

			y_offsets[_speaker_meter_front_left] = 0;
			y_offsets[_speaker_meter_front_right] = 0;
			y_offsets[_speaker_meter_back_left] = render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height;
			y_offsets[_speaker_meter_back_right] = render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height;
			y_offsets[_speaker_meter_front_center] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;
			y_offsets[_speaker_meter_low_frequency] = (render.camera.window_bounds.y1 - render.camera.window_bounds.y0 - k_speaker_meter_height) / 2;

			g_dsound_globals->dsound_object->GetOutputLevels(&speaker_output_levels, FALSE);

			peak_levels[_speaker_meter_front_left] = g_dsound_globals->supermix_enabled ? speaker_output_levels.dwDigitalFrontLeftPeak : speaker_output_levels.dwAnalogLeftTotalPeak;
			peak_levels[_speaker_meter_front_right] = g_dsound_globals->supermix_enabled ? speaker_output_levels.dwDigitalFrontRightPeak : speaker_output_levels.dwAnalogRightTotalPeak;
			peak_levels[_speaker_meter_back_left] = speaker_output_levels.dwDigitalBackLeftPeak;
			peak_levels[_speaker_meter_back_right] = speaker_output_levels.dwDigitalBackRightPeak;
			peak_levels[_speaker_meter_front_center] = speaker_output_levels.dwDigitalFrontCenterPeak;
			peak_levels[_speaker_meter_low_frequency] = speaker_output_levels.dwDigitalLowFrequencyPeak;

			rms_levels[_speaker_meter_front_left] = g_dsound_globals->supermix_enabled ? speaker_output_levels.dwDigitalFrontLeftRMS : speaker_output_levels.dwAnalogLeftTotalRMS;
			rms_levels[_speaker_meter_front_right] = g_dsound_globals->supermix_enabled ? speaker_output_levels.dwDigitalFrontRightRMS : speaker_output_levels.dwAnalogRightTotalRMS;
			rms_levels[_speaker_meter_back_left] = speaker_output_levels.dwDigitalBackLeftRMS;
			rms_levels[_speaker_meter_back_right] = speaker_output_levels.dwDigitalBackRightRMS;
			rms_levels[_speaker_meter_front_center] = speaker_output_levels.dwDigitalFrontCenterRMS;
			rms_levels[_speaker_meter_low_frequency] = speaker_output_levels.dwDigitalLowFrequencyRMS;

			level_sources[_speaker_output_peak] = peak_levels;
			level_sources[_speaker_output_rms] = rms_levels;

			show_flags = 0;
			SET_FLAG(show_flags, _speaker_output_peak, debug_speaker_output_peak);
			SET_FLAG(show_flags, _speaker_output_rms, debug_speaker_output_rms);

			rasterizer_debug_immediate_begin_screenspace();

			time = system_milliseconds();

			for (output_type = 0; output_type < k_number_of_speaker_output_types; output_type++)
			{
				if (TEST_FLAG(show_flags, output_type))
				{
					for (long speaker_index = 0; speaker_index < k_number_of_speaker_meters; speaker_index++)
					{
						real gain_db = -64.0f;
						real gain = (real)level_sources[output_type][speaker_index] / (real)k_full_scale_output_level;

						if (gain > 0.0f)
						{
							gain_db = PIN(log10f(gain) * 20.0f, -64.0f, 0.0f);
						}

						real bar_level = (64.0f + gain_db) / 64.0f;
						long bar_length = (long)MIN(bar_level * k_speaker_meter_height, 20.0f);

						point2d bar_points[4] =
						{
							{
								render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height
							},
							{
								render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height
							},
							{
								render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - bar_length
							},
							{
								render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
								render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - bar_length
							}
						};
						real_rgb_color colors[4] =
						{
							{ 0.0f, 1.0f, 0.0f },
							{ 0.0f, 1.0f, 0.0f },
							{ MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f },
							{ MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f }
						};

						rasterizer_debug_immediate_quad_screenspace(bar_points, colors, NUMBEROF(bar_points));

						if (bar_level > 0.5f)
						{
							long peak_height = (long)(bar_level * k_speaker_meter_height);
							point2d peak_points[4] =
							{
								{
									render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height / 2
								},
								{
									render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height / 2
								},
								{
									render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - peak_height
								},
								{
									render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
									render.camera.window_bounds.y0 + y_offsets[speaker_index] + k_speaker_meter_height - peak_height
								}
							};
							real_rgb_color peak_colors[4] =
							{
								{ 1.0f, 1.0f, 0.0f },
								{ 1.0f, 1.0f, 0.0f },
								{ bar_level, 1.0f - bar_level, 0.0f },
								{ bar_level, 1.0f - bar_level, 0.0f }
							};

							rasterizer_debug_immediate_quad_screenspace(peak_points, peak_colors, NUMBEROF(peak_points));
						}

						{
							bool draw_peak = true;
							unsigned long elapsed_time = time - g_dsound_globals->last_peak_output_time[output_type][speaker_index];
							real_rgb_color color = *global_real_rgb_red;

							if (level_sources[output_type][speaker_index] == k_full_scale_output_level)
							{
								g_dsound_globals->last_peak_output_time[output_type][speaker_index] = time;
							}
							else if (elapsed_time <= k_peak_output_hold_time)
							{
								/* still held at full brightness */
							}
							else if (elapsed_time - k_peak_output_hold_time <= k_peak_output_fade_time)
							{
								color.red = PIN(1.0f - (real)(elapsed_time - k_peak_output_hold_time) / k_peak_output_fade_time, 0.0f, 1.0f);
							}
							else
							{
								draw_peak = false;
							}

							if (draw_peak)
							{
								point2d points[4] =
								{
									{
										render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
										render.camera.window_bounds.y0 + y_offsets[speaker_index]
									},
									{
										render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
										render.camera.window_bounds.y0 + y_offsets[speaker_index]
									},
									{
										render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing + k_speaker_meter_width,
										render.camera.window_bounds.y0 + y_offsets[speaker_index] - 2
									},
									{
										render.camera.window_bounds.x0 + x_offsets[speaker_index] + output_type * k_speaker_meter_spacing,
										render.camera.window_bounds.y0 + y_offsets[speaker_index] - 2
									}
								};

								rasterizer_debug_immediate_quad_screenspace(points, &color, 1);
							}
						}
					}
				}
			}

			rasterizer_debug_immediate_end_screenspace();
		}
	}
}
