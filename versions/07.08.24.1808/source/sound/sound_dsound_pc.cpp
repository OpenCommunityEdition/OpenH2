/* ---------- headers */

#include "cseries/cseries.h"
#ifndef TAG_BUILD
#include <stdio.h> /* only for the number of its declarations: it decides the registers in some functions */
#endif
#include "cache/sound_cache.h"
#include "cseries/cseries_errors.h"
#include "cseries/cseries_windows.h"
#include "cseries/debug_memory.h"
#include "cseries/profile.h"
#include "cseries/runtime_state.h"
#ifndef TAG_BUILD
#include "interface/audio_settings.h"
#endif
#include "math/color_math.h"
#include "math/integer_math.h"
#include "math/real_math.h"
#include "memory/data.h"
#include "memory/static_arrays.h"
#include "rasterizer/rasterizer_debug.h"
#include "render/render.h"
#include "render/render_debug.h"
#include "sound/platform_sound.h"
#include "sound/platform_sound_effect_definitions.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include "sound/sound_classes.h"
#include "sound/sound_definitions.h"
#include "sound/sound_dsound_pc_default_mixbin_config.h"
#include "sound/sound_dsound_pc_mixbin_config.h"
#include "sound/sound_dsound_pc_source.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/sound_environment_definitions.h"
#include "sound/sound_manager.h"
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_xbox_shell.h"
#include "tag_files/tag_groups.h"
#include "text/draw_string.h"

#include <objbase.h>
#include <stddef.h>
#include <stdlib.h>
#include <string.h>

/* Sound for Windows: the interface of the Xbox's DirectSound code on top of the Miles Sound System. */

/* ---------- constants */

#define THIS_FILE "..\\sound\\sound_dsound_pc.cpp"

#define WAVE_FORMAT_XBOX_ADPCM 0x0069
#define WAVE_FORMAT_WINDOWS_MEDIA 0x0161

enum
{
	k_number_of_dsound_oscillators = 2,
	k_number_of_listener_environments = 2,
	k_number_of_debug_display_lines = 128,
	k_number_of_debug_sound_environment_parameters = 12,
	k_maximum_miles_speakers = 6,

	/* ADPCM blocks hold 64 samples in 36 bytes for each channel. */
	k_adpcm_samples_per_block = 64,
	k_adpcm_bytes_per_block = 36,

	k_maximum_trace_text_length = 256,
	k_maximum_trace_depth = 128,

	k_device_check_frame_count = 30,
	k_reverb_update_interval = 48,

	k_maximum_volume = 10,
	k_low_pass_frequency_threshold = 1200
};

#define DSOUND_SAMPLES_PER_SECOND 48000.0f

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
	k_effect_type_distortion = 4,
	k_effect_type_i3dl2_reverb = 12
};

/* the order of the options that the player has, the names are guesses */
enum e_speaker_configuration
{
	_speaker_configuration_default = 0,
	_speaker_configuration_headphones,
	_speaker_configuration_stereo,
	_speaker_configuration_quadraphonic,
	_speaker_configuration_5_1,
	k_number_of_speaker_configurations
};

/* what AIL_open_digital_driver gets for them, the names are guesses */
enum
{
	_miles_driver_stereo = 2,
	_miles_driver_default = 16,
	_miles_driver_headphones = 32,
	_miles_driver_quadraphonic = 80,
	_miles_driver_5_1 = 96
};

enum
{
	_dsound_source_status_playing = 0x10000,
	_dsound_source_status_paused = 0x20000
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

static real const k_reverb_gain_epsilon = 0.01f;
static real const k_reverb_decay_time_epsilon = 0.1f;
static real const k_reverb_delay_epsilon = 0.01f;
static real const k_reverb_damping_epsilon = 0.01f;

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

/* Miles has the y axis upwards. */
#define DSOUND_POINT(point) ((point).x), ((point).z), ((point).y)
#define DSOUND_VECTOR(vector) ((vector).i), ((vector).k), ((vector).j)

#define SOUND_ENVIRONMENT_GET(index) \
	((index) == NONE ? &default_sound_environment : sound_environment_get(index))

/* ---------- types */

/* The interfaces of the Windows Core Audio API that are used here: the SDK of this compiler does not have them. */

struct IAudioSessionControl;
struct IMMDeviceCollection;
struct IPropertyStore;
struct IMMNotificationClient;

enum
{
	_audio_data_flow_render = 0,
	_audio_device_role_console = 0,
	_audio_device_state_active = 1
};

struct ISimpleAudioVolume : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE SetMasterVolume(real level, GUID const *event_context) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetMasterVolume(real *level) = 0;
	virtual HRESULT STDMETHODCALLTYPE SetMute(BOOL mute, GUID const *event_context) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetMute(BOOL *mute) = 0;
};

struct IAudioSessionManager : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE GetAudioSessionControl(GUID const *session, DWORD flags, IAudioSessionControl **control) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetSimpleAudioVolume(GUID const *session, DWORD flags, ISimpleAudioVolume **volume) = 0;
};

struct IMMDevice : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE Activate(IID const &id, DWORD context, PROPVARIANT *parameters, void **object) = 0;
	virtual HRESULT STDMETHODCALLTYPE OpenPropertyStore(DWORD access, IPropertyStore **properties) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetId(WCHAR **id) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetState(DWORD *state) = 0;
};

struct IMMDeviceEnumerator : public IUnknown
{
	virtual HRESULT STDMETHODCALLTYPE EnumAudioEndpoints(long data_flow, DWORD state_mask, IMMDeviceCollection **devices) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDefaultAudioEndpoint(long data_flow, long role, IMMDevice **device) = 0;
	virtual HRESULT STDMETHODCALLTYPE GetDevice(WCHAR const *id, IMMDevice **device) = 0;
	virtual HRESULT STDMETHODCALLTYPE RegisterEndpointNotificationCallback(IMMNotificationClient *client) = 0;
	virtual HRESULT STDMETHODCALLTYPE UnregisterEndpointNotificationCallback(IMMNotificationClient *client) = 0;
};

struct s_dsound_globals_definition
{
	bool initialized;
	bool surround_sound_enabled;
	byte unknown02[0x2];
	short platform_source_count;
	c_dsound_source platform_source_data[MAXIMUM_SOUND_SOURCES];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
	platform_sound_listener_properties listener;
	sound_environment listener_environments[k_number_of_listener_environments];
	real listener_environment_gains[k_number_of_listener_environments];
	s_sound_azimuth_image listener_environment_images[k_number_of_listener_environments];
	c_static_array<bool, k_number_of_listener_environments> listener_environments_dirty;
	bool listener_environment_gains_dirty[k_number_of_listener_environments];
	/* nothing uses these: the names of the first two and the last two members come from the version for the Xbox */
	s_dsound_sound_mix_config sound_mix_config;
	s_dsound_speaker_config speaker_config;
	byte unknown6954[0x18];
	c_static_array<long, k_number_of_dsound_oscillators> oscillator_function_identifiers;
	IDirectSound *direct_sound;
	c_dsound_mixbin_config *mixbin_config;
	s_sound_global_environment_parameters global_environment;
	unsigned long effects_processor_reset_count;
	HDIGDRIVER stereo_driver;
	HDIGDRIVER mono_driver;
	byte wanted_speaker_configuration;
	byte speaker_configuration;
	long speaker_count;
	byte volume;
	IMMDeviceEnumerator *device_enumerator;
	IMMDevice *device;
	IAudioSessionManager *audio_session_manager;
	ISimpleAudioVolume *audio_volume;
	bool low_pass_enabled;
	long low_pass_frequency_threshold;
	short current_master_reverb_type;
	real current_dry_gain;
	real current_wet_gain;
	real current_reverb_time;
	real current_reverb_predelay;
	real current_reverb_damping;
	unsigned long last_reverb_update_time;
};

/* a member of the reverb definition that can be changed while the game runs */
struct s_sound_environment_source_parameter
{
	long offset;
	real lower_bound;
	real upper_bound;
	real scale;
	bool is_real;
};

/* The next three have the layout of the Xbox's DirectSound: DSI3DL2BUFFER, DSI3DL2LISTENER and DSOUTPUTLEVELS. */
struct s_dsound_i3dl2_filter
{
	long lHFLevel;
	real flLFRatio;
};

