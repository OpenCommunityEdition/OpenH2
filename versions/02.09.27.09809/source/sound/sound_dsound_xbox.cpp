/* ---------- headers */

#include "cseries/cseries.h"
#include "cache/cache_files.h"
#include "cache/physical_memory_map.h"
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_cache_file_definitions.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_dsound_xbox_default_mixbin_config.h"
#include "sound/sound_dsound_xbox_mixbin_config.h"
#include "sound/sound_dsound_xbox_packet_controller_default.h"
#include "sound/sound_dsound_xbox_packet_controller_wma.h"
#include "sound/sound_dsound_xbox_source.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_preferences.h"
#include "sound/sound_xbox_shell.h"
#include "tag_files/string_ids.h"
#include "tag_files/tag_group_tags.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"
#include "toolbox/dsp_filter_helpers.h"

#include <xtl.h>
#include <stddef.h>

/* ---------- constants */

#define THIS_FILE "\\halo2\\source\\sound\\sound_dsound_xbox.cpp"

enum
{
	k_number_of_dsound_oscillators = 2,
	k_number_of_listener_environments = 2,
	k_number_of_reverb_speakers = 4,
	k_number_of_debug_display_lines = 128
};

enum
{
	k_oscillator_sample_buffer_size = 1000
};

#define DSOUND_METERS_PER_WORLD_UNIT 3.048f

enum
{
	k_maximum_interrupt_error_length = 1024,
	k_number_of_debug_sound_environment_parameters = 12,
	k_maximum_mixbin_headroom_bits = 7,
	k_number_of_reverb_speaker_ranges = 3,

	/* ADPCM blocks hold 64 samples in 36 bytes for each channel. */
	k_adpcm_samples_per_block = 64,
	k_adpcm_bytes_per_block = 36
};

/* The LFOs count time in blocks of 32 samples. */
#define DSOUND_SAMPLES_PER_SECOND 48000.0f
#define DSOUND_SAMPLES_PER_LFO_BLOCK 32.0f

enum
{
	/* The pitch of a sound of each sample rate, where an octave is 4096 and 48 kHz is 0. */
	k_dsound_base_pitch_22k = -4597,
	k_dsound_base_pitch_44k = -501,
	k_dsound_base_pitch_32k = -2396,

	k_maximum_filter_width = 7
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
	k_debug_string_length = 8192,

	k_full_scale_output_level = 0x7FFFFF,
	k_speaker_meter_width = 5,
	k_speaker_meter_spacing = 7,
	k_speaker_meter_height = 40,

	k_peak_output_hold_time = 10000,
	k_peak_output_fade_time = 4000
};

/* ---------- macros */

#define BEGIN_TRACKING_NONHEAP_ALLOCATION(information) \
	do \
	{ \
		debug_begin_tracking_nonheap_allocation(information); \
	} while (0)

#define END_TRACKING_NONHEAP_ALLOCATION(information, resource, line, type, subtype) \
	do \
	{ \
		debug_end_tracking_nonheap_allocation(information, resource, THIS_FILE, line, type, subtype, NULL); \
	} while (0)

#define GAIN_DB_CHANGED(new_gain_db, old_gain_db) !realcmp_epsilon((new_gain_db).to_real(), (old_gain_db).to_real(), 0.1f)

/* DirectSound's y axis points up. */
#define DSOUND_POINT(point) ((point).x), ((point).z), ((point).y)
#define DSOUND_VECTOR(vector) ((vector).i), ((vector).k), ((vector).j)

#define SOUND_ENVIRONMENT_GET(index) \
	((index) == NONE ? &default_sound_environment : sound_environment_get(index))

/* ---------- types */

/* The 3d position of a sound, or one of the outputs of an effect. */
struct s_platform_voice_datum
{
	unsigned long mixbin;
	bool underwater : 1;
	bool initialized : 1;
	real_point3d position;
	byte unknown14[0x18];
	real occlusion;
	real obstruction;
	IDirectSoundBuffer *mixin_buffer;
	IDirectSoundBuffer *speaker_output_buffer;
};

struct s_dsound_globals_definition
{
	bool initialized;
	bool supermix_enabled;
	byte unknown02[0x2];
	short platform_source_count;
	short platform_voice_count;
	short first_effect_voice_index;
	c_platform_source_datum platform_sources[MAXIMUM_SOUND_SOURCES];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
	s_platform_voice_datum platform_voices[MAXIMUM_SOUND_VOICES];
	platform_sound_listener_properties listener;
	sound_environment listener_environments[k_number_of_listener_environments];
	real listener_environment_gains[k_number_of_listener_environments];
	s_sound_azimuth_image listener_environment_images[k_number_of_listener_environments];
	c_static_array<bool, k_number_of_listener_environments> listener_environments_dirty;
	bool listener_environment_gains_dirty[k_number_of_listener_environments];
	s_dsound_sound_mix_config sound_mix_config;
	s_dsound_speaker_config speaker_config;
	IDirectSoundBuffer *reverb_voices[k_number_of_listener_environments][k_number_of_reverb_speakers];
	IDirectSoundBuffer *oscillator_buffers[k_number_of_dsound_oscillators];
	c_static_array<long, k_number_of_dsound_oscillators> oscillator_function_identifiers;
	DSCAPS capabilities;
	IDirectSound *direct_sound;
	c_dsound_mixbin_config *mixbin_config;
	byte unknown2ab8[0x4];
	s_sound_global_environment_parameters global_environment;
	unsigned long effects_processor_reset_count;
};

/* A member of the reverb definition that can be changed while the game runs. */
struct s_sound_environment_source_parameter
{
	long offset;
	real lower_bound;
	real upper_bound;
	real scale;
	bool is_real;
};

/* The directions a speaker plays the reverb from, over two full circles. */
struct s_reverb_speaker_ranges
{
	struct
	{
		real start_angle;
		real end_angle;
	} ranges[k_number_of_reverb_speaker_ranges];
};

/* Goes through the bits that are set in a flags variable. */
class c_bit_iterator
{
public:
	c_bit_iterator(unsigned long flags)
	{
		m_flags = flags;
		m_bit = NONE;
	}

	bool next()
	{
		bool found = false;

		for (unsigned long bit = m_bit + 1; bit < LONG_BITS && m_flags >= (unsigned long)FLAG(bit); bit++)
		{
			if (TEST_BIT(m_flags, bit))
			{
				m_bit = bit;
				found = true;
				break;
			}
		}

		if (!found)
		{
			m_bit = NONE;
		}

		return found;
	}

	long get_bit() const
	{
		return m_bit;
	}

private:
	unsigned long m_flags;
	long m_bit;
};

/* ---------- prototypes */

static c_platform_source_datum *platform_source_get(long index);
static s_platform_voice_datum *platform_voice_get(long index);
static void dsound_set_mixbin_config(c_dsound_mixbin_config *new_mixbin_config);
static void interrupt_time_error_update(void);
static bool dsound_platform_source_initialize(long source_index, long channel_type);
static void dsound_platform_waveformat_initialize(long channel_type, xbox_adpcmwaveformat_tag *out_waveformat, c_platform_source_packet_controller **out_packet_controller);
static void dsound_platform_source_dispose(long source_index);
static s_platform_sound_dsp_effect_header const *dsp_effect_header_from_data(unsigned long const *effect_data);
static void dsound_set_effect_data(s_platform_sound_dsp_effect_header const *effect_header, long effect_data_size);
static bool dsound_platform_voice_is_effect_voice(long voice_index);
static void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize);
static void __stdcall dsound_platform_source_callback(void *stream_context, void *packet_context, unsigned long status);
static bool dsound_platform_voice_initialize(long voice_index);
static void dsound_platform_voice_dispose(long voice_index);
static void dsound_platform_voice_update_I3DL2_properties(long voice_index, real_decibel reverb_gain_db);
static void create_oscillator_buffer(IDirectSoundBuffer **out_buffer);

/* ---------- globals */

static _DSP_IMAGE_halofx_FX_INDICES const g_reverb_dsp_indices[k_number_of_listener_environments] =
{
	GraphI3DL2_I3DL2Reverb,
	GraphSecondaryI3DL2_I3DL2Reverb
};

static long const g_reverb_gain_dsp_state_offsets[k_number_of_listener_environments] = { 0, 0 };

static s_sound_environment_source_parameter const g_sound_environment_source_parameters[] =
{
	{ offsetof(s_speaker_reverb_definition, reverb.lDirect), -100.0f, 10.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lDirectHF), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lRoom), -100.0f, 10.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.lRoomHF), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.flRoomRolloffFactor), 0.0f, 10.0f, 1.0f, true },
	{ offsetof(s_speaker_reverb_definition, reverb.Obstruction.lHFLevel), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.Obstruction.flLFRatio), 0.0f, 1.0f, 1.0f, true },
	{ offsetof(s_speaker_reverb_definition, reverb.Occlusion.lHFLevel), -100.0f, 0.0f, 100.0f, false },
	{ offsetof(s_speaker_reverb_definition, reverb.Occlusion.flLFRatio), 0.0f, 1.0f, 1.0f, true }
};

extern "C" unsigned long g_dwDirectSoundEPResetCount;

bool g_supermix_reverb_dirty = true;

s_speaker_reverb_definition g_supermix_reverb =
{
	{ 0, 0, 0, 0, 0.0f, { 0, 0.0f }, { 0, 0.25f } },
	8000,
	0.0f
};

/* The source that each line of the debug display shows, or NONE. */
static short g_debug_display_source_indices[k_number_of_debug_display_lines];
unsigned long g_last_peak_output_time[k_number_of_speaker_output_types][DSMIXBIN_SPEAKERS_COUNT];
long interrupt_result;
static char interrupt_error_string[k_maximum_interrupt_error_length + 1];
s_dsound_globals_definition *g_dsound_globals;
bool g_platform_sound_debug_sound_environment;
bool g_platform_debug_sound_environment_dirty;
c_default_dsound_mixbin_config g_default_mixbin_config;
c_platform_source_packet_controller_wma g_only_wma_packet_controller;
c_platform_source_packet_controller_default g_default_packet_controller;
sound_environment g_debug_sound_environment = default_sound_environment;

/* ---------- code */

void platform_sound_set_debug_sound_environment_parameter(long parameter_index, real new_value)
{
	if (IN_RANGE(parameter_index, 0, k_number_of_debug_sound_environment_parameters - 1))
	{
		((real *)&g_debug_sound_environment.room_intensity_db)[parameter_index] = new_value;
		fix_sound_environment(&g_debug_sound_environment);
		g_platform_debug_sound_environment_dirty = true;
	}
}

void platform_sound_set_sound_environment_source_parameter(long parameter_index, real parameter_value)
{
	if (IN_RANGE(parameter_index, 0, (long)NUMBEROF(g_sound_environment_source_parameters) - 1))
	{
		s_sound_environment_source_parameter const *parameter = &g_sound_environment_source_parameters[parameter_index];
		real value = PIN(parameter_value, parameter->lower_bound, parameter->upper_bound) * parameter->scale;

		if (parameter->is_real)
		{
			*(real *)offset_pointer(&g_supermix_reverb, parameter->offset) = value;
		}
		else
		{
			*(long *)offset_pointer(&g_supermix_reverb, parameter->offset) = (long)value;
		}

		g_supermix_reverb_dirty = true;
	}
}

void platform_sound_enable_direct_supermix(bool enable)
{
}

void platform_sound_enable_reverb_supermix(bool enable)
{
}

unsigned long dsound_frequency_to_filter_coefficient(real frequency)
{
	unsigned long coefficient;
	real normalized_frequency = frequency / DSOUND_SAMPLES_PER_SECOND;

	if (frequency < 30.0f)
	{
		coefficient = 0x8000;
	}
	else if (frequency > 8000.0f)
	{
		coefficient = 0;
	}
	else
	{
		real scale = 2.0f * sine(_pi * normalized_frequency);
		long value = real_to_long_chop(logf(scale) * 4096.0f / 0.6931472f);

		coefficient = value & 0xffff;
	}

	return coefficient;
}

unsigned long dsound_resonance_to_filter_coefficient(real resonance_db)
{
	resonance_db = MIN(resonance_db, 22.5f);

	real gain = power_10(-0.05f * resonance_db);
	unsigned long coefficient = (unsigned long)(32768.0f * gain);

	coefficient = MIN(coefficient, 0xffff);

	return coefficient;
}

