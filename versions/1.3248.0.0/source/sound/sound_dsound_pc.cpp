#include "mcc/vista.h"

#include "cseries/cseries.h"
#include "cseries/cseries_windows.h"
#include "cseries/cseries_errors.h"
#include "shell/shell.h"
#include "cache/sound_cache.h"
#include "sound/sound_definitions.h"
#include "sound/miles_sound_system.h"
#include "sound_dsound_pc_source.h"
#include "sound/sound_dsound_xbox.h"
#include "sound/platform_sound_effect_postprocess_xbox.h"
#include "sound/platform_sound_effects_xbox.h"
#include <dsound.h>
#include "sound/sound_dsound.h"
#include <stddef.h>
#include "sound/sound_manager_internals.h"
#include "sound/sound_preferences.h"
#include "sound/sound_environment_definitions.h"

#define THIS_FILE "c:\\mcc\\main\\h2\\prjh2a2\\original\\source\\sound\\sound_dsound_pc.cpp"

enum
{
	k_number_of_debug_sound_environment_parameters = 12,
	_speaker_configuration_default = 0,
	k_dsound_base_pitch_22k = -4597,
	k_dsound_base_pitch_44k = -501,
	k_dsound_base_pitch_32k = -2396,
	_sound_sample_rate_48k = 3
};

extern "C" __declspec(dllimport) void WINAPI CoUninitialize(void);

struct IMMDevice : public IUnknown {};
struct IMMDeviceCollection;
struct IMMDeviceEnumerator : public IUnknown
{
	STDMETHOD(EnumAudioEndpoints)(long data_flow, DWORD state_mask, IMMDeviceCollection **devices) = 0;
	STDMETHOD(GetDefaultAudioEndpoint)(long data_flow, long role, IMMDevice **device) = 0;
	STDMETHOD(GetDevice)(WCHAR const *id, IMMDevice **device) = 0;
};


/* Fields between the listener and the mixer are only partially identified. */
struct s_dsound_globals_definition
{
	bool initialized;
	bool surround_sound_enabled;
	byte unknown02[2];
	short platform_source_count;
	c_dsound_source platform_source_data[MAXIMUM_SOUND_SOURCES];
	short source_first_indices[k_number_of_sound_channel_source_types];
	short source_last_indices[k_number_of_sound_channel_source_types];
	platform_sound_listener_properties listener;
	sound_environment listener_environments[k_number_of_simultaneous_sound_environments];
	real listener_environment_gains[k_number_of_simultaneous_sound_environments];
	s_sound_azimuth_image listener_environment_images[k_number_of_simultaneous_sound_environments];
	c_static_array<bool, k_number_of_simultaneous_sound_environments> listener_environments_dirty;
	bool listener_environment_gains_dirty[k_number_of_simultaneous_sound_environments];
	byte unknownf914[0xf9ac - 0xf914];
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
	bool low_pass_enabled;
	long low_pass_frequency_threshold;
};

struct s_sound_environment_source_parameter
{
	unsigned long offset;
	real lower_bound;
	real upper_bound;
	real scale;
	bool is_real;
};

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

struct s_speaker_reverb_definition
{
	s_dsound_i3dl2_buffer reverb;
	long filter_frequency;
	real filter_gain;
};

extern s_sound_environment_source_parameter const g_sound_environment_source_parameters[] =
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

s_speaker_reverb_definition g_supermix_reverb =
{
	{ 0, 0, 0, 0, 0.0f, { 0, 0.0f }, { 0, 0.25f } },
	8000,
	0.0f
};

extern s_dsound_globals_definition *g_dsound_globals;
extern sound_environment g_debug_sound_environment;
extern bool g_platform_debug_sound_environment_dirty;

#undef profile_enter
#undef profile_exit
#undef platform_sound_debug_sound_cache
void profile_enter(wchar_t const *name);
void profile_exit();
void platform_sound_source_update_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index, bool gain_only);
void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize);
void dsound_dispose_audio_device();
void shell_sound_memory_dispose();

c_dsound_source *platform_source_get(long index)
{
	match_assert(THIS_FILE, 261, index>=0 && index<g_dsound_globals->platform_source_count);
	match_assert(THIS_FILE, 262, index<MAXIMUM_SOUND_SOURCES);

	return &g_dsound_globals->platform_source_data[index];
}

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
			*(real *)((byte *)&g_supermix_reverb + parameter->offset) = value;
		}
		else
		{
			*(long *)((byte *)&g_supermix_reverb + parameter->offset) = (long)value;
		}
	}
}