struct s_dsound_i3dl2_buffer
{
	long lDirect;
	long lDirectHF;
	long lRoom;
	long lRoomHF;
	real flRoomRolloffFactor;
	s_dsound_i3dl2_filter Obstruction;
	s_dsound_i3dl2_filter Occlusion;
};

struct s_dsound_i3dl2_listener
{
	long lRoom;
	long lRoomHF;
	real flRoomRolloffFactor;
	real flDecayTime;
	real flDecayHFRatio;
	long lReflections;
	real flReflectionsDelay;
	long lReverb;
	real flReverbDelay;
	real flDiffusion;
	real flDensity;
	real flHFReference;
};

struct s_dsound_output_levels
{
	unsigned long dwAnalogLeftTotalPeak;
	unsigned long dwAnalogRightTotalPeak;
	unsigned long dwAnalogLeftTotalRMS;
	unsigned long dwAnalogRightTotalRMS;
	unsigned long dwDigitalFrontLeftPeak;
	unsigned long dwDigitalFrontCenterPeak;
	unsigned long dwDigitalFrontRightPeak;
	unsigned long dwDigitalBackLeftPeak;
	unsigned long dwDigitalBackRightPeak;
	unsigned long dwDigitalLowFrequencyPeak;
	unsigned long dwDigitalFrontLeftRMS;
	unsigned long dwDigitalFrontCenterRMS;
	unsigned long dwDigitalFrontRightRMS;
	unsigned long dwDigitalBackLeftRMS;
	unsigned long dwDigitalBackRightRMS;
	unsigned long dwDigitalLowFrequencyRMS;
};

struct s_speaker_reverb_definition
{
	s_dsound_i3dl2_buffer reverb;
	long filter_frequency;
	real filter_gain;
};

struct s_dsound_reverb_effect_description
{
	long effect_type;
	s_dsound_i3dl2_listener I3DL2Reverb;
};

struct s_dsound_source_format
{
	WAVEFORMATEX wfx;
	byte extra[32];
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

static c_dsound_source *platform_source_get(long index);
static bool dsound_platform_source_initialize(long source_index, long channel_type);
static void dsound_platform_waveformat_initialize(long channel_type, WAVEFORMATEX *out_waveformat);
static void dsound_platform_source_dispose(long source_index);
static s_platform_sound_dsp_effect_header const *dsp_effect_header_from_data(unsigned long const *effect_data);
static void dsound_set_effect_data(s_platform_sound_dsp_effect_header const *effect_header, long effect_data_size, c_dsound_source *source);
static void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize);

/* ---------- globals */

static long const g_reverb_dsp_indices[k_number_of_listener_environments] =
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

static GUID const IID_IAudioSessionManager = { 0xBFA971F1, 0x4D5E, 0x40BB, { 0x93, 0x5E, 0x96, 0x70, 0x39, 0xBF, 0xBE, 0xE4 } };
static GUID const CLSID_MMDeviceEnumerator = { 0xBCDE0395, 0xE52F, 0x467C, { 0x8E, 0x3D, 0xC4, 0x57, 0x92, 0x91, 0x69, 0x2E } };
static GUID const IID_IMMDeviceEnumerator = { 0xA95664D2, 0x9614, 0x4F35, { 0xA7, 0x46, 0xDE, 0x8D, 0xB6, 0x36, 0x17, 0xE6 } };

s_speaker_reverb_definition g_supermix_reverb =
{
	{ 0, 0, 0, 0, 0.0f, { 0, 0.0f }, { 0, 0.25f } },
	8000,
	0.0f
};

static real g_master_volume_scale = 1.0f;

/* The source that each line of the debug display shows, or NONE. */
static short g_debug_display_source_indices[k_number_of_debug_display_lines];
unsigned long g_last_peak_output_time[k_number_of_speaker_output_types][k_number_of_speaker_meters];
bool enable_pc_sound;
bool g_platform_sound_debug_sound_environment;
bool g_platform_debug_sound_environment_dirty;
s_dsound_globals_definition *g_dsound_globals;
c_default_dsound_mixbin_config g_default_mixbin_config;
sound_environment g_debug_sound_environment = default_sound_environment;

static unsigned long g_reported_miles_delay;
static long g_last_miles_delay_report_time;
static bool g_miles_delay_changed;
static unsigned long g_maximum_miles_delay;

/* ---------- code */

void platform_sound_set_debug_sound_environment_parameter(long parameter_index, real new_value)
{
	if (_tmpl_IN_RANGE<long>(parameter_index, 0, k_number_of_debug_sound_environment_parameters - 1))
	{
		((real *)&g_debug_sound_environment.room_intensity_db)[parameter_index] = new_value;
		fix_sound_environment(&g_debug_sound_environment);
		g_platform_debug_sound_environment_dirty = true;
	}
}

void platform_sound_set_sound_environment_source_parameter(long parameter_index, real parameter_value)
{
	if (_tmpl_IN_RANGE<long>(parameter_index, 0, NUMBEROF(g_sound_environment_source_parameters) - 1))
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
	}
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

HDIGDRIVER *dsound_get_stereo_driver(void)
{
	return &g_dsound_globals->stereo_driver;
}

HDIGDRIVER *dsound_get_mono_driver(void)
{
	return &g_dsound_globals->mono_driver;
}

void platform_sound_set_volume(byte volume)
{
	if (g_dsound_globals && g_dsound_globals->audio_volume)
	{
		if (volume == k_maximum_volume)
		{
			g_dsound_globals->audio_volume->SetMute(TRUE, NULL);
		}
		else
		{
			real attenuation = (real)PIN(volume, 0, k_maximum_volume);
			real level = 1.0f - attenuation / 10.0f;

			level *= g_master_volume_scale;
			g_dsound_globals->audio_volume->SetMute(FALSE, NULL);
			g_dsound_globals->audio_volume->SetMasterVolume(level, NULL);
		}

		g_dsound_globals->volume = volume;
	}
}

byte platform_sound_get_volume(void)
{
	if (g_dsound_globals)
	{
		return g_dsound_globals->volume;
	}
	else
	{
		return 0;
	}
}

void platform_sound_set_speaker_configuration(byte speaker_configuration)
{
	if (g_dsound_globals)
	{
		g_dsound_globals->wanted_speaker_configuration = speaker_configuration;
	}
}

byte platform_sound_get_speaker_configuration(void)
{
	if (g_dsound_globals)
	{
		return g_dsound_globals->wanted_speaker_configuration;
	}
	else
	{
		return _speaker_configuration_default;
	}
}

platform_sound_listener_properties const *dsound_get_listener(void)
{
	if (g_dsound_globals)
	{
		return &g_dsound_globals->listener;
	}
	else
	{
		return NULL;
	}
}

bool platform_sound_initialize(s_sound_preferences const *preferences)
{
	HRESULT result = S_OK;
	bool success = true;
	s_system_memory_information memory_information;

	g_dsound_globals = (s_dsound_globals_definition *)runtime_state_malloc("dsound globals", NULL, sizeof(s_dsound_globals_definition));
	match_malloc_assert(THIS_FILE, 536, g_dsound_globals);
	csmemset(g_dsound_globals, 0, sizeof(s_dsound_globals_definition));
	g_dsound_globals->initialized = false;
	match_assert(THIS_FILE, 541, preferences);

	csmemset(g_last_peak_output_time, 0, sizeof(g_last_peak_output_time));
	csmemset(g_debug_display_source_indices, NONE, sizeof(g_debug_display_source_indices));

	system_debug_memory_internal("after everything else", THIS_FILE, 551);
	shell_sound_memory_initialize();
	BEGIN_TRACKING_NONHEAP_ALLOCATION(&memory_information);

	result = CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER, IID_IMMDeviceEnumerator, (void **)&g_dsound_globals->device_enumerator);
	if (FAILED(result))
	{
		success = false;
		sound_disable();
		goto done;
	}

	result = g_dsound_globals->device_enumerator->GetDefaultAudioEndpoint(_audio_data_flow_render, _audio_device_role_console, &g_dsound_globals->device);
	if (FAILED(result))
	{
		success = false;
		sound_disable();
		goto done;
	}

	result = g_dsound_globals->device->Activate(IID_IAudioSessionManager, CLSCTX_ALL, NULL, (void **)&g_dsound_globals->audio_session_manager);
	if (FAILED(result))
	{
		success = false;
		sound_disable();
		goto done;
	}

	result = g_dsound_globals->audio_session_manager->GetSimpleAudioVolume(NULL, 0, &g_dsound_globals->audio_volume);
	if (FAILED(result))
	{
		success = false;
		sound_disable();
		goto done;
	}