unsigned long dsound_gain_to_filter_coefficient(real gain_db)
{
	real gain = power_10(0.05f * gain_db) - 1.0f;
	long fixed_point_gain = real_to_long_chop(gain * 8192.0f);
	unsigned long value = fixed_point_gain >= 0 ? PIN(fixed_point_gain, 0, 0x7fff) : PIN(0xc000 - fixed_point_gain, 0xc000, 0xdfff);

	return value;
}

void interrupt_time_error(long *result, char const *string)
{
	if (result)
	{
		interrupt_result = *result;
	}

	csstrnzcat(interrupt_error_string, string, sizeof(interrupt_error_string));
}

IDirectSound *dsound_get(void)
{
	return g_dsound_globals->direct_sound;
}

bool platform_sound_surround_sound_enabled(void)
{
	return g_dsound_globals->supermix_enabled;
}

bool platform_sound_initialize(s_sound_preferences const *preferences)
{
	bool success = false;
	s_system_memory_information memory_information;
	platform_sound_listener_properties initial_listener_properties;
	HRESULT hr;

	g_dsound_globals = (s_dsound_globals_definition *)runtime_state_malloc("dsound globals", NULL, sizeof(s_dsound_globals_definition));
	match_assert(THIS_FILE, 526, g_dsound_globals);
	csmemset(g_dsound_globals, 0, sizeof(s_dsound_globals_definition));
	g_dsound_globals->initialized = false;

	match_assert(THIS_FILE, 531, preferences);

	csmemset(g_last_peak_output_time, 0, sizeof(g_last_peak_output_time));
	csmemset(g_debug_display_source_indices, NONE, sizeof(g_debug_display_source_indices));

	BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
	hr = DirectSoundCreate(NULL, &g_dsound_globals->direct_sound, NULL);
	END_TRACKING_NONHEAP_ALLOCATION(&memory_information, g_dsound_globals->direct_sound, 537, "dsound", "dsound object");
	system_debug_memory_internal("after DirectSoundCreate()", THIS_FILE, 538);

	if (FAILED(hr))
	{
		dsound_error_internal(hr, "could not create direct sound object");
		goto done;
	}

	hr = g_dsound_globals->direct_sound->GetCaps(&g_dsound_globals->capabilities);
	if (FAILED(hr))
	{
		dsound_error_internal(hr, "could not get caps for sound card?");
		goto done;
	}

	hr = g_dsound_globals->direct_sound->SetDistanceFactor(DSOUND_METERS_PER_WORLD_UNIT, DS3D_IMMEDIATE);
	if (FAILED(hr))
	{
		dsound_error_internal(hr, "could not adjust distance factor");
		goto done;
	}

	hr = g_dsound_globals->direct_sound->SetRolloffFactor(0.0f, DS3D_IMMEDIATE);
	if (FAILED(hr))
	{
		dsound_error_internal(hr, "could not adjust rolloff factor");
		goto done;
	}

	{
		unsigned long speaker_config;

		hr = g_dsound_globals->direct_sound->GetSpeakerConfig(&speaker_config);
		if (FAILED(hr))
		{
			dsound_error_internal(hr, "could not retrieve speaker configuration");
			goto done;
		}

		g_dsound_globals->supermix_enabled = DSSPEAKER_BASIC(speaker_config) == DSSPEAKER_SURROUND && (DSSPEAKER_ENCODED(speaker_config) & DSSPEAKER_ENABLE_AC3);
	}

	for (long mixbin = DSMIXBIN_FIRST; mixbin <= DSMIXBIN_LAST; mixbin++)
	{
		g_dsound_globals->direct_sound->SetMixBinHeadroom(mixbin, 0);
	}

	g_dsound_globals->direct_sound->SetDopplerFactor(0.0f, DS3D_DEFERRED);
	DirectSoundUseLightHRTF4Channel();
	system_debug_memory_internal("after DirectSoundUseFullHRTF()", THIS_FILE, 593);

	if (!platform_sound_xbox_initialize_effects(g_dsound_globals->direct_sound))
	{
		goto done;
	}

	csmemset(&initial_listener_properties, 0, sizeof(initial_listener_properties));
	initial_listener_properties.forward = *global_forward3d;
	initial_listener_properties.up = *global_up3d;
	platform_sound_listener_set_properties(&initial_listener_properties);
	system_debug_memory_internal("after everything else", THIS_FILE, 607);
	success = true;

	shell_sound_memory_initialize();
	g_only_wma_packet_controller.initialize();

	BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
	for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		long first_source_index = g_dsound_globals->platform_source_count;

		g_dsound_globals->source_first_indices[channel_type] = g_dsound_globals->platform_source_count;
		g_dsound_globals->platform_source_count += preferences->physical_source_counts[channel_type];

		for (long source_index = 0; success && source_index < preferences->physical_source_counts[channel_type]; source_index++)
		{
			success = success && dsound_platform_source_initialize(first_source_index + source_index, channel_type);
		}

		g_dsound_globals->source_last_indices[channel_type] = g_dsound_globals->platform_source_count - 1;
	}
	END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_source_get(0), 636, "dsound", "platform sources");

	BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
	g_dsound_globals->platform_voice_count = preferences->physical_3d_voice_count;
	g_dsound_globals->first_effect_voice_index = g_dsound_globals->platform_voice_count;
	for (long voice_index = 0; success && voice_index < preferences->physical_3d_voice_count; voice_index++)
	{
		success = success && dsound_platform_voice_initialize(voice_index);
	}
	END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_voice_get(0), 654, "dsound", "platform voices");

	BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);
	platform_sound_xbox_initialize_effect_voices(g_dsound_globals->direct_sound);

	g_dsound_globals->sound_mix_config.first_person_mix.front_surround_mix = k_maximum_sound_gain_db;
	g_dsound_globals->sound_mix_config.first_person_mix.rear_surround_mix = k_half_amplitude_sound_gain_db;
	g_dsound_globals->sound_mix_config.stereo_mix.front_surround_mix = k_maximum_sound_gain_db;
	g_dsound_globals->sound_mix_config.stereo_mix.rear_surround_mix = k_half_amplitude_sound_gain_db;
	g_dsound_globals->sound_mix_config.global_mix.mono_unspatialized_attenuation_db = k_half_amplitude_sound_gain_db;
	g_dsound_globals->sound_mix_config.global_mix.stereo_to_3d_attenuation_db = k_half_power_sound_gain_db;
	g_dsound_globals->sound_mix_config.global_mix.surround_to_stereo_attenuation_db = k_half_amplitude_sound_gain_db;
	g_dsound_globals->sound_mix_config.global_mix.stereo_unspatialized_attenuation_db = k_half_amplitude_sound_gain_db;

	g_dsound_globals->speaker_config.mixbins[_dsound_speaker_voice_left] = DSMIXBIN_FXSEND_12;
	g_dsound_globals->speaker_config.mixbins[_dsound_speaker_voice_right] = DSMIXBIN_FXSEND_13;
	g_dsound_globals->speaker_config.mixbins[_dsound_speaker_voice_reverb] = DSMIXBIN_FXSEND_14;

	for (long speaker_voice_index = 0; speaker_voice_index < k_number_of_dsound_speaker_voices; speaker_voice_index++)
	{
		IDirectSoundBuffer **speaker_effect_voice = &g_dsound_globals->speaker_config.speaker_voices[speaker_voice_index];
		IDirectSoundBuffer **effect_voice_3d = &g_dsound_globals->speaker_config.spatialized_voices[speaker_voice_index];
		unsigned long mixbin = g_dsound_globals->speaker_config.mixbins[speaker_voice_index];

		{
			DSBUFFERDESC description;
			HRESULT hr;

			csmemset(&description, 0, sizeof(description));
			description.dwSize = sizeof(description);
			description.dwFlags = DSBCAPS_FXIN2;
			description.dwInputMixBin = mixbin;

			hr = g_dsound_globals->direct_sound->CreateSoundBuffer(&description, speaker_effect_voice, NULL);
			if (SUCCEEDED(hr))
			{
				(*speaker_effect_voice)->Play(0, 0, 0);
			}
			else
			{
				dsound_error_internal(hr, "couldn't create speaker effect voice.");
			}
		}

		{
			DSBUFFERDESC description;
			HRESULT hr;

			csmemset(&description, 0, sizeof(description));
			description.dwSize = sizeof(description);
			description.dwFlags = DSBCAPS_FXIN2 | DSBCAPS_CTRL3D;
			description.dwInputMixBin = mixbin;

			hr = g_dsound_globals->direct_sound->CreateSoundBuffer(&description, effect_voice_3d, NULL);
			if (SUCCEEDED(hr))
			{
				(*effect_voice_3d)->SetMaxDistance(DS3D_MAXMAXDISTANCE, DS3D_DEFERRED);
				(*effect_voice_3d)->SetMinDistance(DS3D_MAXMINDISTANCE, DS3D_DEFERRED);
				(*effect_voice_3d)->Play(0, 0, 0);
			}
			else
			{
				dsound_error_internal(hr, "couldn't create 3d effect voice.");
			}
		}
	}
	END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_voice_get(0), 727, "dsound", "platform voices");

	dsound_set_mixbin_config(&g_default_mixbin_config);

	{
		unsigned long const reverb_mixbins[k_number_of_listener_environments][k_number_of_reverb_speakers] =
		{
			{ DSMIXBIN_FXSEND_4, DSMIXBIN_FXSEND_5, DSMIXBIN_FXSEND_6, DSMIXBIN_FXSEND_7 },
			{ DSMIXBIN_FXSEND_8, DSMIXBIN_FXSEND_9, DSMIXBIN_FXSEND_10, DSMIXBIN_FXSEND_11 }
		};
		unsigned long const speaker_mixbins[k_number_of_reverb_speakers] =
		{
			DSMIXBIN_3D_FRONT_LEFT,
			DSMIXBIN_3D_FRONT_RIGHT,
			DSMIXBIN_3D_BACK_LEFT,
			DSMIXBIN_3D_BACK_RIGHT
		};

		for (long reverb_index = 0; reverb_index < k_number_of_listener_environments; reverb_index++)
		{
			for (long speaker_index = 0; speaker_index < k_number_of_reverb_speakers; speaker_index++)
			{
				unsigned long voice_input_mixbin = reverb_mixbins[reverb_index][speaker_index];
				IDirectSoundBuffer **reverb_voice = &g_dsound_globals->reverb_voices[reverb_index][speaker_index];
				DSBUFFERDESC description;
				HRESULT hr;

				csmemset(&description, 0, sizeof(description));
				description.dwSize = sizeof(description);
				description.dwFlags = DSBCAPS_FXIN2;
				description.dwInputMixBin = voice_input_mixbin;

				hr = g_dsound_globals->direct_sound->CreateSoundBuffer(&description, reverb_voice, NULL);
				if (SUCCEEDED(hr))
				{
					DSMIXBINVOLUMEPAIR mixbin_volume;
					DSMIXBINS mixbins;

					(*reverb_voice)->SetVolume(DSBVOLUME_MAX);
					mixbin_volume.dwMixBin = speaker_mixbins[speaker_index];
					mixbin_volume.lVolume = DSBVOLUME_MAX;
					mixbins.lpMixBinVolumePairs = &mixbin_volume;
					mixbins.dwMixBinCount = 1;
					(*reverb_voice)->SetMixBins(&mixbins);
					(*reverb_voice)->Play(0, 0, 0);
				}
				else
				{
					dsound_error_internal(hr, "couldn't create reverb speaker effect voice.");
				}
			}
		}
	}

	for (long oscillator_index = 0; oscillator_index < k_number_of_dsound_oscillators; oscillator_index++)
	{
		create_oscillator_buffer(&g_dsound_globals->oscillator_buffers[oscillator_index]);
		g_dsound_globals->oscillator_function_identifiers[oscillator_index] = NONE;
	}

	g_dsound_globals->global_environment.direct_gain = 1.0f;
	g_dsound_globals->global_environment.direct_hf_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_hf_gain = 1.0f;
	g_dsound_globals->global_environment.speaker_filter_frequency = 8000;
	g_dsound_globals->global_environment.speaker_filter_gain = 0.0f;