unsigned long dsound_resonance_to_filter_coefficient(real resonance_db)
{
	resonance_db = MIN(resonance_db, 22.5f);

	real gain = power_10(-0.05f * resonance_db);
	unsigned long coefficient = (unsigned long)(32768.0f * gain);

	coefficient = MIN(coefficient, 0xffff);

	return coefficient;
}

HDIGDRIVER *dsound_get_stereo_driver(void)
{
	return &g_dsound_globals->stereo_driver;
}

HDIGDRIVER *dsound_get_mono_driver(void)
{
	return &g_dsound_globals->mono_driver;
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

void platform_sound_set_volume(byte volume)
{
	if (g_dsound_globals)
	{
		g_dsound_globals->volume = volume;
	}
}

bool platform_sound_is_initialized()
{
	return g_dsound_globals->initialized;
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

bool platform_sound_speaker_configuration_changed(void)
{
	bool changed = false;

	if (!sound_is_disabled())
	{
		changed = g_dsound_globals->speaker_configuration != g_dsound_globals->wanted_speaker_configuration;
	}

	return changed;
}

void platform_sound_reset(void)
{
}

bool platform_sound_surround_sound_enabled(void)
{
	return g_dsound_globals->surround_sound_enabled;
}

void platform_sound_codec_set_memory_size(bool use_large_size)
{
}

bool platform_sound_codec_available(void)
{
	return true;
}

void platform_sound_begin_scene(void)
{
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

bool platform_sound_source_verify_sounds(long source_index, s_sound_permutation_chunk const *sound, s_sound_permutation_chunk const *queued_sound)
{
	c_dsound_source *source = platform_source_get(source_index);

	return source->verify_sounds(sound, queued_sound);
}

void platform_sound_set_global_doppler_factor(real doppler_factor)
{
}

void platform_sound_set_global_mixbin_headroom(long mixbin, long headroom_bits)
{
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

__declspec(noinline) void platform_sound_dispose_sources(void)
{
	if (g_dsound_globals)
	{
		platform_sound_flush();

		if (g_dsound_globals->platform_source_data)
		{
			for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
			{
				platform_source_get(source_index)->dispose();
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
	shell_sound_memory_dispose();
}

void platform_sound_debug_sound_cache(c_sound_cache_debugger *debugger)
{
	match_assert(THIS_FILE, 1124, _countof(g_dsound_globals->platform_source_data) >= g_dsound_globals->platform_source_count);

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		source->debug_sound_cache(debugger);
	}
}

void platform_sound_source_queue_sound(long source_index, s_sound_permutation_chunk const *sound)
{
	match_assert(THIS_FILE, 1683, sound);

	c_dsound_source *source = platform_source_get(source_index);

	profile_enter(L"sound_source_queue");
	source->queue_sound(sound);
	profile_exit();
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
	case _sound_sample_rate_48k:
		bend = power_2(source->m_pitch_offset * (1.0f / 4096.0f));
		break;
	default:
		match_unreachable(THIS_FILE, 1755);
	}

	return bend;
}

void platform_sound_source_initialize_properties(long source_index, s_platform_sound_source_properties const *source_properties, s_platform_sound_playback_submit_parameters const *playback, long sound_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	dsound_platform_source_set_playback(source_index, source_properties->listener_index, playback, source_properties->flags.test(_platform_sound_source_suppress_global_effects_bit), true);
	source->set_initialized(false);
	platform_sound_source_update_properties(source_index, source_properties, NULL, sound_index, false);
	source->set_initialized(true);
}

void platform_sound_source_initialize_3d(long source_index)
{
	c_dsound_source *source = platform_source_get(source_index);

	if (!source->is_mono() && !source->is_weapon_sound())
	{
		return;
	}

	source->initialize_3d();
}

void platform_sound_source_update_3d(long source_index, s_platform_sound_voice_update_definition *update)
{
	c_dsound_source *source = platform_source_get(source_index);
	bool force_update = !source->get_3d_ready() || !g_dsound_globals->initialized;

	if (!source->is_mono() && !source->is_weapon_sound())
	{
		return;
	}

	source->set_position(&update->position);
	source->set_obstruction(&update->obstruction);
	source->set_occlusion(&update->occlusion);
	source->set_obstruction_speed(&update->obstruction_interpolation_speed);
	source->set_occlusion_speed(&update->occlusion_interpolation_speed);
	source->update_3d(force_update);
	source->set_3d_ready(true);
}

void platform_sound_source_set_low_pass_cut_off(long source_index, long frequency)
{
	platform_source_get(source_index)->set_low_pass_filter(frequency);
}

#undef memset
#undef strlen
extern "C" void *memset(void *, int, size_t);
extern "C" size_t strlen(char const *);

enum { k_maximum_trace_depth = 128, k_maximum_trace_text_length = 256 };

class c_report_directory
{
public:
	c_report_directory();
	char const *get_path();
	char const *get_path(char const *name);

private:
	char m_path[260];
	char m_full_path[260];
};

extern "C" __declspec(dllimport) int strcpy_s(char *dest, size_t size, char const *source);
extern "C" __declspec(dllimport) void AIL_configure_logging(char const *path, AILTRACECB callback, long level);

extern unsigned long g_reported_miles_delay;
extern long g_last_miles_delay_report_time;
extern bool g_miles_delay_changed;
extern unsigned long g_maximum_miles_delay;

void WINAPI miles_trace_callback(char *text, long nest_depth)
{
	char spacing_text[k_maximum_trace_depth + 1];
	char cleaned_text[k_maximum_trace_text_length + 1];
	size_t length;

	strcpy_s(cleaned_text, sizeof(cleaned_text), text);
	length = strlen(cleaned_text);
	if (cleaned_text[length - 1] == '\n')
	{
		cleaned_text[length - 1] = '\0';
	}

	memset(spacing_text, ' ', sizeof(spacing_text));
	nest_depth = MIN(nest_depth, k_maximum_trace_depth);
	spacing_text[nest_depth] = '\0';

	OutputDebugStringA("Miles: ");
	OutputDebugStringA(spacing_text);
	OutputDebugStringA(text);
	OutputDebugStringA("\n");
}

void sound_set_trace_callback_level(long level)
{
	c_report_directory directory;
	AIL_configure_logging(directory.get_path("mss.log"), miles_trace_callback, level);
}

__declspec(noinline) void miles_delay_update(void)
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

void platform_sound_get_status(s_platform_sound_status *out_platform_status)
{
	match_assert(THIS_FILE, 1606, out_platform_status);
	memset(out_platform_status, 0, sizeof(*out_platform_status));

	for (long source_index = 0; source_index < g_dsound_globals->platform_source_count; source_index++)
	{
		c_dsound_source *source = platform_source_get(source_index);

		match_assert(THIS_FILE, 1613, IN_RANGE(source->m_state, 0, k_number_of_sound_source_states-1));
		out_platform_status->sources_by_state[source->m_state].set(source_index, true);
	}

	for (long channel_type = 0; channel_type < k_number_of_sound_channel_source_types; channel_type++)
	{
		out_platform_status->source_first_indices[channel_type] = g_dsound_globals->source_first_indices[channel_type];
		out_platform_status->source_last_indices[channel_type] = g_dsound_globals->source_last_indices[channel_type];
	}
}

long dsound_get_speaker_count(void)
{
	return g_dsound_globals->speaker_count;
}

struct s_sound_low_pass_cut_off_parameters
{
	real minimum;
	real maximum;
	c_function_definition function;

	__declspec(noinline) bool is_default() const;
};

real source_distance(long listener_index, s_sound_source const *source);
s_sound_low_pass_cut_off_parameters const *sound_definition_get_low_pass_cut_off_parameters(sound_definition const *definition);

real platform_sound_get_low_pass_cut_off(long sound_index)
{
	sound_datum const *sound = sound_get(sound_index);
	sound_definition const *definition = sound_definition_get(sound->definition_index);
	s_sound_low_pass_cut_off_parameters const *parameters = sound_definition_get_low_pass_cut_off_parameters(definition);
	real distance = source_distance(sound->listener_index, &sound->source);

	distance = PIN(distance, parameters->minimum, parameters->maximum);
	real scale = (distance - parameters->minimum) / (parameters->maximum - parameters->minimum);

	scale = (real)PIN(scale, 0.0, 1.0f);
	return parameters->function.evaluate_and_map_to_output_range(scale, 0.0f);
}

bool platform_sound_initialize_sources(s_sound_preferences const *preferences);

void platform_sound_dispose_from_old_structure_bsp(void)
{
	if (g_dsound_globals && platform_sound_speaker_configuration_changed())
	{
		platform_sound_dispose_sources();
		platform_sound_dispose_drivers();

		s_sound_preferences const *preferences;

		read_sound_preferences(&preferences);
		platform_sound_initialize_sources(preferences);
		g_dsound_globals->initialized = true;
	}
}

__declspec(noinline) void dsound_dispose_audio_device(void)
{
	if (!sound_is_disabled())
	{
		CoUninitialize();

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
	}
}

wchar_t const *shell_get_audio_device_id();

static IMMDevice *dsound_get_audio_device_from_id(IMMDeviceEnumerator *enumerator, wchar_t const *id)
{
	if (enumerator && id)
	{
		IMMDevice *device = NULL;
		HRESULT result = enumerator->GetDevice(id, &device);
		return result == 0 ? device : NULL;
	}
	return NULL;
}

IMMDevice *dsound_get_audio_device(void)
{
	IMMDevice *device = NULL;

	if (shell_application_type() == _shell_application_game)
	{
		device = dsound_get_audio_device_from_id(g_dsound_globals->device_enumerator, shell_get_audio_device_id());
	}

	if (!device)
	{
		HRESULT result = g_dsound_globals->device_enumerator->GetDefaultAudioEndpoint(0, 0, &device);

		if (FAILED(result))
		{
			device = NULL;
		}
	}

	return device;
}

void platform_sound_codec_initialize(e_map_memory_configuration configuration)
{
}

void platform_sound_codec_dispose(void)
{
}

void *debug_malloc(size_t size, long alignment_bits, char const *file, long line, char const *type, char const *subtype, char const *name);
void debug_free(void *pointer, char const *file, long line);

void *miles_malloc(size_t size)
{
	return debug_malloc(size, 4, THIS_FILE, 780, NULL, NULL, NULL);
}

void miles_free(void *pointer)
{
	debug_free(pointer, THIS_FILE, 785);
}

enum { k_effect_type_i3dl2_reverb = 12 };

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

struct s_dsound_reverb_effect_description
{
	long effect_type;
	s_dsound_i3dl2_listener I3DL2Reverb;
};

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

enum { k_effect_type_distortion = 4, k_maximum_filter_width = 7 };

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

		for (long bit = m_bit + 1; bit < sizeof(m_flags) * 8 && m_flags >= (unsigned long)FLAG(bit); bit++)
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
				c_bit_iterator dsp_effect_index_iterator(effect_data->header.dsp_effect_index_flags);

				while (dsp_effect_index_iterator.next())
				{
					if (TEST_FLAG(effect_data->header.flags, _platform_sound_effect_high_level_bit))
					{
						match_assert(THIS_FILE, 1910, effect_data->header.effect_size==sizeof(s_dsound_effect_high_level_definition));

						if (effect_data->high_level.effect_type == k_effect_type_distortion)
						{
							real rail_gain = effect_data->high_level.parameters[2].real_value;
							real midpoint_gain = effect_data->high_level.parameters[0].real_value;
							real base_gain = effect_data->high_level.parameters[5].real_value;

							source->set_gain_block(&rail_gain, &midpoint_gain, &base_gain);
						}
					}
				}
			}
		}
	}
}

void dsound_platform_source_set_playback(long source_index, long listener_index, s_platform_sound_playback_submit_parameters const *playback, bool suppress_global_effects, bool initialize)
{
	if (playback)
	{
		c_dsound_source *source = platform_source_get(source_index);
		unsigned long random_seed = playback->playback_random_seed;
		real scale = playback->playback_scale;
		long channel_type = source->get_channel_type();

		if (playback->filter
			&& (initialize || !((real)fabs(playback->playback_scale - source->m_playback_scale) < k_real_epsilon)))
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
					match_assert(THIS_FILE, 2342, false && "Can't use both filters with stereo sounds.");
				}
				break;
			default:
				match_assert(THIS_FILE, 2346, false && "Undefined  filter_type in dsound_platform_source_set_playback");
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

				source->set_band_pass_filter(frequency_center, frequency_width, scale);
			}
		}

		source->m_playback_scale = scale;
		dsound_set_effect_data(dsp_effect_header_from_data(playback->dsp_effect_data), playback->dsp_effect_size, source);
	}
}