#ifndef TAG_BUILD
	audio_settings_read();
#endif
	success = success && platform_sound_initialize_sources(preferences);
	if (!success)
	{
		sound_disable();
		goto done;
	}

	END_TRACKING_NONHEAP_ALLOCATION(&memory_information, platform_source_get(0), 618, "dsound", "platform sources");

	{
		platform_sound_listener_properties properties;

		csmemset(&properties, 0, sizeof(properties));
		properties.forward = *global_forward3d;
		properties.up = *global_up3d;
		platform_sound_listener_set_properties(&properties);
	}

	g_dsound_globals->global_environment.direct_gain = 1.0f;
	g_dsound_globals->global_environment.direct_hf_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_gain = 1.0f;
	g_dsound_globals->global_environment.reverb_hf_gain = 1.0f;
	g_dsound_globals->global_environment.speaker_filter_frequency = 8000;
	g_dsound_globals->global_environment.speaker_filter_gain = 0.0f;
	g_dsound_globals->low_pass_frequency_threshold = k_low_pass_frequency_threshold;

done:

	if (success)
	{
		g_dsound_globals->initialized = true;
	}
	else
	{
		platform_sound_dispose();
	}

	system_debug_memory_internal("after everything else sound related", THIS_FILE, 654);

	return success;
}

static c_dsound_source *platform_source_get(long index)
{
	match_assert(THIS_FILE, 244, index>=0 && index<g_dsound_globals->platform_source_count);
	match_assert(THIS_FILE, 245, index<MAXIMUM_SOUND_SOURCES);

	return &g_dsound_globals->platform_source_data[index];
}

static void WINAPI miles_trace_callback(char *text, long nest_depth)
{
	char spacing_text[k_maximum_trace_depth + 1];
	char cleaned_text[k_maximum_trace_text_length + 1];
	long length;

	strcpy_s(cleaned_text, sizeof(cleaned_text), text);
	length = strlen(cleaned_text);
	if (cleaned_text[length - 1] == '\n')
	{
		cleaned_text[length - 1] = '\0';
	}

	csmemset(spacing_text, ' ', sizeof(spacing_text));
	nest_depth = MIN(nest_depth, k_maximum_trace_depth);
	spacing_text[nest_depth] = '\0';

	OutputDebugStringA("Miles: ");
	OutputDebugStringA(spacing_text);
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
}

void sound_set_trace_callback_level(long level)
{
	AIL_register_trace_callback(miles_trace_callback, level);
}

static void miles_delay_update(void)
{
	unsigned long delay = AIL_get_timer_highest_delay();

	if (delay > g_maximum_miles_delay)
	{
		g_maximum_miles_delay = delay;
		g_miles_delay_changed = true;
	}

	if (g_miles_delay_changed)
	{
		long time = system_milliseconds();

		if (time > g_last_miles_delay_report_time + 1000)
		{
			g_last_miles_delay_report_time = time;
			error(_error_silent, "Miles reports a max delay of %d (assuming ms)", g_maximum_miles_delay);
			g_reported_miles_delay = g_maximum_miles_delay;
			g_miles_delay_changed = false;
		}
	}
}

void sound_dump_miles_debug(void)
{
	miles_delay_update();
}

bool platform_sound_initialize_sources(s_sound_preferences const *preferences)
{
	bool success = true;
	unsigned long driver_flags;

	g_dsound_globals->speaker_configuration = g_dsound_globals->wanted_speaker_configuration;
	driver_flags = _miles_driver_default;

	switch (g_dsound_globals->speaker_configuration)
	{
	case _speaker_configuration_default:
		driver_flags = _miles_driver_default;
		break;
	case _speaker_configuration_headphones:
		driver_flags = _miles_driver_headphones;
		break;
	case _speaker_configuration_stereo:
		driver_flags = _miles_driver_stereo;
		break;
	case _speaker_configuration_quadraphonic:
		driver_flags = _miles_driver_quadraphonic;
		break;
	case _speaker_configuration_5_1:
		driver_flags = _miles_driver_5_1;
		break;
	}

	AIL_set_redist_directory("*.\\");
	AIL_startup();
	sound_set_trace_callback_level(0);

	g_dsound_globals->stereo_driver = AIL_open_digital_driver(44100, 16, driver_flags, 0);
	if (!g_dsound_globals->stereo_driver)
	{
		AIL_shutdown();

		return false;
	}

	g_dsound_globals->mono_driver = AIL_open_digital_driver(44100, 16, driver_flags, 0);
	if (!g_dsound_globals->mono_driver)
	{
		AIL_shutdown();

		return false;
	}

	AIL_speaker_configuration(g_dsound_globals->mono_driver, NULL, &g_dsound_globals->speaker_count, NULL, NULL);

	if (g_dsound_globals->speaker_count > 2)
	{
		g_dsound_globals->surround_sound_enabled = true;

		if (g_dsound_globals->speaker_count == k_maximum_miles_speakers)
		{
			real dry_level_array[k_maximum_miles_speakers] = { 1.0f, 1.0f, 1.0f, 1.0f, 1.0f, 1.0f };
			real wet_level_array[k_maximum_miles_speakers] = { 1.0f, 1.0f, 0.0f, 1.0f, 1.0f, 1.0f };

			AIL_set_speaker_reverb_levels(g_dsound_globals->stereo_driver, wet_level_array, dry_level_array, k_maximum_miles_speakers);
			AIL_set_speaker_reverb_levels(g_dsound_globals->mono_driver, wet_level_array, dry_level_array, k_maximum_miles_speakers);
		}
	}
	else
	{
		g_dsound_globals->surround_sound_enabled = false;
	}

	{
		short sound_channel_counts[k_number_of_sound_channel_source_types] = { (short)preferences->mono_count, (short)preferences->stereo_count, 1 };

		for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
		{
			long first_source_index = g_dsound_globals->platform_source_count;

			g_dsound_globals->source_first_indices[channel_type] = g_dsound_globals->platform_source_count;
			g_dsound_globals->platform_source_count += sound_channel_counts[channel_type];

			for (long source_index = 0; success && source_index < sound_channel_counts[channel_type]; source_index++)
			{
				success = success && dsound_platform_source_initialize(first_source_index + source_index, channel_type);
			}

			g_dsound_globals->source_last_indices[channel_type] = g_dsound_globals->platform_source_count - 1;
		}
	}

	for (long oscillator_index = 0; oscillator_index < k_number_of_dsound_oscillators; oscillator_index++)
	{
		g_dsound_globals->oscillator_function_identifiers[oscillator_index] = NONE;
	}

	return success;
}

bool platform_sound_speaker_configuration_changed(void)
{
	bool changed = false;

	if (!sound_is_disabled())
	{
		changed = g_dsound_globals->speaker_configuration != g_dsound_globals->wanted_speaker_configuration;
	}

	return changed;
}

long dsound_get_speaker_count(void)
{
	return g_dsound_globals->speaker_count;
}

void platform_sound_reset(void)
{
}

bool platform_sound_surround_sound_enabled(void)
{
	return g_dsound_globals->surround_sound_enabled;
}

static void dsound_dispose_audio_device(void)
{
	if (!sound_is_disabled())
	{
		if (g_dsound_globals->device_enumerator)
		{
			g_dsound_globals->device_enumerator->Release();
			g_dsound_globals->device_enumerator = NULL;
		}

		if (g_dsound_globals->device)
		{
			g_dsound_globals->device->Release();
			g_dsound_globals->device = NULL;
		}

		if (g_dsound_globals->audio_session_manager)
		{
			g_dsound_globals->audio_session_manager->Release();
			g_dsound_globals->audio_session_manager = NULL;
		}

		if (g_dsound_globals->audio_volume)
		{
			g_dsound_globals->audio_volume->Release();
			g_dsound_globals->audio_volume = NULL;
		}
	}
}