done:
	if (success)
	{
		g_dsound_globals->initialized = true;
	}
	else
	{
		platform_sound_dispose();
	}

	system_debug_memory_internal("after everything else sound related", THIS_FILE, 821);

	return success;
}

static c_platform_source_datum *platform_source_get(long index)
{
	match_assert(THIS_FILE, 232, index>=0 && index<g_dsound_globals->platform_source_count);
	match_assert(THIS_FILE, 233, index<MAXIMUM_SOUND_SOURCES);

	return &g_dsound_globals->platform_sources[index];
}

static s_platform_voice_datum *platform_voice_get(long index)
{
	match_assert(THIS_FILE, 241, index>=0 && index<g_dsound_globals->platform_voice_count);
	match_assert(THIS_FILE, 242, index<MAXIMUM_SOUND_VOICES);

	return &g_dsound_globals->platform_voices[index];
}

static void dsound_set_mixbin_config(c_dsound_mixbin_config *new_mixbin_config)
{
	if (g_dsound_globals->mixbin_config)
	{
		g_dsound_globals->mixbin_config->dispose();
	}

	match_assert(THIS_FILE, 475, new_mixbin_config);

	g_dsound_globals->mixbin_config = new_mixbin_config;
	g_dsound_globals->mixbin_config->initialize(&g_dsound_globals->sound_mix_config, &g_dsound_globals->speaker_config, g_dsound_globals->supermix_enabled);
	g_dsound_globals->mixbin_config->set_speaker_reverb(&g_supermix_reverb, g_dsound_globals->supermix_enabled);
}

void platform_sound_reset(void)
{
	platform_sound_xbox_reset_effects();
	g_dsound_globals->oscillator_function_identifiers.set_all(NONE);
}

void platform_sound_dispose(void)
{
	platform_sound_flush();

	if (g_dsound_globals->platform_sources)
	{
		for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			dsound_platform_source_dispose(source_index);
		}

		g_dsound_globals->platform_source_count = 0;
	}

	if (g_dsound_globals->platform_voices)
	{
		for (long voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
		{
			dsound_platform_voice_dispose(voice_index);
		}
	}

	if (g_dsound_globals->direct_sound)
	{
		g_dsound_globals->direct_sound->Release();
		g_dsound_globals->direct_sound = NULL;
	}

	g_only_wma_packet_controller.dispose();
	shell_sound_memory_dispose();
	g_dsound_globals->initialized = false;
}

void platform_sound_codec_initialize(e_map_memory_configuration configuration)
{
	if (configuration == _map_memory_configuration_multiplayer)
	{
		g_only_wma_packet_controller.initialize_memory();
	}
}

void platform_sound_codec_dispose(void)
{
	if (g_only_wma_packet_controller.codec_available())
	{
		g_only_wma_packet_controller.dispose_memory();
	}
}

bool platform_sound_codec_available(void)
{
	return g_only_wma_packet_controller.codec_available();
}

void platform_sound_codec_set_memory_size(bool use_large_size)
{
	g_only_wma_packet_controller.set_packet_size(use_large_size);
}

#ifdef DEBUG
void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	if (g_dsound_globals->platform_sources)
	{
		for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_platform_source_datum *source = platform_source_get(source_index);

			source->debug_sound_cache(debugger);
		}
	}
}
#endif

void platform_sound_begin_scene(void)
{
	if (g_dsound_globals->effects_processor_reset_count != g_dwDirectSoundEPResetCount)
	{
		platform_sound_reset_dsp_image();
		g_dsound_globals->listener_environments_dirty.set_all(true);
		g_dsound_globals->effects_processor_reset_count = g_dwDirectSoundEPResetCount;
	}

	DirectSoundDoWork();
	interrupt_time_error_update();

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		if (source->m_state == _sound_source_stopping)
		{
			source->update_stopped_status(false);
		}

		source->set_can_show_in_debug(true);
		source->verify_channel();
	}
}

static void interrupt_time_error_update(void)
{
	if (interrupt_error_string[0])
	{
		dsound_error_internal(interrupt_result, interrupt_error_string);
	}

	interrupt_error_string[0] = '\0';
	interrupt_result = S_OK;
}

void update_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index, sound_environment const *environment)
{
	DSFX_HIGH_LEVEL_EFFECT_DESCRIPTION description;

	description.effectType = DSFX_EFFECT_TYPE_I3DL2REVERB;

	real_decibel room_gain = real_gain_to_decibels(sound_global_room_gain);

	description.I3DL2Reverb.lRoom = dsound_volume_from_gain_db_default(environment->room_intensity_db + room_gain);
	description.I3DL2Reverb.lRoomHF = dsound_volume_from_gain_db_default(environment->room_intensity_hf_db + room_gain);
	description.I3DL2Reverb.flRoomRolloffFactor = environment->room_rolloff_factor;
	description.I3DL2Reverb.flDecayTime = environment->decay_time;
	description.I3DL2Reverb.flDecayHFRatio = environment->decay_hf_ratio;
	description.I3DL2Reverb.lReflections = dsound_volume_from_gain_db(environment->reflections_intensity_db + room_gain, DSI3DL2LISTENER_MAXREFLECTIONS);
	description.I3DL2Reverb.flReflectionsDelay = environment->reflections_delay;
	description.I3DL2Reverb.lReverb = dsound_volume_from_gain_db(environment->reverb_intensity_db + room_gain, DSI3DL2LISTENER_MAXREVERB);
	description.I3DL2Reverb.flReverbDelay = environment->reverb_delay;
	description.I3DL2Reverb.flDiffusion = 100.0f * environment->diffusion;
	description.I3DL2Reverb.flDensity = 100.0f * environment->density;
	description.I3DL2Reverb.flHFReference = environment->hf_reference;

	platform_sound_set_dsp_image_protection(true);
	XAudioSetEffectData(dsp_effect_index, &description, NULL);
	platform_sound_set_dsp_image_protection(false);
}

void reset_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index)
{
	DSFX_HIGH_LEVEL_EFFECT_DESCRIPTION description;

	description.effectType = DSFX_EFFECT_TYPE_I3DL2REVERB;

	DSI3DL2LISTENER default_reverb = { DSI3DL2_ENVIRONMENT_PRESET_DEFAULT };

	description.I3DL2Reverb = default_reverb;

	platform_sound_set_dsp_image_protection(true);
	XAudioSetEffectData(dsp_effect_index, &description, NULL);
	platform_sound_set_dsp_image_protection(false);
}

real azimuth_intersection(real start_a, real end_a, real start_b, real end_b)
{
	real intersection = MIN(end_a, end_b) - MAX(start_a, start_b);

	return MAX(intersection, 0.0f);
}

void platform_sound_end_scene(void)
{
	if (g_supermix_reverb_dirty)
	{
		match_assert(THIS_FILE, 1068, g_dsound_globals->mixbin_config);

		g_dsound_globals->mixbin_config->set_speaker_reverb(&g_supermix_reverb, g_dsound_globals->supermix_enabled);
		g_supermix_reverb_dirty = false;
	}

	if (g_platform_sound_debug_sound_environment)
	{
		if (g_platform_debug_sound_environment_dirty)
		{
			reset_reverb(GraphSecondaryI3DL2_I3DL2Reverb);
			update_reverb(GraphI3DL2_I3DL2Reverb, &g_debug_sound_environment);
			g_platform_debug_sound_environment_dirty = false;
		}

		for (long speaker_index = 0; speaker_index < k_number_of_reverb_speakers; speaker_index++)
		{
			IDirectSoundBuffer **reverb_voice = &g_dsound_globals->reverb_voices[0][speaker_index];

			(*reverb_voice)->SetVolume(DSBVOLUME_MAX);
		}
	}
	else
	{
		for (long reverb_index = 0; reverb_index < k_number_of_listener_environments; reverb_index++)
		{
			match_assert(THIS_FILE, 1094, IN_RANGE(reverb_index, 0, (long)NUMBEROF(g_reverb_dsp_indices)-1));
			match_assert(THIS_FILE, 1095, IN_RANGE(reverb_index, 0, (long)NUMBEROF(g_reverb_gain_dsp_state_offsets)-1));
			match_assert(THIS_FILE, 1096, IN_RANGE(reverb_index, 0, (long)NUMBEROF(g_dsound_globals->listener_environments)-1));
			match_assert(THIS_FILE, 1097, IN_RANGE(reverb_index, 0, (long)NUMBEROF(g_dsound_globals->listener_environment_gains)-1));

			if (g_dsound_globals->listener_environments_dirty[reverb_index])
			{
				update_reverb(g_reverb_dsp_indices[reverb_index], &g_dsound_globals->listener_environments[reverb_index]);
				g_dsound_globals->listener_environments_dirty[reverb_index] = false;
			}

			if (g_dsound_globals->listener_environment_gains_dirty[reverb_index])
			{
				s_reverb_speaker_ranges const front_left_ranges =
				{{
					{ -0.25f * _pi, 0.75f * _pi },
					{ 1.75f * _pi, 2.0f * _pi },
					{ -2.0f * _pi, -1.25f * _pi }
				}};
				s_reverb_speaker_ranges const front_right_ranges =
				{{
					{ -0.75f * _pi, 0.25f * _pi },
					{ 1.25f * _pi, 2.0f * _pi },
					{ -2.0f * _pi, -1.75f * _pi }
				}};
				s_reverb_speaker_ranges const back_left_ranges =
				{{
					{ 0.25f * _pi, 1.25f * _pi },
					{ -1.75f * _pi, -0.75f * _pi },
					{ 0.0f, 0.0f }
				}};
				s_reverb_speaker_ranges const back_right_ranges =
				{{
					{ 0.75f * _pi, 1.75f * _pi },
					{ -1.25f * _pi, -0.25f * _pi },
					{ 0.0f, 0.0f }
				}};
				s_reverb_speaker_ranges const *speaker_ranges[k_number_of_reverb_speakers] =
				{
					&front_left_ranges,
					&front_right_ranges,
					&back_left_ranges,
					&back_right_ranges
				};
				real environment_gain = g_dsound_globals->listener_environment_gains[reverb_index];
				s_sound_azimuth_image const *image = &g_dsound_globals->listener_environment_images[reverb_index];

				for (long speaker_index = 0; speaker_index < k_number_of_reverb_speakers; speaker_index++)
				{
					IDirectSoundBuffer **reverb_voice = &g_dsound_globals->reverb_voices[reverb_index][speaker_index];
					real gain = azimuth_intersection(image->start_angle, image->end_angle, speaker_ranges[speaker_index]->ranges[0].start_angle, speaker_ranges[speaker_index]->ranges[0].end_angle)
						+ azimuth_intersection(image->start_angle, image->end_angle, speaker_ranges[speaker_index]->ranges[1].start_angle, speaker_ranges[speaker_index]->ranges[1].end_angle)
						+ azimuth_intersection(image->start_angle, image->end_angle, speaker_ranges[speaker_index]->ranges[2].start_angle, speaker_ranges[speaker_index]->ranges[2].end_angle);

					gain /= _pi;
					gain = interpolate_linear(image->gain_fraction, gain, image->pitch_factor);
					gain *= environment_gain;

					(*reverb_voice)->SetVolume(dsound_volume_from_gain(PIN(gain, 0.0f, 1.0f), DSBVOLUME_MAX));
				}

				g_dsound_globals->listener_environment_gains_dirty[reverb_index] = false;
			}
		}
	}

	HRESULT hr = g_dsound_globals->direct_sound->CommitDeferredSettings();
	if (FAILED(hr))
	{
		dsound_error_internal(hr, "couldn't commit deferred settings.");
	}

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		if (source->m_queued_sound_count > 0 && source->m_sound_queue[0])
		{
			long sound_index = sound_cache_sound_get_owner_tag_index(source->m_sound_queue[0]);

			if (sound_index != NONE)
			{
				s_cache_file_sound_definition const *sound = sound_definition_get(sound_index);

				source->set_can_show_in_debug(!sound_class_debug_get(sound->class_index)->suppress_channel_debug);
			}
		}

		source->verify_channel();
		source->fill();
		source->verify_channel();
	}

	platform_sound_xbox_reset_unused_dsp_effects();
}