unsigned long dsound_frequency_to_filter_coefficient(real frequency)
{
	unsigned long coefficient;
	real normalized_frequency = frequency / 48000.0f;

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

unsigned long dsound_gain_to_filter_coefficient(real gain_db)
{
	real gain = power_10(0.05f * gain_db) - 1.0f;
	long fixed_point_gain = real_to_long_chop(gain * 8192.0f);
	unsigned long value = fixed_point_gain >= 0 ? PIN(fixed_point_gain, 0, 0x7fff) : PIN(0xc000 - fixed_point_gain, 0xc000, 0xdfff);

	return value;
}

real azimuth_intersection(real start_a, real end_a, real start_b, real end_b)
{
	real intersection = MIN(end_a, end_b) - MAX(start_a, start_b);

	return MAX(intersection, 0.0f);
}

enum : long
{
	DSERR_CONTROLUNAVAIL = (long)0x8878001eL,
	DSERR_INVALIDCALL = (long)0x88780032L,
	DSERR_GENERIC = (long)0x80004005L,
	DSERR_OUTOFMEMORY = (long)0x8007000eL,
	DSERR_UNSUPPORTED = (long)0x80004001L,
	DSERR_NODRIVER = (long)0x88780078L,
	DSERR_NOAGGREGATION = (long)0x80040110L
};

void dsound_error_internal(long error_code, char *format)
{
	char const *error_string = "<unknown error>";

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

	error(_error_silent, "DirectSound:  '%s' (%s#%d)", format, error_string, error_code);
}

template bool &c_static_array<bool, k_number_of_simultaneous_sound_environments>::operator[](long index);
template s_sound_manager_reverb &c_static_array<s_sound_manager_reverb, k_number_of_simultaneous_sound_environments>::operator[](long index);

#undef memcmp
extern "C" int memcmp(void const *, void const *, size_t);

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
	}

	if (!update_orientation
		&& (!((real)fabs(properties->forward.i - g_dsound_globals->listener.forward.i) < 0.05f)
			|| !((real)fabs(properties->forward.j - g_dsound_globals->listener.forward.j) < 0.05f)
			|| !((real)fabs(properties->forward.k - g_dsound_globals->listener.forward.k) < 0.05f)
			|| !((real)fabs(properties->up.i - g_dsound_globals->listener.up.i) < 0.05f)
			|| !((real)fabs(properties->up.j - g_dsound_globals->listener.up.j) < 0.05f)
			|| !((real)fabs(properties->up.k - g_dsound_globals->listener.up.k) < 0.05f)))
	{
		update_orientation = true;
	}

	if (update_position || update_orientation || update_rolloff)
	{
		if (update_position)
		{
			AIL_set_listener_3D_position(g_dsound_globals->mono_driver, properties->position.x, properties->position.z, properties->position.y);
			g_dsound_globals->listener.position = properties->position;
		}

		if (update_orientation)
		{
			AIL_set_listener_3D_orientation(g_dsound_globals->mono_driver, properties->forward.i, properties->forward.k, properties->forward.j, properties->up.i, properties->up.k, properties->up.j);
			g_dsound_globals->listener.forward = properties->forward;
			g_dsound_globals->listener.up = properties->up;
		}

		if (update_rolloff)
		{
			AIL_set_3D_rolloff_factor(g_dsound_globals->mono_driver, 0.0f);
		}
	}

	long actual_reverb_count = MIN(k_number_of_simultaneous_sound_environments, properties->reverb_count);

	for (long reverb_index = 0; reverb_index < actual_reverb_count; reverb_index++)
	{
		s_platform_sound_listener_reverb const *reverb = &properties->reverbs[reverb_index];

		match_assert(THIS_FILE, 2476, reverb->reverb_settings);

		if (memcmp(reverb->reverb_settings, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *reverb->reverb_settings;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (memcmp(&g_dsound_globals->listener_environment_images[reverb_index], &reverb->azimuth_image, sizeof(s_sound_azimuth_image))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_images[reverb_index] = reverb->azimuth_image;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}

		if (!((real)fabs(g_dsound_globals->listener_environment_gains[reverb_index] - reverb->gain) < k_real_epsilon)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = reverb->gain;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}

	sound_environment const *sound_environment_definition = &default_sound_environment;

	for (long reverb_index = actual_reverb_count; reverb_index < k_number_of_simultaneous_sound_environments; reverb_index++)
	{
		if (memcmp(sound_environment_definition, &g_dsound_globals->listener_environments[reverb_index], sizeof(sound_environment))
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environments[reverb_index] = *sound_environment_definition;
			g_dsound_globals->listener_environments_dirty[reverb_index] = true;
		}

		if (!((real)fabs(g_dsound_globals->listener_environment_gains[reverb_index] - 0.0f) < k_real_epsilon)
			|| !g_dsound_globals->initialized)
		{
			g_dsound_globals->listener_environment_gains[reverb_index] = 0.0f;
			g_dsound_globals->listener_environment_gains_dirty[reverb_index] = true;
		}
	}
}