void platform_sound_dispose_sources(void)
{
	if (!sound_is_disabled())
	{
		platform_sound_flush();

		if (g_dsound_globals->platform_source_data)
		{
			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				dsound_platform_source_dispose(source_index);
			}

			g_dsound_globals->platform_source_count = 0;
		}

		g_dsound_globals->initialized = false;
	}
}

void platform_sound_dispose_drivers(void)
{
	if (!sound_is_disabled())
	{
		g_dsound_globals->stereo_driver = NULL;
		g_dsound_globals->mono_driver = NULL;
		AIL_shutdown();
	}
}

void platform_sound_dispose(void)
{
	platform_sound_dispose_sources();
	dsound_dispose_audio_device();
	platform_sound_dispose_drivers();
}

void platform_sound_codec_initialize(e_map_memory_configuration configuration)
{
}

void platform_sound_codec_dispose(void)
{
}

bool platform_sound_codec_available(void)
{
	return true;
}

void platform_sound_codec_set_memory_size(bool use_large_size)
{
}

void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 986, _countof(g_dsound_globals->platform_source_data) >= g_dsound_globals->platform_source_count);

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		source->debug_sound_cache(debugger);
	}
}

void platform_sound_begin_scene(void)
{
}

/* builds the effect of the Xbox and gives it to nobody */
void update_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index, sound_environment const *environment)
{
	s_dsound_reverb_effect_description effect_description;

	effect_description.effect_type = k_effect_type_i3dl2_reverb;

	real_decibel sound_room_gain_db = real_gain_to_decibels(sound_global_room_gain);

	effect_description.I3DL2Reverb.lRoom = dsound_volume_from_gain_db_default(environment->room_intensity_db + sound_room_gain_db);
	effect_description.I3DL2Reverb.lRoomHF = dsound_volume_from_gain_db_default(environment->room_intensity_hf_db + sound_room_gain_db);
	effect_description.I3DL2Reverb.flRoomRolloffFactor = environment->room_rolloff_factor;
	effect_description.I3DL2Reverb.flDecayTime = environment->decay_time;
	effect_description.I3DL2Reverb.flDecayHFRatio = environment->decay_hf_ratio;
	effect_description.I3DL2Reverb.lReflections = dsound_volume_from_gain_db(environment->reflections_intensity_db + sound_room_gain_db, 1000);
	effect_description.I3DL2Reverb.flReflectionsDelay = environment->reflections_delay;
	effect_description.I3DL2Reverb.lReverb = dsound_volume_from_gain_db(environment->reverb_intensity_db + sound_room_gain_db, 2000);
	effect_description.I3DL2Reverb.flReverbDelay = environment->reverb_delay;
	effect_description.I3DL2Reverb.flDiffusion = environment->diffusion * 100.0f;
	effect_description.I3DL2Reverb.flDensity = environment->density * 100.0f;
	effect_description.I3DL2Reverb.flHFReference = environment->hf_reference;
}

void reset_reverb(_DSP_IMAGE_halofx_FX_INDICES dsp_effect_index)
{
	s_dsound_reverb_effect_description effect_description;

	effect_description.effect_type = k_effect_type_i3dl2_reverb;

	/* the default preset of I3DL2 */
	s_dsound_i3dl2_listener I3DL2Reverb = { -1000, -100, 0.0f, 1.49f, 0.83f, -2602, 0.007f, 200, 0.011f, 100.0f, 100.0f, 5000.0f };

	effect_description.I3DL2Reverb = I3DL2Reverb;
}

real azimuth_intersection(real start_a, real end_a, real start_b, real end_b)
{
	real intersection = MIN(end_a, end_b) - MAX(start_a, start_b);

	return MAX(intersection, 0.0f);
}

static bool dsound_reinitialize(void)
{
	HRESULT result;
	bool success = true;

	platform_sound_dispose_sources();
	dsound_dispose_audio_device();

	result = CoCreateInstance(CLSID_MMDeviceEnumerator, NULL, CLSCTX_INPROC_SERVER, IID_IMMDeviceEnumerator, (void **)&g_dsound_globals->device_enumerator);
	if (FAILED(result))
	{
		success = false;
		sound_disable();

		return success;
	}

	result = g_dsound_globals->device_enumerator->GetDefaultAudioEndpoint(_audio_data_flow_render, _audio_device_role_console, &g_dsound_globals->device);
	if (FAILED(result))
	{
		success = false;
		sound_disable();

		return success;
	}

	result = g_dsound_globals->device->Activate(IID_IAudioSessionManager, CLSCTX_ALL, NULL, (void **)&g_dsound_globals->audio_session_manager);
	if (FAILED(result))
	{
		success = false;
		sound_disable();

		return success;
	}

	result = g_dsound_globals->audio_session_manager->GetSimpleAudioVolume(NULL, 0, &g_dsound_globals->audio_volume);
	if (FAILED(result))
	{
		success = false;
		sound_disable();

		return success;
	}

#ifndef TAG_BUILD
	audio_settings_read();
#endif

	s_sound_preferences const *preferences;

	read_sound_preferences(&preferences);
	success = success && platform_sound_initialize_sources(preferences);
	if (!success)
	{
		sound_disable();

		return success;
	}

	platform_sound_listener_properties properties;

	csmemset(&properties, 0, sizeof(properties));
	properties.forward = *global_forward3d;
	properties.up = *global_up3d;
	platform_sound_listener_set_properties(&properties);

	return success;
}