void platform_sound_flush(void)
{
	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		source->clear_channel();
		source->flush();
	}
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	match_assert(THIS_FILE, 1225, out_platform_status);

	csmemset(out_platform_status, 0, sizeof(s_platform_sound_status));
	out_platform_status->available_voices.fill(g_dsound_globals->first_effect_voice_index, 0xff);

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		match_assert(THIS_FILE, 1234, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));

		out_platform_status->sources_by_state[source->m_state].set(source_index, true);

		if (source->m_output_voice_index != NONE && source->m_state != _sound_source_idle)
		{
			out_platform_status->available_voices.set(source->m_output_voice_index, false);
		}
	}

	for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		out_platform_status->source_first_indices[channel_type] = g_dsound_globals->source_first_indices[channel_type];
		out_platform_status->source_last_indices[channel_type] = g_dsound_globals->source_last_indices[channel_type];
	}
}

void platform_sound_synch_playback(long hardware_synch_id)
{
	bool synchronize = false;

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_platform_source_datum *source = platform_source_get(source_index);

		if (source->m_hardware_synch_id == hardware_synch_id && source->m_state != _sound_source_idle)
		{
			HRESULT hr = source->m_stream->Pause(DSSTREAMPAUSE_SYNCHPLAYBACK);

			match_assert(THIS_FILE, 1278, hr==S_OK);
			synchronize = true;
		}
	}

	if (synchronize)
	{
		g_dsound_globals->direct_sound->SynchPlayback();
	}
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
	error(_error_silent, "doppler factor is per sound class now");
}

void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits)
{
	if (IN_RANGE(mixbin, DSMIXBIN_FIRST, DSMIXBIN_LAST))
	{
		g_dsound_globals->direct_sound->SetMixBinHeadroom(mixbin, PIN(headroom_bits, 0, k_maximum_mixbin_headroom_bits));
	}
}

static bool dsound_platform_source_initialize(long source_index, long channel_type)
{
	bool success = false;
	c_platform_source_datum *source = platform_source_get(source_index);
	c_platform_source_packet_controller *packet_controller = NULL;
	XBOXADPCMWAVEFORMAT waveformat;
	DSSTREAMDESC desc;

	csmemset(&desc, 0, sizeof(desc));
	dsound_platform_waveformat_initialize(channel_type, &waveformat, &packet_controller);
	desc.lpwfxFormat = (LPWAVEFORMATEX)&waveformat;
	desc.dwFlags = 0;
	desc.dwMaxAttachedPackets = c_platform_source_datum::k_maximum_queued_sounds;
	desc.lpfnCallback = dsound_platform_source_callback;
	desc.lpvContext = (void *)source_index;
	success = source->initialize(&desc, packet_controller, (short)channel_type);

	return success;
}

static void dsound_platform_waveformat_initialize(long channel_type, xbox_adpcmwaveformat_tag *out_waveformat, c_platform_source_packet_controller **out_packet_controller)
{
	match_assert(THIS_FILE, 488, out_waveformat);
	match_assert(THIS_FILE, 489, out_packet_controller);

	if (channel_type != _sound_channel_source_codec)
	{
		out_waveformat->wfx.wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
		out_waveformat->wfx.wBitsPerSample = 4;
		out_waveformat->wfx.nChannels = (WORD)(channel_type == _sound_channel_source_stereo ? 2.0f : 1.0f);
		out_waveformat->wfx.nBlockAlign = k_adpcm_bytes_per_block * out_waveformat->wfx.nChannels;
		out_waveformat->wfx.nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
		out_waveformat->wfx.nAvgBytesPerSec = out_waveformat->wfx.nSamplesPerSec / k_adpcm_samples_per_block * out_waveformat->wfx.nBlockAlign;
		out_waveformat->wfx.cbSize = sizeof(out_waveformat->wSamplesPerBlock);
		out_waveformat->wSamplesPerBlock = k_adpcm_samples_per_block;
		*out_packet_controller = &g_default_packet_controller;
	}
	else
	{
		out_waveformat->wfx.wFormatTag = WAVE_FORMAT_PCM;
		out_waveformat->wfx.nChannels = 2;
		out_waveformat->wfx.nSamplesPerSec = 44100;
		out_waveformat->wfx.nAvgBytesPerSec = 176400;
		out_waveformat->wfx.nBlockAlign = 4;
		out_waveformat->wfx.wBitsPerSample = 16;
		out_waveformat->wfx.cbSize = 0;
		*out_packet_controller = &g_only_wma_packet_controller;
	}
}

static void dsound_platform_source_dispose(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->dispose();
}

void platform_sound_pause(void)
{
	for (long oscillator_index = 0; oscillator_index < k_number_of_dsound_oscillators; oscillator_index++)
	{
		g_dsound_globals->oscillator_buffers[oscillator_index]->Pause(DSBPAUSE_PAUSE);
	}
}

void platform_sound_unpause(void)
{
	for (long oscillator_index = 0; oscillator_index < k_number_of_dsound_oscillators; oscillator_index++)
	{
		g_dsound_globals->oscillator_buffers[oscillator_index]->Pause(DSBPAUSE_RESUME);
	}
}

void platform_sound_source_pause(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->pause_channel();
}

void platform_sound_source_prepare_for_unpause(long source_index, long start_offset)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->clear_channel();
	source->flush();
	source->prepare_for_unpause(start_offset);
}

void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound)
{
	match_assert(THIS_FILE, 1392, sound);

	static profile_section profile_section_sound_source_queue = { "sound_source_queue", NONE, true };
	c_platform_source_datum *source = platform_source_get(source_index);

	profile_enter(profile_section_sound_source_queue);
	source->queue_sound(const_cast<s_sound_permutation_chunk *>(sound));
	profile_exit(profile_section_sound_source_queue);
}

bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	return source->verify_sounds(sound, queued_sound);
}

void platform_sound_source_signal_complete(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->signal_complete();
}

void platform_sound_source_stop(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	source->stop();
}

short platform_sound_source_get_state(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	return (short)source->get_state();
}

bool platform_sound_source_is_playing(long source_index)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	return source->get_state() > _sound_source_idle;
}