void platform_sound_end_scene(void)
{
	static char frame_count = 0;
	DWORD dwState;
	s_sound_preferences const *current_sound_preferences;

	read_sound_preferences(&current_sound_preferences);

	if (frame_count++ > k_device_check_frame_count ? 1 : 0)
	{
		frame_count = 0;

		if (g_dsound_globals->device->GetState(&dwState) == S_OK && dwState != _audio_device_state_active)
		{
			if (dsound_reinitialize())
			{
				g_dsound_globals->initialized = true;
			}
			else
			{
				platform_sound_dispose();
			}

			return;
		}
	}

	miles_delay_update();

	if (g_platform_sound_debug_sound_environment)
	{
		if (g_platform_debug_sound_environment_dirty)
		{
			reset_reverb(GraphSecondaryI3DL2_I3DL2Reverb);
			update_reverb(GraphI3DL2_I3DL2Reverb, &g_debug_sound_environment);
			g_platform_debug_sound_environment_dirty = false;
		}
	}
	else if (current_sound_preferences->reverb_enable)
	{
		if (!g_dsound_globals->last_reverb_update_time
			|| system_milliseconds() - g_dsound_globals->last_reverb_update_time >= k_reverb_update_interval)
		{
			for (long reverb_index = 0; reverb_index < k_number_of_listener_environments; reverb_index++)
			{
				match_assert(THIS_FILE, 1210, IN_RANGE(reverb_index, 0, (long)_countof(g_reverb_dsp_indices)-1));
				match_assert(THIS_FILE, 1211, IN_RANGE(reverb_index, 0, (long)_countof(g_reverb_gain_dsp_state_offsets)-1));
				match_assert(THIS_FILE, 1212, IN_RANGE(reverb_index, 0, (long)_countof(g_dsound_globals->listener_environments)-1));
				match_assert(THIS_FILE, 1213, IN_RANGE(reverb_index, 0, (long)_countof(g_dsound_globals->listener_environment_gains)-1));

				if (g_dsound_globals->listener_environments_dirty[reverb_index])
				{
					update_reverb((_DSP_IMAGE_halofx_FX_INDICES)g_reverb_dsp_indices[reverb_index], &g_dsound_globals->listener_environments[reverb_index]);
					g_dsound_globals->listener_environments_dirty[reverb_index] = false;
				}
			}

			long dominant_reverb_index = 0;
			real azimuth_gain[k_number_of_listener_environments] = { 0.0f };

			if (g_sound_manager_globals->active_reverbs[1].reverb_gain > 0.0f || g_sound_manager_globals->active_reverbs[0].reverb_gain > 0.0f)
			{
				if (g_sound_manager_globals->active_reverbs[0].reverb_gain > 0.0f)
				{
					azimuth_gain[0] = interpolate_linear(g_sound_manager_globals->active_reverbs[0].azimuth_image.gain_fraction, 1.0f, g_sound_manager_globals->active_reverbs[0].azimuth_image.pitch_factor);
					azimuth_gain[0] = PIN(azimuth_gain[0], 0.0f, 1.0f);
				}

				if (g_sound_manager_globals->active_reverbs[1].reverb_gain > 0.0f)
				{
					azimuth_gain[1] = interpolate_linear(g_sound_manager_globals->active_reverbs[1].azimuth_image.gain_fraction, 1.0f, g_sound_manager_globals->active_reverbs[1].azimuth_image.pitch_factor);
					azimuth_gain[1] = PIN(azimuth_gain[1], 0.0f, 1.0f);
				}

				dominant_reverb_index = azimuth_gain[1] > azimuth_gain[0] ? 1 : 0;
			}

			long other_reverb_index = !dominant_reverb_index;
			sound_environment const *reverb_settings_dominant = SOUND_ENVIRONMENT_GET(g_sound_manager_globals->active_reverbs[dominant_reverb_index].sound_environment_index);
			sound_environment const *reverb_settings_other = SOUND_ENVIRONMENT_GET(g_sound_manager_globals->active_reverbs[other_reverb_index].sound_environment_index);
			real dominant_weight = 1.0f;
			real other_weight = 0.0f;

			if (reverb_settings_other->priority != NONE && !realcmp(g_sound_manager_globals->active_reverbs[other_reverb_index].reverb_gain, 0.0f))
			{
				s_sound_azimuth_image const *dominant_image = &g_sound_manager_globals->active_reverbs[dominant_reverb_index].azimuth_image;
				s_sound_azimuth_image const *other_image = &g_sound_manager_globals->active_reverbs[other_reverb_index].azimuth_image;
				real dominant_angle = abs(dominant_image->end_angle - dominant_image->start_angle);
				real other_angle = abs(other_image->end_angle - other_image->start_angle);

				if (dominant_angle + other_angle != 0.0f)
				{
					dominant_weight = dominant_angle / (dominant_angle + other_angle);
				}

				other_weight = 1.0f - dominant_weight;
			}

			bool reverb_type_changed = false;
			bool reverb_changed = false;

			if (!g_dsound_globals->last_reverb_update_time
				|| g_dsound_globals->current_master_reverb_type != reverb_settings_dominant->priority)
			{
				g_dsound_globals->current_master_reverb_type = reverb_settings_dominant->priority;
				reverb_type_changed = true;
			}

			if (g_dsound_globals->current_master_reverb_type == NONE)
			{
				if (reverb_type_changed
					|| !realcmp(g_dsound_globals->current_dry_gain, 1.0f)
					|| !realcmp(g_dsound_globals->current_wet_gain, 0.0f))
				{
					g_dsound_globals->current_dry_gain = 1.0f;
					g_dsound_globals->current_wet_gain = 0.0f;
					AIL_set_digital_master_reverb_levels(g_dsound_globals->mono_driver, 1.0f, 0.0f);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->stereo_driver, 1.0f, 0.0f);
					reverb_changed = true;
				}
			}
			else
			{
				static real last_other_weight = -1.0f;
				static real last_dominant_weight = -1.0f;
				static long last_other_type = NONE;
				static long last_dominant_type = NONE;

				match_assert(THIS_FILE, 1317, g_dsound_globals->current_master_reverb_type == reverb_settings_dominant->priority);

				if (reverb_settings_dominant->priority != last_dominant_type
					|| reverb_settings_other->priority != last_other_type
					|| dominant_weight != last_dominant_weight
					|| other_weight != last_other_weight)
				{
					last_dominant_type = reverb_settings_dominant->priority;
					last_other_type = reverb_settings_other->priority;
					last_dominant_weight = dominant_weight;
					last_other_weight = other_weight;
					error(_error_silent, "sound: reverb levels (%d: %f, %d: %f)", reverb_settings_dominant->priority, dominant_weight, reverb_settings_other->priority, other_weight);
				}

				real room_intensity_db = reverb_settings_dominant->room_intensity_db.db * dominant_weight + reverb_settings_other->room_intensity_db.db * other_weight;
				real reflections_intensity_db = reverb_settings_dominant->reflections_intensity_db.db * dominant_weight + reverb_settings_other->reflections_intensity_db.db * other_weight;
				real dry_gain = (room_intensity_db + 100.0f) / 100.0f;

				match_assert(THIS_FILE, 1357, dry_gain >= 0.0f && dry_gain <= 1.0f);
				dry_gain = PIN(dry_gain, 0.0f, 1.0f);

				real wet_gain = (reflections_intensity_db + 100.0f) / 110.0f;

				match_assert(THIS_FILE, 1361, wet_gain >= 0.0f && wet_gain <= 1.0f);
				wet_gain = PIN(wet_gain, 0.0f, 1.0f);

				real decay_hf_ratio = reverb_settings_dominant->decay_hf_ratio * dominant_weight + reverb_settings_other->decay_hf_ratio * other_weight;
				real reverb_damping = decay_hf_ratio / 2.0f;
				real reverb_time = reverb_settings_dominant->decay_time * dominant_weight + reverb_settings_other->decay_time * other_weight;
				real reverb_predelay = reverb_settings_dominant->reverb_delay * dominant_weight + reverb_settings_other->reverb_delay * other_weight;

				if (reverb_type_changed
					|| !_realcmp(g_dsound_globals->current_dry_gain, dry_gain, k_reverb_gain_epsilon)
					|| !_realcmp(g_dsound_globals->current_wet_gain, wet_gain, k_reverb_gain_epsilon)
					|| !_realcmp(g_dsound_globals->current_reverb_time, reverb_time, k_reverb_decay_time_epsilon)
					|| !_realcmp(g_dsound_globals->current_reverb_predelay, reverb_predelay, k_reverb_delay_epsilon)
					|| !_realcmp(g_dsound_globals->current_reverb_damping, reverb_damping, k_reverb_damping_epsilon))
				{
					g_dsound_globals->current_dry_gain = dry_gain;
					g_dsound_globals->current_wet_gain = wet_gain;
					g_dsound_globals->current_reverb_time = reverb_time;
					g_dsound_globals->current_reverb_predelay = reverb_predelay;
					g_dsound_globals->current_reverb_damping = reverb_damping;
					AIL_set_room_type(g_dsound_globals->mono_driver, g_dsound_globals->current_master_reverb_type);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->mono_driver, dry_gain, wet_gain);
					AIL_set_digital_master_reverb(g_dsound_globals->mono_driver, reverb_time, reverb_predelay, reverb_damping);
					AIL_set_room_type(g_dsound_globals->stereo_driver, g_dsound_globals->current_master_reverb_type);
					AIL_set_digital_master_reverb_levels(g_dsound_globals->stereo_driver, dry_gain, wet_gain);
					AIL_set_digital_master_reverb(g_dsound_globals->stereo_driver, reverb_time, reverb_predelay, reverb_damping);
					reverb_changed = true;
				}
			}

			if (reverb_changed)
			{
				g_dsound_globals->last_reverb_update_time = system_milliseconds();
			}
			else
			{
				g_dsound_globals->last_reverb_update_time = system_milliseconds() - k_reverb_update_interval;
			}
		}
	}

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		if (source->m_playing_chunk)
		{
			long definition_index = sound_cache_sound_get_owner_tag_index(source->m_playing_chunk);

			if (definition_index != NONE)
			{
				sound_definition const *definition = sound_definition_get(definition_index);

				match_assert(THIS_FILE, 1432, definition);
				source->set_can_show_in_debug(!sound_class_debug_get(definition->class_index)->suppress_channel_debug);
			}
		}

		source->verify();
		source->update();
	}
}

void platform_sound_flush(void)
{
	if (!sound_is_disabled())
	{
		for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
		{
			c_dsound_source *source = platform_source_get(source_index);

			source->stop();
		}
	}
}

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	match_assert(THIS_FILE, 1464, out_platform_status);
	csmemset(out_platform_status, 0, sizeof(*out_platform_status));

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		match_assert(THIS_FILE, 1471, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));
		out_platform_status->sources_by_state[source->m_state].set(source_index, true);
	}

	for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		out_platform_status->source_first_indices[channel_type] = g_dsound_globals->source_first_indices[channel_type];
		out_platform_status->source_last_indices[channel_type] = g_dsound_globals->source_last_indices[channel_type];
	}
}

static bool dsound_platform_source_initialize(long source_index, long channel_type)
{
	c_dsound_source *source = platform_source_get(source_index);
	byte wfex[sizeof(WAVEFORMATEX) + 32];

	csmemset(wfex, 0, sizeof(wfex));
	dsound_platform_waveformat_initialize(channel_type, (WAVEFORMATEX *)wfex);

	return source->initialize((WAVEFORMATEX *)wfex, (short)channel_type);
}

static void dsound_platform_waveformat_initialize(long channel_type, WAVEFORMATEX *out_waveformat)
{
	match_assert(THIS_FILE, 497, out_waveformat);

	if (channel_type != _sound_channel_source_codec)
	{
		out_waveformat->wFormatTag = WAVE_FORMAT_XBOX_ADPCM;
		out_waveformat->wBitsPerSample = 4;
		out_waveformat->nChannels = (WORD)(channel_type == _sound_channel_source_stereo ? 2.0f : 1.0f);
		out_waveformat->nBlockAlign = out_waveformat->nChannels * k_adpcm_bytes_per_block;
#ifdef TAG_BUILD
		out_waveformat->nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
#else
		{
			WAVEFORMATEX *__restrict format = out_waveformat;
			format->nSamplesPerSec = sound_samples_per_second(_sound_sample_rate_44k);
		}
#endif
		out_waveformat->nAvgBytesPerSec = out_waveformat->nSamplesPerSec / k_adpcm_samples_per_block * out_waveformat->nBlockAlign;
		out_waveformat->cbSize = 2;
	}
	else
	{
		out_waveformat->wFormatTag = WAVE_FORMAT_WINDOWS_MEDIA;
		out_waveformat->nChannels = 2;
		out_waveformat->nSamplesPerSec = 44100;
		out_waveformat->nAvgBytesPerSec = 16002;
		out_waveformat->nBlockAlign = 5945;
		out_waveformat->wBitsPerSample = 16;
		out_waveformat->cbSize = 10;
	}
}

static void dsound_platform_source_dispose(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->dispose();
}

void platform_sound_pause(void)
{
}

void platform_sound_unpause(void)
{
}

void platform_sound_source_pause(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->pause_channel();
}

void platform_sound_source_prepare_for_unpause(long source_index, long start_offset)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->stop();
	source->prepare_for_unpause(start_offset);
	source->set_initialized(false);
	source->set_3d_ready(false);
}

void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound)
{
	static profile_section profile_section_sound_source_queue = { "sound_source_queue", NONE, true };

	match_assert(THIS_FILE, 1541, sound);

	c_dsound_source *source = platform_source_get(source_index);

	profile_enter(profile_section_sound_source_queue);
	source->queue_sound(sound);
	profile_exit(profile_section_sound_source_queue);
}

bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	c_dsound_source *source = platform_source_get(source_index);

	return source->verify_sounds(sound, queued_sound);
}

void platform_sound_source_signal_complete(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->signal_complete();
}

void platform_sound_source_stop(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	source->stop();
}

short platform_sound_source_get_state(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	return (short)source->get_state();
}

bool platform_sound_source_is_playing(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	return source->get_state() > _sound_source_idle;
}

real platform_sound_source_get_bend(long source_index, e_sound_sample_rate reference_sample_rate)
{
	c_dsound_source *source = platform_source_get(source_index);
	real bend = 1.0f;

	switch (reference_sample_rate)
	{
	case _sound_sample_rate_44k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_44k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_22k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_22k) * (1.0f / 4096.0f));
		break;
	case _sound_sample_rate_32k:
		bend = power_2((source->m_pitch_offset - k_dsound_base_pitch_32k) * (1.0f / 4096.0f));
		break;
	default:
		match_unreachable(THIS_FILE, 1609);
	}

	return bend;
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback)
{
	c_dsound_source *source = platform_source_get(source_index);

	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), true);
	source->set_initialized(false);
	platform_sound_source_update_properties(source_index, source_properties, NULL, false);
	source->set_initialized(true);
}

void platform_sound_source_update_3d(long source_index, long sound_index, s_platform_sound_voice_update_definition const *update)
{
	c_dsound_source *source = platform_source_get(source_index);
	bool force_update = !source->get_3d_ready() || !g_dsound_globals->initialized;

	if (!source->is_mono() && !source->m_weapon_sound)
	{
		if (force_update)
		{
			sound_datum const *sound = (sound_datum const *)datum_get(g_sound_data, sound_index);
			sound_definition const *definition = sound_definition_get(sound->definition_index);

			match_assert(THIS_FILE, 1661, definition);

			if (definition->class_index >= _sound_class_weapon_fire && definition->class_index <= _sound_class_weapon_animation)
			{
				source->m_weapon_sound = true;
			}
			else
			{
				source->set_3d_ready(true);

				return;
			}
		}
		else
		{
			return;
		}
	}

	source->set_position(&update->position);
	source->set_obstruction(&update->obstruction);
	source->set_occlusion(&update->occlusion);
	source->set_obstruction_speed(&update->obstruction_interpolation_speed);
	source->set_occlusion_speed(&update->occlusion_interpolation_speed);
	source->update_3d(force_update);
	source->set_3d_ready(true);
}

void platform_sound_source_initialize_3d(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	if (!source->is_mono())
	{
		return;
	}

	source->initialize_3d();
}