real platform_sound_source_get_bend(long source_index, e_sound_sample_rate reference_sample_rate)
{
	c_platform_source_datum *source = platform_source_get(source_index);
	real bend = 1.0f;

	switch (reference_sample_rate)
	{
	case _sound_sample_rate_44k:
		bend = power_2((source->m_pitch - k_dsound_base_pitch_44k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_22k:
		bend = power_2((source->m_pitch - k_dsound_base_pitch_22k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_32k:
		bend = power_2((source->m_pitch - k_dsound_base_pitch_32k) * (1.0f / 4096.0f));
		break;
	default:
		match_unreachable(THIS_FILE, 1461);
	}

	return bend;
}

void platform_sound_set_global_mixes(s_sound_surround_mix_definition const *first_person_mix, s_sound_surround_mix_definition const *stereo_mix, s_sound_global_mix_configuration const *global_mix)
{
	match_assert(THIS_FILE, 1472, first_person_mix);
	match_assert(THIS_FILE, 1473, stereo_mix);
	match_assert(THIS_FILE, 1474, global_mix);

	g_dsound_globals->sound_mix_config.first_person_mix = *first_person_mix;
	g_dsound_globals->sound_mix_config.stereo_mix = *stereo_mix;
	g_dsound_globals->sound_mix_config.global_mix = *global_mix;

	dsound_set_mixbin_config(g_dsound_globals->mixbin_config);
}

void platform_sound_set_global_playback_parameters(s_platform_sound_global_effect_submit_parameters const *playback)
{
	dsound_set_effect_data(dsp_effect_header_from_data(playback->dsp_effect_data), playback->dsp_effect_size);
}

static s_platform_sound_dsp_effect_header const *dsp_effect_header_from_data(unsigned long const *effect_data)
{
	return (s_platform_sound_dsp_effect_header const *)effect_data;
}

void platform_sound_set_low_frequency_effect_input(s_platform_sound_low_frequency_output_definition const *low_frequency_output)
{
	if (IN_RANGE(low_frequency_output->mixbin_index, DSMIXBIN_FIRST, DSMIXBIN_LAST)
		&& IN_RANGE(low_frequency_output->oscillator_index, 0, k_number_of_dsound_oscillators - 1))
	{
		long oscillator_index = low_frequency_output->oscillator_index;
		IDirectSoundBuffer *oscillator_buffer = g_dsound_globals->oscillator_buffers[oscillator_index];

		if (low_frequency_output->function_identifier != g_dsound_globals->oscillator_function_identifiers[oscillator_index])
		{
			void *buffer_data;
			unsigned long bytes_locked;

			oscillator_buffer->Pause(DSBPAUSE_PAUSE);
			oscillator_buffer->Lock(0, k_oscillator_sample_buffer_size, &buffer_data, &bytes_locked, NULL, NULL, 0);
			match_assert(THIS_FILE, 1515, bytes_locked==k_oscillator_sample_buffer_size);

			for (long sample_index = 0; sample_index < bytes_locked; sample_index++)
			{
				real sample_value = low_frequency_output->function->evaluate_and_map_to_output_range(sample_index / (real)k_oscillator_sample_buffer_size, 0.0f);
				byte sample = (byte)real_to_long_round(255.0f * sample_value);

				((byte *)buffer_data)[sample_index] = PIN(sample, 0, UNSIGNED_CHAR_MAX);
			}

			oscillator_buffer->Pause(DSBPAUSE_RESUME);
			g_dsound_globals->oscillator_function_identifiers[oscillator_index] = low_frequency_output->function_identifier;
		}

		oscillator_buffer->SetCurrentPosition(0);
		oscillator_buffer->SetVolume(DSBVOLUME_MAX);
	}
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback)
{
	match_assert(THIS_FILE, 1544, source_properties);
	match_assert(THIS_FILE, 1545, playback);

	c_platform_source_datum *source = platform_source_get(source_index);
	HRESULT result = DS_OK;

	match_assert(THIS_FILE, 1550, source->m_stream);
	match_assert(THIS_FILE, 1552, source->m_state==_sound_source_idle);

	SET_FLAG(source->m_flags, c_platform_source_datum::_platform_source_in_use_bit, true);
	source->initialize_channel(source_properties->hardware_synch_id);

	if (source_properties->output_3d_channel_index != NONE)
	{
		s_platform_voice_datum *output_voice = platform_voice_get(source_properties->output_3d_channel_index);

		match_assert(THIS_FILE, 1562, output_voice->mixin_buffer);
		result = source->m_stream->SetOutputBuffer(output_voice->mixin_buffer);
		source->m_output_voice_index = (char)source_properties->output_3d_channel_index;
	}
	else
	{
		result = source->m_stream->SetOutputBuffer(NULL);
		source->m_output_voice_index = NONE;
	}

	if (FAILED(result))
	{
		dsound_error_internal(result, "couldn't set channel output.");
	}

	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), true);

	source->set_initialized(false);
	platform_sound_source_update_properties(source_index, source_properties, NULL, false);
	source->set_initialized(true);
}

static void dsound_set_effect_data(s_platform_sound_dsp_effect_header const *effect_header, long effect_data_size)
{
	if (effect_header && effect_data_size)
	{
		platform_sound_set_dsp_image_protection(true);

		for (c_platform_sound_dsp_effect_iterator iterator(effect_header, effect_data_size); !iterator.done(); iterator.next())
		{
			s_platform_sound_effect_data const *effect_data = iterator.get_sound_effect_data();

			if (!TEST_FLAG(effect_data->header.flags, _platform_sound_effect_disabled_bit))
			{
				c_bit_iterator bit_iterator(effect_data->header.dsp_effect_index_flags);

				while (bit_iterator.next())
				{
					long dsp_effect_index = bit_iterator.get_bit();

					if (TEST_FLAG(effect_data->header.flags, _platform_sound_effect_high_level_bit))
					{
						match_assert(THIS_FILE, 1660, effect_data->header.effect_size==sizeof(s_dsound_effect_high_level_definition));
						XAudioSetEffectData(dsp_effect_index, (DSFX_HIGH_LEVEL_EFFECT_DESCRIPTION const *)&effect_data->high_level, NULL);
					}
					else if (platform_sound_xbox_effect_data_valid(dsp_effect_index, effect_data)
						&& platform_sound_xbox_effect_image_difference(dsp_effect_index, effect_data))
					{
						g_dsound_globals->direct_sound->SetEffectData(dsp_effect_index, effect_data->header.initial_offset, effect_data->effect_state, effect_data->header.effect_size, DSFX_IMMEDIATE);
					}
				}

				platform_sound_xbox_mark_dsp_effects_used(effect_data->header.dsp_effect_index_flags);
			}
		}

		platform_sound_set_dsp_image_protection(false);
	}
}

void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, bool gain_only)
{
	c_platform_source_datum *source = platform_source_get(source_index);

	match_assert(THIS_FILE, 1694, g_dsound_globals->mixbin_config);
	match_assert(THIS_FILE, 1695, source_properties->gain_db<=k_maximum_sound_gain_db);
	match_assert(THIS_FILE, 1696, source->m_stream);

	bool force_update = !source->initialized() || !g_dsound_globals->initialized;
	real_decibel stream_gain_db = MAX(source_properties->gain_db, k_minimum_sound_gain_db);
	bool suppress_speaker_output = source_properties->flags.test(_platform_sound_source_suppress_default_output_bit);
	e_sound_channel_type channel_type = source->get_sound_channel_type();
	HRESULT result;

	if (force_update || GAIN_DB_CHANGED(stream_gain_db, source->m_gain_db))
	{
		if (dsound_platform_voice_is_effect_voice(source_properties->output_3d_channel_index))
		{
			static profile_section profile_section_platform_source_get_voiceprops = { "platform_source_get_voiceprops", NONE, true };
			DSVOICEPROPS voice_properties;

			profile_enter(profile_section_platform_source_get_voiceprops);
			source->m_stream->GetVoiceProperties(&voice_properties);
			profile_exit(profile_section_platform_source_get_voiceprops);

			s_platform_voice_datum *output_voice = platform_voice_get(source_properties->output_3d_channel_index);
			c_platform_sound_mixbins mixbins;

			switch (channel_type)
			{
			case _sound_channel_source_stereo:
				mixbins.add_mixbin_volume(output_voice->mixbin, stream_gain_db);
				mixbins.add_mixbin_volume(output_voice->mixbin, stream_gain_db);
				break;
			case _sound_channel_source_mono:
				mixbins.add_mixbin_volume(output_voice->mixbin, stream_gain_db);
				break;
			default:
				match_warn(THIS_FILE, 1727, false);
			}

			mixbins.submit(source->m_stream, &voice_properties);
			result = source->m_stream->SetVolume(dsound_volume_from_gain_db_default(k_maximum_sound_gain_db));
			result = DS_OK;
		}
		else
		{
			result = source->m_stream->SetVolume(dsound_volume_from_gain_db_default(stream_gain_db));
		}

		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set channel volume.");
		}

		source->m_gain_db = stream_gain_db;
	}

	static profile_section profile_section_platform_sound_update_mixbins = { "platform_sound_update_mixbins", NONE, true };

	profile_enter(profile_section_platform_sound_update_mixbins);

	if (force_update
		|| suppress_speaker_output != TEST_FLAG(source->m_flags, c_platform_source_datum::_platform_source_suppress_default_output_bit)
		|| (!suppress_speaker_output
			&& (GAIN_DB_CHANGED(source_properties->first_person_gain_db, source->m_first_person_gain_db)
				|| GAIN_DB_CHANGED(source_properties->reverb_gain_db, source->m_reverb_gain_db)
				|| GAIN_DB_CHANGED(source_properties->left_stereo_mix_db, k_maximum_sound_gain_db)
				|| GAIN_DB_CHANGED(source_properties->right_stereo_mix_db, k_maximum_sound_gain_db)))
		|| (source_properties->output_3d_channel_index != NONE
			&& GAIN_DB_CHANGED(source_properties->output_3d_gain_db, source->m_output_3d_gain_db)))
	{
		s_platform_sound_source_volumes volumes;

		volumes.flags.set(_dsound_source_volume_use_center_channel_bit, source_properties->flags.test(_platform_sound_source_use_center_channel_bit));
		volumes.flags.set(_dsound_source_volume_bypass_global_effects_bit, source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit));
		volumes.flags.set(_dsound_source_volume_ambient_mix_bit, source_properties->flags.test(_platform_sound_source_ambient_mix_bit));
		volumes.flags.set(_dsound_source_volume_ignore_stereo_headroom_bit, source_properties->flags.test(_platform_sound_source_ignore_stereo_headroom_bit));

		SET_FLAG(source->m_flags, c_platform_source_datum::_platform_source_suppress_default_output_bit, suppress_speaker_output);

		if (source_properties->flags.test(_platform_sound_source_override_speaker_output_bit))
		{
			volumes.override_speaker_gain_db = source_properties->override_speaker_gain_db;

			real total_power = 0.0f;

			for (long speaker_index = 0; speaker_index < k_number_of_platform_sound_effect_speakers; speaker_index++)
			{
				real gain = real_decibels_to_gain(volumes.override_speaker_gain_db[speaker_index]);

				total_power += gain * gain;
			}

			volumes.first_person_gain_db = real_gain_to_decibels(square_root(total_power));
			volumes.reverb_gain_db = source_properties->reverb_gain_db;
			volumes.flags.set(_dsound_source_volume_override_speaker_output_bit, true);
		}
		else
		{
			if (!source_properties->flags.test(_platform_sound_source_suppress_default_output_bit))
			{
				volumes.first_person_gain_db = source_properties->first_person_gain_db;
				volumes.reverb_gain_db = source_properties->reverb_gain_db;
				volumes.left_stereo_mix_db = source_properties->left_stereo_mix_db;
				volumes.right_stereo_mix_db = source_properties->right_stereo_mix_db;
				volumes.flags.set(_dsound_source_volume_default_output_bit, true);

				source->m_first_person_gain_db = source_properties->first_person_gain_db;
				source->m_reverb_gain_db = source_properties->reverb_gain_db;
			}

			if (source_properties->output_3d_channel_index != NONE)
			{
				volumes.output_3d_gain_db = source_properties->output_3d_gain_db;
				volumes.flags.set(_dsound_source_volume_3d_output_bit, true);

				source->m_output_3d_gain_db = volumes.output_3d_gain_db;
			}
		}

		if (dsound_platform_voice_is_effect_voice(source_properties->output_3d_channel_index)
			&& !volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
		{
			c_platform_sound_mixbins mixbins;
			s_platform_voice_datum *output_voice = platform_voice_get(source_properties->output_3d_channel_index);
			DSVOICEPROPS mixin_properties;
			DSVOICEPROPS speaker_properties;

			match_assert(THIS_FILE, 1821, output_voice->mixin_buffer);
			match_assert(THIS_FILE, 1822, output_voice->speaker_output_buffer);

			output_voice->mixin_buffer->GetVoiceProperties(&mixin_properties);
			output_voice->speaker_output_buffer->GetVoiceProperties(&speaker_properties);

			if (volumes.flags.test(_dsound_source_volume_3d_output_bit))
			{
				long volume = dsound_volume_from_gain_db(volumes.output_3d_gain_db, DSBVOLUME_MAX);

				output_voice->mixin_buffer->SetVolume(volume);
			}
			else
			{
				output_voice->mixin_buffer->SetVolume(DSBVOLUME_MIN);
			}

			if (volumes.flags.test(_dsound_source_volume_default_output_bit))
			{
				c_platform_sound_mixbins speaker_mixbins;
				unsigned long status;

				/* The supermix flag and the channel type are the wrong way round here. */
				g_dsound_globals->mixbin_config->setup_source_mixbins(&volumes, _sound_channel_source_mono, g_dsound_globals->supermix_enabled, &speaker_mixbins);
				speaker_mixbins.submit(output_voice->speaker_output_buffer, &speaker_properties);

				output_voice->speaker_output_buffer->GetStatus(&status);
				if (!(status & DSBSTATUS_PLAYING))
				{
					output_voice->speaker_output_buffer->Play(0, 0, 0);
				}
			}
			else
			{
				unsigned long status;

				output_voice->speaker_output_buffer->GetStatus(&status);
				if (status & DSBSTATUS_PLAYING)
				{
					output_voice->speaker_output_buffer->StopEx(0, 0);
				}
			}
		}
		else
		{
			c_platform_sound_mixbins mixbins;

			if (volumes.flags.test(_dsound_source_volume_default_output_bit))
			{
				g_dsound_globals->mixbin_config->setup_source_mixbins(&volumes, g_dsound_globals->supermix_enabled, channel_type, &mixbins);
			}

			if (volumes.flags.test(_dsound_source_volume_3d_output_bit))
			{
				g_dsound_globals->mixbin_config->setup_voice_mixbins((e_dsound_mixbin)DSMIXBIN_SUBMIX, channel_type, volumes.output_3d_gain_db, &mixbins);
			}

			if (volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
			{
				g_dsound_globals->mixbin_config->setup_override_mixbins(&volumes, g_dsound_globals->supermix_enabled, channel_type, &mixbins);
			}

			g_dsound_globals->mixbin_config->setup_speaker_mixbins(source_properties, g_dsound_globals->supermix_enabled, channel_type, &mixbins);
			mixbins.submit(source->m_stream, NULL);

#ifdef DEBUG
			/* only to look at them in the debugger */
			DSVOICEPROPS source_voice_properties;

			source->m_stream->GetVoiceProperties(&source_voice_properties);
			source_voice_properties = source_voice_properties;
#endif
		}
	}

	profile_exit(profile_section_platform_sound_update_mixbins);

	if (!gain_only)
	{
		long base_pitch = 0;

		switch (source_properties->sample_rate)
		{
		case _sound_sample_rate_22k:
			base_pitch = k_dsound_base_pitch_22k;
			break;
		case _sound_sample_rate_32k:
			base_pitch = k_dsound_base_pitch_32k;
			break;
		case _sound_sample_rate_44k:
			base_pitch = k_dsound_base_pitch_44k;
			break;
		default:
			match_unreachable(THIS_FILE, 1917);
		}

		long pitch = dsound_pitch_from_pitch_cents(source_properties->pitch_in_cents, base_pitch);

		if (force_update || abs(pitch - source->m_pitch) >= 1.5f)
		{
			result = source->m_stream->SetPitch(pitch);
			if (FAILED(result))
			{
				dsound_error_internal(result, "couldn't set channel pitch.");
			}

			source->m_pitch = pitch;
		}
	}

	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), false);
}

static bool dsound_platform_voice_is_effect_voice(long voice_index)
{
	return voice_index >= g_dsound_globals->first_effect_voice_index;
}