void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, bool gain_only)
{
	c_dsound_source *source = platform_source_get(source_index);

	match_assert(THIS_FILE, 1802, source_properties->gain_db<=k_maximum_sound_gain_db);

	bool force_update = !source->initialized() || !g_dsound_globals->initialized;
	real_decibel true_gain_db = MAX(source_properties->gain_db, k_minimum_sound_gain_db);
	bool suppress_speaker_output = source_properties->flags.test(_platform_sound_source_suppress_default_output_bit);
	s_platform_sound_source_volumes source_volumes;

	source_volumes.flags.set(_dsound_source_volume_use_center_channel_bit, source_properties->flags.test(_platform_sound_source_use_center_channel_bit));
	source_volumes.flags.set(_dsound_source_volume_bypass_global_effects_bit, source_properties->flags.test(_platform_sound_source_bypass_global_effects_bit));
	source_volumes.flags.set(_dsound_source_volume_ambient_mix_bit, source_properties->flags.test(_platform_sound_source_ambient_mix_bit));
	source_volumes.flags.set(_dsound_source_volume_ignore_stereo_headroom_bit, source_properties->flags.test(_platform_sound_source_ignore_stereo_headroom_bit));

	SET_FLAG(source->m_flags, _dsound_source_suppress_default_output_bit, suppress_speaker_output);

	if (source_properties->flags.test(_platform_sound_source_override_speaker_output_bit))
	{
		source_volumes.override_speaker_gain_db = source_properties->override_speaker_gain_db;

		real total_power = 0.0f;

		for (long speaker_index = 0; speaker_index < k_number_of_positional_speakers; speaker_index++)
		{
			real gain = real_decibels_to_gain(source_volumes.override_speaker_gain_db[speaker_index]);

			total_power += gain * gain;
		}

		source_volumes.first_person_gain_db = real_gain_to_decibels(square_root(total_power));
		source_volumes.reverb_gain_db = source_properties->reverb_gain_db;
		source_volumes.flags.set(_dsound_source_volume_override_speaker_output_bit, true);
	}
	else
	{
		if (!source_properties->flags.test(_platform_sound_source_suppress_default_output_bit))
		{
			source_volumes.first_person_gain_db = source_properties->first_person_gain_db;
			source_volumes.reverb_gain_db = source_properties->reverb_gain_db;
			source_volumes.left_stereo_mix_db = source_properties->left_stereo_mix_db;
			source_volumes.right_stereo_mix_db = source_properties->right_stereo_mix_db;
			source_volumes.flags.set(_dsound_source_volume_default_output_bit, true);
		}

		if (source_properties->output_3d)
		{
			source_volumes.output_3d_gain_db = source_properties->output_3d_gain_db;
			source_volumes.flags.set(_dsound_source_volume_3d_output_bit, true);
		}
	}

	if (source_properties->output_3d && !source_volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
	{
		if (!source_properties->flags.test(_platform_sound_source_use_center_channel_bit))
		{
			true_gain_db += source_properties->output_3d_gain_db;
			source->set_speaker_mode(_dsound_source_speaker_mode_all);
		}
		else
		{
			source->set_speaker_mode(_dsound_source_speaker_mode_center);
		}
	}
	else
	{
		switch (source_properties->effect_type)
		{
		case _sound_output_front_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_front);
			break;
		case _sound_output_rear_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_rear);
			break;
		case _sound_output_center_speakers:
			source->set_speaker_mode(_dsound_source_speaker_mode_center);
			break;
		}

		if (source_volumes.flags.test(_dsound_source_volume_override_speaker_output_bit))
		{
			true_gain_db = source_volumes.first_person_gain_db + source_volumes.reverb_gain_db;
			source->set_speaker_mode(_dsound_source_speaker_mode_all);
		}
		else if (source_volumes.flags.test(_dsound_source_volume_default_output_bit))
		{
			if (source_volumes.flags.test(_dsound_source_volume_ambient_mix_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_ambient);
			}
			else if (source_volumes.flags.test(_dsound_source_volume_use_center_channel_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_center);
			}
			else
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_front);
			}
		}
		else
		{
			if (source_volumes.flags.test(_dsound_source_volume_ambient_mix_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_ambient);
			}
			else if (source_volumes.flags.test(_dsound_source_volume_use_center_channel_bit))
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_center);
			}
			else
			{
				source->set_speaker_mode(_dsound_source_speaker_mode_all);
			}
		}
	}

	source->set_gain(true_gain_db);
	source->set_reverb_gain(source_properties->reverb_gain_db);

	if (force_update || !gain_only)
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
			match_unreachable(THIS_FILE, 1957);
		}

		long pitch = dsound_pitch_from_pitch_cents(source_properties->pitch_in_cents, base_pitch);

		if (force_update || abs(pitch - source->m_pitch_offset) >= 1.5f)
		{
			source->set_pitch((real)pitch);
			source->m_pitch_offset = pitch;
		}
	}

	source->update_volume(force_update);
	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), force_update);

	if (force_update && g_dsound_globals->low_pass_enabled && !sound_class_get(source_properties->sound_class_index)->is_speech())
	{
		source->set_low_pass_filter(g_dsound_globals->global_environment.speaker_filter_frequency);
	}

	source->set_initialized(true);
}

static void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize)
{
	if (playback)
	{
		c_dsound_source *source = platform_source_get(source_index);
		unsigned long random_seed = playback->playback_random_seed;
		real scale = playback->playback_scale;
		long channel_type = source->get_channel_type();

		if (playback->filter
			&& (initialize || !realcmp(playback->playback_scale, source->m_playback_scale)))
		{
			s_platform_sound_source_filter const *filter = playback->filter;
			bool use_parametric_eq = false;
			bool use_band_pass_filter = false;

			switch (filter->filter_type)
			{
			case _sound_filter_parametric_eq:
				use_parametric_eq = true;
				break;
			case _sound_filter_dls2:
				use_band_pass_filter = true;
				break;
			case _sound_filter_both:
				if (channel_type == _sound_channel_source_mono)
				{
					use_parametric_eq = true;
					use_band_pass_filter = true;
				}
				else
				{
					match_assert(THIS_FILE, 2032, false && "Can't use both filters with stereo sounds.");
				}
				break;
			default:
				match_assert(THIS_FILE, 2036, false && "Undefined  filter_type in dsound_platform_source_set_playback");
				break;
			}

			if (use_parametric_eq)
			{
				real frequency = sound_playback_parameter_get_value(&filter->right_filter_frequency, &random_seed, scale);
				real gain_db = sound_playback_parameter_get_value(&filter->right_filter_gain_db, &random_seed, scale);
				long q_coefficient = PIN(filter->filter_width, 0, k_maximum_filter_width);

				source->set_parametric_eq(frequency, gain_db, q_coefficient);
			}

			if (use_band_pass_filter)
			{
				real frequency_center = filter->left_filter_frequency.scale_lower_bound;
				real frequency_width = filter->left_filter_frequency.scale_upper_bound;

				source->set_band_pass_filter(frequency_center, frequency_width);
			}
		}

		source->m_playback_scale = scale;
		dsound_set_effect_data(dsp_effect_header_from_data(playback->dsp_effect_data), playback->dsp_effect_size, source);
	}
}

static s_platform_sound_dsp_effect_header const *dsp_effect_header_from_data(unsigned long const *effect_data)
{
	return (s_platform_sound_dsp_effect_header const *)effect_data;
}

static void dsound_set_effect_data(s_platform_sound_dsp_effect_header const *effect_header, long effect_data_size, c_dsound_source *source)
{
	if (effect_header && effect_data_size)
	{
		c_platform_sound_dsp_effect_iterator dsp_effect_iterator(effect_header, effect_data_size);

		for (; !dsp_effect_iterator.done(); dsp_effect_iterator.next())
		{
			s_platform_sound_effect_data const *effect_data = dsp_effect_iterator.get_sound_effect_data();

			if (!TEST_FLAG(effect_data->header.flags, _platform_sound_effect_disabled_bit))
			{
				c_bit_iterator dsp_effect_index_interator(effect_data->header.dsp_effect_index_flags);

				while (dsp_effect_index_interator.next())
				{
					if (TEST_FLAG(effect_data->header.flags, _platform_sound_effect_high_level_bit))
					{
						match_assert(THIS_FILE, 1775, effect_data->header.effect_size==sizeof(s_dsound_effect_high_level_definition));

						if (effect_data->high_level.effect_type == k_effect_type_distortion)
						{
							static real rail_gain = 0.0f;
							static real midpoint_gain = 10.0f;
							static real base_gain = -10.0f;

							source->set_gain_block(&rail_gain, &midpoint_gain, &base_gain);
						}
					}
				}
			}
		}
	}
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
}

void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits)
{
}

void platform_sound_listener_set_properties(platform_sound_listener_properties const *properties)
{
	bool update_position = false;
	bool update_orientation = false;
	bool update_rolloff = false;

	if (!g_dsound_globals->initialized)
	{
		update_position = true;
		update_orientation = true;
		update_rolloff = true;
		AIL_set_speaker_configuration(g_dsound_globals->mono_driver, NULL, 0, 16.0f);
		AIL_set_speaker_configuration(g_dsound_globals->stereo_driver, NULL, 0, 16.0f);
	}

	if (!update_orientation
		&& (!_realcmp(properties->forward.i, g_dsound_globals->listener.forward.i, 0.05f)
			|| !_realcmp(properties->forward.j, g_dsound_globals->listener.forward.j, 0.05f)
			|| !_realcmp(properties->forward.k, g_dsound_globals->listener.forward.k, 0.05f)
			|| !_realcmp(properties->up.i, g_dsound_globals->listener.up.i, 0.05f)
			|| !_realcmp(properties->up.j, g_dsound_globals->listener.up.j, 0.05f)
			|| !_realcmp(properties->up.k, g_dsound_globals->listener.up.k, 0.05f)))
	{
		update_orientation = true;
	}

	if (update_position || update_orientation || update_rolloff)
	{
		if (update_position)
		{
			AIL_set_listener_3D_position(g_dsound_globals->mono_driver, DSOUND_POINT(properties->position));
			AIL_set_listener_3D_position(g_dsound_globals->stereo_driver, DSOUND_POINT(properties->position));
			g_dsound_globals->listener.position = properties->position;
		}

		if (update_orientation)
		{
			AIL_set_listener_3D_orientation(g_dsound_globals->mono_driver, DSOUND_VECTOR(properties->forward), DSOUND_VECTOR(properties->up));
			AIL_set_listener_3D_orientation(g_dsound_globals->stereo_driver, DSOUND_VECTOR(properties->forward), DSOUND_VECTOR(properties->up));
			g_dsound_globals->listener.forward = properties->forward;
			g_dsound_globals->listener.up = properties->up;
		}

		if (update_rolloff)
		{
			AIL_set_3D_rolloff_factor(g_dsound_globals->mono_driver, 0.0f);
			AIL_set_3D_rolloff_factor(g_dsound_globals->stereo_driver, 0.0f);
		}
	}

	long actual_reverb_count = MIN(k_number_of_listener_environments, properties->reverb_count);

	for (long reverb_index = 0; reverb_index < actual_reverb_count; reverb_index++)
	{
		s_platform_sound_listener_reverb const *reverb = &properties->reverbs[reverb_index];

		match_assert(THIS_FILE, 2188, reverb->reverb_settings);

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

void platform_sound_set_global_environment_parameters(s_sound_global_environment_parameters const *global_environment)
{
	if (!sound_is_disabled())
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

		if (g_dsound_globals->global_environment.speaker_filter_frequency <= g_dsound_globals->low_pass_frequency_threshold)
		{
			g_dsound_globals->low_pass_enabled = true;
		}
		else
		{
			g_dsound_globals->low_pass_enabled = false;
		}
	}
}

void dsound_error_internal(long error_code, char *format)
{
	char const *error_string = "<unknown error>";
	va_list arglist;
	char errorbuf[4096];

	va_start(arglist, format);
	cvsnzprintf(errorbuf, sizeof(errorbuf), format, arglist);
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

	error(_error_silent, "DirectSound:  '%s' (%s#%d)", errorbuf, error_string);
}

void platform_sound_debug_render(void)
{
	if (g_dsound_globals->initialized)
	{
		if (debug_sound_channels)
		{
			char buffer[k_debug_string_length];

			buffer[0] = '\0';
			draw_string_set_tab_stops(NULL, 0);

			c_static_flags<MAXIMUM_SOUND_SOURCES> active_sources;

			active_sources.clear();

			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				unsigned long status = 0;
				c_dsound_source *source = platform_source_get(source_index);

				active_sources.set(source_index, source->can_show_in_debug() && (status & (_dsound_source_status_playing | _dsound_source_status_paused)));
			}

			for (long i = 0; i < NUMBEROF(g_debug_display_source_indices); i++)
			{
				long source_index = g_debug_display_source_indices[i];

				if (source_index != NONE)
				{
					if (active_sources.test(source_index))
					{
						active_sources.set(source_index, false);
					}
					else
					{
						g_debug_display_source_indices[i] = NONE;
					}
				}
			}

			long line_index = 0;

			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				if (active_sources.test(source_index))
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
					c_dsound_source *source = platform_source_get(source_index);
					unsigned long status = 0;

					csnzappendf(buffer, sizeof(buffer), "s%d: %s %s:%d(%s:%d)",
						source_index,
						(status & _dsound_source_status_paused) ? "(paused) " : "",
						source->m_playing_chunk ? sound_permutation_chunk_get_debug_name(source->m_playing_chunk) : "",
						source->m_playing_chunk ? sound_permutation_chunk_get_debug_index(source->m_playing_chunk) : NONE,
						source->m_queued_chunk ? sound_permutation_chunk_get_debug_name(source->m_queued_chunk) : "",
						source->m_queued_chunk ? sound_permutation_chunk_get_debug_index(source->m_queued_chunk) : NONE);
				}

				csstrnzcat(buffer, "|n", sizeof(buffer));
			}

			render_debug_string(buffer);
		}

		if (debug_speaker_output_peak || debug_speaker_output_rms)
		{
			long x_offsets[k_number_of_speaker_meters];
			long y_offsets[k_number_of_speaker_meters];
			s_dsound_output_levels output_levels;
			unsigned long peak_outputs[k_number_of_speaker_meters];
			unsigned long rms_outputs[k_number_of_speaker_meters];
			unsigned long *outputs[k_number_of_speaker_output_types];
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

			csmemset(&output_levels, 0, sizeof(output_levels));

			peak_outputs[_speaker_meter_front_left] = g_dsound_globals->surround_sound_enabled ? output_levels.dwDigitalFrontLeftPeak : output_levels.dwAnalogLeftTotalPeak;
			peak_outputs[_speaker_meter_front_right] = g_dsound_globals->surround_sound_enabled ? output_levels.dwDigitalFrontRightPeak : output_levels.dwAnalogRightTotalPeak;
			peak_outputs[_speaker_meter_back_left] = output_levels.dwDigitalBackLeftPeak;
			peak_outputs[_speaker_meter_back_right] = output_levels.dwDigitalBackRightPeak;
			peak_outputs[_speaker_meter_front_center] = output_levels.dwDigitalFrontCenterPeak;
			peak_outputs[_speaker_meter_low_frequency] = output_levels.dwDigitalLowFrequencyPeak;

			rms_outputs[_speaker_meter_front_left] = g_dsound_globals->surround_sound_enabled ? output_levels.dwDigitalFrontLeftRMS : output_levels.dwAnalogLeftTotalRMS;
			rms_outputs[_speaker_meter_front_right] = g_dsound_globals->surround_sound_enabled ? output_levels.dwDigitalFrontRightRMS : output_levels.dwAnalogRightTotalRMS;
			rms_outputs[_speaker_meter_back_left] = output_levels.dwDigitalBackLeftRMS;
			rms_outputs[_speaker_meter_back_right] = output_levels.dwDigitalBackRightRMS;
			rms_outputs[_speaker_meter_front_center] = output_levels.dwDigitalFrontCenterRMS;
			rms_outputs[_speaker_meter_low_frequency] = output_levels.dwDigitalLowFrequencyRMS;

			outputs[_speaker_output_peak] = peak_outputs;
			outputs[_speaker_output_rms] = rms_outputs;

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
						real gain = (real)outputs[output_type][speaker_index] / (real)k_full_scale_output_level;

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
						real_argb_color bar_colors[4] =
						{
							{ 1.0f, 0.0f, 1.0f, 0.0f },
							{ 1.0f, 0.0f, 1.0f, 0.0f },
							{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f },
							{ 1.0f, MIN(1.0f, bar_level / 0.5f), 1.0f, 0.0f }
						};

						rasterizer_debug_quad_screenspace(bar_points, bar_colors, NUMBEROF(bar_points));

						if (bar_level > 0.5f)
						{
							long peak_height = (long)(bar_level * k_speaker_meter_height);
							point2d local_bar_points[4] =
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
							real_argb_color local_bar_colors[4] =
							{
								{ 1.0f, 1.0f, 1.0f, 0.0f },
								{ 1.0f, 1.0f, 1.0f, 0.0f },
								{ 1.0f, bar_level, 1.0f - bar_level, 0.0f },
								{ 1.0f, bar_level, 1.0f - bar_level, 0.0f }
							};

							rasterizer_debug_quad_screenspace(local_bar_points, local_bar_colors, NUMBEROF(local_bar_points));
						}

						{
							bool draw_peak = true;
							unsigned long elapsed_time = time - g_last_peak_output_time[output_type][speaker_index];
							real_argb_color clip_color = *global_real_argb_red;

							if (outputs[output_type][speaker_index] == k_full_scale_output_level)
							{
								g_last_peak_output_time[output_type][speaker_index] = time;
							}
							else if (elapsed_time <= k_peak_output_hold_time)
							{
								/* still held at full brightness */
							}
							else if (elapsed_time - k_peak_output_hold_time <= k_peak_output_fade_time)
							{
								clip_color.red = PIN(1.0f - (real)(elapsed_time - k_peak_output_hold_time) / k_peak_output_fade_time, 0.0f, 1.0f);
							}
							else
							{
								draw_peak = false;
							}

							if (draw_peak)
							{
								point2d bar_points[4] =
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

								rasterizer_debug_quad_screenspace(bar_points, &clip_color, 1);
							}
						}
					}
				}
			}

			rasterizer_debug_end_screenspace();
			rasterizer_debug_begin(true);
		}

		draw_string_set_tab_stops(NULL, 0);
	}
}