static void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize)
{
	if (playback)
	{
		c_platform_source_datum *source = platform_source_get(source_index);
		bool has_filter = false;
		bool has_pitch_lfo = false;
		bool has_filter_lfo = false;
		unsigned long random_seed = playback->playback_random_seed;
		real scale = playback->playback_scale;
		e_sound_channel_type channel_type = source->get_sound_channel_type();

		if (playback->filter
			&& (initialize || !realcmp(playback->playback_scale, source->m_playback_scale)))
		{
			s_platform_sound_source_filter const *filter = playback->filter;
			DSFILTERDESC filter_desc = { 0 };
			real left_frequency = sound_playback_parameter_get_value(&filter->left_filter_frequency, &random_seed, scale);
			real left_gain_db = sound_playback_parameter_get_value(&filter->left_filter_gain_db, &random_seed, scale);
			real right_frequency = sound_playback_parameter_get_value(&filter->right_filter_frequency, &random_seed, scale);
			real right_gain_db = sound_playback_parameter_get_value(&filter->right_filter_gain_db, &random_seed, scale);

			switch (filter->filter_type)
			{
			case _sound_filter_parametric_eq:
				filter_desc.dwMode = DSFILTER_MODE_PARAMEQ;
				filter_desc.dwQCoefficient = PIN(filter->filter_width, 0, k_maximum_filter_width);
				filter_desc.adwCoefficients[0] = dsound_frequency_to_filter_coefficient(left_frequency);
				filter_desc.adwCoefficients[1] = dsound_gain_to_filter_coefficient(left_gain_db);
				filter_desc.adwCoefficients[2] = dsound_frequency_to_filter_coefficient(right_frequency);
				filter_desc.adwCoefficients[3] = dsound_gain_to_filter_coefficient(right_gain_db);
				has_filter = true;
				break;
			case _sound_filter_dls2:
				filter_desc.dwMode = DSFILTER_MODE_DLS2;
				filter_desc.adwCoefficients[0] = dsound_frequency_to_filter_coefficient(left_frequency);
				filter_desc.adwCoefficients[1] = dsound_resonance_to_filter_coefficient(left_gain_db);
				filter_desc.adwCoefficients[2] = dsound_frequency_to_filter_coefficient(right_frequency);
				filter_desc.adwCoefficients[3] = dsound_resonance_to_filter_coefficient(right_gain_db);
				has_filter = true;
				break;
			case _sound_filter_both:
				if (channel_type == _sound_channel_source_mono)
				{
					filter_desc.dwMode = DSFILTER_MODE_MULTI;
					filter_desc.dwQCoefficient = PIN(filter->filter_width, 0, k_maximum_filter_width);
					filter_desc.adwCoefficients[0] = dsound_frequency_to_filter_coefficient(left_frequency);
					filter_desc.adwCoefficients[1] = dsound_resonance_to_filter_coefficient(left_gain_db);
					filter_desc.adwCoefficients[2] = dsound_frequency_to_filter_coefficient(right_frequency);
					filter_desc.adwCoefficients[3] = dsound_gain_to_filter_coefficient(right_gain_db);
					has_filter = true;
				}
				break;
			}

			if (has_filter)
			{
				source->m_stream->SetFilter(&filter_desc);
			}
		}

		if (initialize)
		{
			if (playback->pitch_lfo)
			{
				s_platform_sound_source_pitch_lfo const *pitch_lfo = playback->pitch_lfo;
				DSLFODESC lfo_desc = { 0 };

				lfo_desc.dwLFO = DSLFO_PITCH;

				real delay = sound_playback_parameter_get_value(&pitch_lfo->delay, &random_seed, scale);
				real frequency = sound_playback_parameter_get_value(&pitch_lfo->frequency, &random_seed, scale);
				real pitch_modulation = sound_playback_parameter_get_value(&pitch_lfo->pitch_modulation, &random_seed, scale);
				long lfo_value;

				lfo_value = real_to_long_chop(delay * DSOUND_SAMPLES_PER_SECOND / DSOUND_SAMPLES_PER_LFO_BLOCK);
				lfo_desc.dwDelay = PIN(lfo_value, DSLFO_DELAY_MIN, DSLFO_DELAY_MAX);
				lfo_value = real_to_long_chop(frequency * 65536.0f / 1500.0f);
				lfo_desc.dwDelta = PIN(lfo_value, DSLFO_DELTA_MIN, DSLFO_DELTA_MAX);
				lfo_value = real_to_long_chop(pitch_modulation * 128.0f);
				lfo_desc.lPitchModulation = PIN(lfo_value, DSLFO_PITCHMOD_MIN, DSLFO_PITCHMOD_MAX);

				source->m_stream->SetLFO(&lfo_desc);
				has_pitch_lfo = true;
			}

			if (playback->filter_lfo)
			{
				s_platform_sound_source_filter_lfo const *filter_lfo = playback->filter_lfo;
				DSLFODESC lfo_desc = { 0 };

				lfo_desc.dwLFO = DSLFO_MULTI;

				real delay = sound_playback_parameter_get_value(&filter_lfo->delay, &random_seed, scale);
				real frequency = sound_playback_parameter_get_value(&filter_lfo->frequency, &random_seed, scale);
				real cutoff_modulation = sound_playback_parameter_get_value(&filter_lfo->cutoff_modulation, &random_seed, scale);
				real gain_modulation = sound_playback_parameter_get_value(&filter_lfo->gain_modulation, &random_seed, scale);
				long lfo_value;

				lfo_value = real_to_long_chop(delay * DSOUND_SAMPLES_PER_SECOND / DSOUND_SAMPLES_PER_LFO_BLOCK);
				lfo_desc.dwDelay = PIN(lfo_value, DSLFO_DELAY_MIN, DSLFO_DELAY_MAX);
				lfo_value = real_to_long_chop(frequency * 65536.0f / 1500.0f);
				lfo_desc.dwDelta = PIN(lfo_value, DSLFO_DELTA_MIN, DSLFO_DELTA_MAX);
				lfo_value = real_to_long_chop(cutoff_modulation * 16.0f);
				lfo_desc.lFilterCutOffRange = PIN(lfo_value, DSLFO_FCRANGE_MIN, DSLFO_FCRANGE_MAX);
				lfo_value = real_to_long_chop(gain_modulation * 16.0f);
				lfo_desc.lAmplitudeModulation = PIN(lfo_value, DSLFO_AMPMOD_MIN, DSLFO_AMPMOD_MAX);

				source->m_stream->SetLFO(&lfo_desc);
				has_filter_lfo = true;
			}

			if (!has_filter)
			{
				DSFILTERDESC filter_desc = { 0 };

				filter_desc.dwMode = DSFILTER_MODE_BYPASS;
				source->m_stream->SetFilter(&filter_desc);
			}

			if (!has_pitch_lfo)
			{
				DSLFODESC lfo_desc = { 0 };

				lfo_desc.dwLFO = DSLFO_PITCH;
				source->m_stream->SetLFO(&lfo_desc);
			}

			if (!has_filter_lfo)
			{
				DSLFODESC lfo_desc = { 0 };

				lfo_desc.dwLFO = DSLFO_MULTI;
				source->m_stream->SetLFO(&lfo_desc);
			}
		}

		source->m_playback_scale = scale;
		dsound_set_effect_data(dsp_effect_header_from_data(playback->dsp_effect_data), playback->dsp_effect_size);
	}
}

static void __stdcall dsound_platform_source_callback(void *stream_context, void *packet_context, unsigned long status)
{
	if (packet_context)
	{
		long source_index = (long)stream_context;

		if (IN_RANGE(source_index, 0, g_dsound_globals->platform_source_count - 1))
		{
			c_platform_source_datum *source = platform_source_get(source_index);

			source->completion_callback(packet_context, status);
		}
		else
		{
			error(_error_silent, "callback invoked on an invalid channel (%d).", source_index);
		}
	}
}

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
	HRESULT result;

	if (!g_dsound_globals->initialized)
	{
		result = g_dsound_globals->direct_sound->SetPosition(DSOUND_POINT(properties->position), DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set listener position.");
		}

		g_dsound_globals->listener.position = properties->position;
	}

	if (!realcmp_epsilon(properties->forward.i, g_dsound_globals->listener.forward.i, 0.05f)
		|| !realcmp_epsilon(properties->forward.j, g_dsound_globals->listener.forward.j, 0.05f)
		|| !realcmp_epsilon(properties->forward.k, g_dsound_globals->listener.forward.k, 0.05f)
		|| !realcmp_epsilon(properties->up.i, g_dsound_globals->listener.up.i, 0.05f)
		|| !realcmp_epsilon(properties->up.j, g_dsound_globals->listener.up.j, 0.05f)
		|| !realcmp_epsilon(properties->up.k, g_dsound_globals->listener.up.k, 0.05f)
		|| !g_dsound_globals->initialized)
	{
		result = g_dsound_globals->direct_sound->SetOrientation(DSOUND_VECTOR(properties->forward), DSOUND_VECTOR(properties->up), DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set listener orientation.");
		}

		g_dsound_globals->listener.forward = properties->forward;
		g_dsound_globals->listener.up = properties->up;
	}

	long actual_reverb_count = MIN(k_number_of_listener_environments, properties->reverb_count);

	for (long reverb_index = 0; reverb_index < actual_reverb_count; reverb_index++)
	{
		s_platform_sound_listener_reverb const *reverb = &properties->reverbs[reverb_index];

		match_assert(THIS_FILE, 2193, reverb->reverb_settings);

		if (csmemcmp(reverb->reverb_settings, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *reverb->reverb_settings;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (csmemcmp(&g_dsound_globals->listener_environment_images[reverb_index], &reverb->azimuth_image, sizeof(s_sound_azimuth_image))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_images[reverb_index] = reverb->azimuth_image;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}

		if (!realcmp(g_dsound_globals->listener_environment_gains[reverb_index], reverb->gain)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = reverb->gain;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}

	sound_environment const *sound_environment_definition = SOUND_ENVIRONMENT_GET(NONE);

	for (long reverb_index = actual_reverb_count; reverb_index < k_number_of_listener_environments; reverb_index++)
	{
		if (csmemcmp(sound_environment_definition, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *sound_environment_definition;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (!realcmp(g_dsound_globals->listener_environment_gains[reverb_index], 0.0f)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = 0.0f;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}
}

static bool dsound_platform_voice_initialize(long voice_index)
{
	bool success = false;
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	DSBUFFERDESC buffer_description;
	HRESULT result;

	csmemset(&buffer_description, 0, sizeof(buffer_description));
	buffer_description.dwSize = sizeof(buffer_description);
	buffer_description.dwFlags = DSBCAPS_MIXIN | DSBCAPS_CTRL3D;

	result = g_dsound_globals->direct_sound->CreateSoundBuffer(&buffer_description, &voice->mixin_buffer, NULL);
	if (SUCCEEDED(result))
	{
		DSMIXBINVOLUMEPAIR mixbin_volumes[] =
		{
			{ DSMIXBIN_XTLK_FRONT_LEFT, DSBVOLUME_MAX },
			{ DSMIXBIN_XTLK_BACK_LEFT, DSBVOLUME_MAX },
			{ DSMIXBIN_XTLK_FRONT_RIGHT, DSBVOLUME_MAX },
			{ DSMIXBIN_XTLK_BACK_RIGHT, DSBVOLUME_MAX },
			{ DSMIXBIN_I3DL2, DSBVOLUME_MAX }
		};
		DSMIXBINS mixbins = { NUMBEROF(mixbin_volumes), mixbin_volumes };

		voice->mixin_buffer->SetMixBins(&mixbins);
		voice->mixbin = DSMIXBIN_SUBMIX;

		result = voice->mixin_buffer->SetMaxDistance(DS3D_MAXMAXDISTANCE, DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set voice max distance.");
		}

		result = voice->mixin_buffer->SetMinDistance(DS3D_MAXMINDISTANCE, DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set voice min distance.");
		}

		result = voice->mixin_buffer->SetRolloffFactor(DS3D_MINROLLOFFFACTOR, DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set voice rolloff factor.");
		}

		result = voice->mixin_buffer->SetDopplerFactor(DS3D_MINDOPPLERFACTOR, DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set voice doppler factor.");
		}

		result = voice->mixin_buffer->SetConeOutsideVolume(DSBVOLUME_MAX, DS3D_DEFERRED);
		if (FAILED(result))
		{
			dsound_error_internal(result, "couldn't set outside cone volume.");
		}

		success = true;
	}
	else
	{
		dsound_error_internal(result, "couldn't create 3d sound voice.");
	}

	voice->speaker_output_buffer = NULL;

	return success;
}

short dsound_xbox_allocate_effect_voice(e_dsound_mixbin mixbin, unsigned long flags)
{
	short voice_index = NONE;

	if (g_dsound_globals->platform_voice_count < MAXIMUM_SOUND_VOICES)
	{
		bool is_3d = TEST_FLAG(flags, _effect_voice_3d_bit);
		bool accumulate = TEST_FLAG(flags, _effect_voice_accumulate_bit);
		s_platform_voice_datum *voice;

		voice_index = g_dsound_globals->platform_voice_count;
		g_dsound_globals->platform_voice_count += 1;
		voice = platform_voice_get(voice_index);

		{
			DSBUFFERDESC description;
			HRESULT hr;

			csmemset(&description, 0, sizeof(description));
			description.dwSize = sizeof(description);
			description.dwFlags = DSBCAPS_FXIN2;
			description.dwInputMixBin = mixbin;

			hr = g_dsound_globals->direct_sound->CreateSoundBuffer(&description, &voice->speaker_output_buffer, NULL);
			if (SUCCEEDED(hr))
			{
				voice->speaker_output_buffer->SetVolume(DSBVOLUME_MAX);

				DSMIXBINS mixbins;
				DSMIXBINVOLUMEPAIR volume_pairs[] = { DSMIXBINVOLUMEPAIRS_DEFAULT_6CHANNEL };

				mixbins.lpMixBinVolumePairs = volume_pairs;
				mixbins.dwMixBinCount = NUMBEROF(volume_pairs);

				voice->speaker_output_buffer->SetMixBins(&mixbins);
				voice->speaker_output_buffer->Play(0, 0, 0);
			}
			else
			{
				dsound_error_internal(hr, "couldn't create speaker effect voice.");
			}
		}

		if (is_3d)
		{
			DSBUFFERDESC description;
			HRESULT hr;

			csmemset(&description, 0, sizeof(description));
			description.dwSize = sizeof(description);
			description.dwFlags = (accumulate ? DSBCAPS_FXIN2 : DSBCAPS_FXIN) | DSBCAPS_CTRL3D;
			description.dwInputMixBin = mixbin;

			hr = g_dsound_globals->direct_sound->CreateSoundBuffer(&description, &voice->mixin_buffer, NULL);
			if (SUCCEEDED(hr))
			{
				DSMIXBINS mixbins;
				DSMIXBINVOLUMEPAIR volume_pairs[] = { DSMIXBINVOLUMEPAIRS_DEFAULT_3D };

				mixbins.lpMixBinVolumePairs = volume_pairs;
				mixbins.dwMixBinCount = NUMBEROF(volume_pairs);

				voice->mixin_buffer->SetMixBins(&mixbins);
				voice->mixbin = mixbin;

				hr = voice->mixin_buffer->SetMaxDistance(FLT_MAX, DS3D_DEFERRED);
				if (FAILED(hr))
				{
					dsound_error_internal(hr, "couldn't set voice max distance.");
				}

				hr = voice->mixin_buffer->SetMinDistance(FLT_MAX, DS3D_DEFERRED);
				if (FAILED(hr))
				{
					dsound_error_internal(hr, "couldn't set voice min distance.");
				}

				if (accumulate)
				{
					voice->mixin_buffer->Play(0, 0, 0);
				}
			}
			else
			{
				dsound_error_internal(hr, "couldn't create 3d effect voice.");
				voice_index = NONE;
				g_dsound_globals->platform_voice_count -= 1;
			}
		}
		else
		{
			voice->mixin_buffer = NULL;
		}
	}

	return voice_index;
}

static void dsound_platform_voice_dispose(long voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);

	if (voice->mixin_buffer)
	{
		voice->mixin_buffer->Release();
		voice->mixin_buffer = NULL;
	}

	if (voice->speaker_output_buffer)
	{
		voice->speaker_output_buffer->Release();
		voice->speaker_output_buffer = NULL;
	}
}

bool platform_sound_voice_is_idle_async(long voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	unsigned long status;

	match_assert(THIS_FILE, 2428, voice->mixin_buffer);

	voice->mixin_buffer->GetStatus(&status);

	return !(status & DSBSTATUS_PLAYING);
}

void platform_sound_voice_update_properties(long voice_index, s_platform_sound_voice_update_definition const *update_properties)
{
	HRESULT hr;
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	bool force_update = false;
	bool initialize = !(voice->initialized && g_dsound_globals->initialized);

	match_assert(THIS_FILE, 2451, voice->mixin_buffer);

	bool underwater = TEST_FLAG(update_properties->flags, _platform_sound_voice_underwater_bit);
	real occlusion = update_properties->occlusion;
	real obstruction = update_properties->obstruction;

	if (initialize
		|| !realcmp_epsilon(update_properties->position.x, voice->position.x, 0.05f)
		|| !realcmp_epsilon(update_properties->position.y, voice->position.y, 0.05f)
		|| !realcmp_epsilon(update_properties->position.z, voice->position.z, 0.05f))
	{
		hr = voice->mixin_buffer->SetPosition(
			DSOUND_POINT(update_properties->position),
			DS3D_DEFERRED);

		if (FAILED(hr))
		{
			dsound_error_internal(hr, "couldn't set channel position.");
		}

		voice->position = update_properties->position;
	}

	if (initialize
		|| !realcmp_epsilon(occlusion, voice->occlusion, 0.001f)
		|| !realcmp_epsilon(obstruction, voice->obstruction, 0.001f)
		|| voice->underwater != underwater
		|| force_update)
	{
		if (initialize || voice->underwater != underwater || update_properties->obstruction_interpolation_speed <= 0.0f)
		{
			voice->obstruction = obstruction;
		}
		else
		{
			interpolate_scalar(&voice->obstruction, obstruction, update_properties->obstruction_interpolation_speed);
		}

		if (initialize || voice->underwater != underwater || update_properties->occlusion_interpolation_speed <= 0.0f)
		{
			voice->occlusion = occlusion;
		}
		else
		{
			interpolate_scalar(&voice->occlusion, occlusion, update_properties->occlusion_interpolation_speed);
		}

		voice->underwater = underwater;
		dsound_platform_voice_update_I3DL2_properties(voice_index, update_properties->reverb_gain_db);
	}

	voice->initialized = true;
}

void platform_sound_voice_initialize_properties(long voice_index)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);

	voice->initialized = false;
}

void platform_sound_set_global_environment_parameters(s_sound_global_environment_parameters const *global_environment)
{
	g_dsound_globals->global_environment.direct_gain = PIN(global_environment->direct_gain, 0.0f, 1.0f);
	g_dsound_globals->global_environment.direct_hf_gain = PIN(global_environment->direct_hf_gain, 0.0f, 1.0f);
	g_dsound_globals->global_environment.reverb_gain = PIN(global_environment->reverb_gain, 0.0f, 1.0f);
	g_dsound_globals->global_environment.reverb_hf_gain = PIN(global_environment->reverb_hf_gain, 0.0f, 1.0f);
	g_dsound_globals->global_environment.speaker_filter_frequency = global_environment->speaker_filter_frequency;
	g_dsound_globals->global_environment.speaker_filter_gain = global_environment->speaker_filter_gain;

	g_supermix_reverb.reverb.lDirect = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_gain, DSBVOLUME_MAX);
	g_supermix_reverb.reverb.lDirectHF = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_hf_gain, DSBVOLUME_MAX);
	g_supermix_reverb.reverb.flRoomRolloffFactor = 0.0f;
	g_supermix_reverb.reverb.Obstruction.flLFRatio = 0.0f;
	g_supermix_reverb.reverb.Occlusion.flLFRatio = 0.25f;
	g_supermix_reverb.reverb.lRoom = dsound_volume_from_gain(g_dsound_globals->global_environment.reverb_gain, DSBVOLUME_MAX);
	g_supermix_reverb.reverb.lRoom = PIN(g_supermix_reverb.reverb.lRoom, DSBVOLUME_MIN, DSBVOLUME_MAX);
	g_supermix_reverb.reverb.lRoomHF = g_supermix_reverb.reverb.lRoom;
	g_supermix_reverb.filter_frequency = g_dsound_globals->global_environment.speaker_filter_frequency;
	g_supermix_reverb.filter_gain = g_dsound_globals->global_environment.speaker_filter_gain;

	for (long voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
	{
		s_platform_voice_datum *voice = platform_voice_get(voice_index);

		voice->initialized = false;
	}

	g_supermix_reverb_dirty = true;
}

static void dsound_platform_voice_update_I3DL2_properties(long voice_index, real_decibel reverb_gain_db)
{
	s_platform_voice_datum *voice = platform_voice_get(voice_index);
	real_decibel room_gain_db = reverb_gain_db;
	DSI3DL2BUFFER properties;

	csmemset(&properties, 0, sizeof(properties));
	properties.lDirect = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_gain, DSBVOLUME_MAX);
	properties.lDirectHF = dsound_volume_from_gain(g_dsound_globals->global_environment.direct_hf_gain, DSBVOLUME_MAX);
	properties.flRoomRolloffFactor = 0.0f;
	properties.Obstruction.flLFRatio = 0.0f;
	properties.Occlusion.flLFRatio = 0.25f;
	properties.lRoom = dsound_volume_from_gain_db_default(room_gain_db) + dsound_volume_from_gain(g_dsound_globals->global_environment.reverb_gain, DSBVOLUME_MAX);
	properties.lRoom = PIN(properties.lRoom, DSBVOLUME_MIN, DSBVOLUME_MAX);
	properties.lRoomHF = properties.lRoom;
	properties.Obstruction.lHFLevel = dsound_obstruction_from_obstruction(voice->obstruction);
	properties.Occlusion.lHFLevel = dsound_occlusion_from_occlusion(voice->occlusion);
	voice->mixin_buffer->SetI3DL2Source(&properties, DS3D_DEFERRED);

	{
		DSFILTERDESC filter_properties;

		filter_properties.dwMode = DSFILTER_MODE_DLS2;
		filter_properties.dwQCoefficient = 0;
		filter_properties.adwCoefficients[0] = dsound_frequency_to_filter_coefficient((real)g_supermix_reverb.filter_frequency);
		filter_properties.adwCoefficients[1] = dsound_resonance_to_filter_coefficient(g_supermix_reverb.filter_gain);
		filter_properties.adwCoefficients[2] = 0;
		filter_properties.adwCoefficients[3] = 0;
		voice->mixin_buffer->SetFilter(&filter_properties);
	}
}

static void create_oscillator_buffer(IDirectSoundBuffer **out_buffer)
{
	IDirectSoundBuffer *buffer = NULL;
	WAVEFORMATEX wfx;
	DSMIXBINS mixbins;
	DSBUFFERDESC buffer_desc;
	DSMIXBINVOLUMEPAIR mixbin_volume;
	HRESULT hr;
	void *buffer_data;

	csmemset(&wfx, 0, sizeof(wfx));
	wfx.wFormatTag = WAVE_FORMAT_PCM;
	wfx.nChannels = 1;
	wfx.nSamplesPerSec = 1000;
	wfx.nAvgBytesPerSec = 1000;
	wfx.nBlockAlign = 1;
	wfx.wBitsPerSample = 8;
	wfx.cbSize = 0;

	csmemset(&buffer_desc, 0, sizeof(buffer_desc));
	buffer_desc.dwSize = sizeof(buffer_desc);
	buffer_desc.dwBufferBytes = 0;
	buffer_desc.lpwfxFormat = &wfx;
	buffer_desc.lpMixBins = &mixbins;
	mixbins.dwMixBinCount = 1;
	mixbins.lpMixBinVolumePairs = &mixbin_volume;
	mixbin_volume.dwMixBin = DSMIXBIN_FXSEND_3;
	mixbin_volume.lVolume = DSBVOLUME_MAX;

	hr = DirectSoundCreateBuffer(&buffer_desc, &buffer);
	match_assert(THIS_FILE, 2638, SUCCEEDED(hr));

	buffer_data = runtime_state_malloc("oscillator buffer data", NULL, k_oscillator_sample_buffer_size);
	match_assert(THIS_FILE, 2641, buffer_data);

	csmemset(buffer_data, 0, k_oscillator_sample_buffer_size);
	buffer->SetBufferData(buffer_data, k_oscillator_sample_buffer_size);
	buffer->SetHeadroom(0);
	buffer->SetVolume(DSBVOLUME_MIN);
	buffer->Play(0, 0, DSBPLAY_LOOPING);

	*out_buffer = buffer;
}

void dsound_error_internal(long error_code, char *format)
{
	char temporary[4096];
	char const *error_string = "<unknown error>";
	va_list arglist;

	va_start(arglist, format);
	cvsnzprintf(temporary, sizeof(temporary), format, arglist);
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

			string[0] = '\0';
			draw_string_set_tab_stops(NULL, 0);

			{
				DSVOICEPROPS osc_voice_properties[k_number_of_dsound_oscillators];
				DSCAPS caps;

				g_dsound_globals->direct_sound->GetCaps(&caps);
				g_dsound_globals->oscillator_buffers[0]->GetVoiceProperties(&osc_voice_properties[0]);
				g_dsound_globals->oscillator_buffers[1]->GetVoiceProperties(&osc_voice_properties[1]);

				csnzappendf(string, sizeof(string), "Free 2d voices: %d|n", caps.dwFree2DBuffers);
				csnzappendf(string, sizeof(string), "Free 3d voices: %d|n", caps.dwFree3DBuffers);
				csnzappendf(string, sizeof(string), "Sound memory: %d|n", caps.dwMemoryAllocated);
				csnzappendf(string, sizeof(string), "oscillator volumes: %.1f, %.1f|n",
					osc_voice_properties[0].MixBinVolumePairs[0].lVolume / 100.0f,
					osc_voice_properties[1].MixBinVolumePairs[0].lVolume / 100.0f);
			}

			for (long voice_index = 0; voice_index < g_dsound_globals->platform_voice_count; voice_index++)
			{
				s_platform_voice_datum *voice = platform_voice_get(voice_index);

				if (voice->mixin_buffer && !platform_sound_voice_is_idle_async(voice_index))
				{
					DSVOICEPROPS voice_properties;

					voice->mixin_buffer->GetVoiceProperties(&voice_properties);
					csnzappendf(string, sizeof(string), "v%d: %d b:%1.2f c:%1.2f",
						voice_index,
						voice_properties.l3DDopplerPitch,
						voice->obstruction,
						voice->occlusion);
					csstrnzcat(string, "|n", sizeof(string));
				}
			}

			{
				long line_index;
				c_static_flags<MAXIMUM_SOUND_SOURCES> new_sources;

				new_sources.clear();

				for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
				{
					c_platform_source_datum *source = platform_source_get(source_index);
					unsigned long status;

					source->m_stream->GetStatus(&status);
					new_sources.set(source_index, source->can_show_in_debug() && (status & (DSSTREAMSTATUS_PLAYING | DSSTREAMSTATUS_PAUSED)));
				}

				for (long i = 0; i < NUMBEROF(g_debug_display_source_indices); i++)
				{
					long source_index = g_debug_display_source_indices[i];

					if (source_index != NONE)
					{
						if (new_sources.test(source_index))
						{
							new_sources.set(source_index, false);
						}
						else
						{
							g_debug_display_source_indices[i] = NONE;
						}
					}
				}

				line_index = 0;
				for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
				{
					if (new_sources.test(source_index))
					{
						while (line_index < NUMBEROF(g_debug_display_source_indices) && g_debug_display_source_indices[line_index] != NONE)
						{
							line_index++;
						}

						if (line_index < NUMBEROF(g_debug_display_source_indices))
						{
							g_debug_display_source_indices[line_index] = (short)source_index;
						}
						else
						{
							break;
						}
					}
				}

				for (long i = 0; i < NUMBEROF(g_debug_display_source_indices); i++)
				{
					long source_index = g_debug_display_source_indices[i];

					if (source_index != NONE)
					{
						c_platform_source_datum *source = platform_source_get(source_index);
						DSVOICEPROPS properties;
						unsigned long status;
						XMEDIAINFO info;

						source->m_stream->GetStatus(&status);
						source->m_stream->GetVoiceProperties(&properties);
						source->m_stream->GetInfo(&info);

						csnzappendf(string, sizeof(string), "s%d: %s%s%s%s fp: %1.1f 3p: %1.1f vol: %1.1f %d %s:%d(%s:%d)",
							source_index,
							(status & DSSTREAMSTATUS_PAUSED) ? "(paused) " : "",
							"",
							"",
							source->flushing() ? "(flush) " : "",
							source->m_first_person_gain_db.to_real(),
							source->m_output_3d_gain_db.to_real(),
							source->m_gain_db.to_real(),
							properties.lPitch,
							source->m_sound_queue[0] ? sound_permutation_chunk_get_debug_name(source->m_sound_queue[0]) : "",
							source->m_sound_queue[0] ? sound_permutation_chunk_get_debug_index(source->m_sound_queue[0]) : NONE,
							source->m_sound_queue[1] ? sound_permutation_chunk_get_debug_name(source->m_sound_queue[1]) : "",
							source->m_sound_queue[1] ? sound_permutation_chunk_get_debug_index(source->m_sound_queue[1]) : NONE);
					}

					csstrnzcat(string, "|n", sizeof(string));
				}
			}

			render_debug_string(string);
		}

		if (false)
		{
			char string[k_debug_string_length];
			long valid_count;

			string[0] = '\0';

			short tab_stops[] = { 320 };
			draw_string_set_tab_stops(tab_stops, NUMBEROF(tab_stops));

			long class_counts[NUMBER_OF_SOUND_CLASSES] = { 0 };

			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				c_platform_source_datum *source = platform_source_get(source_index);

				if (source->m_sound_queue[0])
				{
					long sound_definition_index = sound_cache_sound_get_owner_tag_index(source->m_sound_queue[0]);

					if (sound_definition_index != NONE)
					{
						s_cache_file_sound_definition *sound = sound_definition_get(sound_definition_index);

						class_counts[sound->class_index]++;
					}
				}
			}

			valid_count = 0;
			for (long class_index = 0; class_index < NUMBER_OF_SOUND_CLASSES; class_index++)
			{
				if (sound_class_names[class_index][0])
				{
					valid_count++;

					if (class_counts[class_index])
					{
						csnzappendf(string, sizeof(string), "%s: %d|t", sound_class_names[class_index], class_counts[class_index]);
					}

					if (!(valid_count & 1))
					{
						csstrnzcat(string, "|n", sizeof(string));
					}
				}
			}

			render_debug_string(string);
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

			g_dsound_globals->direct_sound->GetOutputLevels(&speaker_output_levels, FALSE);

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

			rasterizer_debug_end();
			rasterizer_debug_begin_screenspace();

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

						real bar_level = gain;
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
						real_argb_color colors[4] =
						{
							{ 1.0f, 0.0f, 1.0f, 0.0f },
							{ 1.0f, 0.0f, 1.0f, 0.0f },
							{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f },
							{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f }
						};

						rasterizer_debug_quad_screenspace(bar_points, colors, NUMBEROF(bar_points));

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
							real_argb_color peak_colors[4] =
							{
								{ 1.0f, 1.0f, 1.0f, 0.0f },
								{ 1.0f, 1.0f, 1.0f, 0.0f },
								{ 1.0f, bar_level, 1.0f - bar_level, 0.0f },
								{ 1.0f, bar_level, 1.0f - bar_level, 0.0f }
							};

							rasterizer_debug_quad_screenspace(peak_points, peak_colors, NUMBEROF(peak_points));
						}

						{
							bool draw_peak = true;
							unsigned long elapsed_time = time - g_last_peak_output_time[output_type][speaker_index];
							real_argb_color color = *global_real_argb_red;

							if (level_sources[output_type][speaker_index] == k_full_scale_output_level)
							{
								g_last_peak_output_time[output_type][speaker_index] = time;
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

								rasterizer_debug_quad_screenspace(points, &color, 1);
							}
						}
					}
				}
			}

			rasterizer_debug_end_screenspace();
			rasterizer_debug_begin(true);
		}

		draw_string_set_tab_stops(NULL, 0);

		if (false)
		{
			rasterizer_debug_end();
			rasterizer_debug_begin_screenspace();

			long dsp_effect_index = platform_sound_effect_dsp_index_from_name(_string_id_sfx_mono_distortion);

			if (dsp_effect_index != NONE)
			{
				DSFX_DISTORTION_PARAMS params;

				g_dsound_globals->direct_sound->GetEffectData(dsp_effect_index, 0, &params, sizeof(params));

				long const k_sample_count = 256;
				s_biquad_filter biquads[2];
				point2d pre_response_curve[k_sample_count];
				point2d post_response_curve[k_sample_count];
				point2d total_response_curve[k_sample_count];
				point2d pre_unity_line[2];
				point2d pre_base_line[2];
				point2d post_unity_line[2];
				point2d post_base_line[2];

				biquads[0].a1 = dsound_dsp_dword_to_float(params.dwPreFilterA1);
				biquads[0].a2 = dsound_dsp_dword_to_float(params.dwPreFilterA2);
				biquads[0].b0 = dsound_dsp_dword_to_float(params.dwPreFilterB0);
				biquads[0].b1 = dsound_dsp_dword_to_float(params.dwPreFilterB1);
				biquads[0].b2 = dsound_dsp_dword_to_float(params.dwPreFilterB2);
				biquads[1].a1 = dsound_dsp_dword_to_float(params.dwPostFilterA1);
				biquads[1].a2 = dsound_dsp_dword_to_float(params.dwPostFilterA2);
				biquads[1].b0 = dsound_dsp_dword_to_float(params.dwPostFilterB0);
				biquads[1].b1 = dsound_dsp_dword_to_float(params.dwPostFilterB1);
				biquads[1].b2 = dsound_dsp_dword_to_float(params.dwPostFilterB2);

				for (long sample_index = 0; sample_index < k_sample_count; sample_index++)
				{
					real normalized_frequency = sample_index / (real)k_sample_count;
					real pre_gain = calculate_biquad_frequency_response(&biquads[0], normalized_frequency);
					real post_gain = calculate_biquad_frequency_response(&biquads[1], normalized_frequency);
					real scale = dsound_dsp_dword_to_float(params.dwGain);
					real final_gain = fabs(scale) * pre_gain * post_gain;
					real pre_gain_in_db = log10f(MAX(pre_gain, 0.0005f)) * 20.0f;
					real post_gain_in_db = log10f(MAX(post_gain, 0.0005f)) * 20.0f;
					real overall_gain_in_db = log10f(MAX(final_gain, 0.0005f)) * 20.0f;
					real pre_gain_fraction = normalize_and_clamp_linear(-64.0f, 20.0f, pre_gain_in_db, true);
					real post_gain_fraction = normalize_and_clamp_linear(-64.0f, 20.0f, post_gain_in_db, true);
					real overall_gain_fraction = normalize_and_clamp_linear(-64.0f, 20.0f, overall_gain_in_db, true);

					pre_response_curve[sample_index].x = render.camera.window_bounds.x0 + sample_index * 2;
					pre_response_curve[sample_index].y = (short)((render.camera.window_bounds.y0 + render.camera.window_bounds.y1) / 2 - pre_gain_fraction * 120.0f);
					post_response_curve[sample_index].x = render.camera.window_bounds.x0 + sample_index * 2;
					post_response_curve[sample_index].y = (short)(render.camera.window_bounds.y1 - post_gain_fraction * 120.0f);
					total_response_curve[sample_index].x = render.camera.window_bounds.x0 + sample_index * 2;
					total_response_curve[sample_index].y = (short)(render.camera.window_bounds.y1 - overall_gain_fraction * 120.0f);
				}

				pre_unity_line[0].x = render.camera.window_bounds.x0;
				pre_unity_line[1].x = render.camera.window_bounds.x1;
				pre_unity_line[0].y = (short)((render.camera.window_bounds.y0 + render.camera.window_bounds.y1) / 2 - normalize_and_clamp_linear(-64.0f, 20.0f, 0.0f, true) * 120.0f);
				pre_unity_line[1].y = pre_unity_line[0].y;

				post_unity_line[0].x = render.camera.window_bounds.x0;
				post_unity_line[1].x = render.camera.window_bounds.x1;
				post_unity_line[0].y = (short)(render.camera.window_bounds.y1 - normalize_and_clamp_linear(-64.0f, 20.0f, 0.0f, true) * 120.0f);
				post_unity_line[1].y = post_unity_line[0].y;

				pre_base_line[0].x = render.camera.window_bounds.x0;
				pre_base_line[1].x = render.camera.window_bounds.x1;
				pre_base_line[0].y = (render.camera.window_bounds.y0 + render.camera.window_bounds.y1) / 2;
				pre_base_line[1].y = pre_base_line[0].y;

				post_base_line[0].x = render.camera.window_bounds.x0;
				post_base_line[1].x = render.camera.window_bounds.x1;
				post_base_line[0].y = render.camera.window_bounds.y1;
				post_base_line[1].y = post_base_line[0].y;

				rasterizer_debug_linestrip_screenspace(pre_unity_line, NUMBEROF(pre_unity_line), global_real_argb_lightblue);
				rasterizer_debug_linestrip_screenspace(pre_base_line, NUMBEROF(pre_base_line), global_real_argb_lightblue);
				rasterizer_debug_linestrip_screenspace(pre_response_curve, k_sample_count, global_real_argb_cyan);
				rasterizer_debug_linestrip_screenspace(post_unity_line, NUMBEROF(post_unity_line), global_real_argb_pink);
				rasterizer_debug_linestrip_screenspace(post_base_line, NUMBEROF(post_base_line), global_real_argb_pink);
				rasterizer_debug_linestrip_screenspace(post_response_curve, k_sample_count, global_real_argb_salmon);
				rasterizer_debug_linestrip_screenspace(total_response_curve, k_sample_count, global_real_argb_yellow);
			}

			rasterizer_debug_end_screenspace();
			rasterizer_debug_begin(true);
		}
	}
}
